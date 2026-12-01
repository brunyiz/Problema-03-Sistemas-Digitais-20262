// UC: decodifica o IR, controla o datapath e despacha os motores.
module unidade_controle (
   input  wire        clk,
   input  wire        reset_n,

   // Interface de instrucao (handshake valid / busy / done)
   input  wire        instr_valid,
   input  wire [31:0] instr,
   input  wire        quadro_concluido,
   output wire        quadro_solicitar,
   output wire        busy,
   output reg         done,
   output reg         instr_invalida,

   // Sinais internos ISA->motor de sprites (nao conectados a pinos da placa).
   output reg  [8:0]  sprite_atributos_isa,
   output reg         sprite_pos_wr,
   output reg  [8:0]  sprite_pos_x,
   output reg  [7:0]  sprite_pos_y,

   // Escrita simples no tilemap do background
   output reg         tile_wr_en,
   output reg  [5:0]  tile_wr_x,
   output reg  [4:0]  tile_wr_y,
   output reg  [7:0]  tile_wr_cor,

   // Scroll relativo em tiles, aplicado pelo background no proximo clock.
   output reg         scroll_atualizar,
   output reg  [1:0]  scroll_direcao,
   output reg  [3:0]  scroll_quantidade,

   // Dados para o rasterizador. O pulso tri_desenhar indica que P3 chegou.
   output reg         tri_desenhar,
   output reg         tri_slot, tri_margem,
   output wire [8:0]  tri_x1, tri_x2, tri_x3,
   output wire [7:0]  tri_y1, tri_y2, tri_y3,
   output wire [7:0]  tri_cor,

   // Dados para retangulo/quadrado. O pulso ret_desenhar ocorre na palavra 2.
   output reg         ret_desenhar,
   output wire [8:0]  ret_x1, ret_x2,
   output wire [7:0]  ret_y1, ret_y2,
   output wire [7:0]  ret_cor,
   output reg modo_menu,
   output reg ret_slot,
   output reg sprite_pat_wr,
   output reg [4:0] sprite_pat_id,
   output reg [5:0] sprite_pat_val
);
   localparam [3:0] OP_TILE=4'h1, OP_SPRITE=4'h2, OP_RETANGULO=4'h3,
                    OP_TRIANGULO=4'h4, OP_VSYNC=4'h5, OP_SCROLL=4'h6,
                    OP_LOADI=4'h7, OP_ALU=4'h8, OP_SPRITER=4'h9;
   localparam [2:0] IDLE=3'd0, SPR_X=3'd1, SPR_Y=3'd2,
                    SPR_COMMIT=3'd3, WAIT_QUADRO=3'd4, WAIT_SPR_QUADRO=3'd5;
   reg [2:0] estado;
   wire [3:0] opcode = instr[31:28];
   wire de_reg = opcode == OP_SPRITER;
   wire [4:0] sprite_id = de_reg ? instr[23:19] : instr[27:23];
   wire [22:0] sprite_campos;
   wire [8:0] eixo_limitado;
   wire aceitar = instr_valid && estado == IDLE;
   wire alu_valida = instr[13:0] == 14'd0;
   wire spriter_valida = instr[17:0] == 18'd0;
   wire sprite_no_vblank = de_reg && instr[18];
   assign busy = estado != IDLE;
   assign quadro_solicitar = (aceitar && opcode == OP_VSYNC && instr[27:0] == 28'd0) ||
                             (estado == SPR_Y && sprite_no_vblank);

   // Formato do comando TILE (opcode 0001):
   // [31:28] opcode | [27:22] tile_x | [21:17] tile_y | [16:8] reservado | [7:0] cor RGB332
   wire [5:0] tile_x_cmd   = instr[27:22];
   wire [4:0] tile_y_cmd   = instr[21:17];
   wire [7:0] tile_cor_cmd = instr[7:0];

   // Campos do scroll: quantidade 1..15; bits [21:0] reservados.
   wire [1:0] scroll_dir_cmd = instr[27:26];
   wire [3:0] scroll_qtd_cmd = instr[25:22];

   // Cada palavra de triangulo e completa por si: nao existe campo cortado.
   wire [1:0] tri_etapa_cmd = instr[27:26];
   wire [8:0] tri_x_cmd     = instr[25:17];
   wire [7:0] tri_y_cmd     = instr[16:9];
   wire [7:0] tri_cor_cmd   = instr[8:1];
   reg  [1:0] tri_etapa; // 0=espera P1, 1=espera P2, 2=espera P3

   // Mesmo formato do triangulo, mas com somente dois pontos.
   reg  ret_etapa; // 0=espera P1, 1=espera P2

   wire [31:0] dp_r0, dp_r1, dp_r2, dp_r3, dp_r4;
   reg dp_write;
   reg [4:0] dp_addr;
   reg wb_ula;
   reg [31:0] dp_data;
   wire tri_etapa_valida = (tri_etapa == 2'd0 && tri_etapa_cmd == 2'd0) ||
                           (tri_etapa == 2'd1 && tri_etapa_cmd == 2'd1) ||
                           (tri_etapa == 2'd2 && tri_etapa_cmd == 2'd2);
   wire ret_etapa_valida = (!ret_etapa && tri_etapa_cmd == 2'd0) ||
                           (ret_etapa && tri_etapa_cmd == 2'd1);

   datapath_grafico datapath (
      .clk(clk), .reset_n(reset_n), .reg_write(dp_write), .rd(dp_addr),
      .imediato(dp_data), .wb_ula(wb_ula),
      .ra(de_reg ? instr[27:24] : instr[21:18]), .rb(instr[17:14]),
      .ula_op(instr[27:26]),
      .eixo(estado == SPR_X ? 2'd1 : estado == SPR_Y ? 2'd2 : 2'd0),
      .sprite_imediato(instr[22:0]), .sprite_de_reg(de_reg),
      .sprite_campos(sprite_campos), .eixo_limitado(eixo_limitado),
      .p0(dp_r0), .p1(dp_r1), .p2(dp_r2), .p3(dp_r3), .p4(dp_r4)
   );

   // P1 armazena tambem a cor em [7:0]; P2/P3 ocupam somente X/Y.
   assign tri_x1 = dp_r0[24:16]; assign tri_y1 = dp_r0[15:8];
   assign tri_cor = dp_r0[7:0];
   assign tri_x2 = dp_r1[16:8];  assign tri_y2 = dp_r1[7:0];
   assign tri_x3 = dp_r2[16:8];  assign tri_y3 = dp_r2[7:0];
   assign ret_x1 = dp_r3[24:16]; assign ret_y1 = dp_r3[15:8];
   assign ret_cor = dp_r3[7:0];
   assign ret_x2 = dp_r4[16:8];  assign ret_y2 = dp_r4[7:0];

   // Decodificacao de escrita do banco: somente etapas aceitas pela ISA.
   always @(*) begin
      dp_write = 1'b0; dp_addr = 5'd0; dp_data = 32'd0; wb_ula = 1'b0;
      if (aceitar && opcode == OP_LOADI) begin
         dp_write = 1'b1; dp_addr = {1'b0,instr[27:24]}; dp_data = {8'd0,instr[23:0]};
      end else if (aceitar && opcode == OP_ALU && alu_valida) begin
         dp_write = 1'b1; dp_addr = {1'b0,instr[25:22]}; wb_ula = 1'b1;
      end else if (aceitar && opcode == OP_TRIANGULO && tri_etapa_valida) begin
         dp_write = 1'b1;
         case (tri_etapa_cmd)
            2'd0: begin dp_addr = 5'd16; dp_data = {7'd0, tri_x_cmd, tri_y_cmd, tri_cor_cmd}; end
            2'd1: begin dp_addr = 5'd17; dp_data = {15'd0, tri_x_cmd, tri_y_cmd}; end
            2'd2: begin dp_addr = 5'd18; dp_data = {15'd0, tri_x_cmd, tri_y_cmd}; end
         endcase
      end else if (instr_valid && estado == IDLE && opcode == OP_RETANGULO && ret_etapa_valida) begin
         dp_write = 1'b1;
         if (!ret_etapa) begin dp_addr = 5'd19; dp_data = {7'd0, tri_x_cmd, tri_y_cmd, tri_cor_cmd}; end
         else begin dp_addr = 5'd20; dp_data = {15'd0, tri_x_cmd, tri_y_cmd}; end
      end
   end

   always @(posedge clk or negedge reset_n) begin
      if (!reset_n) begin
         estado         <= IDLE;
         done           <= 1'b0;
         instr_invalida <= 1'b0;
         sprite_atributos_isa <= 9'd0;
         sprite_pos_wr       <= 1'b0;
         sprite_pos_x        <= 9'd0;
         sprite_pos_y        <= 8'd0;
         tile_wr_en     <= 1'b0;
         tile_wr_x      <= 6'd0;
         tile_wr_y      <= 5'd0;
         tile_wr_cor    <= 8'd0;
         scroll_atualizar  <= 1'b0;
         scroll_direcao    <= 2'd0;
         scroll_quantidade <= 4'd0;
         tri_desenhar <= 1'b0;
         tri_slot <= 1'b0; tri_margem <= 1'b0;
         tri_etapa <= 2'd0;
         ret_desenhar <= 1'b0;
         ret_etapa <= 1'b0;
         modo_menu <= 1'b0; ret_slot <= 1'b0;
         sprite_pat_wr <= 0; sprite_pat_id <= 0; sprite_pat_val <= 0;
      end else begin
         done       <= 1'b0;
         sprite_pos_wr <= 1'b0;
         sprite_pat_wr <= 1'b0;
         tile_wr_en <= 1'b0;   // pulso de somente 1 ciclo
         scroll_atualizar <= 1'b0; // nao repetir o mesmo comando
         tri_desenhar <= 1'b0; // nao redesenhar sem uma terceira palavra
         ret_desenhar <= 1'b0; // nao redesenhar sem a segunda palavra

         case (estado)
            // ---------------------------------------------------------
            IDLE: begin
               if (instr_valid) begin
                  if (opcode == OP_TILE) begin
                     // Alterar um tile e terminar imediatamente.
                     // A RAM do background grava no mesmo clock.
                     if ((tile_x_cmd < 6'd40) && (tile_y_cmd < 5'd30)) begin
                        instr_invalida <= 1'b0;
                        tile_wr_x      <= tile_x_cmd;
                        tile_wr_y      <= tile_y_cmd;
                        tile_wr_cor    <= tile_cor_cmd;
                        tile_wr_en     <= 1'b1;
                     end else begin
                        instr_invalida <= 1'b1;
                     end
                     done <= 1'b1;
                  end else if (opcode == OP_SCROLL) begin
                     if (scroll_qtd_cmd != 4'd0) begin
                        instr_invalida    <= 1'b0;
                        scroll_direcao    <= scroll_dir_cmd;
                        scroll_quantidade <= scroll_qtd_cmd;
                        scroll_atualizar  <= 1'b1;
                     end else begin
                        instr_invalida <= 1'b1;
                     end
                     // No proximo flanco, o motor aplica o pulso e a FIFO
                     // observa done. Nao e necessario criar outra UC.
                     done <= 1'b1;
                  end else if (opcode == OP_VSYNC) begin
                     if (instr[27:0] == 28'd0) begin
                        instr_invalida <= 1'b0;
                        estado <= WAIT_QUADRO;
                     end else begin
                        instr_invalida <= 1'b1;
                        done <= 1'b1;
                     end
                  end else if (opcode == 4'hA || opcode == 4'hB) begin
                     // A: cena (0 jogo, 1 menu); B: slot do retangulo (0 ou 1).
                     instr_invalida <= instr[27:1] != 0;
                     if (instr[27:1] == 0) begin
                        if (opcode == 4'hA) modo_menu <= instr[0];
                        else ret_slot <= instr[0];
                     end
                     done <= 1'b1;
                  end else if (opcode == 4'hC) begin
                     // C: escolhe o padrao da ROM sem alterar a posicao do sprite.
                     instr_invalida <= (instr[22:6] != 0);
                     if (instr[22:6] == 0) begin
                        sprite_pat_wr <= 1'b1;
                        sprite_pat_id <= instr[27:23];
                        sprite_pat_val <= instr[5:0];
                     end
                     done <= 1'b1;
                  end else if (opcode == OP_RETANGULO) begin
                     // Dois pontos opostos, igual ao uso manual antigo do
                     // rasterizador: P1+cor e depois P2+desenhar.
                     if (!ret_etapa && (tri_etapa_cmd == 2'd0)) begin
                        ret_etapa <= 1'b1;
                        instr_invalida <= 1'b0;
                     end else if (ret_etapa && (tri_etapa_cmd == 2'd1)) begin
                        ret_desenhar <= 1'b1;
                        ret_etapa <= 1'b0;
                        instr_invalida <= 1'b0;
                     end else begin
                        ret_etapa <= 1'b0;
                        instr_invalida <= 1'b1;
                     end
                     done <= 1'b1;
                  end else if (opcode == OP_TRIANGULO) begin
                     // Tres instrucoes de 32 bits, sempre na ordem P1, P2, P3.
                     // Cada uma termina imediatamente; a FIFO nao precisa mudar.
                     if ((tri_etapa == 2'd0) && (tri_etapa_cmd == 2'd0)) begin
                        tri_etapa <= 2'd1;
                        instr_invalida <= 1'b0;
                     end else if ((tri_etapa == 2'd1) && (tri_etapa_cmd == 2'd1)) begin
                        tri_etapa <= 2'd2;
                        instr_invalida <= 1'b0;
                     end else if ((tri_etapa == 2'd2) && (tri_etapa_cmd == 2'd2)) begin
                        tri_desenhar <= 1'b1;
                        tri_slot <= instr[0];
                        tri_margem <= instr[1];
                        tri_etapa <= 2'd0;
                        instr_invalida <= 1'b0;
                     end else begin
                        tri_etapa <= 2'd0;
                        instr_invalida <= 1'b1;
                     end
                     done <= 1'b1;
                  end else if (opcode == OP_LOADI || opcode == OP_ALU) begin
                     instr_invalida <= opcode == OP_ALU && !alu_valida;
                     done <= 1'b1;
                  end else if (opcode == OP_SPRITE || (de_reg && spriter_valida)) begin
                     instr_invalida <= 1'b0;
                     estado <= SPR_X;
                  end else begin
                     instr_invalida <= 1'b1;   // opcode nao tratado: ignora
                     done           <= 1'b1;
                  end
               end
            end

            // ---------------------------------------------------------
            // O IR permanece estavel ate DONE, pela unidade de busca.
            SPR_X: begin
               sprite_pos_x <= eixo_limitado;
               estado <= SPR_Y;
            end
            SPR_Y: begin
               sprite_pos_y <= eixo_limitado[7:0];
               sprite_atributos_isa <= {sprite_campos[5], sprite_campos[2],
                                        sprite_campos[3], sprite_campos[4], sprite_id};
               if (sprite_no_vblank)
                  estado <= WAIT_SPR_QUADRO;
               else begin
                  sprite_pos_wr <= 1'b1;
                  estado <= SPR_COMMIT;
               end
            end
            WAIT_SPR_QUADRO: begin
               if (quadro_concluido) begin
                  sprite_pos_wr <= 1'b1;
                  estado <= SPR_COMMIT;
               end
            end
            SPR_COMMIT: begin
               // O motor amostra X, Y e atributos neste flanco.
               done <= 1'b1;
               estado <= IDLE;
            end
            WAIT_QUADRO: begin
               if (quadro_concluido) begin
                  done <= 1'b1;
                  estado <= IDLE;
               end
            end

            default: estado <= IDLE;
         endcase
      end
   end

endmodule
