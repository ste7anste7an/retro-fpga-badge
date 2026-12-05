// TUDCTF2026: 32 KiB ROM-only cartridge, native DMG framebuffer and mono audio.
module gameboy_soc(input wire clk,pixel_clk,locked,
 input wire [15:0] host_addr,input wire [7:0] host_wdata,input wire host_write,
 output reg [7:0] host_rdata,output wire vga_green,vga_hsync,vga_vsync,audio_out,
 output wire [10:0] leds);
reg run=0;reg [7:0] keys=0,gain=0;
always @(posedge clk)if(host_write)begin
 if(host_addr==16'hf000)run<=host_wdata[0];
 if(host_addr==16'hf002)keys<=host_wdata;
 if(host_addr==16'hf005)gain<=host_wdata;
end
reg [1:0] divider=0;reg gb_clk=0;
always @(posedge pixel_clk)begin
 if(!locked)begin divider<=0;gb_clk<=0;end
 else if(divider==2)begin divider<=0;gb_clk<=~gb_clk;end
 else divider<=divider+1'b1;
end
(* async_reg="true" *) reg [1:0] run_sync=0;
(* async_reg="true" *) reg [7:0] keys_meta=0,keys_sync=0;
always @(posedge gb_clk)begin run_sync<={run_sync[0],run};keys_meta<=keys;keys_sync<=keys_meta;end
wire reset=!run_sync[1] || !locked;
wire [15:0] cart_addr,left,right;wire [7:0] cart_out;wire [7:0] cart_in;reg [7:0] cartridge_q;
wire cart_wr,cart_rd,hs,vs,valid,fault,done;wire [1:0] pixel;
(* ramstyle="M9K" *) reg [7:0] cartridge[0:32767];
reg [7:0] host_rom_q;
always @(posedge clk)begin
 if(host_write && !run && host_addr<16'h8000)cartridge[host_addr[14:0]]<=host_wdata;
 host_rom_q<=cartridge[host_addr[14:0]];
end
always @(posedge gb_clk)cartridge_q<=cartridge[cart_addr[14:0]];
assign cart_in=cart_addr<16'h8000 ? cartridge_q : 8'hff;
boy core(.rst(reset),.clk(gb_clk),.phi(),.a(cart_addr),.dout(cart_out),.din(cart_in),
 .wr(cart_wr),.rd(cart_rd),.key(keys_sync),.hs(hs),.vs(vs),.cpl(),.pixel(pixel),.valid(valid),
 .left(left),.right(right),.done(done),.fault(fault));
wire [7:0] fb_byte,frame_number;wire frame_ready;
gameboy_video video(.pixel_clk(pixel_clk),.write_clk(gb_clk),.reset(reset),
 .pixel(pixel),.valid(valid),.frame_sync(vs),.host_clk(clk),.host_addr(host_addr[12:0]),
 .host_byte(fb_byte),.frame_number(frame_number),.frame_ready(frame_ready),
 .green(vga_green),.hsync(vga_hsync),.vsync(vga_vsync));
reg [7:0] gain_meta=0,gain_sync=0;reg [1:0] run_pixel=0;
always @(posedge pixel_clk)begin gain_meta<=gain;gain_sync<=gain_meta;run_pixel<={run_pixel[0],run};end
wire [16:0] stereo_sum={1'b0,left}+{1'b0,right};
wire [7:0] mono=stereo_sum[15:8];
wire [15:0] attenuated=mono*gain_sync;
reg [7:0] residue=0;reg audio=0;
wire [8:0] pdm_sum={1'b0,residue}+{1'b0,attenuated[15:8]};
always @(posedge pixel_clk)begin
 if(!run_pixel[1] || gain_sync==0)begin residue<=0;audio<=0;end
 else begin residue<=pdm_sum[7:0];audio<=pdm_sum[8];end
end
assign audio_out=audio;
(* async_reg="true" *) reg [2:0] flags_meta=0,flags_sync=0;
reg [7:0] frame_meta=0,frame_sync=0;
always @(posedge clk)begin flags_meta<={fault,frame_ready,run_sync[1]};flags_sync<=flags_meta;frame_meta<=frame_number;frame_sync<=frame_meta;end
always @*begin
 host_rdata=8'hff;
 if(host_addr<16'h8000)host_rdata=host_rom_q;
 else if(host_addr>=16'ha000 && host_addr<16'hb680)host_rdata=fb_byte;
 else case(host_addr)
 16'hf000:host_rdata={7'b0,run};
 16'hf001:host_rdata={5'b0,flags_sync};
 16'hf002:host_rdata=keys;
 16'hf003:host_rdata=8'h47;
 16'hf004:host_rdata=1;
 16'hf005:host_rdata=gain;
 16'hf006:host_rdata=frame_sync;
 16'hf010:host_rdata=cart_addr[7:0];
 16'hf011:host_rdata=cart_addr[15:8];
 default:;
 endcase
end
assign leds={8'b0,flags_sync[2],frame_ready,run};
endmodule
