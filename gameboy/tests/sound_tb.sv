`timescale 1ns/1ps
module sound_tb;
reg clk=0;always #119.047 clk=~clk;reg rst=1,wr=0;reg [15:0] a=0;reg [7:0] din=0;wire [7:0] dout;wire [15:0] left,right;wire [3:0] c1,c2,c3,c4;
sound dut(.clk(clk),.rst(rst),.a(a),.dout(dout),.din(din),.rd(1'b1),.wr(wr),.left(left),.right(right),.ch1_level(c1),.ch2_level(c2),.ch3_level(c3),.ch4_level(c4));
task put(input [15:0] addr,input [7:0] value);@(negedge clk);a=addr;din=value;wr=1;@(negedge clk);wr=0;endtask
integer min_level,max_level;
initial begin
 for(integer channel=0;channel<4;channel++)begin
  rst=1;repeat(8)@(negedge clk);rst=0;
  for(integer i=16;i<=38;i++)put(16'hff00+16'(i),0);
  put(16'hff26,8'h80);put(16'hff24,8'h77);put(16'hff25,8'(17<<channel));
  case(channel)
   0:begin put(16'hff11,8'h80);put(16'hff12,8'hf0);put(16'hff13,8'hd6);put(16'hff14,8'h86);end
   1:begin put(16'hff16,8'h80);put(16'hff17,8'hf0);put(16'hff18,8'hd6);put(16'hff19,8'h86);end
   2:begin for(integer i=0;i<16;i++)put(16'hff30+16'(i),8'hf0);put(16'hff1a,8'h80);put(16'hff1c,8'h20);put(16'hff1d,8'hd6);put(16'hff1e,8'h86);end
   3:begin put(16'hff21,8'hf0);put(16'hff22,8'h35);put(16'hff23,8'h80);end
  endcase
  min_level=65535;max_level=0;
  repeat(100000)begin @(negedge clk);if(left<min_level)min_level=left;if(left>max_level)max_level=left;if(left!==right)$fatal(1,"Stereo routing");end
  if(max_level<=min_level||max_level==0)$fatal(1,"Silent/stuck Game Boy APU channel %0d",channel+1);
  $display("Game Boy APU channel %0d: PCM min=%0d max=%0d PASS",channel+1,min_level,max_level);
  case(channel)
   0:put(16'hff12,0);1:put(16'hff17,0);2:put(16'hff1a,0);3:put(16'hff21,0);
  endcase
  repeat(4)@(negedge clk);if(left!==0||right!==0)$fatal(1,"Channel DAC disable");
  put(16'hff26,0);repeat(4)@(negedge clk);if(left!==0||right!==0)$fatal(1,"Master mute");
 end
 $finish;
end
endmodule
