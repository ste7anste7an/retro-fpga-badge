TV80 from https://github.com/lipro/tv80 commit 880d0207b90f80defd91ade873b0582941244211.
MIT license retained in each source. Local changes: rename the Verilog `do` identifier to `dout` for SystemVerilog compatibility; expose and apply a synchronous clock enable in tv80s.

Additional local changes for the debugger: expose architectural register banks
and an instruction-boundary signal, allow reset PC/SP vectors, maintain the R
register even without external DRAM refresh cycles, and specify a consistent
simulation timescale. These changes do not replace the original MIT license.
