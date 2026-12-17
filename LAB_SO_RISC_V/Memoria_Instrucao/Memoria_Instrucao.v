/*module Memoria_Instrucao
#(parameter DATA_WIDTH = 32, parameter ADDR_WIDTH = 8)
(  input [(ADDR_WIDTH-1):0] addr,
	input clk, 	
	output reg [(DATA_WIDTH-1):0] q
);

	reg [DATA_WIDTH-1:0] rom[255:0];

	initial
	begin
		$readmemb("codigo.txt", rom);
	end

	always @ (posedge clk)
	begin
		q <= rom[addr];
	end

endmodule*/

// Quartus Prime Verilog Template
// Simple Dual Port RAM with separate read/write addresses and
// separate read/write clocks
module Memoria_Instrucao
#(parameter DATA_WIDTH = 32, parameter ADDR_WIDTH=10)
(
	input [(DATA_WIDTH-1):0] data,
	input [(ADDR_WIDTH-1):0] read_addr, write_addr,
	input carregando, read_clock, write_clock, reset,
	output reg [(DATA_WIDTH-1):0] q
);
	
	
	// Declare the RAM variable
	reg [DATA_WIDTH-1:0] ram[2**ADDR_WIDTH-1:0];

	// O endereco 0 e a faixa 600..822 nao saem da RAM. O HD grava o SO
	// a partir do 1, e o reset continua lendo o salto para a BIOS no 0.
	function [31:0] palavra_fixa;
		input [9:0] endereco;
		begin
			case (endereco)
				10'd0: palavra_fixa = 32'b00000000000000001001011000010110; // J 600
				10'd600: palavra_fixa = 32'b00000000100000000000000001001001; // ADDI a0, zero, 32
				10'd601: palavra_fixa = 32'b00000000000001000000000000111100; // PRINT a0
				10'd602: palavra_fixa = 32'b00000000000000000000000001111110; // IN a0
				10'd603: palavra_fixa = 32'b00001111111111000000000101001001; // ADDI t0, zero, 1023
				10'd604: palavra_fixa = 32'b00000000000101000001000100011001; // BEQ a0, t0, minimo
				10'd605: palavra_fixa = 32'b00000000100010000000000001001001; // ADDI a0, zero, 34
				10'd606: palavra_fixa = 32'b00000000000001000000000000111100; // PRINT a0
				10'd607: palavra_fixa = 32'b11111111111111111111111001010110; // J maximo
				10'd608: palavra_fixa = 32'b00000000100001000000000001001001; // ADDI a0, zero, 33
				10'd609: palavra_fixa = 32'b00000000000001000000000000111100; // PRINT a0
				10'd610: palavra_fixa = 32'b00000000000000000000000001111110; // IN a0
				10'd611: palavra_fixa = 32'b00000000000000000001000100011001; // BEQ a0, zero, hd
				10'd612: palavra_fixa = 32'b00000000100010000000000001001001; // ADDI a0, zero, 34
				10'd613: palavra_fixa = 32'b00000000000001000000000000111100; // PRINT a0
				10'd614: palavra_fixa = 32'b11111111111111111111111010010110; // J minimo
				10'd615: palavra_fixa = 32'b00000000100011000000000001001001; // ADDI a0, zero, 35
				10'd616: palavra_fixa = 32'b00000000000001000000000000111100; // PRINT a0
				10'd617: palavra_fixa = 32'b00000000001010000000000101001001; // ADDI t0, zero, 10
				10'd618: palavra_fixa = 32'b00000000000000000101000000111000; // HDLOAD t0
				10'd619: palavra_fixa = 32'b11111111111111110110010110010110; // J 1
				default: palavra_fixa = 32'b00000000000000001001011000010110; // J 600
			endcase
		end
	endfunction
	
	// A RAM tambem nasce com a BIOS. Quem vale na leitura e a funcao acima.
	initial begin
		ram[0] = 32'b00000000000000001001011000010110; // J bios
		ram[600] = 32'b00000000100000000000000001001001; // ADDI a0, zero, 32
		ram[601] = 32'b00000000000001000000000000111100; // PRINT a0
		ram[602] = 32'b00000000000000000000000001111110; // IN a0
		ram[603] = 32'b00001111111111000000000101001001; // ADDI t0, zero, 1023
		ram[604] = 32'b00000000000101000001000100011001; // BEQ a0, t0, minimo
		ram[605] = 32'b00000000100010000000000001001001; // ADDI a0, zero, 34
		ram[606] = 32'b00000000000001000000000000111100; // PRINT a0
		ram[607] = 32'b11111111111111111111111001010110; // J maximo
		ram[608] = 32'b00000000100001000000000001001001; // ADDI a0, zero, 33
		ram[609] = 32'b00000000000001000000000000111100; // PRINT a0
		ram[610] = 32'b00000000000000000000000001111110; // IN a0
		ram[611] = 32'b00000000000000000001000100011001; // BEQ a0, zero, hd
		ram[612] = 32'b00000000100010000000000001001001; // ADDI a0, zero, 34
		ram[613] = 32'b00000000000001000000000000111100; // PRINT a0
		ram[614] = 32'b11111111111111111111111010010110; // J minimo
		ram[615] = 32'b00000000100011000000000001001001; // ADDI a0, zero, 35
		ram[616] = 32'b00000000000001000000000000111100; // PRINT a0
		ram[617] = 32'b00000000001010000000000101001001; // ADDI t0, zero, 10
		ram[618] = 32'b00000000000000000101000000111000; // HDLOAD t0
		ram[619] = 32'b11111111111111110110010110010110; // J 1
	end
	
	always @ (posedge write_clock)
	begin
		// Write
		if (carregando)
			ram[write_addr] <= data;
	end
	
	always @ (posedge read_clock or posedge reset)
	begin
		// O reset apaga a instrucao do programa anterior. Sem isso o
		// salto que estava no registrador devolve o PC para esse programa.
		if (reset)
			q <= 32'b0;
		else if (read_addr == 10'd0 || (read_addr >= 10'd600 && read_addr < 10'd823))
			q <= palavra_fixa(read_addr);
		else
			q <= ram[read_addr];
	end
	
endmodule
