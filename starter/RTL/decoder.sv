module decoder (
    input  logic  [15:0] instr,
    output logic  [3:0]  alu_op,
    output logic  [3:0]  rf_idx_1,
    output logic  [3:0]  rf_idx_2,
    output logic  [3:0]  rf_idx_write,
    output logic  [7:0]  rf_in,
    output logic         rf_write_en,
    output logic         rf_write_high_en,
    output logic         rf_write_low_en,
    output logic         rf_swap_en,
    output logic         flag_write_en,
    output logic         halt_instruction,
    output logic         cycle_read,
    output logic         alu_use_imm_idx_2,
    output logic  [7:0]  alu_b_lower,
    output logic  [2:0]  pc_mode,
    output logic         pc_imm_mux,
    output logic  [7:0]  pc_imm,
    output logic         ram_addr_mux,
    output logic         ram_we,
    output logic         ram_req,
    output logic signed [1:0] sp_change,
    output logic  [1:0]  wb_src
);

always_comb begin
    alu_op = 'b0;
    rf_idx_1 = 'b0;
    rf_idx_2 = 'b0;
    rf_idx_write = 'b0;
    rf_in = 'b0;
    rf_write_en = 'b0;
    rf_write_high_en = 'b0;
    rf_write_low_en = 'b0;
    rf_swap_en = 'b0;
    flag_write_en = 'b0;
    halt_instruction = 'b0;
    cycle_read = 'b0;
    alu_use_imm_idx_2 = 'b0;
    alu_b_lower = 'b0;
    pc_mode = 'b010;
    pc_imm_mux = 'b0;
    pc_imm = 'b0;
    ram_addr_mux = 'b0;
    ram_we = 'b0;
    ram_req = 'b0;
    sp_change = 'b0;
    wb_src = 'b0;
    
    case (instr[15:14])
        2'b00: begin
            if (instr[11:8] == 4'hf)
                halt_instruction = 1'b1;
            else if (instr[11:8] == 4'hd) begin
                cycle_read = 1'b1;
                rf_write_en = 1'b1;
                rf_idx_write = 4'd0;
            end else begin
                flag_write_en = 1'b1;
                alu_op = instr[11:8];
                rf_idx_1 = instr[7:4];
                rf_idx_2 = instr[3:0];
                rf_idx_write = instr[7:4];
                rf_write_en = 1'b1;
                if (alu_op[3:1] == 3'b100) begin
                    alu_use_imm_idx_2 = 1'b1;
                    alu_b_lower = 8'(instr[3:0]);
                end
            end
        end
        2'b01: begin
            if (instr[13]) begin
                flag_write_en = 1'b1;
                alu_op = 4'b0001;
                rf_idx_1 = instr[7:4];
                rf_idx_2 = instr[3:0];
            end
            else begin
                rf_in = instr[7:0];
                rf_idx_write = instr[11:8];
                if (instr[12]) begin
                    rf_write_high_en = 1'b1;
                end else begin
                    rf_write_low_en = 1'b1;
                end
            end
        end
        2'b10: begin
            if (instr[13]) begin
                ram_req = 1'b1;
                ram_addr_mux = 1'b1;
                if (instr[11]) begin
                    rf_write_en = 1'b1;
                    sp_change = 'b1;
                    rf_idx_write = instr[3:0];
                    wb_src = 2'b10;
                end else begin
                    ram_we = 1'b1;
                    sp_change = -'b1;
                    rf_idx_1 = instr[3:0];
                end
            end else if (instr[12])
                if (instr[11]) begin
                    rf_idx_1 = instr[7:4];
                    rf_idx_2 = instr[3:0];
                    rf_swap_en = 1'b1;
                end else begin
                    rf_idx_1 = instr[3:0];
                    rf_idx_write = instr[7:4];
                    rf_write_en = 1'b1;
                    wb_src = 2'b11;
                end
            else if (instr[11]) begin
                    rf_idx_1 = instr[7:4];
                    rf_idx_2 = instr[3:0];
                    ram_req = 1'b1;
                    ram_we = 1'b1;
                end else begin
                    rf_idx_2 = instr[3:0];
                    rf_idx_write = instr[7:4];
                    ram_req = 1'b1;
                    rf_write_en = 1'b1;
                    wb_src = 2'b10;
            end
        end
        2'b11: begin
            pc_mode = instr[13:11];
            rf_idx_1 = instr[3:0];
            pc_imm = instr[7:0];
            if (instr[13:12] == 2'b00) pc_imm_mux = 1'b1;
        end
    endcase
end

endmodule
