module Fatiador(input [31:0] instrucao, 
output [5:0] opcode, 
output [5:0] RD, 
output [5:0] RS, 
output [5:0] RT, 
output [13:0] quatorze, 
output [13:0] quatorze_branch, 
output [19:0] vinte,
output [25:0] vinte_seis);

	assign opcode = instrucao[5:0];
	assign RD = instrucao[11:6];
	assign RS = instrucao[17:12];
	assign RT = instrucao[23:18];
	assign quatorze = instrucao[31:18];
	assign quatorze_branch = {instrucao[31:24], instrucao[11:6]};
	assign vinte = instrucao[31:12];
	assign vinte_seis = instrucao[31:6];	
endmodule