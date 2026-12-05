module ram #(
    parameter int ADDR_WIDTH = 16
)(
    input  logic                  clk,
    input  logic                  req,
    input  logic                  we,
    input  logic [ADDR_WIDTH-1:0] addr,
    input  logic [15:0]           data_in,
    output logic [15:0]           data,

    input  logic                  req_b,
    input  logic                  we_b,
    input  logic [ADDR_WIDTH-1:0] addr_b,
    input  logic [15:0]           data_in_b,
    output logic [15:0]           data_b,
    output logic                  ready_b
);
    (* ram_style = "block", ramstyle = "M9K" *)
    logic [15:0] mem [0:(1<<ADDR_WIDTH)-1];

    always_ff @(posedge clk) begin
        if (req && we) mem[addr] <= data_in;
        data <= mem[addr];
    end

    always_ff @(posedge clk) begin
        ready_b <= req_b;
        if (req_b && we_b) mem[addr_b] <= data_in_b;
        data_b <= mem[addr_b];
    end

endmodule
