module alu (
    input  logic [15:0] a,
    input  logic [15:0] b,
    input  logic [3:0]  op,
    output logic [15:0] out,
    output logic        zero,
    output logic        negative,
    output logic        carry,
    output logic        overflow,
    output logic        fault
);

always_comb begin
    logic [31:0] res;

    {zero, negative, carry, overflow, fault, res} = 'b0;

    case (op)
        4'b0000: begin 
            {carry, out} = a + b;
            overflow = ~(a[15] ^ b[15]) & (out[15] ^ a[15]);
        end
        4'b0001: begin
            out = a - b;
            carry = (a < b);
            overflow = (a[15] ^ b[15]) & (out[15] ^ a[15]);
        end
        4'b0010: begin 
            res = $signed(a) * $signed(b);
            out = res[15:0];
            overflow = (res[31:16] != {16{res[15]}});
        end
        4'b0101: out = a & b;
        4'b0110: out = a | b;
        4'b0111: out = a ^ b;
        4'b1000: {carry, out} = {1'b0, a} << b;
        4'b1001: {out, carry} = {a, 1'b0} >> b;
        4'b1010: out = ~a;
        default: begin 
            fault = 1'b1;
            out = 16'b0;
        end
    endcase

    if (out == 16'b0) zero = 1'b1;

    negative = out[15];
end

endmodule
