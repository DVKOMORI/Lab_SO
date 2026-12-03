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
	input carregando, read_clock, write_clock,
	output reg [(DATA_WIDTH-1):0] q
);
	
	
	// Declare the RAM variable
	reg [DATA_WIDTH-1:0] ram[2**ADDR_WIDTH-1:0];
	
	// Rotina simples antes de executar o código em si.
	initial begin
		ram[0] = 32'b00000000001010000000000101001111;
		ram[1] = 32'b00000000000000000101000000111000;
	end
	
	always @ (posedge write_clock)
	begin
		// Write
		if (carregando)
			ram[write_addr] <= data;
	end
	
	always @ (posedge read_clock)
	begin
		// Read 
		q <= ram[read_addr];
	end
	
endmodule
