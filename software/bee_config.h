/* bee_config.h - TODAS as constantes do jogo em um unico lugar.
 *
 * Aqui ficam: geometria da tela, limites do hardware, mapa de IDs de sprite,
 * mapa de PADROES da ROM (sprite_patterns_v04.mif), cores, armas, ondas e
 * parametros de jogo. Nenhum outro modulo usa "numero magico": se algo mudar
 * na arte ou no hardware, o ajuste e feito somente neste arquivo.
 */
#ifndef BEE_CONFIG_H
#define BEE_CONFIG_H

/* ---------------------------------------------------------------------- */
/* Tela e limites do hardware                                             */
/* ---------------------------------------------------------------------- */
#define TELA_LARGURA 320   /* resolucao logica (ampliada 2x para o VGA) */
#define TELA_ALTURA  240
#define SPRITE_TAM   16
#define SPRITE_X_MAX 304   /* limite do driver para sprites 16x16 */
#define SPRITE_Y_MAX 224
#define NUM_SPRITES  32    /* a ISA enderece so 5 bits de ID (0..31) */

/* Mapa percorrido pelo SCROLL (background_map.mif atual: 40x30 tiles). */
#define MAPA_TILES_X 40
#define MAPA_TILES_Y 30
#define TILE_PX 8
/* Mundo virtual 3x3; viewport inteiro permanece dentro da arena. */
#define MUNDO_TILES_X (3 * MAPA_TILES_X)
#define MUNDO_TILES_Y (3 * MAPA_TILES_Y)
#define CAM_LIM_X ((MUNDO_TILES_X - MAPA_TILES_X) / 2)
#define CAM_LIM_Y ((MUNDO_TILES_Y - MAPA_TILES_Y) / 2)
typedef enum { MODO_LIGHT, MODO_NORMAL, MODO_NIGHTMARE } Dificuldade;

/* Direcoes do SCROLL (movimento da camera), conforme ISA.txt. */
#define SCR_DIREITA  0
#define SCR_ESQUERDA 1
#define SCR_CIMA     2
#define SCR_BAIXO    3

/* Bits do STATUS (ver gpu_driver_arm.S). */
#define ST_ERRO 0x02u
#define ST_DONE 0x10u

/* Temporizacao VGA 640x480@60 Hz: VBlank = 45 linhas de 32 us = 1,44 ms. */
#define VBLANK_NS    1440000LL
#define QUADRO_NS    16667000LL

/* ---------------------------------------------------------------------- */
/* PADROES da ROM de sprites (sprite_patterns_v05.mif, 64 padroes)        */
/* Conferido: a silhueta dos 64 PNGs de sprites_p03_v05 bate com o .mif.  */
/* ---------------------------------------------------------------------- */
#define PAT_FAVO          0   /* cursor no menu e na pausa */
#define PAT_MIRA          1   /* cursor durante a partida */
#define PAT_LETRA_A       2   /* A..Z = 2..27 */
#define PAT_VIRGULA       28
#define PAT_EXCLAMACAO    29
#define PAT_INTERROGACAO  30
#define PAT_DIGITO_0      40  /* os digitos estao em ORDEM DECRESCENTE: */
#define PAT_DIGITO_PASSO  (-1)/*   9=31, 8=32 ... 1=39, 0=40            */
#define PAT_ABELHA_A      41  /* abelha amarela (jogadora), 3 quadros   */
#define PAT_ABELHA_B      42  /* (o quadro 43 nao e usado: so 2 IDs)    */
#define PAT_VESPA_A       44
#define PAT_VESPA_B       45
#define PAT_VERDE_A       46  /* 46,47,48 */
#define PAT_VERDE_B       47
#define PAT_VERMELHA_A    49  /* 49,50,51 */
#define PAT_VERMELHA_B    50
#define PAT_CORACAO_CHEIO 52
#define PAT_CORACAO_MEIO  53
#define PAT_CORACAO_VAZIO 54
#define PAT_RAIO_CHEIO    55
#define PAT_RAIO_MEIO     56
#define PAT_RAIO_VAZIO    57
#define PAT_TIRO_NORMAL   58
#define PAT_TIRO_RAJADA   59
#define PAT_TIRO_ESTRELA  60
#define PAT_TIRO_FORTE    61
#define PAT_TIRO_VERDE    62
#define PAT_TIRO_VERMELHO 63

/* ---------------------------------------------------------------------- */
/* IDs de sprite (menor ID = mais prioridade sobre os outros sprites)     */
/* ---------------------------------------------------------------------- */
#define ID_CURSOR             0
#define ID_CORACAO_BASE       1   /* 1..5 */
#define ID_RAIO               6
#define ID_ABELHA             7
#define ID_SCORE_BASE         8   /* 8..10: placar de tres digitos */
#define SCORE_DIGITOS         3
#define ID_INIMIGO_BASE      11   /* 11..16 normal, 11..26 nightmare */
#define ID_TIRO_INIMIGO_BASE  17  /* normal; nightmare comeca em 27 */
#define ID_TIRO_BASE          27  /* normal/light; nightmare comeca em 29 */

#define N_INIMIGOS_NORMAL 6
#define N_INIMIGOS     16 /* slots reservados aos inimigos no NIGHTMARE */
#define TIROS_VERDES   7
#define TIROS_INIMIGOS 10
#define NIGHTMARE_TIROS_INIMIGOS 2
#define NIGHTMARE_SPAWN_S 2.0f
#define MAX_TIROS      5
#define NIGHTMARE_TIROS_JOGADORA (NUM_SPRITES - ID_INIMIGO_BASE - N_INIMIGOS - NIGHTMARE_TIROS_INIMIGOS)
#define NIGHTMARE_VERDES 8
#define NIGHTMARE_VESPAS 5
#define NIGHTMARE_VERMELHAS 3
#if NIGHTMARE_TIROS_JOGADORA < 1 || NIGHTMARE_TIROS_JOGADORA > MAX_TIROS
#error Orcamento de sprites NIGHTMARE invalido
#endif
#if NIGHTMARE_VERDES + NIGHTMARE_VESPAS + NIGHTMARE_VERMELHAS != N_INIMIGOS
#error Distribuicao de inimigos NIGHTMARE invalida
#endif
#define NUM_CORACOES   5

/* Letras do banner de onda reutilizam os IDs dos inimigos (11..26): o banner
 * so aparece quando nao ha inimigos nem tiros inimigos em campo. */
#define ID_BANNER_BASE ID_INIMIGO_BASE
#define ID_BANNER_FIM  26

/* ---------------------------------------------------------------------- */
/* Cores RGB332 (indice 0 = transparente)                                 */
/* ---------------------------------------------------------------------- */
#define COR_JOGAR        16
#define COR_JOGAR_HOVER  28
#define COR_SAIR         73
#define COR_SAIR_HOVER   109
#define COR_REINICIAR    0x68
#define COR_REINICIAR_HV 0xFC
#define COR_ENERGIA      0xFC /* amarelo */
#define COR_ENERGIA_INFINITA 0x07 /* azul vivo (RGB332) */
#define COR_ENERGIA_PISCAR   0x02 /* azul escuro */
#define COR_ESTRELA      0xFCu
#define COR_BANNER       0x25 /* faixa escura atras do texto */
#define COR_FIM_DERROTA  0xE0
#define COR_FIM_VITORIA  0xFC

/* ---------------------------------------------------------------------- */
/* Menu inicial (modo menu: imagem de fundo com o titulo)                 */
/* ---------------------------------------------------------------------- */
#define MENU_PLAY_X1 8
#define MENU_PLAY_Y1 176
#define MENU_PLAY_X2 135
#define MENU_PLAY_Y2 231
#define MENU_EXIT_X1 200
#define MENU_EXIT_Y1 176
#define MENU_EXIT_X2 311
#define MENU_EXIT_Y2 231
#define MENU_PASSO_LETRA 18
#define MENU_ID_LETRAS   10 /* IDs 0..8 sao forcados pelo modo menu antigo */

/* ---------------------------------------------------------------------- */
/* Tela de pausa (3 botoes + titulo)                                      */
/* ---------------------------------------------------------------------- */
#define PAUSA_BTN_X1 40
#define PAUSA_BTN_X2 279
#define PAUSA_BTN_ALT 28
#define PAUSA_BTN_Y0  72  /* topo do primeiro botao */
#define PAUSA_BTN_GAP 40  /* distancia entre topos */
#define PAUSA_PASSO_LETRA 16
#define PAUSA_TITULO_Y 36

/* ---------------------------------------------------------------------- */
/* Abelha, combate e energia                                              */
/* ---------------------------------------------------------------------- */
#define ABELHA_CX 160
#define ABELHA_CY 120
#define RAIO_CONTATO 13.0f
#define FLAP_HZ 8.0f          /* trocas de quadro de asa por segundo */

#define MEIOS_POR_CORACAO 2   /* 1 hit = 1 meio; 2 hits = 1 coracao */
#define VIDA_MEIOS (NUM_CORACOES * MEIOS_POR_CORACAO)

#define ENERGIA_MAX 100.0f
#define ENERGIA_REGEN 22.0f   /* por segundo, depois do atraso abaixo */
#define ENERGIA_ATRASO_S 0.7f /* regen so volta 0,7 s apos o ultimo tiro */

#define VELOCIDADE_TIRO 240.0f
#define RAIO_TIRO 5.0f
#define TIRO_ALCANCE 215.0f
#define TIRO_RAJADA_S 0.12f
#define TIRO_VERDE_S 1.0f
#define TIRO_VERMELHO_S 1.0f
#define VEL_TIRO_VERDE 110.0f
#define VEL_TIRO_VERMELHO 150.0f
#define GUIA_VERMELHO_S 2.0f
#define RAIO_HIT_TIRO_INIMIGO 11.0f
#define ESTRELA_PONTA_PX 36 /* extensao maxima a partir do impacto */
#define ESTRELA_BASE_PX  21
#define DURACAO_ESTRELA_S 0.45f
#define CUSTO_ESTRELA 90.0f /* 90% da energia maxima */

enum { ARMA_NORMAL, ARMA_RAJADA, ARMA_ESTRELA, ARMA_FORTE, N_ARMAS };
typedef struct {
    unsigned padrao;   /* padrao do sprite do tiro */
    int dano_meios;    /* dois meios = um ponto de dano */
    float energia;     /* custo por tiro, em unidades da barra (0..100) */
} PerfilTiro;
/* Custos escolhidos para a barra DESCER de forma visivel (64 px = 100). */
static const PerfilTiro PERFIL_TIRO[N_ARMAS] = {
    {PAT_TIRO_NORMAL, 2, 8.0f},
    {PAT_TIRO_RAJADA, 1, 4.0f},
    {PAT_TIRO_ESTRELA, 6, CUSTO_ESTRELA},
    {PAT_TIRO_FORTE, 4, 16.0f},
};

/* ---------------------------------------------------------------------- */
/* Inimigos e ondas                                                       */
/* ---------------------------------------------------------------------- */
enum { T_VERDE = 0, T_VESPA = 1, T_VERMELHA = 2, N_TIPOS = 3 };
static const int   TIPO_VIDA[N_TIPOS]  = {1, 3, 6};
static const float TIPO_VEL[N_TIPOS]   = {30.0f, 72.0f, 54.0f};
static const int   TIPO_PONTOS[N_TIPOS] = {1, 5, 10};
static const int   TIPO_GRUPO[N_TIPOS] = {3, 2, 1};
static const unsigned TIPO_PAT_A[N_TIPOS] = {PAT_VERDE_A, PAT_VESPA_A, PAT_VERMELHA_A};
static const unsigned TIPO_PAT_B[N_TIPOS] = {PAT_VERDE_B, PAT_VESPA_B, PAT_VERMELHA_B};
/* 1 se a ARTE olha para a direita (troque se o bicho parecer de costas). */
#define ARTE_ABELHA_OLHA_DIREITA 0
static const int TIPO_ARTE_DIR[N_TIPOS] = {0, 0, 0};
/* Layout original dos modos NORMAL/LIGHT; NIGHTMARE definido em jogo_tipo. */
static const int ENM_TIPO[N_INIMIGOS_NORMAL] = {T_VERDE, T_VERDE, T_VERDE,
                                         T_VESPA, T_VESPA, T_VERMELHA};
static const char *const TIPO_NOME[N_TIPOS] = {"abelha verde", "vespa",
                                               "abelha vermelha"};

/* Power-ups: um sorteio por abate, mesmas probabilidades em todos os modos.
 * Os itens ocupam temporariamente o proprio slot do inimigo eliminado. */
enum { ITEM_NENHUM, ITEM_HEALTH, ITEM_ENERGY, N_ITENS };
#define MAX_COLETAVEIS 2
#define DROP_DURACAO_S 10.0f
#define DROP_PISCAR_S 3.0f
#define DROP_PISCAR_HZ 4.0f /* ciclos completos por segundo */
#define DROP_RAIO_COLETA 13.0f
#define HEALTH_HP 2
#define INFINITY_ENERGY_S 5.0f
#define INFINITY_PISCAR_S 1.0f
static const int DROP_HEALTH[N_TIPOS] = {8, 12, 18};
static const int DROP_ENERGY[N_TIPOS] = {4, 8, 12};

#define NUM_ONDAS 5
static const int ONDAS[NUM_ONDAS][N_TIPOS] = {
    /* verde vespa vermelha */
    {6, 0, 0}, {8, 2, 0}, {8, 4, 1}, {10, 6, 2}, {12, 8, 3}};
#define ANUNCIO_ONDA_S 2.4f   /* banner "WAVE n" antes de a onda comecar */
#define PAUSA_ENTRE_ONDAS_S 1.0f

/* ---------------------------------------------------------------------- */
/* HUD                                                                    */
/* ---------------------------------------------------------------------- */
#define HUD_CORACAO_X 6
#define HUD_CORACAO_Y 4
#define HUD_CORACAO_PASSO 17
#define HUD_RAIO_X 6
#define HUD_RAIO_Y 22
#define HUD_BARRA_X 26
#define HUD_BARRA_Y1 27
#define HUD_BARRA_Y2 33
#define HUD_BARRA_PX 64

/* Banner de onda: faixa (retangulo) + duas setas (triangulos) + letras. */
#define BANNER_X1 40
#define BANNER_X2 279
#define BANNER_Y1 56
#define BANNER_Y2 111
#define BANNER_LETRA_Y 64
#define BANNER_ICONE_Y 86
#define BANNER_PASSO_LETRA 16
#define BANNER_GAP_TIPOS 14  /* espaco entre os grupos icone+numero */

/* ---------------------------------------------------------------------- */
/* Scroll por WASD                                                        */
/* ---------------------------------------------------------------------- */
/* Cadencia FIXA em quadros (antes era por tempo acumulado, o que alternava
 * passos de 2 e 3 quadros e causava tremedeira). 3 quadros = 160 px/s. */
#define SCROLL_QUADROS 3
#define DIAGONAL_NORMA 0.70710678f /* mantem a velocidade igual na diagonal */

#define MOUSE_SENSIBILIDADE 1
#define GRACA_CLIQUE_NS 400000000LL /* ignora cliques logo ao entrar numa tela */

#endif /* BEE_CONFIG_H */
