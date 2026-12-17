// Controlador do LCD 16x2 da DE2-115 (HD44780, barramento de 8 bits).
//
// As frases ficam neste modulo. print escolhe uma delas pelo numero n
// e a escreve nas duas linhas. n e copiado no ciclo em que print sobe;
// o texto nao entra pelo processador.
//
// 0..9   nome do programa, na estreia. A segunda linha fica vazia.
// 10..19 Entrada na primeira linha, nome do programa na segunda
// 20..29 Saida na primeira linha, nome do programa na segunda
// 30     "Preempcao?" na primeira linha, "1-Sim  0-Nao" na segunda
// 32..35 teste de partida da BIOS: maximo, minimo, falha e carga do HD
// 36..49 menu, perguntas e avisos. Ficam 400 ms antes do botao.
// 50..59 indice logico 0..9, na estreia do programa escolhido
//
// Cada frase tem 32 caracteres: os 16 primeiros na linha de cima,
// os 16 seguintes na de baixo. Um espaco apaga a posicao.
//
// clk e o relogio de 50 MHz da placa. ocupado fica em 1 desde o pedido
// ate a frase poder ser lida. A escrita de cada byte continua em 50 us
// e o comando de limpar em 2 ms; isso e o que o HD44780 exige. A pausa
// depois da frase pronta segura o PC por 2 s, ou 3 s no menu, para a leitura.
// O PC usa ocupado para esperar, no mesmo papel de carregando.
// print pode ser um pulso: o pedido fica guardado.
module LCD (
	input clk,
	input reset,
	input print,
	input [5:0] n,
	output reg ocupado,
	output LCD_ON,
	output LCD_BLON,
	output LCD_RW,
	output reg LCD_EN,
	output reg LCD_RS,
	output reg [7:0] LCD_DATA
);

	assign LCD_ON = 1'b1;
	assign LCD_BLON = 1'b1;
	assign LCD_RW = 1'b0;

	localparam [31:0] CICLO_SETUP  = 32'd20;          // 400 ns com o dado estavel
	localparam [31:0] CICLO_EN     = 32'd25;          // 500 ns de LCD_EN em 1
	localparam [31:0] ESPERA_CMD   = 32'd2500;        // 50 us
	localparam [31:0] ESPERA_LIMPA = 32'd100000;      // 2 ms, comando 0x01
	localparam [31:0] ESPERA_LIGA  = 32'd2000000;     // 40 ms depois do reset
	localparam [31:0] ESPERA_LEITURA = 32'd100000000;  // 2 s com a frase pronta
	localparam [31:0] ESPERA_MENU    = 32'd150000000;  // 3 s na pergunta, antes do botao

	localparam [1:0] S_LIGA   = 2'd0;
	localparam [1:0] S_ENVIA  = 2'd1;
	localparam [1:0] S_OCIOSO = 2'd2;
	localparam [1:0] S_SEGURA = 2'd3;

	reg [1:0] estado;
	reg [1:0] fase;
	reg [31:0] contagem;
	reg [1:0] indice_init;
	reg [5:0] passo;
	reg [5:0] msg;
	reg modo;       // 0 = configuracao, 1 = frase
	reg limpa;      // 1 = a espera deste byte e a do comando de limpar
	reg atendido;   // print ainda nao desceu desde o pedido aceito
	reg pendente;   // ha uma frase para escrever
	function [7:0] cmd_init;
		input [1:0] i;
		begin
			case (i)
				2'd0: cmd_init = 8'h38; // 8 bits, 2 linhas
				2'd1: cmd_init = 8'h0C; // liga o visor
				2'd2: cmd_init = 8'h01; // limpa
				default: cmd_init = 8'h06; // cursor avanca sozinho
			endcase
		end
	endfunction

	// O processador nao pode pedir a primeira frase enquanto o visor liga.
	initial ocupado = 1'b1;

	// A pergunta fica 3 s. Nesse tempo o botao ainda nao vale.
	// Nome, entrada, saida, BIOS (32..35) e indice logico ficam 2 s.
	wire segura_menu;
	assign segura_menu = (msg == 6'd30) || ((msg >= 6'd36) && (msg <= 6'd49));

	// i = 0 e o primeiro caractere da linha de cima.
	// i = 16 e o primeiro da linha de baixo.
	// 0..9 estreia, 10..19 entrada, 20..29 saida, 30 preempcao, 32..35 BIOS.
	// 36..49 menu e 50..59 indice logico. 32 nao pode cair na frase 0.
	function [7:0] caractere;
		input [5:0] sel;
		input [4:0] i;
		reg [255:0] texto;
		begin
			case (sel)
				6'd0:  texto = {"Busca           ", "                "};
				6'd1:  texto = {"Collatz         ", "                "};
				6'd2:  texto = {"Fatorial        ", "                "};
				6'd3:  texto = {"Fibonacci       ", "                "};
				6'd4:  texto = {"MDC             ", "                "};
				6'd5:  texto = {"Palindromo      ", "                "};
				6'd6:  texto = {"Potencia        ", "                "};
				6'd7:  texto = {"Primo           ", "                "};
				6'd8:  texto = {"Soma PA         ", "                "};
				6'd9:  texto = {"Ordenacao       ", "                "};
				6'd10: texto = {"Entrada         ", "Busca           "};
				6'd11: texto = {"Entrada         ", "Collatz         "};
				6'd12: texto = {"Entrada         ", "Fatorial        "};
				6'd13: texto = {"Entrada         ", "Fibonacci       "};
				6'd14: texto = {"Entrada         ", "MDC             "};
				6'd15: texto = {"Entrada         ", "Palindromo      "};
				6'd16: texto = {"Entrada         ", "Potencia        "};
				6'd17: texto = {"Entrada         ", "Primo           "};
				6'd18: texto = {"Entrada         ", "Soma PA         "};
				6'd19: texto = {"Entrada         ", "Ordenacao       "};
				6'd20: texto = {"Saida           ", "Busca           "};
				6'd21: texto = {"Saida           ", "Collatz         "};
				6'd22: texto = {"Saida           ", "Fatorial        "};
				6'd23: texto = {"Saida           ", "Fibonacci       "};
				6'd24: texto = {"Saida           ", "MDC             "};
				6'd25: texto = {"Saida           ", "Palindromo      "};
				6'd26: texto = {"Saida           ", "Potencia        "};
				6'd27: texto = {"Saida           ", "Primo           "};
				6'd28: texto = {"Saida           ", "Soma PA         "};
				6'd29: texto = {"Saida           ", "Ordenacao       "};
				6'd30: texto = {"Preempcao?      ", "1-Sim  0-Nao    "};
				6'd32: texto = {"Teste de partida", "digite 1023     "};
				6'd33: texto = {"Valor minimo    ", "digite 0        "};
				6'd34: texto = {"Teste falhou    ", "repita o valor  "};
				6'd35: texto = {"HD programa 10  ", "carregando SO   "};
				6'd36: texto = {"Bem-vindo ao SO ", "RISC-DV!        "};
				6'd37: texto = {"MENU PRINCIPAL  ", "0-Editar 1-Exec "};
				6'd38: texto = {"0-ADD 1-DEL     ", "2-REN           "};
				6'd39: texto = {"Quantos ADD?    ", "e os indices    "};
				6'd40: texto = {"Informe indice  ", "e tecle o botao "};
				6'd41: texto = {"Quantos DEL?    ", "e os indices    "};
				6'd42: texto = {"Quantos REN?    ", "indice e destino"};
				6'd43: texto = {"Indice atual    ", "cadastrado      "};
				6'd44: texto = {"Novo indice     ", "0 a 9           "};
				6'd45: texto = {"Quantos executar", "e os indices    "};
				6'd46: texto = {"Qual programa?  ", "um indice       "};
				6'd47: texto = {"Operacao        ", "invalida        "};
				6'd48: texto = {"Nenhum programa ", "cadastrado      "};
				6'd49: texto = {"Indices         ", "trocados        "};
				6'd50: texto = {"Indice logico   ", "0               "};
				6'd51: texto = {"Indice logico   ", "1               "};
				6'd52: texto = {"Indice logico   ", "2               "};
				6'd53: texto = {"Indice logico   ", "3               "};
				6'd54: texto = {"Indice logico   ", "4               "};
				6'd55: texto = {"Indice logico   ", "5               "};
				6'd56: texto = {"Indice logico   ", "6               "};
				6'd57: texto = {"Indice logico   ", "7               "};
				6'd58: texto = {"Indice logico   ", "8               "};
				6'd59: texto = {"Indice logico   ", "9               "};
				default: texto = {"Mensagem        ", "invalida        "};
			endcase
			caractere = texto[(8 * (31 - i)) +: 8];
		end
	endfunction

	always @(posedge clk) begin
		if (reset) begin
			estado <= S_LIGA;
			fase <= 2'd0;
			contagem <= 32'd0;
			indice_init <= 2'd0;
			passo <= 6'd0;
			msg <= 6'd0;
			modo <= 1'b0;
			limpa <= 1'b0;
			atendido <= 1'b0;
			pendente <= 1'b0;
			ocupado <= 1'b1;
			LCD_EN <= 1'b0;
			LCD_RS <= 1'b0;
			LCD_DATA <= 8'h00;
		end else begin
			// Aceita o pedido uma vez por subida de print.
			// atendido so zera quando print volta a 0, entao a frase
			// nao recomeça enquanto a instrucao continua parada no PC.
			if (!print)
				atendido <= 1'b0;
			else if (!atendido) begin
				atendido <= 1'b1;
				msg <= n;
				pendente <= 1'b1;
				ocupado <= 1'b1;
			end

			case (estado)
				S_LIGA: begin
					LCD_EN <= 1'b0;
					if (contagem == ESPERA_LIGA - 1) begin
						contagem <= 32'd0;
						fase <= 2'd0;
						modo <= 1'b0;
						limpa <= 1'b0;
						indice_init <= 2'd0;
						LCD_RS <= 1'b0;
						LCD_DATA <= cmd_init(2'd0);
						estado <= S_ENVIA;
					end else
						contagem <= contagem + 1'b1;
				end

				// Um byte: dado estavel, pulso de EN, espera do LCD.
				S_ENVIA: begin
					case (fase)
						2'd0: begin
							LCD_EN <= 1'b0;
							if (contagem == CICLO_SETUP - 1) begin
								contagem <= 32'd0;
								fase <= 2'd1;
								LCD_EN <= 1'b1;
							end else
								contagem <= contagem + 1'b1;
						end
						2'd1: begin
							if (contagem == CICLO_EN - 1) begin
								contagem <= 32'd0;
								fase <= 2'd2;
								LCD_EN <= 1'b0;
							end else begin
								LCD_EN <= 1'b1;
								contagem <= contagem + 1'b1;
							end
						end
						default: begin
							LCD_EN <= 1'b0;
							if (contagem == (limpa ? ESPERA_LIMPA : ESPERA_CMD) - 1) begin
								contagem <= 32'd0;
								fase <= 2'd0;
								if (modo == 1'b0) begin
									if (indice_init == 2'd3) begin
										ocupado <= 1'b0;
										estado <= S_OCIOSO;
									end else begin
										indice_init <= indice_init + 1'b1;
										LCD_RS <= 1'b0;
										LCD_DATA <= cmd_init(indice_init + 1'b1);
										limpa <= (cmd_init(indice_init + 1'b1) == 8'h01);
									end
								end else if (passo == 6'd33) begin
									pendente <= 1'b0;
									contagem <= 32'd0;
									estado <= S_SEGURA;
								end else begin
									passo <= passo + 1'b1;
									if (passo + 1'b1 == 6'd17) begin
										LCD_RS <= 1'b0;
										LCD_DATA <= 8'hC0;
										limpa <= 1'b0;
									end else if (passo + 1'b1 < 6'd17) begin
										LCD_RS <= 1'b1;
										LCD_DATA <= caractere(msg, passo[4:0]);
										limpa <= 1'b0;
									end else begin
										LCD_RS <= 1'b1;
										LCD_DATA <= caractere(msg, (passo + 1'b1) - 6'd2);
										limpa <= 1'b0;
									end
								end
							end else
								contagem <= contagem + 1'b1;
						end
					endcase
				end

				S_OCIOSO: begin
					LCD_EN <= 1'b0;
					if (pendente) begin
						pendente <= 1'b0;
						// O PRINT pode ter chegado com o registrador ainda em zero.
						if (print)
							msg <= n;
						ocupado <= 1'b1;
						modo <= 1'b1;
						passo <= 6'd0;
						fase <= 2'd0;
						contagem <= 32'd0;
						limpa <= 1'b1;
						LCD_RS <= 1'b0;
						LCD_DATA <= 8'h01;
						estado <= S_ENVIA;
					end
				end

				// A frase ja esta nas duas linhas. ocupado segue em 1
				// para o PC nao pedir outra antes da leitura.
				S_SEGURA: begin
					LCD_EN <= 1'b0;
					if (contagem == (segura_menu ? ESPERA_MENU : ESPERA_LEITURA) - 1) begin
						contagem <= 32'd0;
						ocupado <= 1'b0;
						estado <= S_OCIOSO;
					end else
						contagem <= contagem + 1'b1;
				end

				default: estado <= S_LIGA;
			endcase
		end
	end
endmodule
	