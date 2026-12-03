module ULA (input [31:0] A, input [31:0] B, input [3:0] S, output reg [31:0] R, output reg Zero);

always @(*) begin
    R = 32'b00000000000000000000000000000000;      
    Zero = 1'b0;    

    case (S)
        4'b0000: R = ~ B;	
		  4'b0001: R = A + B;
        4'b0010: R = A - B;
        4'b0011: R = A * B;
        4'b0100: R = (B != 0) ? (A / B) : 32'b0;
        4'b0101: R = A & B;
        4'b0110: R = A | B;
        4'b0111: R = A ^ B;
		  4'b1000: R = (A < B) ? 32'd1 : 32'd0;
        4'b1001: Zero = (A == B) ? 1'b1 : 1'b0;
        4'b1010: Zero = (A >  B) ? 1'b1 : 1'b0;
        4'b1011: Zero = (A <  B) ? 1'b1 : 1'b0;
        4'b1100: Zero = (A >= B) ? 1'b1 : 1'b0;
        4'b1101: Zero = (A <= B) ? 1'b1 : 1'b0;
		  4'b1110: R = A << B;
		  4'b1111: R = A >> B;

        default: R = 32'b0;  
    endcase
end

endmodule