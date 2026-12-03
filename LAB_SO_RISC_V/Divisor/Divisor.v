module Divisor #(
    parameter DIVISOR = 25  // Para obter 1 Hz == 25000000 
											 // Para obter 1 MHz == 25
)(
    input wire CLK_50,      // Clock de entrada de 50 MHz
    input wire reset,       // Reset síncrono, ativo alto
    output reg clk          // Clock de saída dividido
);

    reg [$clog2(DIVISOR)-1:0] contador = 0;

    always @(posedge CLK_50) begin
        if (reset) begin
            contador <= 0;
            clk <= 0;
        end else begin
            if (contador == DIVISOR - 1) begin
                contador <= 0;
                clk <= ~clk;  // Inverte o clock a cada DIVISOR ciclos
            end else begin
                contador <= contador + 1'b1;
            end
        end
    end

endmodule
