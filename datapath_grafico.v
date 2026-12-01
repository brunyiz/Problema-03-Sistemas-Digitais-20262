// A UC seleciona enderecos, fontes da ULA e fonte do writeback.
module datapath_grafico (
    input wire clk, reset_n, reg_write, wb_ula,
    input wire [4:0] rd,
    input wire [3:0] ra, rb,
    input wire [31:0] imediato,
    input wire [1:0] ula_op,
    input wire [1:0] eixo, // 0: R[ra],R[rb]; 1: X,304; 2: Y,224
    input wire [22:0] sprite_imediato,
    input wire sprite_de_reg,
    output wire [22:0] sprite_campos,
    output wire [8:0] eixo_limitado,
    output wire [31:0] p0, p1, p2, p3, p4
);
    wire [31:0] a, b, resultado;
    wire limite = eixo != 2'd0;
    wire [31:0] alu_a = eixo == 2'd1 ? {23'd0,sprite_campos[22:14]} :
                        eixo == 2'd2 ? {24'd0,sprite_campos[13:6]} : a;
    wire [31:0] alu_b = eixo == 2'd1 ? 32'd304 : eixo == 2'd2 ? 32'd224 : b;
    wire menor;

    banco_registradores_graficos banco (
        .clk(clk), .reset_n(reset_n), .write_enable(reg_write),
        .write_addr(rd), .write_data(wb_ula ? resultado : imediato),
        .ra(ra), .rb(rb), .a(a), .b(b), .p0(p0), .p1(p1), .p2(p2), .p3(p3), .p4(p4)
    );
    ula_grafica ula (.a(alu_a), .b(alu_b), .op(limite ? 2'd1 : ula_op),
                    .resultado(resultado), .emprestimo(menor));
    assign sprite_campos = sprite_de_reg ? a[22:0] : sprite_imediato;
    assign eixo_limitado = menor ? alu_a[8:0] : alu_b[8:0];
endmodule
