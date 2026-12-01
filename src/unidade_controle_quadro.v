// Funciona a cada clock VGA, mesmo com FIFO vazia ou UC ocupada.
// Um pedido recebe resposta no primeiro inicio de VBlank ainda nao amostrado.
module unidade_controle_quadro (
    input wire clk, reset_n,
    input wire vblank_vga, solicitar,
    output reg concluido,
    output reg [9:0] numero_quadro
);
    reg vblank_anterior, pendente;
    wire inicio = vblank_vga && !vblank_anterior;
    always @(posedge clk or negedge reset_n) begin
        if (!reset_n) begin
            vblank_anterior <= 1'b0;
            pendente <= 1'b0;
            concluido <= 1'b0;
            numero_quadro <= 10'd0;
        end else begin
            vblank_anterior <= vblank_vga;
            concluido <= 1'b0;
            if (solicitar) pendente <= 1'b1;
            if (inicio) begin
                numero_quadro <= numero_quadro + 10'd1;
                if (pendente || solicitar) begin
                    concluido <= 1'b1;
                    pendente <= 1'b0;
                end
            end
        end
    end
endmodule
