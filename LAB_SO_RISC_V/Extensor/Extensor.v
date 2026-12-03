module Extensor(input [13:0] quatorze,input [13:0] quatorze_branch, input [19:0] vinte, input [25:0] vinte_seis, input [1:0] Imediate_size, output reg [31:0] saida);
    always @(*) begin
        case (Imediate_size)
            2'b00: saida = {{18{quatorze[13]}}, quatorze};                     // Sinal de 14 bits -> 32 bits
            2'b01: saida = {{12{vinte[19]}}, vinte};                           // Sinal de 20 bits -> 32 bits
            2'b10: saida = {{6{vinte_seis[25]}}, vinte_seis};                  // Sinal de 26 bits -> 32 bits
            2'b11: saida = {{18{quatorze_branch[13]}}, quatorze_branch};       // Sinal de 14 bits -> 32 bits
				default: saida = 31'b0; 
				endcase
    end
endmodule
