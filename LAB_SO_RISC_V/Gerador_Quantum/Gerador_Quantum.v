module Gerador_Quantum(
    input clk,
    input reset,
    input Sinal_quantum,
    output reg preempta
);

    reg [3:0] contador_quantum;

    always @(posedge clk) begin
        if (reset) begin
            contador_quantum <= 0;
            preempta <= 0;
        end
        else begin
            preempta <= 0;

            if (Sinal_quantum) begin
                if (contador_quantum == 9) begin
                    contador_quantum <= 0;
                    preempta <= 1;
                end
                else begin
                    contador_quantum <= contador_quantum + 1;
                end
            end
            else begin
                contador_quantum <= 0;
            end
        end
    end

endmodule