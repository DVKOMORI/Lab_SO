// Controlador do LCD 16x2 da DE2-115 (HD44780, barramento de 8 bits).
//
// As frases ficam neste modulo. print escolhe uma delas pelo numero n
// e a escreve nas duas linhas. n e copiado no ciclo em que print sobe;
// o texto nao entra pelo processador.
//
// Cada frase tem 32 caracteres: os 16 primeiros na linha de cima,
// os 16 seguintes na de baixo. Um espaco apaga a posicao.
//
// clk e o relogio de 50 MHz da placa. ocupado fica em 1 desde o pedido
// ate a ultima escrita. O PC pode usa-lo para esperar, no mesmo papel
// de carregando. print pode ser um pulso: o pedido fica guardado.
module LCD (
	input clk,
	input reset,
	input print,
	input [3:0] n,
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

	localparam [31:0] CICLO_SETUP  = 32'd20;      // 400 ns com o dado estavel
	localparam [31:0] CICLO_EN     = 32'd25;      // 500 ns de LCD_EN em 1
	localparam [31:0] ESPERA_CMD   = 32'd2500;    // 50 us
	localparam [31:0] ESPERA_LIMPA = 32'd100000;  // 2 ms, comando 0x01
	localparam [31:0] ESPERA_LIGA  = 32'd2000000; // 40 ms depois do reset

	localparam [1:0] S_LIGA   = 2'd0;
	localparam [1:0] S_ENVIA  = 2'd1;
	localparam [1:0] S_OCIOSO = 2'd2;

	reg [1:0] estado;
	reg [1:0] fase;
	reg [31:0] contagem;
	reg [1:0] indice_init;
	reg [5:0] passo;
	reg [3:0] msg;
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

	// i = 0 e o primeiro caractere da linha de cima.
	// i = 16 e o primeiro da linha de baixo.
	function [7:0] caractere;
		input [3:0] sel;
		input [4:0] i;
		reg [255:0] texto;
		begin
			case (sel)
				4'd0: texto = {"Busca           ", "programa 0      "};
				4'd1: texto = {"Collatz         ", "programa 1      "};
				4'd2: texto = {"Fatorial        ", "programa 2      "};
				4'd3: texto = {"Fibonacci       ", "programa 3      "};
				4'd4: texto = {"MDC             ", "programa 4      "};
				4'd5: texto = {"Palindromo      ", "programa 5      "};
				4'd6: texto = {"Potencia        ", "programa 6      "};
				4'd7: texto = {"Primo           ", "programa 7      "};
				4'd8: texto = {"Soma PA         ", "programa 8      "};
				4'd9: texto = {"Ordenacao       ", "programa 9      "};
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
			msg <= 4'd0;
			modo <= 1'b0;
			limpa <= 1'b0;
			atendido <= 1'b0;
			pendente <= 1'b0;
			ocupado <= 1'b0;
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
									if (indice_init == 2'd3)
										estado <= S_OCIOSO;
									else begin
										indice_init <= indice_init + 1'b1;
										LCD_RS <= 1'b0;
										LCD_DATA <= cmd_init(indice_init + 1'b1);
										limpa <= (cmd_init(indice_init + 1'b1) == 8'h01);
									end
								end else if (passo == 6'd33) begin
									pendente <= 1'b0;
									ocupado <= 1'b0;
									estado <= S_OCIOSO;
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

				default: estado <= S_LIGA;
			endcase
		end
	end
endmodule
	