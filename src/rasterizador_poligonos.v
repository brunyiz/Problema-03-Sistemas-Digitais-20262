// Rasterizador dos poligonos da ISA e dos quatro retangulos fixos da arena.
module rasterizador_poligonos (
   input wire ret_slot, tri_slot, tri_margem,
   input wire arena_vblank, arena_modo_menu, arena_scroll,
   input wire [1:0] arena_direcao,
   input wire [3:0] arena_quantidade,
   input  wire        clk,
   input  wire        reset_n,
   input  wire [8:0]  x_logico,
   input  wire [7:0]  y_logico,
   input  wire        triangulo_desenhar,
   input  wire [8:0]  tri_x1, tri_x2, tri_x3,
   input  wire [7:0]  tri_y1, tri_y2, tri_y3,
   input  wire [7:0]  tri_cor,
   input  wire        retangulo_desenhar,
   input  wire [8:0]  ret_x1, ret_x2,
   input  wire [7:0]  ret_y1, ret_y2,
   input  wire [7:0]  ret_cor,
   output reg  [7:0]  indice_cor,
   output wire [8:0]  cursor_x_debug,
   output wire [7:0]  cursor_y_debug,
   output wire [1:0]  estado_debug
);
   reg [8:0] X1 [0:1], X2 [0:1], X3 [0:1];
   reg [7:0] Y1 [0:1], Y2 [0:1], Y3 [0:1];
   reg [1:0] tri_valido, tri_margem_reg;
   reg [1:0] ret_valido;
   reg [7:0] tri_cor_reg [0:1];
   reg [7:0] ret_cor_reg [0:1];
   reg [8:0] RX1 [0:1], RX2 [0:1];
   reg [7:0] RY1 [0:1], RY2 [0:1];

   // Portas antigas de depuracao mantidas para compatibilidade do top-level.
   assign cursor_x_debug = 9'd0;
   assign cursor_y_debug = 8'd0;
   assign estado_debug = 2'd0;

   always @(posedge clk or negedge reset_n) begin
      if (!reset_n) begin
         X1[0] <= 0; X2[0] <= 0; X3[0] <= 0;
         Y1[0] <= 0; Y2[0] <= 0; Y3[0] <= 0;
         X1[1] <= 0; X2[1] <= 0; X3[1] <= 0;
         Y1[1] <= 0; Y2[1] <= 0; Y3[1] <= 0;
         tri_valido <= 0; ret_valido <= 0; tri_margem_reg <= 0;
         tri_cor_reg[0] <= 0; tri_cor_reg[1] <= 0;
         ret_cor_reg[0] <= 0; ret_cor_reg[1] <= 0;
         RX1[0] <= 0; RX2[0] <= 0; RY1[0] <= 0; RY2[0] <= 0;
         RX1[1] <= 0; RX2[1] <= 0; RY1[1] <= 0; RY2[1] <= 0;
      end else begin
         if (triangulo_desenhar) begin
            X1[tri_slot] <= tri_x1; Y1[tri_slot] <= tri_y1;
            X2[tri_slot] <= tri_x2; Y2[tri_slot] <= tri_y2;
            X3[tri_slot] <= tri_x3; Y3[tri_slot] <= tri_y3;
            tri_cor_reg[tri_slot] <= tri_cor;
            tri_valido[tri_slot] <= (tri_cor != 0);
            tri_margem_reg[tri_slot] <= tri_margem;
         end
         if (retangulo_desenhar) begin
            RX1[ret_slot] <= ret_x1; RY1[ret_slot] <= ret_y1;
            RX2[ret_slot] <= ret_x2; RY2[ret_slot] <= ret_y2;
            ret_cor_reg[ret_slot] <= ret_cor;
            ret_valido[ret_slot] <= (ret_cor != 0);
         end
      end
   end

   wire [1:0] pixel_no_retangulo;
   genvar n;
   generate for (n=0; n<2; n=n+1) begin : slots
      wire [8:0] min_x = RX1[n] < RX2[n] ? RX1[n] : RX2[n];
      wire [8:0] max_x = RX1[n] > RX2[n] ? RX1[n] : RX2[n];
      wire [7:0] min_y = RY1[n] < RY2[n] ? RY1[n] : RY2[n];
      wire [7:0] max_y = RY1[n] > RY2[n] ? RY1[n] : RY2[n];
      assign pixel_no_retangulo[n] = x_logico >= min_x && x_logico <= max_x &&
                                     y_logico >= min_y && y_logico <= max_y;
   end endgenerate

   // Dois triangulos de verdade; cada slot e avaliado no mesmo pixel.
   wire [1:0] pixel_no_triangulo;
   genvar t;
   generate for (t=0; t<2; t=t+1) begin : triangulos
      // Margem opcional: coordenadas armazenadas com +8, para poder
      // desenhar vertices ate 8 pixels fora da borda superior/esquerda.
      wire [9:0] x_t = {1'b0,x_logico} + (tri_margem_reg[t] ? 10'd8 : 10'd0);
      wire [8:0] y_t = {1'b0,y_logico} + (tri_margem_reg[t] ? 9'd8 : 9'd0);
      // Testes de aresta assinados para rasterizar o triangulo preenchido.
      wire signed [10:0] px_x1 = $signed({1'b0,x_t}) - $signed({1'b0,X1[t]});
      wire signed [10:0] px_x2 = $signed({1'b0,x_t}) - $signed({1'b0,X2[t]});
      wire signed [10:0] px_x3 = $signed({1'b0,x_t}) - $signed({1'b0,X3[t]});
      wire signed [9:0] py_y1 = $signed({1'b0,y_t}) - $signed({1'b0,Y1[t]});
      wire signed [9:0] py_y2 = $signed({1'b0,y_t}) - $signed({1'b0,Y2[t]});
      wire signed [9:0] py_y3 = $signed({1'b0,y_t}) - $signed({1'b0,Y3[t]});
      wire signed [9:0] dy12 = $signed({1'b0,Y2[t]}) - $signed({1'b0,Y1[t]});
      wire signed [9:0] dy23 = $signed({1'b0,Y3[t]}) - $signed({1'b0,Y2[t]});
      wire signed [9:0] dy31 = $signed({1'b0,Y1[t]}) - $signed({1'b0,Y3[t]});
      wire signed [10:0] dx12 = $signed({1'b0,X2[t]}) - $signed({1'b0,X1[t]});
      wire signed [10:0] dx23 = $signed({1'b0,X3[t]}) - $signed({1'b0,X2[t]});
      wire signed [10:0] dx31 = $signed({1'b0,X1[t]}) - $signed({1'b0,X3[t]});
      wire signed [21:0] e12 = px_x1 * dy12 - py_y1 * dx12;
      wire signed [21:0] e23 = px_x2 * dy23 - py_y2 * dx23;
      wire signed [21:0] e31 = px_x3 * dy31 - py_y3 * dx31;
      wire todos_positivos = (e12 >= 0) && (e23 >= 0) && (e31 >= 0);
      wire todos_negativos = (e12 <= 0) && (e23 <= 0) && (e31 <= 0);
      assign pixel_no_triangulo[t] = todos_positivos || todos_negativos;
   
   end endgenerate

   // Coordenadas de mundo (sem o wrap visual do fundo). Espelham o
   // SCROLL ja existente, e travam cada quadro no mesmo VBlank do fundo.
   reg signed [11:0] arena_cam_x, arena_cam_y;
   reg signed [11:0] arena_quadro_x, arena_quadro_y;
   wire signed [11:0] arena_passo = $signed({5'd0,arena_quantidade,3'b000});
   always @(posedge clk or negedge reset_n) begin
      if (!reset_n) begin
         arena_cam_x <= 0; arena_cam_y <= 0;
         arena_quadro_x <= 0; arena_quadro_y <= 0;
      end else begin
         if (arena_scroll) begin
            case (arena_direcao)
              2'd0: arena_cam_x <= arena_cam_x + arena_passo;
              2'd1: arena_cam_x <= arena_cam_x - arena_passo;
              2'd2: arena_cam_y <= arena_cam_y - arena_passo;
              2'd3: arena_cam_y <= arena_cam_y + arena_passo;
            endcase
         end
         if (arena_vblank) begin
            arena_quadro_x <= arena_cam_x;
            arena_quadro_y <= arena_cam_y;
         end
      end
   end

   // Centro da abelha: (160,120). Limites da camera: +/-40 e +/-30
   // tiles de 8 px. A linha de 2 px fica fora da caixa do sprite 16x16.
   localparam signed [11:0] ESQ = 12'sd160 - 12'sd320 - 12'sd8 - 12'sd2;
   localparam signed [11:0] DIR = 12'sd160 + 12'sd320 + 12'sd8;
   localparam signed [11:0] CIMA = 12'sd120 - 12'sd240 - 12'sd8 - 12'sd2;
   localparam signed [11:0] BAIXO = 12'sd120 + 12'sd240 + 12'sd8;
   wire signed [11:0] mundo_x = arena_quadro_x + $signed({3'd0,x_logico});
   wire signed [11:0] mundo_y = arena_quadro_y + $signed({4'd0,y_logico});
   wire na_largura = mundo_x >= ESQ && mundo_x < DIR + 12'sd2;
   wire na_altura = mundo_y >= CIMA && mundo_y < BAIXO + 12'sd2;
   wire faixa_esq = na_altura && mundo_x >= ESQ && mundo_x < ESQ + 12'sd2;
   wire faixa_dir = na_altura && mundo_x >= DIR && mundo_x < DIR + 12'sd2;
   wire faixa_cima = na_largura && mundo_y >= CIMA && mundo_y < CIMA + 12'sd2;
   wire faixa_baixo = na_largura && mundo_y >= BAIXO && mundo_y < BAIXO + 12'sd2;
   wire pixel_na_arena = !arena_modo_menu && (faixa_esq || faixa_dir || faixa_cima || faixa_baixo);

   always @(*) begin
      if (tri_valido[0] && pixel_no_triangulo[0])
         indice_cor = tri_cor_reg[0];
      else if (tri_valido[1] && pixel_no_triangulo[1])
         indice_cor = tri_cor_reg[1];
      else if (ret_valido[0] && pixel_no_retangulo[0])
         indice_cor = ret_cor_reg[0];
      else if (ret_valido[1] && pixel_no_retangulo[1])
         indice_cor = ret_cor_reg[1];
      else if (pixel_na_arena)
         indice_cor = 8'hFC; // amarelo no RGB332
      else
         indice_cor = 8'd0;
   end
endmodule
