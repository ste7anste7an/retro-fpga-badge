// First-order 8-bit pulse-density DAC. Clock directly from the 24 MHz domain.
// Reconstruct through an external analog low-pass filter, then AC couple.
module audio_dac(input wire clk,enable,sample,input wire [7:0] volume,
 output reg audio_out=0);
reg [7:0] residue=0;
wire [7:0] half_gain={1'b0,volume[7:1]};
// Symmetric gain around midscale, with at most half an LSB of DC offset.
wire [7:0] level=sample ? 8'd128+half_gain :
 8'd128-half_gain-{7'b0,volume[0]};
wire [8:0] sum={1'b0,residue}+{1'b0,level};
always @(posedge clk)begin
 if(!enable || volume==0)begin residue<=0;audio_out<=0;end
 else begin residue<=sum[7:0];audio_out<=sum[8];end
end
endmodule
