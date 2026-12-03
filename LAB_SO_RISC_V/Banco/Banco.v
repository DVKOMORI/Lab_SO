module Banco(input RW, input CLK, 
input [31:0] WD, 
input [5:0] RD, 
input [5:0] RS, 
input [5:0] RT, 
output [31:0] RS1, 
output [31:0] RS2);
    
	reg [31:0] registradores [0:63];	

always @(posedge CLK) begin
    if (RW && RD != 6'd0) begin
        registradores[RD] <= WD;
    end
	 registradores[0] <= 32'b0;
end

    assign RS1 = registradores[RS];
    assign RS2 = registradores[RT];
	
endmodule	