// SPI mode 0, <=500 kHz, oversampled at 24 MHz. No secondary clock domain.
// command (1=read, 2=write), address high, address low, dummy, data...
module spi_bridge(input wire clk,sck,cs,mosi, output wire miso,
 output reg [15:0] addr=0, output reg [7:0] wdata=0, input wire [7:0] rdata,
 output reg write_strobe=0,read_strobe=0);
(* async_reg="true" *) reg [2:0] ss=0,cc=7;
(* async_reg="true" *) reg [1:0] mm=0;
reg [7:0] rx=0,tx=0,command=0;
reg [2:0] bits=0,stage=0;
wire [7:0] received={rx[6:0],mm[1]};
assign miso=cs ? 1'bz : tx[7];
always @(posedge clk) begin
 ss<={ss[1:0],sck}; cc<={cc[1:0],cs}; mm<={mm[0],mosi};
 write_strobe<=0; read_strobe<=0;
 if(cc[2]) begin bits<=0;stage<=0;rx<=0;tx<=0;end
 else begin
  if(ss[2:1]==2'b01) begin
   rx<=received;bits<=bits+1'b1;
   if(bits==7) case(stage)
    0:begin command<=received;stage<=1;end
    1:begin addr[15:8]<=received;stage<=2;end
    2:begin addr[7:0]<=received;stage<=3;end
    3:stage<=4;
    4:begin
     if(command==2) begin wdata<=received;write_strobe<=1;end
     if(command==1) read_strobe<=1;
     stage<=5;
    end
    default:;
   endcase
  end
  // Consume the strobe before changing its address.
  if(stage==5) begin
   if(addr!=16'hf020 && addr!=16'hf030 && addr!=16'hf041) addr<=addr+1'b1;
   stage<=4;
  end
  if(ss[2:1]==2'b10) begin
   if(bits==0) tx<=rdata;else tx<={tx[6:0],1'b0};
  end
 end
end
endmodule
