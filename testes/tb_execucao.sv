`timescale 1ns/1ps
module tb_execucao;
    reg clk=0, reset_n=0, req=0, vblank=0;
    reg [31:0] comando=0;
    always #5 clk=~clk;

    wire ack, ready, busy, done, erro, valido, uc_busy, uc_done, invalida;
    wire [31:0] ir;
    wire [3:0] quantidade;
    wire solicitar, quadro_done, spr_wr, tile_wr, scroll_wr, tri_wr, ret;
    wire [9:0] quadro;
    wire modo_menu, pat_wr, tri_slot, tri_margem, ret_slot;
    reg [8:0] x_pixel=0;
    reg [7:0] y_pixel=0;
    wire [7:0] pixel;
    reg conferir_legado=1;
    wire [4:0] pat_id;
    wire [5:0] pat_val;
    wire [8:0] sx, attr, xmotor;
    wire [7:0] sy, ymotor;
    wire [5:0] tx;
    wire [4:0] ty;
    wire [7:0] cor;
    wire [1:0] sd;
    wire [3:0] sq;
    wire [8:0] tx1, tx2, tx3, rx1, rx2;
    wire [7:0] ty1, ty2, ty3, tc, ry1, ry2, rc;
    integer escritas=0;
    reg [8:0] ultimo_x, ultimo_attr;
    reg [7:0] ultimo_y;
    integer ntile=0, nscroll=0, ntri=0, nret=0;

    fila_comandos fila (.clk(clk),.reset_n(reset_n),.mmio_comando(comando),
      .mmio_req(req),.ack(ack),.ready(ready),.uc_busy(uc_busy),.uc_done(uc_done),
      .uc_invalida(invalida),.ir(ir),.instr_valid(valido),.busy(busy),
      .done(done),.erro(erro),.quantidade(quantidade));
    unidade_controle_quadro sincroniza (.clk(clk),.reset_n(reset_n),
      .vblank_vga(vblank),.solicitar(solicitar),.concluido(quadro_done),.numero_quadro(quadro));
    unidade_controle uc (.modo_menu(modo_menu), .sprite_pat_wr(pat_wr),
      .sprite_pat_id(pat_id), .sprite_pat_val(pat_val), .clk(clk),.reset_n(reset_n),.instr_valid(valido),.instr(ir),
      .quadro_concluido(quadro_done),.quadro_solicitar(solicitar),
      .busy(uc_busy),.done(uc_done),.instr_invalida(invalida),
      .sprite_pos_wr(spr_wr),.sprite_pos_x(sx),.sprite_pos_y(sy),.sprite_atributos_isa(attr),
      .tile_wr_en(tile_wr),.tile_wr_x(tx),.tile_wr_y(ty),.tile_wr_cor(cor),
      .scroll_atualizar(scroll_wr),.scroll_direcao(sd),.scroll_quantidade(sq),
      .tri_slot(tri_slot),.tri_margem(tri_margem),.ret_slot(ret_slot),
      .tri_desenhar(tri_wr),.tri_x1(tx1),.tri_x2(tx2),.tri_x3(tx3),
      .tri_y1(ty1),.tri_y2(ty2),.tri_y3(ty3),.tri_cor(tc),
      .ret_desenhar(ret),.ret_x1(rx1),.ret_x2(rx2),.ret_y1(ry1),.ret_y2(ry2),.ret_cor(rc));
    motor_sprites motor (.modo_menu(modo_menu), .sprite_pat_wr(pat_wr),
      .sprite_pat_id(pat_id), .sprite_pat_val(pat_val), .clk(clk),.reset_n(reset_n),.x_logico(9'd0),.y_logico(8'd0),
      .atributos_isa(attr),.sprite_pos_wr(spr_wr),.sprite_pos_x(sx),.sprite_pos_y(sy),
      .sprite_x_debug(xmotor),.sprite_y_debug(ymotor));

    rasterizador_poligonos raster (.clk(clk),.reset_n(reset_n),
      .arena_vblank(vblank),.arena_modo_menu(modo_menu),.arena_scroll(scroll_wr),
      .arena_direcao(sd),.arena_quantidade(sq),
      .tri_slot(tri_slot),.tri_margem(tri_margem),.ret_slot(ret_slot),
      .x_logico(x_pixel),.y_logico(y_pixel),
      .triangulo_desenhar(tri_wr),.tri_x1(tx1),.tri_x2(tx2),.tri_x3(tx3),
      .tri_y1(ty1),.tri_y2(ty2),.tri_y3(ty3),.tri_cor(tc),
      .retangulo_desenhar(ret),.ret_x1(rx1),.ret_x2(rx2),.ret_y1(ry1),.ret_y2(ry2),
      .ret_cor(rc),.indice_cor(pixel));

    always @(posedge clk) begin
        if (spr_wr) begin
            escritas <= escritas+1;
            ultimo_x <= sx; ultimo_y <= sy; ultimo_attr <= attr;
        end
        if (tile_wr) begin
            if ({tx,ty,cor} !== {6'd39,5'd29,8'h37}) $fatal(1,"TILE");
            ntile <= ntile+1;
        end
        if (scroll_wr && conferir_legado) begin
            if ({sd,sq} !== {2'd3,4'd7}) $fatal(1,"SCROLL");
            nscroll <= nscroll+1;
        end
        if (tri_wr && conferir_legado) begin
            if ({tx1,ty1,tx2,ty2,tx3,ty3,tc} !== {9'd1,8'd2,9'd3,8'd4,9'd5,8'd6,8'h55})
                $fatal(1,"TRI");
            ntri <= ntri+1;
        end
        if (ret && conferir_legado) begin
            if ({rx1,ry1,rx2,ry2,rc} !== {9'd7,8'd8,9'd9,8'd10,8'hAA}) $fatal(1,"RECT");
            nret <= nret+1;
        end
    end

    task send(input [31:0] palavra);
      begin
        @(negedge clk); while (!ready) @(negedge clk);
        comando=palavra;
        @(negedge clk); req=~req;
        while (ack !== req) @(negedge clk);
      end
    endtask
    task idle;
      begin
        @(negedge clk); while (!done) @(negedge clk);
        if (erro) $fatal(1,"Erro inesperado no status");
      end
    endtask
    function [31:0] alu(input [1:0] op, input [3:0] rd, ra, rb);
      alu = {4'h8,op,rd,ra,rb,14'd0};
    endfunction
    function [31:0] poly(input [3:0] op,input [1:0] etapa,input [8:0] x,
                          input [7:0] y,c);
      poly = {op,etapa,x,y,c,1'b0};
    endfunction

    task pixel_igual(input [8:0] x,input [7:0] y,c);
      begin
        x_pixel=x; y_pixel=y; #1;
        if (pixel !== c) $fatal(1,"Pixel (%0d,%0d): visto %h, esperado %h",x,y,pixel,c);
      end
    endtask

    initial begin
        repeat (3) @(negedge clk); reset_n=1;
        @(negedge clk); vblank=1;
        repeat (3) @(negedge clk);
        if (quadro !== 10'd1 || quadro_done !== 0 || !done) $fatal(1,"Contagem sem pedido");
        send(32'h50000000);
        repeat (12) @(negedge clk);
        if (!uc_busy || done || quadro !== 10'd1) $fatal(1,"VSYNC aceitou janela antiga");
        vblank=0;
        repeat (3) @(negedge clk); vblank=1;
        idle();
        if (quadro !== 10'd2) $fatal(1,"VSYNC perdeu quadro");
        send({4'h2,5'd3,9'd511,8'd255,1'b1,2'b10,1'b1,2'b00});
        idle();
        if (escritas != 1 || {xmotor,ymotor,ultimo_attr} !== {9'd304,8'd224,9'b110100011})
            $fatal(1,"SPRITE legado / limitacao");
        @(negedge clk); vblank=0;

        send(32'h71000000 | (80<<14) | (100<<6) | 32'h3f);
        send(32'h72000000 | (24<<14));
        send(alu(0,3,1,2));
        send(32'h74000000 | (4<<14));
        send(alu(1,3,3,4));
        send(32'h757fffc0);
        send(alu(2,3,3,5));
        send(32'h76000024);
        send(alu(3,3,3,6));
        send({4'h9,4'd3,5'd1,1'b1,18'd0});
        repeat (16) @(negedge clk);
        if (escritas != 1 || !uc_busy || done) $fatal(1,"SPRITER escreveu antes do VBlank");
        vblank=1;
        idle();
        if (escritas != 2 || {ultimo_x,ultimo_y,ultimo_attr} !== {9'd100,8'd100,9'b110000001} ||
            {xmotor,ymotor} !== {9'd100,8'd100}) $fatal(1,"Cadeia banco/ULA/SPRITER");

        send({4'h1,6'd39,5'd29,9'd0,8'h37});
        send({4'h6,2'd3,4'd7,22'd0});
        send(poly(4,0,1,2,8'h55)); send(poly(4,1,3,4,0)); send(poly(4,2,5,6,0));
        send(poly(3,0,7,8,8'hAA)); send(poly(3,1,9,10,0));
        idle();
        if (ntile != 1 || nscroll != 1 || ntri != 1 || nret != 1) $fatal(1,"Regressao ISA");
        send(32'hC080000E); // ID 1, coracao meio (padrao 14)
        idle();
        if (motor.sprite_pat[1] !== 6'd14) $fatal(1,"SPRITE_PATTERN");
        send(32'hA0000001); idle();
        if (modo_menu !== 1'b1) $fatal(1,"MODO MENU");
        send(32'hA0000000); idle();
        if (modo_menu !== 1'b0) $fatal(1,"MODO JOGO");
        conferir_legado=0;
        send(32'hB0000000);
        send(poly(3,0,90,90,8'hA1)); send(poly(3,1,100,100,0));
        send(32'hB0000001);
        send(poly(3,0,120,120,8'hA2)); send(poly(3,1,130,130,0));

        // Estrela centrada em (4,4), com vertices fora da tela.
        send(poly(4,0,12,1,8'hFC));
        send(poly(4,1,1,18,0));
        send(poly(4,2,23,18,0)|2);
        send(poly(4,0,12,23,8'hFC));
        send(poly(4,1,1,6,0));
        send(poly(4,2,23,6,0)|3);
        idle();
        pixel_igual(4,0,8'hFC);   // ponta de cima
        pixel_igual(4,14,8'hFC);  // ponta de baixo
        pixel_igual(4,4,8'hFC);   // centro preenchido
        pixel_igual(15,14,8'h00); // fora da estrela
        pixel_igual(95,95,8'hA1);
        pixel_igual(125,125,8'hA2);
        send(poly(4,0,0,0,0)); send(poly(4,1,1,0,0)); send(poly(4,2,0,1,0)|1);
        idle();
        pixel_igual(4,14,8'h00);
        pixel_igual(4,0,8'hFC);
        pixel_igual(125,125,8'hA2);
        $display("OK: dois triangulos e dois retangulos coexistem na saida.");
        // As pernas da moldura seguem o SCROLL original, sem novo opcode.
        // O teste anterior deixou a camera em (0,+7 tiles).
        vblank=0;
        send({4'h6,2'd2,4'd7,22'd0}); idle(); // volta a origem
        send({4'h6,2'd0,4'd15,22'd0}); send({4'h6,2'd0,4'd15,22'd0});
        send({4'h6,2'd0,4'd10,22'd0}); idle(); repeat (2) @(negedge clk); // +40 X
        pixel_igual(168,120,8'h00); // nao muda fora do VBlank
        vblank=1; repeat (2) @(negedge clk);
        pixel_igual(167,120,8'h00);
        pixel_igual(168,120,8'hFC);
        pixel_igual(169,120,8'hFC);
        pixel_igual(170,120,8'h00);
        pixel_igual(95,95,8'hA1);   // retangulo ISA ainda ativo
        send(32'hA0000001); idle(); pixel_igual(168,120,8'h00);
        send(32'hA0000000); idle();
        repeat (5) send({4'h6,2'd1,4'd15,22'd0});
        send({4'h6,2'd1,4'd5,22'd0}); idle(); repeat (2) @(negedge clk); // -40 X
        pixel_igual(150,120,8'hFC);
        pixel_igual(151,120,8'hFC);
        pixel_igual(152,120,8'h00);
        repeat (2) send({4'h6,2'd2,4'd15,22'd0}); idle(); repeat (2) @(negedge clk); // -30 Y
        pixel_igual(160,110,8'hFC);
        pixel_igual(160,111,8'hFC);
        pixel_igual(160,112,8'h00);
        pixel_igual(149,110,8'h00); // canto: faixa horizontal termina no limite
        pixel_igual(150,110,8'hFC);
        repeat (4) send({4'h6,2'd3,4'd15,22'd0}); idle(); repeat (2) @(negedge clk); // +30 Y
        pixel_igual(160,127,8'h00);
        pixel_igual(160,128,8'hFC);
        pixel_igual(160,129,8'hFC);
        repeat (2) send({4'h6,2'd2,4'd15,22'd0});
        send({4'h6,2'd0,4'd15,22'd0}); send({4'h6,2'd0,4'd15,22'd0});
        send({4'h6,2'd0,4'd10,22'd0}); idle(); repeat (2) @(negedge clk);
        pixel_igual(150,120,8'h00);
        pixel_igual(160,128,8'h00);
        $display("OK: quatro bordas, VBlank, modo menu e retorno ao centro");
        send(32'h93080001);
        @(negedge clk); while (!done) @(negedge clk);
        if (!erro || escritas != 2) $fatal(1,"SPRITER invalido");
        $display("OK: FIFO, UC, banco, ULA, sprites, quadro e comandos graficos");
        $finish;
    end
    initial begin #30000; $fatal(1,"Timeout do teste"); end
endmodule

// Modelo para elaborar o motor sem a biblioteca altsyncram; teste verifica
// escrita dos atributos/posicao, nao o desenho dos pixels da ROM.
module sprite_rom(input [13:0] address, input clock, input rden, output [7:0] q);
    assign q = 8'hff;
endmodule
