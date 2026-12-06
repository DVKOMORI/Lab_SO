module PC (
    input wire CLK, 
    input wire reset,
    input wire HLT,
	 input wire carregando,
	 input wire ocupado_lcd,
    input wire freeze,
    input wire RJC,                  // [PREEMPCAO] PC <= pc_salvo
    input wire desvia_quantum,       // [PREEMPCAO] PC <= tratador
    input wire [31:0] pc_salvo,
    input wire [31:0] tratador,
    input wire [31:0] endereco, 
    output reg [31:0] pc
);

    // A partida nasce no endereco 0. Essa leitura vem da ROM e salta
    // para a BIOS; o reset nao reaproveita o programa que ficou na RAM.
    initial pc = 32'b0;

    always @(negedge CLK or posedge reset) begin
        if (reset)
            pc <= 32'b0;
        else if (!HLT && !freeze && !carregando && !ocupado_lcd) begin
            // [PREEMPCAO] Sem RJC e sem quantum, o PC segue em endereco.
            if (RJC)
                pc <= pc_salvo;
            else if (desvia_quantum)
                pc <= tratador;
            else
                pc <= endereco;
        end
    end

endmodule
