module Controle_HD
#(
    parameter ADDR_WIDTH = 12,
    parameter [ADDR_WIDTH-1:0] PROG_SIZE = 12'd200,
    parameter [ADDR_WIDTH-1:0] RAM_SIZE = 12'd1023,
    parameter [3:0] SO_PROGRAMA = 4'd10,
    parameter [ADDR_WIDTH-1:0] SO_SIZE = 12'd600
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

    // 200 = 128 + 64 + 8. Os deslocamentos ficam em 12 bits.
    wire [ADDR_WIDTH-1:0] numero_estendido = {{(ADDR_WIDTH-4){1'b0}}, numero_programa};
    wire [ADDR_WIDTH-1:0] base_programa =
        (numero_estendido << 7) + (numero_estendido << 6) + (numero_estendido << 3);

    always @(posedge clk) begin

        if(reset) begin
            carregando <= 1'b0;
            addr_HD <= {ADDR_WIDTH{1'b0}};
            addr_RAM <= {ADDR_WIDTH{1'b0}};
            contador <= {ADDR_WIDTH{1'b0}};
            limite <= {ADDR_WIDTH{1'b0}};
        end

        else if(carregando) begin

            if((contador + 12'd1) < limite && (addr_RAM + 12'd1) < RAM_SIZE) begin
                addr_HD <= addr_HD + 12'd1;
                addr_RAM <= addr_RAM + 12'd1;
                contador <= contador + 12'd1;
            end

            else begin
                carregando <= 1'b0;
            end

        end

        else if(Sinal_HD) begin

            carregando <= 1'b1;
            addr_HD <= base_programa;
            contador <= {ADDR_WIDTH{1'b0}};

            if(numero_programa == SO_PROGRAMA) begin
                /* O endereco 0 permanece o salto fixo para a BIOS. */
                addr_RAM <= 12'd1;
                limite <= SO_SIZE;
            end

            else begin
                addr_RAM <= RAM_SIZE - PROG_SIZE;
                limite <= PROG_SIZE;
            end

        end

    end

endmodule
