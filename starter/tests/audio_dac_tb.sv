`timescale 1ns/1ps
module audio_dac_tb;
reg clk=0;always #5 clk=~clk;
reg enable=0,sample=0;reg [7:0] volume=0;wire audio;
integer high_count,low_count,previous=-1;
audio_dac dut(.clk(clk),.enable(enable),.sample(sample),.volume(volume),.audio_out(audio));
task count_window(output integer result);
 result=0;repeat(256)begin @(negedge clk);if(audio)result++;end
endtask
initial begin
 repeat(4)@(negedge clk);if(audio!==0)$fatal(1,"Initial mute");
 enable=1;
 for(integer v=0;v<256;v++)begin
  volume=8'(v);sample=1;count_window(high_count);
  sample=0;count_window(low_count);
  if(v==0)begin
   if(high_count!=0||low_count!=0)$fatal(1,"Zero volume still switches");
  end else begin
   if(high_count!=128+v/2||low_count!=128-(v+1)/2)
    $fatal(1,"Wrong density at volume %0d: %0d/%0d",v,high_count,low_count);
  end
  if(high_count-low_count!=v||high_count-low_count<=previous)$fatal(1,"Gain not monotonic");
  previous=high_count-low_count;
 end
 sample=1;enable=0;repeat(4)@(negedge clk);
 if(audio!==0)$fatal(1,"Disabled DAC not silent");
 enable=1;count_window(high_count);if(high_count!=255)$fatal(1,"Resume density");
 volume=0;repeat(4)@(negedge clk);if(audio!==0)$fatal(1,"Runtime mute");
 $display("PDM DAC: all 256 gain levels, exact pulse density, linear/monotonic amplitude, mute and enable: PASS");
 $finish;
end
endmodule
