module top(input wire clk,sck,cs,mosi,ps2_clk,ps2_data, output wire miso,irq,vga_green,vga_hsync,vga_vsync,audio_out, output wire [10:0] leds);
wire [15:0] addr;
wire [7:0] wd,rd;
wire we,re;
spi_bridge bridge(.clk(clk),.sck(sck),.cs(cs),.mosi(mosi),.miso(miso),.addr(addr),.wdata(wd),.rdata(rd),.write_strobe(we),.read_strobe(re));
wire video_we,wide,pclk,locked;
wire [9:0] va;
wire [7:0] vd;
video_clock clockgen(.inclk(clk),.pixel_clk(pclk),.locked(locked));
trs80_vga display(.write_clk(clk),.pixel_clk(pclk),.locked(locked),.wide(wide),
 .write_enable(video_we),.write_addr(va),.write_data(vd),.green(vga_green),.hsync(vga_hsync),.vsync(vga_vsync));
trs80_soc machine(.clk(clk),.ps2_clk(ps2_clk),.ps2_data(ps2_data),.host_addr(addr),.host_wdata(wd),.host_rdata(rd),.host_write(we),.host_read(re),.irq(irq),.leds(leds),.video_write_enable(video_we),.video_write_addr(va),.video_write_data(vd),.wide(wide),.audio_out(audio_out));
endmodule
