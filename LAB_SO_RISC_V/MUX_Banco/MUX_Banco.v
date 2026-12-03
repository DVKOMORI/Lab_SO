module MUX_Banco (input [5:0] A, input [5:0] B, input [5:0] C, input [1:0] S, output reg [5:0]out);
    always @(*) begin
        case(S)
            2'b00: out = A;  
            2'b01: out = B;  
            2'b10: out = C;  
            default: out = 6'b00000;  
        endcase
    end
endmodule