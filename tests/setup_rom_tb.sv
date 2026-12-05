`timescale 1ns/1ps
module setup_rom_tb;
reg clk=0;always #20 clk=~clk;
reg [15:0] addr=0;reg [7:0] wd=0;reg we=0;
wire [7:0] rd;
trs80_soc dut(.clk(clk),.ps2_clk(1'b1),.ps2_data(1'b1),.host_addr(addr),.host_wdata(wd),.host_rdata(rd),.host_write(we),.host_read(1'b0),.irq(),.leds());
integer i;
initial begin
 $readmemh("starter/roms/setup-monitor.hex",dut.rom);
 for(i=0;i<32768;i=i+1)dut.ram[i]=0;
 for(i=0;i<1024;i=i+1)dut.video[i]=32;
 @(negedge clk);addr=16'hf000;wd=1;we=1;@(negedge clk);we=0;
 repeat(1000000)@(negedge clk);
 for(i=0;i<576;i=i+1)if(dut.video[i]!==dut.rom[256+i])$fatal(1,"Setup ROM screen mismatch at %d",i);
 if(dut.video[0]!==8'h52||dut.video[1]!==8'h45)$fatal(1,"Setup title absent");
 $display("Original setup ROM executes through TV80 and fills TRS-80 video RAM: PASS");$finish;
end
endmodule
