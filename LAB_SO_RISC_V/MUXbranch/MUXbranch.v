module MUXbranch(input [31:0] A, input [31:0] B, input [31:0] C, input [31:0] D, input [1:0] S, output reg [31:0] out);
    always @(*) begin
        case(S)
            2'b00: out = A;  // memória
            2'b01: out = B;  // ULA
            2'b10: out = C;  // PC+1
            default: out = D; // [PREEMPCAO] S_dado = 11 seleciona pc_salvo
        endcase
    end
endmodule