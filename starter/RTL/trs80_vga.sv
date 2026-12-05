// 640x480 @60 Hz, negative syncs. 64x16 cells, green text/block graphics.
module trs80_vga(input wire write_clk,pixel_clk,locked,wide,
 input wire write_enable,input wire [9:0] write_addr,input wire [7:0] write_data,
 output reg green=0,hsync=1,vsync=1);
(* ramstyle="M9K" *) reg [7:0] screen[0:1023];
always @(posedge write_clk) if(write_enable) screen[write_addr]<=write_data;
reg [9:0] h=0,v=0;
reg [1:0] wide_sync=0;
reg [7:0] character;
wire visible=h<640 && v>=48 && v<432;
// Explicit cell counters avoid a long divide/modulo path at pixel rate.
reg [3:0] subpixel=0;
reg [5:0] column=0;
reg [4:0] subline=0;
reg [3:0] row=0;
wire [4:0] wide_pixel={1'b0,subpixel}+(column[0]?5'd10:5'd0);
wire [9:0] address={row,(wide_sync[1]?{column[5:1],1'b0}:column)};
reg visible_q=0,hs_q=1,vs_q=1;
reg [3:0] cx=0,cy=0;
`include "font4x7.vh"
reg on;
always @* begin
 on=0;
 if(visible_q) begin
  if(character[7]) on=character[((cy/4)*2)+(cx<2?0:1)];
  else if(cy>=2 && cy<9 && cx<4) on=(glyph(character[6:0],3'(cy-2)) & (4'b1000>>cx))!=0;
 end
end
always @(posedge pixel_clk) begin
 wide_sync<={wide_sync[0],wide};
 if(!locked)begin h<=0;v<=0;subpixel<=0;column<=0;subline<=0;row<=0;green<=0;hsync<=1;vsync<=1;end
 else begin
  if(h==799)begin h<=0;if(v==524)v<=0;else v<=v+1'b1;end else h<=h+1'b1;
  if(h<640)begin
   if(subpixel==9)begin subpixel<=0;column<=column+1'b1;end
   else subpixel<=subpixel+1'b1;
  end else begin subpixel<=0;column<=0;end
  if(h==799)begin
   if(v>=48 && v<432)begin
    if(subline==23)begin subline<=0;row<=row+1'b1;end
    else subline<=subline+1'b1;
   end else begin subline<=0;row<=0;end
  end
  character<=screen[address];
  visible_q<=visible;
  cx<=wide_sync[1] ? {1'b0,wide_pixel[4:2]}:{1'b0,subpixel[3:1]};
  cy<=subline[4:1];
  hs_q<=!(h>=656 && h<752);vs_q<=!(v>=490 && v<492);
  green<=on;hsync<=hs_q;vsync<=vs_q;
 end
end
endmodule
