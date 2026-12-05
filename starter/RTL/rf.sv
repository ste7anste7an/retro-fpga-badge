module rf (
    input  logic        clk, rst,
    input  logic [15:0] in,
    input  logic [3:0]  idx_1,
    input  logic [3:0]  idx_2,
    input  logic [3:0]  idx_write,
    input  logic        write_en,
    input  logic        write_low_en,
    input  logic        write_high_en,
    input  logic        swap_en,
    input  logic [3:0]  debug_idx,
    input  logic [15:0] debug_in,
    input  logic        debug_write_en,
    output logic [15:0] debug_out,
    output logic [15:0] out_1,
    output logic [15:0] out_2
);

logic [15:0] regs[16];
always_ff @(posedge clk or negedge rst) begin
    if (!rst)
        for (int i = 0; i < 16; i++)
            regs[i] <= 16'b0;
    else if (debug_write_en) regs[debug_idx] <= debug_in;
    else if (write_en)      regs[idx_write] <= in;
    else if (write_high_en) regs[idx_write][15:8] <= in[7:0];
    else if (write_low_en)  regs[idx_write][7:0] <= in[7:0];
    else if (swap_en) begin
        regs[idx_1] <= regs[idx_2];
        regs[idx_2] <= regs[idx_1];
    end
end

assign out_1 = regs[idx_1];
assign out_2 = regs[idx_2];
assign debug_out = regs[debug_idx];

endmodule
