	module Integracao(
    input  wire        CLK,
    input  wire        reset,
    input  wire [9:0]  entrada,
	 input  wire        botao,
    output wire [6:0]  unidade,
    output wire [6:0]  dezena,
    output wire [6:0]  centena,
    output wire [6:0]  milhar,
    output wire [6:0]  dez_milhar,
    output wire [6:0]  cent_milhar,
    output wire        LEDR,
	 output wire 		  LED_DO_BOTAO, 
		
		output wire       LCD_ON,
		output wire       LCD_BLON,
		output wire       LCD_RW,
		output wire       LCD_EN,
		output wire       LCD_RS,
		output wire [7:0] LCD_DATA
	 
	 );

    // Sinais internos
    wire [31:0] RS1, RS2, Im, banco_ula, instruction, saida_mem, jump_incondicional;
    wire [31:0] endereco, prox, salto, addr, jump_condicional, Result_ula, result_final;
	 wire [5:0]  op, RD, RS, RT, RT1;
    wire [13:0] quat, quat_b;
    wire [19:0] vint;
    wire [25:0] vinte_s;
    wire        Zero;
    wire        clock;
    wire        freeze;
	 
	 //Sinais HD
	 wire [11:0]addr_RAM;
	 wire [11:0]addr_HD;
	 wire [31:0]instrucao_HD;
	 wire carregando;
	 wire Sinal_HD;
	 
	 //Sinais do LCD
	 wire ocupado_lcd;
	 
	 
	 //Debug do PC
	 wire [31:0] program_counter;
	 
	 //TESTE do JAL
	 reg [31:0] pc_instrucao;
	 
	 always @(posedge clock)
		begin
			 pc_instrucao <= addr;
		end
	 //FIM DO TESTE
		

    // Unidade de Controle
    wire        Congela;
	 wire [1:0]  Imediate_size;
    wire        RW;
    wire [3:0]  S_ULA;
    wire        Branch;
    wire        Jump;
    wire [1:0]  S_banco;
    wire        S_num;
    wire [1:0]  S_dado;
    wire        HLT;
    wire        we;
    wire        Print;
    wire        Sinal_input;
	 wire  		 JALR;
	 wire        Print_LCD;
	 

    // saída BCD interna (10 dígitos de 4 bits)
    wire [3:0] BCD [9:0];
    wire [31:0] cabo;
    wire [31:0] saidinha;

    // Divisor de clock (gera 'clock' a partir de CLK)
    Divisor div_inst(.CLK_50(CLK), .reset(reset), .clk(clock));

	 // TESTE DO BOTAO
    Botao bot_inst(.clock(CLK), .reset(reset), .botao(botao), .Congela(Congela), .freeze(freeze));

    Unidade_de_Controle uc_inst (
        .opcode         (op),
		  .Congela        (Congela),
        .Imediate_size  (Imediate_size),
        .RW             (RW),
        .S_ULA          (S_ULA),
        .Branch         (Branch),
        .Jump           (Jump),
		  .JALR				(JALR),
        .S_banco        (S_banco),
        .S_num          (S_num),
        .S_dado         (S_dado),
        .HLT            (HLT),
        .we             (we),
        .Print          (Print),
        .Sinal_input    (Sinal_input),
		  .Sinal_HD			(Sinal_HD),
		  .Print_LCD      (Print_LCD)
    );

    // PC / salto
	 assign prox = addr + 1;
    Somador desvio_inst(.A(addr), .B(Im), .C(salto));

    MUX desvio_branch(.A(prox), .B(salto), .S((Branch & Zero)), .out(jump_condicional));
    MUX desvio_incondicional(.A(jump_condicional), .B(salto), .S(Jump), .out(jump_incondicional));
	 MUX desvio_registrador(.A(jump_incondicional), .B(RS1), .S(JALR), .out(endereco));
    PC pc_inst(.CLK(clock), .HLT(HLT), .reset(reset), .carregando(carregando), .ocupado_lcd(ocupado_lcd), .freeze(freeze), .endereco(endereco), .pc(addr));

    // Memória de instrução / fatiador / extensor
    Memoria_Instrucao mem_inst(.data(instrucao_HD),
	.read_addr(addr), 
	.write_addr(addr_RAM),
	.carregando(carregando),
	.read_clock(clock),
	.write_clock(clock),
	.q(instruction));
	 
	 
    Fatiador fatiador_inst(.instrucao(instruction), .opcode(op), .RD(RD), .RS(RS), .RT(RT), .quatorze(quat), .quatorze_branch(quat_b), .vinte(vint), .vinte_seis(vinte_s));
    Extensor extensor_inst(.quatorze(quat), .quatorze_branch(quat_b), .vinte(vint), .vinte_seis(vinte_s), .Imediate_size(Imediate_size), .saida(Im));
		
	 //ALERTA DE ORDEM ERRADA NO EXTENSOR quatorze_branch é o ultimo
		
    // Banco de registradores
	 MUX_Banco mem_banco_inst(.A(6'b000000), .B(RT), .C(6'b111111), .S(S_banco), .out(RT1));
    
	 Banco banco_registradores_inst(.RW(RW), .CLK(clock), .WD(cabo), .RD(RD), .RS(RS), .RT(RT1), .RS1(RS1), .RS2(RS2));

    // Lógica da ULA e multiplexers de entrada
    MUX modulo_entrada_inst(.A(result_final), .B(entrada), .S(Sinal_input), .out(cabo));
    MUX tipo_dado_inst(.A(RS2), .B(Im), .S(S_num), .out(banco_ula));
    ULA ula_inst(.A(RS1), .B(banco_ula), .S(S_ULA), .R(Result_ula), .Zero(Zero));

    // Memória de dados
    Memoria_Dados dados_inst(.data(RS2), .read_addr(Result_ula), .write_addr(Result_ula), .we(we), .write_clock(clock), .read_clock(CLK), .q(saida_mem));

    // Resultado final
    MUXbranch dado_escrito_inst(.A(saida_mem), .B(Result_ula), .C(pc_instrucao + 1), .S(S_dado), .out(result_final));

    // MUX para display / saidinha
    MUX saidinha_mux_inst(.A(result_final), .B(cabo), .S(Sinal_input), .out(saidinha));

    // Módulo que gera BCD para display (verificar portas do seu Output)
	 
	 //voltar para saidinha depois e Print = Print
    Output saida_inst(
        .dado_print(saidinha),
        .Print(Print),
        .CLK(clock),
        .unidade  (BCD[0]),
        .dezena   (BCD[1]),
        .centena  (BCD[2]),
        .milhar   (BCD[3]),
        .d_milhar (BCD[4]),
        .c_milhar (BCD[5]),
        .milhao   (BCD[6]),
        .d_milhao (BCD[7]),
        .c_milhao (BCD[8]),
        .bilhao   (BCD[9])
    );

    // Drivers dos displays (top-level outputs)
    Display D0(.bcd(BCD[0]), .seg(unidade));
    Display D1(.bcd(BCD[1]), .seg(dezena));
    Display D2(.bcd(BCD[2]), .seg(centena));
    Display D3(.bcd(BCD[3]), .seg(milhar));
    Display D4(.bcd(BCD[4]), .seg(dez_milhar));
    Display D5(.bcd(BCD[5]), .seg(cent_milhar));
	 
	 /* MUDANÇAS DE LAB-SO*/
	 
	 // HD
	 Controle_HD controlador_HD(.clk(clock), .reset(reset), .Sinal_HD(Sinal_HD), 
	 .numero_programa(RS1[3:0]), .carregando(carregando), .addr_HD(addr_HD), .addr_RAM(addr_RAM));
	 
	 HD hard_disk (.clk(clock), .addr(addr_HD), .instrucao(instrucao_HD));

	 // LCD
	 
	 LCD lcd (
    .clk(CLK),
    .reset(reset),
    .print(Print_LCD),
    .n(RS2[3:0]),
    .ocupado(ocupado_lcd),
    .LCD_ON(LCD_ON),
    .LCD_BLON(LCD_BLON),
    .LCD_RW(LCD_RW),
    .LCD_EN(LCD_EN),
    .LCD_RS(LCD_RS),
    .LCD_DATA(LCD_DATA)
	);
	 
    // Exposições top-level
    assign LEDR = Sinal_input;
	 assign program_counter = endereco;
	 assign LED_DO_BOTAO = freeze;
endmodule
