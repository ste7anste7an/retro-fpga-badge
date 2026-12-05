`timescale 1ns/1ps
module audio_tb;
reg clk=0;always #20.833 clk=~clk;
reg [15:0] addr=0;reg [7:0] wd=0;reg we=0;
wire sound;wire [7:0] rd;
integer clocks=0,first_edge,period_clocks,tone_file,byte_value;
integer pulse_count;
always @(posedge clk)clocks<=clocks+1;
trs80_soc dut(.clk(clk),.ps2_clk(1'b1),.ps2_data(1'b1),.host_addr(addr),
 .host_wdata(wd),.host_rdata(rd),.host_write(we),.host_read(1'b0),
 .irq(),.leds(),.video_write_enable(),.video_write_addr(),.video_write_data(),
 .wide(),.audio_out(sound));
task put(input [15:0] a,input [7:0] b);
 @(negedge clk);addr=a;wd=b;we=1;@(negedge clk);we=0;
endtask
task level(input [7:0] value,input expected);
 put(16'hf000,0);repeat(10)@(negedge clk);
 if(sound!==0)$fatal(1,"Sound during CPU reset");
 // LD A,value; OUT (FF),A; HALT -- exercise the real CPU I/O path.
 put(0,8'h3e);put(1,value);put(2,8'hd3);put(3,8'hff);put(4,8'h76);
 put(16'hf000,1);
 wait(!dut.halt_n);repeat(4)@(negedge clk);
 addr=16'hf001;repeat(3)@(negedge clk);
 if(rd!==value)$fatal(1,"Port FF=%h, read=%h",value,rd);
 density(expected?255:0);
endtask
task density(input integer expected);
 pulse_count=0;repeat(256)begin @(negedge clk);if(sound)pulse_count++;end
 if(pulse_count!=expected)$fatal(1,"Expected %0d PDM pulses, got %0d",expected,pulse_count);
endtask
initial begin
 addr=16'hf005;repeat(4)@(negedge clk);if(rd!==0)$fatal(1,"Volume must power up muted");
 put(16'hf005,255);addr=16'hf005;repeat(4)@(negedge clk);if(rd!==255)$fatal(1,"Volume register readback");
 level(0,0);level(1,1);level(2,0);level(3,1);
 level(5,0); // Cassette motor suppresses audio even with bit 0 high.
 level(9,1); // Wide-video mode must not mute game sound.
 put(16'hf050,1);wait(dut.debug_paused);repeat(2)@(negedge clk);
 if(sound!==0)$fatal(1,"Debugger pause did not mute sound");
 put(16'hf050,2);repeat(4)@(negedge clk);
 density(255);
 put(16'hf005,128);density(192);
 put(16'hf005,0);repeat(4)@(negedge clk);density(0);
 put(16'hf005,255);density(255);
 put(16'hf000,0);repeat(4)@(negedge clk);
 if(sound!==0)$fatal(1,"Reset did not silence audio");
 // Execute the user-facing CMD example and measure its actual audio period.
 tone_file=$fopen("examples/audio-test.cmd","rb");
 if(!tone_file)$fatal(1,"Missing audio-test.cmd");
 byte_value=$fgetc(tone_file);if(byte_value!=1)$fatal(1,"CMD load record");
 byte_value=$fgetc(tone_file);if(byte_value!=17)$fatal(1,"CMD load length");
 byte_value=$fgetc(tone_file);if(byte_value!=0)$fatal(1,"CMD address low");
 byte_value=$fgetc(tone_file);if(byte_value!=8'h52)$fatal(1,"CMD address high");
 for(integer i=0;i<15;i++)begin byte_value=$fgetc(tone_file);put(16'h5200+16'(i),8'(byte_value));end
 $fclose(tone_file);
 put(16'hf052,0);put(16'hf053,8'h52);put(16'hf000,1);
 @(posedge dut.port_ff[0]);first_edge=clocks;
 @(posedge dut.port_ff[0]);period_clocks=clocks-first_edge;
 if(period_clocks<36240 || period_clocks>36280)$fatal(1,"Tone period %0d clocks",period_clocks);
 put(16'hf000,0);repeat(4)@(negedge clk);
 if(sound!==0)$fatal(1,"Tone did not stop on reset");
 $display("Audio: real Z80 OUT FF, PDM gain over SPI registers, motor/pause/reset mute and gain persistence: PASS");
 $display("Audio example: ~662 Hz, measured full period %0d system clocks: PASS",period_clocks);
 $finish;
end
initial begin #5000000;$fatal(1,"Audio test timed out");end
endmodule
