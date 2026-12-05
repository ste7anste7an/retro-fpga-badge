// Receive-only PS/2 set-2 byte FIFO. External pull-ups/level shifter required.
module ps2_receiver(input wire clk,ps2_clk,ps2_data,pop,clear_errors,
 output wire [7:0] data,count,status);
(* async_reg="true" *) reg [2:0] ck=7,dt=7;
reg [7:0] filter=8'hff;
reg filtered=1,previous=1;
reg [10:0] frame=0;
reg [3:0] bits=0;
reg [15:0] timeout_count=0;
(* ramstyle="logic" *) reg [7:0] fifo[0:15];
reg [4:0] wr=0,rd=0;
reg parity_error=0,overflow=0;
wire [10:0] incoming={dt[2],frame[10:1]};
wire [4:0] used=wr-rd;
assign count={3'b0,used};
assign data=wr==rd ? 8'hff:fifo[rd[3:0]];
assign status={6'b0,overflow,parity_error};
always @(posedge clk)begin
 ck<={ck[1:0],ps2_clk};dt<={dt[1:0],ps2_data};filter<={filter[6:0],ck[2]};
 if(&filter)filtered<=1;else if(~|filter)filtered<=0;
 previous<=filtered;
 if(clear_errors)begin parity_error<=0;overflow<=0;end
 if(pop && wr!=rd)rd<=rd+1'b1;
 if(bits!=0)begin
  if(timeout_count==48000)begin bits<=0;timeout_count<=0;parity_error<=1;end
  else timeout_count<=timeout_count+1'b1;
 end
 if(previous && !filtered)begin
  timeout_count<=0;frame<=incoming;
  if(bits==10)begin
   bits<=0;
   if(!incoming[0] && incoming[10] && (^incoming[9:1]))begin
    if(used<16)begin fifo[wr[3:0]]<=incoming[8:1];wr<=wr+1'b1;end
    else overflow<=1;
   end else parity_error<=1;
  end else bits<=bits+1'b1;
 end
end
endmodule
