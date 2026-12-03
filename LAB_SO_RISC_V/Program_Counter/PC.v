module PC (
    input wire CLK, 
    input wire reset,
    input wire HLT,
	 input wire carregando,
	 input wire ocupado_lcd,
    input wire freeze,               
    input wire [31:0] endereco, 
    output reg [31:0] pc
);

    always @(negedge CLK or posedge reset) begin
        if (reset)
            pc <= 32'b0;
        else if (!HLT && !freeze && !carregando && !ocupado_lcd)
            pc <= endereco;
    end

endmodule
