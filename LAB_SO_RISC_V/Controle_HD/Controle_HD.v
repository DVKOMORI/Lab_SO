module Controle_HD
#(
    parameter ADDR_WIDTH = 12,
    parameter PROG_SIZE = 200,
    parameter RAM_SIZE = 1023,
    parameter SO_PROGRAMA = 10,
    parameter SO_SIZE = 600
)
(
    input clk,
    input reset,
    input Sinal_HD,
    input [3:0] numero_programa,

    output reg carregando,
    output reg [ADDR_WIDTH-1:0] addr_HD,
    output reg [ADDR_WIDTH-1:0] addr_RAM
);

    reg [ADDR_WIDTH-1:0] contador;
    reg [ADDR_WIDTH-1:0] limite;

    always @(posedge clk) begin

        if(reset) begin
            carregando <= 0;
            addr_HD <= 0;
            addr_RAM <= 0;
            contador <= 0;
            limite <= 0;
        end

        else if(carregando) begin

            if(contador + 1 < limite && addr_RAM + 1 < RAM_SIZE) begin
                addr_HD <= addr_HD + 1;
                addr_RAM <= addr_RAM + 1;
                contador <= contador + 1;
            end

            else begin
                carregando <= 0;
            end

        end

        else if(Sinal_HD) begin

            carregando <= 1;
            addr_HD <= numero_programa * PROG_SIZE;
            contador <= 0;

            if(numero_programa == SO_PROGRAMA) begin
                addr_RAM <= 0;
                limite <= SO_SIZE;
            end

            else begin
                addr_RAM <= RAM_SIZE - PROG_SIZE;
                limite <= PROG_SIZE;
            end

        end

    end

endmodule
