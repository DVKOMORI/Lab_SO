module Unidade_de_Controle (
    input [5:0] opcode,
	 output reg Congela,
    output reg [1:0] Imediate_size,
    output reg RW,
    output reg [3:0] S_ULA,
    output reg Branch,
    output reg Jump,
	 output reg JALR,
    output reg [1:0] S_banco,
    output reg S_num,
    output reg [1:0]S_dado,
    output reg HLT,
    output reg we,
	 output reg Print,
	 output reg Sinal_input,
	 output reg Sinal_HD,
	 output reg Print_LCD,
	 // [PREEMPCAO] WPC grava pc_salvo. RJC faz o PC receber pc_salvo.
	 // MODO grava o bit que libera o quantum.
	 output reg Grava_pc,
	 output reg RJC,
	 output reg Grava_modo
);

always @(*) begin
    // Valores padrão (NOP)
    Congela = 1'b0;
	 Imediate_size = 2'b11;  	// 14 || 20 || 26|| 14branch
    RW = 1'b0;			         //escreve no banco
    S_ULA = 4'b0001;          //operação da ULA
    Branch = 1'b0;				//Branch
    Jump = 1'b0;		         //jump
	 JALR = 1'b0;					//JALR
    S_banco = 2'b00;				//0 || dado || 63
    S_num = 1'b0;					//banco || imediato
    S_dado = 2'b01;				//Memoria || ULA || PC || pc_salvo
    HLT = 1'b0;					//Trava o PC
    we = 1'b0;						//Memoria de Dados
	 Print = 1'b0; 				//Mostra Display
	 Sinal_input = 1'b0;       //Congela o PC para entrada 
	 Sinal_HD = 1'b0;				//Sinal que o HD deve enviar dados ao programa
	 Print_LCD = 1'b0;			//Sinal de controle do Display LCD
	 Grava_pc = 1'b0;				// [PREEMPCAO] WPC
	 RJC = 1'b0;					// [PREEMPCAO] salto para pc_salvo
	 Grava_modo = 1'b0;			// [PREEMPCAO] MODO liga ou desliga o quantum
	 
    case (opcode)
        6'b000000: begin end // NOP (valores padrão mantidos)

        // --- Instruções R-Tipo ---
        6'b000001: begin RW=1; S_ULA=4'b0001; S_banco=01; end // ADD
        6'b000010: begin RW=1; S_ULA=4'b0010; S_banco=01; end // SUB
        6'b000011: begin RW=1; S_ULA=4'b0011; S_banco=01; end // MUL
        6'b000100: begin RW=1; S_ULA=4'b0100; S_banco=01; end // DIV
        6'b000101: begin RW=1; S_ULA=4'b0101; S_banco=01; end // AND
        6'b000110: begin RW=1; S_ULA=4'b0110; S_banco=01; end // OR	
        6'b000111: begin RW=1; S_ULA=4'b0111; S_banco=01; end // XOR
        6'b001000: begin RW=1; S_ULA=4'b1000; S_banco=01; end // SLT
        6'b010111: begin RW=1; S_ULA=4'b0000; S_banco=01; end // NOT
	
        // --- Instruções I-Tipo ---
        6'b001001: begin RW=1; S_ULA=4'b0001; S_banco=01; S_num=1; Imediate_size = 2'b00; end // ADDi
        6'b001010: begin RW=1; S_ULA=4'b0010; S_banco=01; S_num=1; Imediate_size = 2'b00; end // SUBi
        6'b001011: begin RW=1; S_ULA=4'b0011; S_banco=01; S_num=1; Imediate_size = 2'b00; end // MULi
        6'b001100: begin RW=1; S_ULA=4'b0100; S_banco=01; S_num=1; Imediate_size = 2'b00; end // DIVi
        6'b001101: begin RW=1; S_ULA=4'b0101; S_banco=01; S_num=1; Imediate_size = 2'b00; end // ANDi
        6'b001110: begin RW=1; S_ULA=4'b0110; S_banco=01; S_num=1; Imediate_size = 2'b00; end // ORi
        6'b001111: begin RW=1; S_ULA=4'b0001; S_num=1; Imediate_size = 2'b00; end 				 // LUi

        // --- Desvios Condicionais ---
        6'b011001: begin S_banco = 2'b01; Imediate_size = 2'b11; Branch = 1'b1; S_ULA=4'b1001;  end // BEQ
        6'b011010: begin S_banco = 2'b01; Imediate_size = 2'b11; Branch = 1'b1; S_ULA=4'b1010;  end // BGT
        6'b011011: begin S_banco = 2'b01; Imediate_size = 2'b11; Branch = 1'b1; S_ULA=4'b1011;  end // BLT
        6'b011100: begin S_banco = 2'b01; Imediate_size = 2'b11; Branch = 1'b1; S_ULA=4'b1100;  end // BGE
        6'b011101: begin S_banco = 2'b01; Imediate_size = 2'b11; Branch = 1'b1; S_ULA=4'b1101;  end // BLE

        // --- Jump ---
        6'b010110: begin Imediate_size = 2'b10; Jump = 1'b1; end 									  // J (salto direto)
		  6'b100001: begin Imediate_size = 2'b01; RW = 1'b1; Jump = 1'b1; S_dado = 2'b10; end // JAL
		  6'b100010: begin  RW = 1'b1; JALR = 1'b1; S_dado = 2'b10; end 			  //JALR																												  // JALR
		  // [PREEMPCAO] PC fora do banco. RD em [11:6], RS em [17:12], resto zero.
		  6'b100011: begin RW = 1'b1; S_dado = 2'b11; end // RPC rd: registrador <= pc_salvo
		  6'b100100: begin Grava_pc = 1'b1; end          // WPC rs: pc_salvo <= RS
		  6'b100101: begin RJC = 1'b1; end               // RJC: PC <= pc_salvo
		  6'b100110: begin Grava_modo = 1'b1; end        // MODO rs: quantum_ligado <= RS[0]
        
		  // --- Memória ---
        6'b011110: begin we=1'b1; S_banco = 2'b01; S_num = 1'b1; Imediate_size = 2'b11; end // SW (Store Byte/Palavra)       
		  6'b011111: begin RW=1'b1; S_banco = 2'b01; S_num = 1'b1; Imediate_size = 2'b00; S_dado = 2'b00; end // LW (Load Byte/Palavra)
       
		  // --- Entrada/Saida ---
		  6'b111101: begin Print = 1'b1; S_ULA = 4'b0001; S_banco = 1'b1; Congela = 1'b1;	end			// OUT
		  6'b111110: begin Sinal_input = 1'b1; RW = 1'b1; S_ULA = 4'b0001; S_num = 1'b1; Print = 1'b1; Congela = 1'b1; end //IN
		  6'b111100: begin Print_LCD = 1'b1; S_banco = 2'b01; end
		  
		  // --- HD ---
		  6'b111000: begin Sinal_HD = 1'b1; S_dado = 2'b10; end //HDload //ALTERADO PARA TENTAR IMPEDIR O SO DE RODAR
		  
		  default: HLT = 1; // Instrução inválida → trava processador
    endcase
end

endmodule