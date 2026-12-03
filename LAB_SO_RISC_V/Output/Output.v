module Output(
    input [31:0] dado_print,
	 input Print,
	 input CLK,
    output reg [3:0] unidade, 
    output reg [3:0] dezena,
    output reg [3:0] centena,   
    output reg [3:0] milhar,
    output reg [3:0] d_milhar,
    output reg [3:0] c_milhar,
    output reg [3:0] milhao,
    output reg [3:0] d_milhao,
    output reg [3:0] c_milhao,
    output reg [3:0] bilhao
); 
    integer i, j;
    reg [71:0] vetorzao;

    always @(posedge CLK) begin
        if(Print)begin
				vetorzao = 72'd0;
				vetorzao[31:0] = dado_print;

				for (i = 0; i < 32; i = i + 1) begin
					for (j = 0; j < 10; j = j + 1) begin
						if (vetorzao[(j*4 + 35) -: 4] >= 5)
							vetorzao[(j*4 + 35) -: 4] = vetorzao[(j*4 + 35) -: 4] + 3;
					end
					vetorzao = vetorzao << 1;
			end

				  // Atribuições para os 10 dígitos BCD
				  unidade    = vetorzao[(0*4 + 35) -: 4];
				  dezena     = vetorzao[(1*4 + 35) -: 4];
				  centena    = vetorzao[(2*4 + 35) -: 4]; 
				  milhar     = vetorzao[(3*4 + 35) -: 4];
				  d_milhar   = vetorzao[(4*4 + 35) -: 4];
				  c_milhar   = vetorzao[(5*4 + 35) -: 4];
				  milhao     = vetorzao[(6*4 + 35) -: 4];
				  d_milhao   = vetorzao[(7*4 + 35) -: 4];
				  c_milhao   = vetorzao[(8*4 + 35) -: 4];
				  bilhao     = vetorzao[(9*4 + 35) -: 4];
			 end
	 end
endmodule