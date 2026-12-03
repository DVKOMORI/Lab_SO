module Botao (
    input wire clock,
    input wire reset,
    input wire botao,
    input wire Congela,
    output reg freeze
);

    reg [2:0] btn_sync;
    reg btn_prev;
    reg sinal_prev;

    always @(posedge clock or posedge reset) begin
        if (reset) begin
            btn_sync   <= 3'b111;
            btn_prev   <= 1'b1;
            sinal_prev <= 1'b0;
            freeze     <= 1'b0;
        end
        else begin

            btn_sync <= {btn_sync[1:0], botao};

            // Detecta chegada de uma nova instrução IN
            if (!sinal_prev && Congela)
                freeze <= 1'b1;

            // KEY0 pressionado (ativo baixo)
            if (btn_prev && !btn_sync[2])
                freeze <= 1'b0;

            btn_prev   <= btn_sync[2];
            sinal_prev <= Congela;
        end
    end

endmodule