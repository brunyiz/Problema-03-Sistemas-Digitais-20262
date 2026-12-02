module ula_grafica (
    input wire [31:0] a, b,
    input wire [1:0] op,
    output reg [31:0] resultado,
    output wire emprestimo
);
    // O bit 32 da subtracao estendida indica A < B sem sinal.
    wire [32:0] diferenca = {1'b0,a} - {1'b0,b};
    assign emprestimo = diferenca[32];
    always @* begin
        case (op)
            2'd0: resultado = a + b;
            2'd1: resultado = diferenca[31:0];
            2'd2: resultado = a & b;
            2'd3: resultado = a | b;
        endcase
    end
endmodule
