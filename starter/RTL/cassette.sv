// Tape negative-edge interval queues, microseconds. All timing in FPGA.
module cassette(input wire clk,motor,clear_latch,negative_edge,reset,
 output reg latch=0,input wire play_write,input wire [7:0] play_data,
 input wire rec_read,output wire [7:0] rec_data,status,play_free,rec_count);
reg [4:0] us_div=0;
wire tick=us_div==23;
always @(posedge clk) if(tick) us_div<=0;else us_div<=us_div+1'b1;
(* ramstyle="logic" *) reg [15:0] play_fifo[0:63];
(* ramstyle="logic" *) reg [15:0] rec_fifo[0:63];
reg [6:0] pw=0,pr=0,rw=0,rr=0;
wire [6:0] play_used=pw-pr,rec_used=rw-rr;
reg [15:0] countdown=0,elapsed=0;
reg active=0,play_half=0,rec_half=0,seen_edge=0;
reg [7:0] play_low=0;
reg underrun=0,overflow=0;
assign play_free=8'd64-{1'b0,play_used};
assign rec_count={1'b0,rec_used};
assign rec_data=rec_used==0 ? 8'hff : (rec_half ? rec_fifo[rr[5:0]][15:8] : rec_fifo[rr[5:0]][7:0]);
assign status={3'b0,motor,active,overflow,underrun,latch};
always @(posedge clk) begin
 if(clear_latch) latch<=0;
 if(reset) begin
  pw<=0;pr<=0;rw<=0;rr<=0;countdown<=0;elapsed<=0;active<=0;
  play_half<=0;rec_half<=0;seen_edge<=0;underrun<=0;overflow<=0;latch<=0;
 end else begin
  if(play_write) begin
   play_half<=~play_half;
   if(!play_half) play_low<=play_data;
   else if(play_used<64) begin play_fifo[pw[5:0]]<={play_data,play_low};pw<=pw+1'b1;end
   else overflow<=1;
  end
  if(rec_read && rec_used!=0) begin rec_half<=~rec_half;if(rec_half) rr<=rr+1'b1;end
  if(!motor) begin active<=0;elapsed<=0;seen_edge<=0;end
  else begin
   if(!active && play_used!=0) begin countdown<=play_fifo[pr[5:0]];pr<=pr+1'b1;active<=1;end
   else if(tick && active) begin
    if(countdown>1) countdown<=countdown-1'b1;
    else begin
     latch<=1;
     if(play_used!=0) begin countdown<=play_fifo[pr[5:0]];pr<=pr+1'b1;end
     else begin active<=0;underrun<=1;end
    end
   end
   if(tick && elapsed!=16'hffff) elapsed<=elapsed+1'b1;
   if(negative_edge) begin
    if(seen_edge) begin
     if(rec_used<64) begin rec_fifo[rw[5:0]]<=elapsed;rw<=rw+1'b1;end
     else overflow<=1;
    end
    seen_edge<=1;elapsed<=0;
   end
  end
 end
end
endmodule
