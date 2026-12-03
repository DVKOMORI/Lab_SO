module MUXbranch(input [31:0] A, input [31:0] B, input [31:0] C, input [1:0] S, output reg [31:0] out);
    always @(*) begin
        case(S)
            2'b00: out = A;  
            2'b01: out = B;  
            2'b10: out = C;  
            default: out = 32'd0;  
        endcase
    end
endmodule