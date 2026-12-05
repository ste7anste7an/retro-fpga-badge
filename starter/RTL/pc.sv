module pc (
    input  logic        clk, rst,
    input  logic        halt,
    input  logic        debug_write_en,
    input  logic [15:0] debug_data,
    input  logic [2:0]  mode,
    input  logic [15:0] imm,
    input  logic        zero,
    input  logic        negative,
    output logic [15:0] addr
);

logic [15:0] pc;
logic [15:0] next;

always_comb begin 
    if (mode == 3'b010) next = pc + 1; 
    else case (mode[2:1])
        2'b00: if (!mode[0]) next = pc + imm;
               else next = pc - imm;
        2'b01: next = imm;
        2'b10: if (!mode[0]) if (zero)  next = imm;
                             else next = pc + 1;
               else          if (!zero) next = imm;
                             else next = pc + 1;
        2'b11: if (!mode[0]) if (negative)  next = imm;
                             else next = pc + 1;
               else          if (!negative) next = imm;
                             else next = pc + 1;
    endcase
end

always_ff @(posedge clk or negedge rst) begin
    if (!rst) pc <= 16'd0;
    else if (debug_write_en) pc <= debug_data;
    else if (!halt) pc <= next;
end

assign addr = pc;

endmodule
