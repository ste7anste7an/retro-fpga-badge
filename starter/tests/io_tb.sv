`timescale 1ns/1ps
module io_tb;
reg clk=0;always #20.833 clk=~clk;
reg sck=0,cs=1,mosi=0,kclk=1,kdata=1;
wire miso;
top dut(.clk(clk),.sck(sck),.cs(cs),.mosi(mosi),.miso(miso),.ps2_clk(kclk),.ps2_data(kdata),.irq(),.leds(),.vga_green(),.vga_hsync(),.vga_vsync());
task spi_byte(input [7:0] tx,output [7:0] rx);
 for(integer i=7;i>=0;i=i-1)begin
  mosi=tx[i];#1000;sck=1;#5;rx[i]=miso;#995;sck=0;
 end
endtask
reg [7:0] tmp,value;
task begin_spi(input [7:0] cmd,input [15:0] addr);
 cs=0;#500;spi_byte(cmd,tmp);spi_byte(addr[15:8],tmp);spi_byte(addr[7:0],tmp);spi_byte(0,tmp);
endtask
task end_spi;#1000;cs=1;#1000;endtask
task put(input [15:0] a,input [7:0] d);begin_spi(2,a);spi_byte(d,tmp);end_spi();endtask
task get(input [15:0] a,output [7:0] d);begin_spi(1,a);spi_byte(0,d);end_spi();endtask
task ps2(input [7:0] code,input bad_parity);
 reg [10:0] frame;
 frame={1'b1,(~^code)^bad_parity,code,1'b0};
 for(integer i=0;i<11;i=i+1)begin kdata=frame[i];#30000;kclk=0;#30000;kclk=1;end
 kdata=1;#100000;
endtask
initial begin
 #1000;get(16'hf002,value);if(value!==8'h81)$fatal(1,"SPI ID %h",value);
 begin_spi(2,16'h4000);spi_byte(8'h12,tmp);spi_byte(8'h34,tmp);spi_byte(8'h56,tmp);end_spi();
 begin_spi(1,16'h4000);spi_byte(0,value);if(value!==8'h12)$fatal(1,"read byte 0");
 spi_byte(0,value);if(value!==8'h34)$fatal(1,"read byte 1");
 spi_byte(0,value);if(value!==8'h56)$fatal(1,"read byte 2");end_spi();
 put(0,8'h76);put(16'hf000,1);#100000;put(0,8'h00);get(0,value);
 if(value!==8'h76)$fatal(1,"CPU ROM not protected");
 put(16'h4000,8'h99);get(16'h4000,value);if(value!==8'h12)$fatal(1,"host RAM write while running");
 put(16'hf010,8'h02);get(16'hf010,value);if(value!==2)$fatal(1,"key matrix register");
 ps2(8'h1c,0);ps2(8'hf0,0);ps2(8'h1c,0);
 get(16'hf040,value);if(value!==3)$fatal(1,"PS2 FIFO count %h",value);
 begin_spi(1,16'hf041);spi_byte(0,value);if(value!==8'h1c)$fatal(1,"PS2 make %h",value);
 spi_byte(0,value);if(value!==8'hf0)$fatal(1,"PS2 break prefix %h",value);
 spi_byte(0,value);if(value!==8'h1c)$fatal(1,"PS2 break %h",value);end_spi();
 get(16'hf040,value);if(value!==0)$fatal(1,"PS2 FIFO did not drain");
 ps2(8'h32,1);get(16'hf042,value);if(!value[0])$fatal(1,"PS2 parity check");
 get(16'hf040,value);if(value!==0)$fatal(1,"PS2 accepted bad parity");
 $display("SPI bursts, ROM protection, keyboard registers, PS2 make/break/parity: PASS");$finish;
end
initial begin #50000000;$fatal(1,"timeout");end
endmodule
