create_clock -name clk -period 41.667 [get_ports {clk}]
# Asynchronous SPI inputs terminate in oversampling synchronizers. SCK <=500kHz.
set_false_path -from [get_ports {sck cs mosi}] -to [get_registers {*bridge*ss[0] *bridge*cc[0] *bridge*mm[0]}]
# PS/2 also enters through two synchronizers; only the first stage is exempt.
set_false_path -from [get_ports {ps2_clk ps2_data}] -to [get_registers {*machine*keyboard*ck[0] *machine*keyboard*dt[0]}]
# Wide-mode bit is resynchronized at the pixel-clock boundary.
set_false_path -to [get_registers {*display*wide_sync[0]}]
derive_pll_clocks
derive_clock_uncertainty
