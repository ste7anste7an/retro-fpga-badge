module top(input wire clk,sck,cs,mosi,ps2_clk,ps2_data,
 output wire miso,irq,vga_green,vga_hsync,vga_vsync,audio_out,output wire [10:0] leds);
wire [15:0] addr;wire [7:0] wd,rd;wire we,re,pclk,locked;
spi_bridge bridge(.clk(clk),.sck(sck),.cs(cs),.mosi(mosi),.miso(miso),.addr(addr),.wdata(wd),.rdata(rd),.write_strobe(we),.read_strobe(re));
video_clock clockgen(.inclk(clk),.pixel_clk(pclk),.locked(locked));
wire [7:0] soc_rd,ps2_byte,ps2_count,ps2_status;
ps2_receiver keyboard(.clk(clk),.ps2_clk(ps2_clk),.ps2_data(ps2_data),
 .pop(re&&addr==16'hf041),.clear_errors(we&&addr==16'hf042),.data(ps2_byte),.count(ps2_count),.status(ps2_status));
assign rd=addr==16'hf040 ? ps2_count:addr==16'hf041 ? ps2_byte:addr==16'hf042 ? ps2_status:soc_rd;
gameboy_soc machine(.clk(clk),.pixel_clk(pclk),.locked(locked),.host_addr(addr),.host_wdata(wd),.host_write(we),.host_rdata(soc_rd),
 .vga_green(vga_green),.vga_hsync(vga_hsync),.vga_vsync(vga_vsync),.audio_out(audio_out),.leds(leds));
assign irq=ps2_count!=0;
endmodule
