// One 2-bit framebuffer, two BRAM ports. VGA and SPI share the read port.
// Host address is stable across SPI's dummy byte; its CDC/cache latency is <1us.
module gameboy_video(input wire pixel_clk,write_clk,reset,
 input wire [1:0] pixel,input wire valid,frame_sync,
 input wire host_clk,input wire [12:0] host_addr,output wire [7:0] host_byte,
 output reg [7:0] frame_number=0,output reg frame_ready=0,
 output reg green=0,hsync=1,vsync=1);
(* ramstyle="M9K" *) reg [1:0] framebuffer[0:23039];
reg [14:0] write_pos=0;reg old_vs=0;
always @(posedge write_clk)begin
 old_vs<=frame_sync;
 if(reset)begin write_pos<=0;old_vs<=0;frame_ready<=0;frame_number<=0;end
 else if(frame_sync && !old_vs)begin
  if(write_pos==23040)begin frame_ready<=1;frame_number<=frame_number+1'b1;end
  write_pos<=0;
 end else if(valid && write_pos<23040)begin
  framebuffer[write_pos]<=pixel;write_pos<=write_pos+1'b1;
 end
end
reg [9:0] h=0,v=0;reg [7:0] column=0,row=0;reg [1:0] subx=0,suby=0;
wire visible=h>=80&&h<560&&v>=24&&v<456;
wire vga_request=visible&&subx==0;
wire [14:0] vga_address=({7'b0,row}<<7)+({7'b0,row}<<5)+{7'b0,column};
(* async_reg="true" *) reg [12:0] addr_meta=0,addr_sync=0;
reg [12:0] old_address=0,read_tag_address=0;
reg [2:0] issue_part=0;reg [1:0] read_tag_part=0;
reg read_was_vga=0,read_was_host=0;reg [1:0] read_data=0,display_pixel=0;
reg [7:0] work_byte[0:1],cache_byte[0:1];
reg [12:0] work_tag[0:1],cache_tag[0:1];
reg [2:0] work_mask[0:1];reg [1:0] cache_valid=0;
wire [12:0] requested_byte=addr_sync+{12'b0,issue_part[2]};
wire [14:0] read_address=vga_request?vga_address:{requested_byte,issue_part[1:0]};
reg [1:0] vis_pipe=0,hs_pipe=3,vs_pipe=3;reg [3:0] rank_pipe0=0,rank_pipe1=0;
reg [1:0] ready_sync=0;
function automatic [3:0] dither_rank(input [1:0] x,y);
 case({y,x})
 4'b0000:dither_rank=0;4'b0001:dither_rank=7;4'b0010:dither_rank=3;
 4'b0100:dither_rank=6;4'b0101:dither_rank=5;4'b0110:dither_rank=2;
 4'b1000:dither_rank=4;4'b1001:dither_rank=1;default:dither_rank=8;
 endcase
endfunction
always @(posedge pixel_clk)begin
 addr_meta<=host_addr;addr_sync<=addr_meta;old_address<=addr_sync;
 ready_sync<={ready_sync[0],frame_ready};
 if(h==799)begin h<=0;if(v==524)v<=0;else v<=v+1'b1;end else h<=h+1'b1;
 if(h>=80&&h<560)begin
  if(subx==2)begin subx<=0;column<=column+1'b1;end else subx<=subx+1'b1;
 end else begin subx<=0;column<=0;end
 if(h==799)begin
  if(v>=24&&v<456)begin if(suby==2)begin suby<=0;row<=row+1'b1;end else suby<=suby+1'b1;end
  else begin suby<=0;row<=0;end
 end
 // Synchronous port B; the read tag follows the same latency as read_data.
 read_data<=framebuffer[read_address<23040?read_address:15'd0];
 read_was_vga<=vga_request;read_was_host<=!vga_request && addr_sync==old_address;read_tag_part<=issue_part[1:0];read_tag_address<=requested_byte;
 if(addr_sync!=old_address)issue_part<=0;
 else if(!vga_request)issue_part<=issue_part+1'b1;
 if(read_was_vga)display_pixel<=read_data;
 else if(read_was_host)begin
  case(read_tag_part)
   0:begin work_byte[read_tag_address[0]][1:0]<=read_data;work_tag[read_tag_address[0]]<=read_tag_address;work_mask[read_tag_address[0]]<=1;end
   1:if(work_tag[read_tag_address[0]]==read_tag_address)begin work_byte[read_tag_address[0]][3:2]<=read_data;work_mask[read_tag_address[0]][1]<=1;end
   2:if(work_tag[read_tag_address[0]]==read_tag_address)begin work_byte[read_tag_address[0]][5:4]<=read_data;work_mask[read_tag_address[0]][2]<=1;end
   3:if(work_tag[read_tag_address[0]]==read_tag_address && work_mask[read_tag_address[0]]==7)begin
    cache_byte[read_tag_address[0]]<={read_data,work_byte[read_tag_address[0]][5:0]};
    cache_tag[read_tag_address[0]]<=read_tag_address;cache_valid[read_tag_address[0]]<=1;
   end
  endcase
 end
 vis_pipe<={vis_pipe[0],visible&&ready_sync[1]};
 hs_pipe<={hs_pipe[0],!(h>=656&&h<752)};
 vs_pipe<={vs_pipe[0],!(v>=490&&v<492)};
 rank_pipe0<=dither_rank(subx,suby);rank_pipe1<=rank_pipe0;
 green<=vis_pipe[1] && ((display_pixel==0)||
  (display_pixel==1&&rank_pipe1<6)||(display_pixel==2&&rank_pipe1<3));
 hsync<=hs_pipe[1];vsync<=vs_pipe[1];
end
// Two-byte read-ahead: SPI address increments must not wait for a new RAM scan.
reg [7:0] byte_meta0=0,byte_meta1=0,byte_sync0=0,byte_sync1=0;
reg [12:0] tag_meta0=0,tag_meta1=0,tag_sync0=0,tag_sync1=0;
reg [1:0] valid_meta=0,valid_sync=0;
always @(posedge host_clk)begin
 byte_meta0<=cache_byte[0];byte_meta1<=cache_byte[1];byte_sync0<=byte_meta0;byte_sync1<=byte_meta1;
 tag_meta0<=cache_tag[0];tag_meta1<=cache_tag[1];tag_sync0<=tag_meta0;tag_sync1<=tag_meta1;
 valid_meta<=cache_valid;valid_sync<=valid_meta;
end
assign host_byte=host_addr[0] ? ((valid_sync[1] && tag_sync1==host_addr)?byte_sync1:8'd0) :
 ((valid_sync[0] && tag_sync0==host_addr)?byte_sync0:8'd0);
endmodule
