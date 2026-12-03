module MUX(input [31:0]A, input [31: 0]B, input S, output reg [31:0]out);
	
	always @(*)
	if(S == 0)	begin
		out = A;
	end
	else begin
		out = B;
	end

endmodule