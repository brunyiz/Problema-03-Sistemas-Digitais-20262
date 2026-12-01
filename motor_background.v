// Background de natureza: imagem 320x240 RGB332 + edicoes por tile 8x8.
// Scroll e portas da ISA preservados. MIF lido pela ROM_CENARIO.
// Escritas TILE cobrem o bloco com uma cor; reset revela novamente a imagem.
module motor_background (
    input wire modo_menu,
    input wire vblank,
    input  wire        clk,
    input  wire        reset_n,
    input  wire [8:0]  x_logico,        // 0..319
    input  wire [7:0]  y_logico,        // 0..239
    // Comando da UC unica: direcao da camera e quantidade 1..15 tiles.
    input  wire        scroll_atualizar,
    input  wire [1:0]  scroll_direcao,
    input  wire [3:0]  scroll_quantidade,

    // Escrita do tilemap pelo HPS (um tile = um bloco 8x8 de uma cor RGB332).
    input  wire        tile_wr_en,
    input  wire [5:0]  tile_wr_x,       // 0..39
    input  wire [4:0]  tile_wr_y,       // 0..29
    input  wire [7:0]  tile_wr_cor,     // RGB332

    output wire [7:0]  indice_cor
);

    localparam TILES_X = 6'd40;
    localparam TILES_Y = 5'd30;

    // ============================================================
    // SCROLL EM TILES
    // ============================================================
    reg [5:0] scroll_tile_x;   // 0..39
    reg [4:0] scroll_tile_y;   // 0..29

    // A quantidade maxima e 15. Uma unica correcao basta para o wrap.
    // As somas sao alargadas para nao perder o carry antes da comparacao.
    wire [6:0] scroll_soma_x = {1'b0, scroll_tile_x} +
                               {3'd0, scroll_quantidade};
    wire [5:0] scroll_soma_y = {1'b0, scroll_tile_y} +
                               {2'd0, scroll_quantidade};
    wire [6:0] scroll_sub_x = {1'b0, scroll_tile_x} + 7'd40 -
                              {3'd0, scroll_quantidade};
    wire [5:0] scroll_sub_y = {1'b0, scroll_tile_y} + 6'd30 -
                              {2'd0, scroll_quantidade};

    always @(posedge clk or negedge reset_n) begin
        if (!reset_n) begin
            scroll_tile_x <= 6'd0;
            scroll_tile_y <= 5'd0;
        end
        else if (scroll_atualizar) begin
            case (scroll_direcao)
                2'b00: begin // camera para a direita
                    if (scroll_soma_x >= 7'd40)
                        scroll_tile_x <= scroll_soma_x - 7'd40;
                    else
                        scroll_tile_x <= scroll_soma_x[5:0];
                end
                2'b01: begin // camera para a esquerda
                    if (scroll_tile_x < {2'd0, scroll_quantidade})
                        scroll_tile_x <= scroll_sub_x[5:0];
                    else
                        scroll_tile_x <= scroll_tile_x - {2'd0, scroll_quantidade};
                end
                2'b10: begin // camera para cima
                    if (scroll_tile_y < {1'b0, scroll_quantidade})
                        scroll_tile_y <= scroll_sub_y[4:0];
                    else
                        scroll_tile_y <= scroll_tile_y - {1'b0, scroll_quantidade};
                end
                2'b11: begin // camera para baixo
                    if (scroll_soma_y >= 6'd30)
                        scroll_tile_y <= scroll_soma_y - 6'd30;
                    else
                        scroll_tile_y <= scroll_soma_y[4:0];
                end
            endcase
        end
    end

    // A camera de desenho so muda durante o apagamento vertical.
    // Assim o scroll nao troca de posicao no meio da imagem.
    reg [5:0] camera_x_quadro;
    reg [4:0] camera_y_quadro;
    always @(posedge clk or negedge reset_n) begin
        if (!reset_n) begin camera_x_quadro <= 0; camera_y_quadro <= 0; end
        else if (vblank) begin
            camera_x_quadro <= scroll_tile_x;
            camera_y_quadro <= scroll_tile_y;
        end
    end

    // ============================================================
    // TILE DA TELA + SCROLL (COM WRAP)
    // ============================================================
    // Como o scroll e em tiles inteiros, nao ha soma em pixels:
    // basta somar o scroll ao indice do tile da tela.
    wire [5:0] tela_tile_x = x_logico[8:3];   // 0..39
    wire [4:0] tela_tile_y = y_logico[7:3];   // 0..29

    wire [6:0] soma_x = {1'b0, tela_tile_x} + {1'b0, camera_x_quadro};  // 0..78
    wire [5:0] soma_y = {1'b0, tela_tile_y} + {1'b0, camera_y_quadro};  // 0..58

    wire [5:0] tile_x = (soma_x >= {1'b0, TILES_X}) ? (soma_x - {1'b0, TILES_X}) : soma_x[5:0];
    wire [4:0] tile_y = (soma_y >= {1'b0, TILES_Y}) ? (soma_y - {1'b0, TILES_Y}) : soma_y[4:0];

    // endereco = tile_y * 40 + tile_x   (40 = 32 + 8)
    wire [10:0] linha_x40     = ({6'd0, tile_y} << 5) + ({6'd0, tile_y} << 3);
    wire [10:0] endereco_mapa = linha_x40 + {5'd0, tile_x};

    // ============================================================
    // MAPA_RAM: leitura para o VGA + escrita pelo HPS
    // endereco de escrita = tile_wr_y * 40 + tile_wr_x
    // ============================================================
    wire [10:0] wr_linha_x40 = ({6'd0, tile_wr_y} << 5) +
                                ({6'd0, tile_wr_y} << 3);
    wire [10:0] endereco_escrita = wr_linha_x40 + {5'd0, tile_wr_x};

    // Protecao simples: ignora coordenadas fora do tilemap 40x30.
    wire escrita_valida = tile_wr_en &&
                          (tile_wr_x < 6'd40) &&
                          (tile_wr_y < 5'd30);

    // Mantem a escrita de tiles da ISA como uma camada de cor por tile.
    wire [7:0] cor_tile;
    reg [1199:0] tile_editado;
    reg editado_d1, editado_d2;
    always @(posedge clk or negedge reset_n) begin
        if (!reset_n) begin
            tile_editado <= 1200'd0;
            editado_d1 <= 1'b0;
            editado_d2 <= 1'b0;
        end else begin
            if (escrita_valida) tile_editado[endereco_escrita] <= 1'b1;
            // Dois clocks, como a leitura registrada da mapa_ram.
            editado_d1 <= (endereco_mapa < 1200) ? tile_editado[endereco_mapa] : 1'b0;
            editado_d2 <= editado_d1;
        end
    end

    // Tile rolado + posicao dentro dele -> pixel da imagem RGB332.
    wire [8:0] imagem_x = {tile_x, x_logico[2:0]};
    wire [7:0] imagem_y = {tile_y, y_logico[2:0]};
    wire [16:0] linha_pixels = ({9'd0, imagem_y} << 8) +
                              ({9'd0, imagem_y} << 6);
    wire [16:0] endereco_pixel = (imagem_x < 320 && imagem_y < 240) ?
                                 linha_pixels + {8'd0, imagem_x} : 17'd0;
    wire [7:0] cor_imagem;
    wire [16:0] endereco_menu = (x_logico < 320 && y_logico < 240) ?
          ({9'd0,y_logico} << 8) + ({9'd0,y_logico} << 6) + {8'd0,x_logico} : 17'd0;
    // As duas cenas compartilham a ROM: jogo 0..76799, menu 76800..153599.
    wire [17:0] endereco_cena = modo_menu ? 18'd76800 + {1'b0,endereco_menu} :
                                                     {1'b0,endereco_pixel};
    reg menu_d1, menu_d2;
    always @(posedge clk or negedge reset_n) begin
        if (!reset_n) begin menu_d1 <= 0; menu_d2 <= 0; end
        else begin menu_d1 <= modo_menu; menu_d2 <= menu_d1; end
    end
    // Mesmo tipo de memoria Intel ja utilizado pelo projeto.
    altsyncram #(
        .operation_mode("ROM"),
        .width_a(8), .widthad_a(18), .numwords_a(153600),
        .outdata_reg_a("CLOCK0"),
        .clock_enable_input_a("BYPASS"),
        .clock_enable_output_a("BYPASS"),
        .init_file("background_pixels.mif"),
        .intended_device_family("Cyclone V"),
        .ram_block_type("M10K"), .lpm_type("altsyncram")
    ) ROM_CENARIO (
        .clock0(clk), .address_a(endereco_cena), .q_a(cor_imagem),
        .wren_a(1'b0), .data_a(8'd0), .rden_a(1'b1),
        .clocken0(1'b1), .clocken2(1'b1), .aclr0(1'b0),
        .addressstall_a(1'b0), .byteena_a(1'b1)
    );
    assign indice_cor = (!menu_d2 && editado_d2) ? cor_tile : cor_imagem;

    mapa_ram RAM_MAPA (
        .clock      (clk),
        .rdaddress  (endereco_mapa),
        .wraddress  (endereco_escrita),
        .data       (tile_wr_cor),
        .wren       (escrita_valida),
        .q          (cor_tile)
    );

endmodule
