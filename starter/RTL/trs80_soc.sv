// Minimal Model I: 12 KiB ROM, 32 KiB RAM, 1 KiB VRAM, keyboard, port FF.
module trs80_soc(input wire clk,ps2_clk,ps2_data,input wire [15:0] host_addr,
 input wire [7:0] host_wdata,output reg [7:0] host_rdata,
 input wire host_write,host_read,output wire irq,output wire [10:0] leds,
 output wire video_write_enable,output wire [9:0] video_write_addr,
 output wire [7:0] video_write_data,output wire wide,audio_out);
reg running=0;
reg [7:0] keys[0:7];
reg [7:0] port_ff=0;
reg [7:0] audio_volume=0; // Power-up mute; independent of CPU reset/launch.
reg [24:0] phase=0;
wire [24:0] phase_next=phase+25'd1774080;
wire cpu_tick=phase_next>=25'd24000000;
always @(posedge clk) if(cpu_tick) phase<=phase_next-25'd24000000;else phase<=phase_next;
reg debug_pause_request=0,debug_paused=0,debug_step=0,step_departed=0;
reg break_enable=0,skip_break=0;
reg [15:0] break_address=0,boot_pc=0,boot_sp=16'hffff;
wire [255:0] debug_regs;
reg [255:0] debug_snapshot=0;
wire instruction_boundary;
wire break_hit=break_enable && !skip_break && debug_regs[15:0]==break_address;
wire stop_boundary=instruction_boundary && (debug_pause_request || break_hit || (debug_step && step_departed));
wire cpu_en=cpu_tick && !debug_paused && !stop_boundary;
always @(posedge clk)begin
 if(!running)begin debug_paused<=0;debug_pause_request<=0;debug_step<=0;step_departed<=0;skip_break<=0;end
 else begin
  if(stop_boundary)begin debug_paused<=1;debug_pause_request<=0;debug_step<=0;end
  if(cpu_en && debug_step)step_departed<=1;
  if(cpu_en && instruction_boundary)skip_break<=0;
 end
 if(host_write && host_addr==16'hf050)begin
  if(host_wdata[0])debug_pause_request<=1;
  if(host_wdata[1])begin debug_paused<=0;debug_pause_request<=0;debug_step<=0;skip_break<=1;end
  if(host_wdata[2] && debug_paused)begin debug_paused<=0;debug_pause_request<=0;debug_step<=1;step_departed<=0;skip_break<=1;end
  if(host_wdata[3])debug_snapshot<=debug_regs;
 end
 if(host_write)case(host_addr)
  16'hf052:boot_pc[7:0]<=host_wdata;
  16'hf053:boot_pc[15:8]<=host_wdata;
  16'hf054:boot_sp[7:0]<=host_wdata;
  16'hf055:boot_sp[15:8]<=host_wdata;
  16'hf056:break_address[7:0]<=host_wdata;
  16'hf057:break_address[15:8]<=host_wdata;
  16'hf058:break_enable<=host_wdata[0];
  default:;
 endcase
end
integer k;
initial for(k=0;k<8;k=k+1) keys[k]=0;
wire [15:0] a;
wire [7:0] dout;
reg [7:0] din;
wire mreq_n,iorq_n,rd_n,wr_n,halt_n;
tv80s cpu(.boot_pc(boot_pc),.boot_sp(boot_sp),.debug_regs(debug_regs),.debug_boundary(instruction_boundary),.reset_n(running),.clk(clk),.cen(cpu_en),.wait_n(1'b1),.int_n(1'b1),
 .nmi_n(1'b1),.busrq_n(1'b1),.di(din),.dout(dout),.A(a),.mreq_n(mreq_n),
 .iorq_n(iorq_n),.rd_n(rd_n),.wr_n(wr_n),.halt_n(halt_n),.m1_n(),.rfsh_n(),.busak_n());
(* ramstyle="M9K" *) reg [7:0] rom[0:12287];
(* ramstyle="M9K" *) reg [7:0] ram[0:32767];
(* ramstyle="M9K" *) reg [7:0] video[0:1023];
reg [7:0] rom_q,ram_q,video_q,host_rom_q,host_ram_q,host_video_q;
always @(posedge clk) begin
 rom_q<=rom[a[13:0]];ram_q<=ram[a[14:0]];video_q<=video[a[9:0]];
 if(running && !mreq_n && !wr_n && cpu_en) begin
  if(a>=16'h4000 && a<16'hc000) ram[a[14:0]]<=dout;
  if(a>=16'h3c00 && a<16'h4000) video[a[9:0]]<=dout;
 end
end
always @(posedge clk) begin
 host_rom_q<=rom[host_addr[13:0]];host_ram_q<=ram[host_addr[14:0]];
 host_video_q<=video[host_addr[9:0]];
 if(host_write && (!running || debug_paused)) begin
  if(host_addr<16'h3000 && !running) rom[host_addr[13:0]]<=host_wdata;
  if(host_addr>=16'h4000 && host_addr<16'hc000) ram[host_addr[14:0]]<=host_wdata;
  if(host_addr>=16'h3c00 && host_addr<16'h4000) video[host_addr[9:0]]<=host_wdata;
 end
end
reg [7:0] key_data;
wire tape_latch;
always @* begin
 key_data=0;
 for(integer r=0;r<8;r=r+1) if(a[r]) key_data=key_data|keys[r];
 din=8'hff;
 if(!mreq_n) begin
  if(a<16'h3000) din=rom_q;
  else if(a>=16'h3800 && a<16'h3c00) din=key_data;
  else if(a>=16'h3c00 && a<16'h4000) din=video_q;
  else if(a>=16'h4000 && a<16'hc000) din=ram_q;
 end else if(!iorq_n && a[7:0]==8'hff) din={tape_latch,~port_ff[3],6'b111111};
end
reg io_written=0;
wire ff_write=running && !iorq_n && !wr_n && a[7:0]==8'hff && !io_written;
always @(posedge clk) begin
 if(!running) begin port_ff<=0;io_written<=0;end
 else begin
  if(iorq_n || wr_n) io_written<=0;
  if(ff_write) begin port_ff<=dout;io_written<=1;end
 end
 if(host_write && host_addr==16'hf000) running<=host_wdata[0];
 if(host_write && host_addr==16'hf005) audio_volume<=host_wdata;
 if(host_write && host_addr>=16'hf010 && host_addr<16'hf018) keys[host_addr[2:0]]<=host_wdata;
end
wire [7:0] ps2_byte,ps2_count,ps2_status;
ps2_receiver keyboard(.clk(clk),.ps2_clk(ps2_clk),.ps2_data(ps2_data),
 .pop(host_read && host_addr==16'hf041),
 .clear_errors(host_write && host_addr==16'hf042),
 .data(ps2_byte),.count(ps2_count),.status(ps2_status));
wire [7:0] tape_status,tape_play_free,tape_rec_count,tape_rec_data;
cassette tape(.clk(clk),.motor(port_ff[2] && !debug_paused),.clear_latch(ff_write),
 .negative_edge(ff_write && dout[1:0]==2 && port_ff[1:0]!=2),.latch(tape_latch),
 .reset(host_write && host_addr==16'hf021),
 .play_write(host_write && host_addr==16'hf020),.play_data(host_wdata),
 .rec_read(host_read && host_addr==16'hf030),.rec_data(tape_rec_data),
 .status(tape_status),.play_free(tape_play_free),.rec_count(tape_rec_count));
always @* begin
 host_rdata=8'hff;
 if(host_addr<16'h3000) host_rdata=host_rom_q;
 else if(host_addr>=16'h3c00 && host_addr<16'h4000) host_rdata=host_video_q;
 else if(host_addr>=16'h4000 && host_addr<16'hc000) host_rdata=host_ram_q;
 else case(host_addr)
  16'hf000:host_rdata={7'b0,running};
  16'hf001:host_rdata=port_ff;
  16'hf002:host_rdata=8'h81;
  16'hf003:host_rdata=3;
  16'hf004:host_rdata={6'b0,halt_n,running};
  16'hf005:host_rdata=audio_volume;
  16'hf022:host_rdata=tape_play_free;
  16'hf023:host_rdata=tape_rec_count;
  16'hf024:host_rdata=tape_status;
  16'hf030:host_rdata=tape_rec_data;
  16'hf040:host_rdata=ps2_count;
  16'hf041:host_rdata=ps2_byte;
  16'hf042:host_rdata=ps2_status;
  16'hf050:host_rdata={4'b0,debug_step,debug_pause_request,debug_paused,running};
  16'hf052:host_rdata=boot_pc[7:0];
  16'hf053:host_rdata=boot_pc[15:8];
  16'hf054:host_rdata=boot_sp[7:0];
  16'hf055:host_rdata=boot_sp[15:8];
  16'hf056:host_rdata=break_address[7:0];
  16'hf057:host_rdata=break_address[15:8];
  16'hf058:host_rdata={7'b0,break_enable};
  default:if(host_addr>=16'hf060 && host_addr<16'hf080)host_rdata=debug_snapshot[host_addr[4:0]*8 +:8];
  else if(host_addr>=16'hf010 && host_addr<16'hf018) host_rdata=keys[host_addr[2:0]];
 endcase
end
wire video_cpu_write=running && !mreq_n && !wr_n && cpu_en && a>=16'h3c00 && a<16'h4000;
wire video_host_write=host_write && (!running || debug_paused) && host_addr>=16'h3c00 && host_addr<16'h4000;
assign video_write_enable=video_cpu_write || video_host_write;
assign video_write_addr=video_host_write ? host_addr[9:0]:a[9:0];
assign video_write_data=video_host_write ? host_wdata:dout;
assign wide=port_ff[3];
// Big80-compatible Model I cassette-bit sound. Tape transfers stay silent.
audio_dac sound(.clk(clk),.enable(running && !debug_paused && !port_ff[2]),
 .sample(port_ff[0]),.volume(audio_volume),.audio_out(audio_out));
assign irq=tape_rec_count!=0 || tape_play_free>32;
assign leds={7'b0,tape_latch,port_ff[2],~halt_n,running};
endmodule
