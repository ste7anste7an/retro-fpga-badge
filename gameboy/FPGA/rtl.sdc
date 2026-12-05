create_clock -name clk -period 41.667 [get_ports {clk}]
# Asynchronous SPI inputs terminate in oversampling synchronizers. SCK <=500kHz.
set_false_path -from [get_ports {sck cs mosi}] -to [get_registers {*bridge*ss[0] *bridge*cc[0] *bridge*mm[0]}]
# PS/2 also enters through two synchronizers; only the first stage is exempt.
set_false_path -from [get_ports {ps2_clk ps2_data}] -to [get_registers {*keyboard*ck[0] *keyboard*dt[0]}]
derive_pll_clocks
create_generated_clock -name gb_clk -source [get_ports clk] -multiply_by 21 -divide_by 120 [get_registers {*machine*gb_clk}]
set_clock_groups -asynchronous -group [get_clocks clk] -group [get_clocks {*clockgen* gb_clk}]
derive_clock_uncertainty
