`timescale 1ns/1ps
module spi_video_tb;
reg clk=0,pclk=0,wclk=0;always #20.833 clk=~clk;always #19.841 pclk=~pclk;always #119.047 wclk=~wclk;
reg sck=0,cs=1,mosi=0,reset=1,valid=0,vs=0;reg [1:0] pixel=0;
wire miso,we,re;wire [15:0] addr;wire [7:0] wd,rd,frames;wire ready,g,hs,vgs;
spi_bridge bridge(.clk(clk),.sck(sck),.cs(cs),.mosi(mosi),.miso(miso),.addr(addr),.wdata(wd),.rdata(rd),.write_strobe(we),.read_strobe(re));
gameboy_video dut(.pixel_clk(pclk),.write_clk(wclk),.reset(reset),.pixel(pixel),.valid(valid),.frame_sync(vs),.host_clk(clk),.host_addr(addr[12:0]),.host_byte(rd),.frame_number(frames),.frame_ready(ready),.green(g),.hsync(hs),.vsync(vgs));
task spi_byte(input [7:0] tx,output [7:0] rx);
 for(integer bit_index=7;bit_index>=0;bit_index--)begin mosi=tx[bit_index];#250;sck=1;#5;rx[bit_index]=miso;#245;sck=0;end
endtask
reg [7:0] tmp,value;integer pos,x,y,sx,sy,index,shade,rank;reg expected;
task read_burst(input [15:0] base,input integer size);
 cs=0;#500;spi_byte(1,tmp);spi_byte(base[15:8],tmp);spi_byte(base[7:0],tmp);spi_byte(0,tmp);
 for(integer i=0;i<size;i++)begin spi_byte(0,value);if(value!==8'(base+i))$fatal(1,"SPI 2MHz framebuffer %h: expected %h got %h",base+i,8'(base+i),value);end
 #1000;cs=1;#1000;
endtask
initial begin
 repeat(4)@(negedge wclk);reset=0;
 for(integer i=0;i<23040;i++)begin valid=1;pixel=2'((i>>2)>>((i&3)*2));@(negedge wclk);end
 valid=0;vs=1;repeat(2)@(negedge wclk);vs=0;#500;
 if(!ready)$fatal(1,"Frame capture count");
 read_burst(16'ha000,128);read_burst(16'ha0f0,512);read_burst(16'hb5f0,144);
 wait(dut.h==0&&dut.v==0);@(negedge pclk);
 repeat(420000)begin
  @(negedge pclk);pos=(dut.v*800+dut.h+420000-3)%420000;x=pos%800;y=pos/800;
  expected=0;
  if(x>=80&&x<560&&y>=24&&y<456)begin
   sx=(x-80)/3;sy=(y-24)/3;index=(sy*160+sx)/4;shade=(index>>((sx%4)*2))&3;
   case(((y-24)%3)*3+(x-80)%3)
   0:rank=0;1:rank=7;2:rank=3;3:rank=6;4:rank=5;5:rank=2;6:rank=4;7:rank=1;default:rank=8;
   endcase
   expected=rank<(9-shade*3);
  end
  if(g!==expected)$fatal(1,"VGA pixel %0d,%0d expected %b got %b",x,y,expected,g);
  if(hs!==!(x>=656&&x<752)||vgs!==!(y>=490&&y<492))$fatal(1,"VGA sync position");
 end
 $display("VGA: every pixel, all four dithered shades, scale, blanking and sync positions: PASS");
 $display("Video: native framebuffer capture and 2MHz SPI bursts/read-ahead across address/page boundaries while VGA runs: PASS");$finish;
end
initial begin #50000000;$fatal(1,"SPI video timeout");end
endmodule
