`timescale 1ns/1ps
module debug_tb;
reg clk=0;always #20.833 clk=~clk;
reg [15:0] addr=0;reg [7:0] wd=0;wire [7:0] rd;reg we=0;
trs80_soc dut(.clk(clk),.ps2_clk(1'b1),.ps2_data(1'b1),.host_addr(addr),.host_wdata(wd),.host_rdata(rd),.host_write(we),.host_read(1'b0),.irq(),.leds(),.video_write_enable(),.video_write_addr(),.video_write_data(),.wide());
task put(input [15:0] a,input [7:0] b);@(negedge clk);addr=a;wd=b;we=1;@(negedge clk);we=0;endtask
task paused;
 integer n;n=0;while(!dut.debug_paused && n<10000)begin @(negedge clk);n++;end
 if(!dut.debug_paused)$fatal(1,"pause timed out");
endtask
task check(input [15:0] pc,input [7:0] acc);
 put(16'hf050,8);@(negedge clk);
 if(dut.debug_snapshot[15:0]!==pc)$fatal(1,"PC expected %h got %h",pc,dut.debug_snapshot[15:0]);
 if(dut.debug_snapshot[47:40]!==acc)$fatal(1,"A expected %h got %h",acc,dut.debug_snapshot[47:40]);
endtask
task step;put(16'hf050,4);@(negedge clk);paused();endtask
initial begin
 put(0,8'hc3);put(1,0);put(2,8'h40);
 put(16'h4000,8'h3e);put(16'h4001,8'h12);
 put(16'h4002,8'h01);put(16'h4003,8'h56);put(16'h4004,8'h34);
 put(16'h4005,8'hdd);put(16'h4006,8'h21);put(16'h4007,8'h9a);put(16'h4008,8'h78);
 put(16'h4009,8'h3c);put(16'h400a,8'hcb);put(16'h400b,8'h07);put(16'h400c,8'hfd);put(16'h400d,8'h21);put(16'h400e,8'hbc);put(16'h400f,8'h9a);put(16'h4010,8'hed);put(16'h4011,8'h47);put(16'h4012,8'h76);
 put(16'hf056,0);put(16'hf057,8'h40);put(16'hf058,1);put(16'hf000,1);
 paused();check(16'h4000,8'hff);
 repeat(100)@(negedge clk);check(16'h4000,8'hff);
 step();check(16'h4002,8'h12);
 step();check(16'h4005,8'h12);if(dut.debug_snapshot[63:48]!==16'h3456)$fatal(1,"BC");
 step();check(16'h4009,8'h12);if(dut.debug_snapshot[111:96]!==16'h789a)$fatal(1,"IX prefix");
 step();check(16'h400a,8'h13);
 step();check(16'h400c,8'h26);
 step();check(16'h4010,8'h26);if(dut.debug_snapshot[127:112]!==16'h9abc)$fatal(1,"IY prefix");
 step();check(16'h4012,8'h26);if(dut.debug_snapshot[207:200]!==8'h26)$fatal(1,"ED prefix / I register");
 put(16'h4100,8'hab);addr=16'h4100;repeat(3)@(negedge clk);if(rd!==8'hab)$fatal(1,"paused RAM write");
 put(0,0);addr=0;repeat(3)@(negedge clk);if(rd!==8'hc3)$fatal(1,"paused ROM protection");
 put(16'hf050,2);repeat(400)@(negedge clk);
 put(16'hf050,1);paused();
 // Fast-loader reset vector does not modify ROM.
 put(16'hf000,0);put(16'hf052,9);put(16'hf053,8'h40);put(16'hf054,8'hf0);put(16'hf055,8'hbf);
 put(16'hf056,9);put(16'hf057,8'h40);put(16'hf000,1);paused();check(16'h4009,8'hff);
 if(dut.debug_snapshot[31:16]!==16'hbff0)$fatal(1,"boot SP");
 $display("Debugger: coherent registers, pause/resume, breakpoint, prefix-aware instruction step, RAM access and boot vector: PASS");$finish;
end
endmodule
