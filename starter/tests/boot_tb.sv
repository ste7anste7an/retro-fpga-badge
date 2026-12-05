`timescale 1ns/1ps
module boot_tb;
reg clk=0;always #20.833 clk=~clk;
reg [15:0] addr=0;
reg [7:0] wd=0;
wire [7:0] rd;
reg we=0,re=0;
trs80_soc dut(.clk(clk),.ps2_clk(1'b1),.ps2_data(1'b1),.host_addr(addr),.host_wdata(wd),.host_rdata(rd),.host_write(we),.host_read(re),.irq(),.leds());
task put(input [15:0] a,input [7:0] d);
 @(negedge clk);addr=a;wd=d;we=1;@(negedge clk);we=0;
endtask
task run_cycles(input integer n);repeat(n) @(negedge clk);endtask
task enter;
 put(16'hf016,1);run_cycles(1200000);put(16'hf016,0);run_cycles(1200000);
endtask
integer x;
initial begin
 $readmemh("roms/model1-level2.hex",dut.rom);
 for(x=0;x<32768;x=x+1) dut.ram[x]=0;
 for(x=0;x<1024;x=x+1) dut.video[x]=32;
 put(16'hf000,1);
 run_cycles(12000000);
 $display("SCREEN AFTER BOOT, PC=%h",dut.cpu.i_tv80_core.PC);
 for(x=0;x<1024;x=x+1) begin
  $write("%c",dut.video[x]<32 ? dut.video[x]+64 : dut.video[x]);
  if(x%64==63) $write("\n");
 end
 enter();run_cycles(120000000);
 $display("SCREEN AFTER ENTER, PC=%h",dut.cpu.i_tv80_core.PC);
 for(x=0;x<1024;x=x+1) begin
  $write("%c",dut.video[x]<32 ? dut.video[x]+64 : dut.video[x]);
  if(x%64==63) $write("\n");
 end
 $finish;
end
endmodule
