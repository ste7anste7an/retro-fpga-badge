// 24 MHz * 21 / 20 = 25.2 MHz: 800*525*60 Hz VGA timing.
module video_clock(input wire inclk,output wire pixel_clk,locked);
`ifdef VERILATOR
assign pixel_clk=inclk;
assign locked=1'b1;
`else
wire [4:0] clocks;
altpll #(.inclk0_input_frequency(41667),.clk0_multiply_by(21),.clk0_divide_by(20),
 .compensate_clock("CLK0"),.operation_mode("NORMAL"),.pll_type("AUTO"),
 .intended_device_family("Cyclone IV E"),.width_clock(5)) pll(
 .inclk({1'b0,inclk}),.areset(1'b0),.clk(clocks),.locked(locked),
 .clkena(6'b111111),.extclkena(4'b1111),.pfdena(1'b1),.pllena(1'b1));
assign pixel_clk=clocks[0];
`endif
endmodule
