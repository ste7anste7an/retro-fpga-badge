module spi (
    input  logic sck,
    input  logic cs,
    input  logic mosi,
    output logic miso,

    output spi_pkg::cpu_request_t request = spi_pkg::NONE,
    output logic                  release_toggle = 1'b0,
    input  logic                  release_ack,
    output logic [15:0]           argv0,
    output logic [15:0]           argv1,
    input  logic                  done,
    input  logic [15:0]           response
);
    import spi_pkg::*;

    logic [15:0] shift_in;
    logic [15:0] shift_out;
    logic [3:0] sck_count;

    logic [15:0] input_word;
    logic [15:0] output_word;

    logic done_meta = 1'b0, done_sck = 1'b0;
    logic release_ack_meta = 1'b0, release_ack_sck = 1'b0;
    logic cs_aborted = 1'b0;

    typedef enum logic [3:0] {
        READ_COMMAND,

        READ_RAM_ADDRESS,

        WRITE_RAM_ADDRESS,
        WRITE_RAM_DATA,

        READ_REGISTER_INDEX,

        WRITE_REGISTER_INDEX,
        WRITE_REGISTER_VALUE,

        BREAKPOINT_ADDRESS,

        WAIT_RESPONSE,
        WRITE_RESPONSE,
        DISCARD_FRAME
    } state_t;
    state_t state;

    return_t return_val = NO_COMMANDS_RAN;
    logic busy;

    assign busy = request != NONE || done_sck ||
                  release_ack_sck != release_toggle;

    assign input_word = {shift_in[14:0], mosi};

    always_ff @(posedge sck or posedge cs) begin
        if (cs) begin
            shift_in     <= 16'b0;
            sck_count    <= 4'b0;
            state        <= READ_COMMAND;
            output_word <= 16'b0;
            if (request != NONE) cs_aborted <= 1'b1;
        end else begin
            shift_in     <= input_word;
            sck_count    <= sck_count + 1'b1;

            done_meta <= done;
            done_sck  <= done_meta;
            release_ack_meta <= release_ack;
            release_ack_sck  <= release_ack_meta;
            if (done_sck && request != NONE &&
                (cs_aborted || (request != READ_RAM &&
                                request != READ_REGISTER &&
                                request != READ_CPU_STATE))) begin
                request        <= NONE;
                release_toggle <= ~release_toggle;
                cs_aborted     <= 1'b0;
            end
            
            if (sck_count == 4'b1111) begin
                output_word <= 16'b0;
                case (state)
                    READ_COMMAND: if (input_word == 16'h6) begin
                        if (busy)
                            output_word <= ERR_CPU_BUSY;
                        else begin
                            output_word <= return_val;
                            return_val  <= SUCCESS;
                        end
                    end
                    else if (input_word == 16'h0) begin
                        state <= READ_COMMAND;
                    end
                    else if (busy) begin
                        return_val <= ERR_CPU_BUSY;
                        state <= DISCARD_FRAME;
                    end
                    else case (input_word)
                        16'h1: state <= READ_RAM_ADDRESS;
                        16'h2: state <= WRITE_RAM_ADDRESS;
                        16'h3: state <= READ_REGISTER_INDEX;
                        16'h4: state <= WRITE_REGISTER_INDEX;
                        16'h5: state <= BREAKPOINT_ADDRESS;
                        default: begin
                            state <= READ_COMMAND;
                            if (input_word >= 16'hc) begin
                                return_val <= ERR_INVALID_COMMAND;
                                state <= DISCARD_FRAME;
                            end
                            else begin
                                if (input_word == 16'ha) begin
                                    output_word <= 16'b0;
                                    state <= WAIT_RESPONSE;
                                end
                                case (input_word)
                                    16'h7: request <= HALT_CPU;
                                    16'h8: request <= START_CPU;
                                    16'h9: request <= STEP_ONE;
                                    16'ha: request <= READ_CPU_STATE;
                                    16'hb: request <= CLEAR_RAM;
                                    default: ;
                                endcase
                                return_val <= COMMAND_SENT;
                            end
                        end
                    endcase
                    WRITE_RAM_ADDRESS: begin
                        argv0 <= input_word;
                        state <= WRITE_RAM_DATA;
                    end
                    WRITE_RAM_DATA: begin
                        state      <= READ_COMMAND;
                        if (busy) begin
                            return_val <= ERR_CPU_BUSY;
                            state <= DISCARD_FRAME;
                        end
                        else begin
                            argv1      <= input_word;
                            request    <= WRITE_RAM;
                            return_val <= COMMAND_SENT;
                        end
                    end
                    READ_RAM_ADDRESS: begin
                        if (busy) begin
                            state      <= DISCARD_FRAME;
                            return_val <= ERR_CPU_BUSY;
                        end
                        else begin
                            argv0      <= input_word;
                            output_word <= 16'b0;
                            state      <= WAIT_RESPONSE;
                            request    <= READ_RAM;
                            return_val <= COMMAND_SENT;
                        end
                    end
                    READ_REGISTER_INDEX: begin
                        if (busy) begin
                            state      <= DISCARD_FRAME;
                            return_val <= ERR_CPU_BUSY;
                        end
                        else begin
                            argv0      <= input_word;
                            output_word <= 16'b0;
                            state      <= WAIT_RESPONSE;
                            request    <= READ_REGISTER;
                            return_val <= COMMAND_SENT;
                        end
                    end
                    BREAKPOINT_ADDRESS: begin
                        state      <= READ_COMMAND;
                        if (busy) begin
                            return_val <= ERR_CPU_BUSY;
                            state <= DISCARD_FRAME;
                        end
                        else begin
                            argv0      <= input_word;
                            request    <= SET_BREAKPOINT;
                            return_val <= COMMAND_SENT;
                        end
                    end
                    WRITE_REGISTER_INDEX: begin
                        argv0 <= input_word;
                        state <= WRITE_REGISTER_VALUE;
                    end
                    WRITE_REGISTER_VALUE: begin
                        state      <= READ_COMMAND;
                        if (busy) begin
                            return_val <= ERR_CPU_BUSY;
                            state <= DISCARD_FRAME;
                        end
                        else begin
                            argv1      <= input_word;
                            request    <= WRITE_REGISTER;
                            return_val <= COMMAND_SENT;
                        end
                    end
                    WAIT_RESPONSE: begin
                        if (done_sck) begin 
                            output_word <= 16'b1;
                            state       <= WRITE_RESPONSE;
                        end
                    end
                    WRITE_RESPONSE: begin
                        output_word <= response;
                        request     <= NONE;
                        release_toggle <= ~release_toggle;
                        state       <= READ_COMMAND;
                    end
                    DISCARD_FRAME: ;
                    default: begin
                        state      <= DISCARD_FRAME;
                        return_val <= ERR_INVALID_STATE;
                    end
                endcase
            end
        end
    end

    always_ff @(negedge sck or posedge cs) begin
        if (cs) shift_out <= 16'b0;
        else if (sck_count == 4'b0) shift_out <= output_word;
        else shift_out <= {shift_out[14:0], 1'b0};
    end
    assign miso = shift_out[15];
endmodule
