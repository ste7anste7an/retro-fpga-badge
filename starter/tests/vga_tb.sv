`timescale 1ns/1ps
module vga_tb;
reg pixel_clk=0,write_clk=0;always #19.841 pixel_clk=~pixel_clk;always #20.833 write_clk=~write_clk;
reg we=0;reg [9:0] addr=0;reg [7:0] data=32;wire g,h,v;
trs80_vga dut(.write_clk(write_clk),.pixel_clk(pixel_clk),.locked(1'b1),.wide(1'b0),.write_enable(we),.write_addr(addr),.write_data(data),.green(g),.hsync(h),.vsync(v));
integer greens=0,hs=0,vs=0,lower=0,number=0,alias_letter=0,ascii_letter=0;
initial begin
 for(integer i=0;i<1024;i=i+1)begin @(negedge write_clk);we=1;addr=10'(i);data=i==0?8'h81:i==1?8'h72:i==2?8'h32:i==3?8'h12:i==4?8'h52:32;end
 @(negedge write_clk);we=0;
 wait(dut.h==0 && dut.v==0);@(negedge pixel_clk);
 repeat(420000)begin @(negedge pixel_clk);if(g)begin
  greens++;
  if(dut.h>=10 && dut.h<20)lower++;
  if(dut.h>=20 && dut.h<30)number++;
  if(dut.h>=30 && dut.h<40)alias_letter++;
  if(dut.h>=40 && dut.h<50)ascii_letter++;
 end if(!h)hs++;if(!v)vs++;end
 if(hs!=50400 || vs!=1600)$fatal(1,"VGA sync dimensions %0d %0d",hs,vs);
 if(lower!=32 || number!=48 || alias_letter!=64 || ascii_letter!=64 || greens!=240)
  $fatal(1,"VGA character decode: lower=%0d digit=%0d alias=%0d ASCII=%0d total=%0d",lower,number,alias_letter,ascii_letter,greens);
 $display("VGA 800x525 totals, sync widths, green semigraphics and blanking: PASS");$finish;
end
endmodule
