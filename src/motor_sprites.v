// motor_sprites.v
// Motor de 64 sprites 16x16.
// Posicao e atributos escritos juntos por uma instrucao da ISA.
// Nao ha entradas de botoes/chaves da placa neste motor.

module motor_sprites (
   input  wire        modo_menu,
   input  wire        sprite_pat_wr,
   input  wire [4:0]  sprite_pat_id,
   input  wire [5:0]  sprite_pat_val,
   input  wire        clk,
   input  wire        reset_n,
   input  wire [8:0]  x_logico,
   input  wire [7:0]  y_logico,
   input  wire [8:0]  atributos_isa,
   input  wire        sprite_pos_wr,   // escrita atomica de X/Y pela ISA
   input  wire [8:0]  sprite_pos_x,
   input  wire [7:0]  sprite_pos_y,
   output reg  [7:0]  indice_cor,
   output wire        pixel_valido,
   output wire [8:0]  sprite_x_debug,
   output wire [7:0]  sprite_y_debug,
   output wire [4:0]  sprite_id_debug
);

   wire [5:0] selecao_sprite   = {1'b0, atributos_isa[4:0]};
   wire       sw_mirror_v      = atributos_isa[5];
   wire       sw_mirror_h      = atributos_isa[6];
   wire       sw_transparencia = atributos_isa[7];
   wire       sw_visivel       = atributos_isa[8];

   reg [8:0] sprite_x [0:63];
   reg [7:0] sprite_y [0:63];
   reg [5:0] sprite_pat [0:63];      // indice do padrao real na sprite_rom (0 a 63)
   reg       sprite_en [0:63];
   reg       sprite_mirror_h [0:63];
   reg       sprite_mirror_v [0:63];
   reg       sprite_transp [0:63];

   always @(posedge clk or negedge reset_n) begin
      if (!reset_n) begin : reset_sprites
         integer k;
         for (k = 0; k < 64; k = k + 1) begin
            // Grade segura dentro de 320x240 (8 colunas x 8 linhas).
            sprite_x[k] <= 9'd16 + ({6'd0, k[2:0]} * 9'd36);
            sprite_y[k] <= 8'd16 + ({5'd0, k[5:3]} * 8'd26);
            // Padroes iniciais. A ISA C permite trocar o padrao por ID.
            if (k == 0)       sprite_pat[k] <= 6'd1;  // mira em jogo
            else if (k <= 5)  sprite_pat[k] <= 6'd52; // coracoes
            else if (k == 6)  sprite_pat[k] <= 6'd55; // energia
            else if (k == 7)  sprite_pat[k] <= 6'd41; // jogadora
            else if (k <= 10) sprite_pat[k] <= 6'd46; // abelhas verdes
            else if (k <= 12) sprite_pat[k] <= 6'd44; // vespas
            else if (k == 13) sprite_pat[k] <= 6'd49; // abelha vermelha
            else if (k <= 22) sprite_pat[k] <= 6'd62; // tiros verdes
            else if (k <= 26) sprite_pat[k] <= 6'd63; // tiros vermelhos
            else              sprite_pat[k] <= 6'd58; // tiros da jogadora
            sprite_en[k]       <= 1'b0; // sprites aparecem somente apos comando ISA visivel=1
            sprite_mirror_h[k] <= 1'b0;
            sprite_mirror_v[k] <= 1'b0;
            sprite_transp[k]   <= 1'b1;
         end
      end else begin
         if (sprite_pat_wr) sprite_pat[{1'b0, sprite_pat_id}] <= sprite_pat_val;
         if (sprite_pos_wr) begin
            sprite_transp[selecao_sprite]   <= sw_transparencia;
            sprite_mirror_h[selecao_sprite] <= sw_mirror_h;
            sprite_mirror_v[selecao_sprite] <= sw_mirror_v;
            sprite_en[selecao_sprite]       <= sw_visivel;
            sprite_x[selecao_sprite]        <= sprite_pos_x;
            sprite_y[selecao_sprite]        <= sprite_pos_y;
         end
      end
   end

   assign sprite_x_debug  = sprite_x[selecao_sprite];
   assign sprite_y_debug  = sprite_y[selecao_sprite];
   assign sprite_id_debug = atributos_isa[4:0];

   // Busca do sprite que cobre o pixel.
   // Indice 0 = maior prioridade (fica por cima).
   // O loop varre de 0 a 63; o primeiro encontrado trava a selecao.
   // ------------------------------------------------------------------
   reg       pixel_encontrado;
   reg [3:0] px_local;
   reg [3:0] py_local;
   reg [5:0] pat_local;
   reg       transp_local;
   reg       pixel_encontrado_d;
   reg       transp_local_d;
   integer idx;
   reg [8:0] dx_local;
   reg [7:0] dy_local;

   always @(*) begin
      pixel_encontrado = 1'b0;
      px_local = 4'd0;
      py_local = 4'd0;
      pat_local = 6'd0;
      transp_local = 1'b1;
      dx_local = 9'd0;
      dy_local = 8'd0;

      // Varredura de 0 ate 63 garante prioridade absoluta para o Sprite 00
      for (idx = 0; idx <= 63; idx = idx + 1) begin
         if (!pixel_encontrado && sprite_en[idx] &&
            x_logico >= sprite_x[idx] && x_logico < sprite_x[idx] + 9'd16 &&
            y_logico >= sprite_y[idx] && y_logico < sprite_y[idx] + 8'd16) begin

            pixel_encontrado = 1'b1;
            dx_local = x_logico - sprite_x[idx];
            dy_local = y_logico - sprite_y[idx];
            px_local = sprite_mirror_h[idx] ? (4'd15 - dx_local[3:0]) : dx_local[3:0];
            py_local = sprite_mirror_v[idx] ? (4'd15 - dy_local[3:0]) : dy_local[3:0];
            pat_local = sprite_pat[idx]; // padroes sempre vindos do opcode C (letras e cursor inclusive)
            transp_local = sprite_transp[idx];
         end
      end
   end

   // Padroes de sprite armazenados em ROM dedicada (sprite_rom.v + sprite_patterns.mif)
   wire [7:0] cor_rom;
   sprite_rom rom_sprites (
       .address ({pat_local, py_local, px_local}),
       .clock   (clk),
       .rden    (1'b1),
       .q       (cor_rom)
   );

   // Transparencia e independente da visibilidade do sprite:
   // invisivel nao gera pixel; transparente torna apenas a cor zero vazada.
   // Metadados atrasados um clock para acompanhar a saida registrada da ROM.
   always @(posedge clk or negedge reset_n) begin
      if (!reset_n) begin
         pixel_encontrado_d <= 1'b0;
         transp_local_d <= 1'b1;
      end else begin
         pixel_encontrado_d <= pixel_encontrado;
         transp_local_d <= transp_local;
      end
   end

   assign pixel_valido = pixel_encontrado_d && (!transp_local_d || cor_rom != 8'd0);
   always @(*) begin
      if (pixel_valido) indice_cor = cor_rom;
      else indice_cor = 8'd0;
   end

endmodule