/* bee_gpu.h - camada fina sobre o driver: sprites com cache, poligonos,
 * camera (scroll) e sincronismo de quadro. Nenhuma regra de jogo aqui. */
#ifndef BEE_GPU_H
#define BEE_GPU_H
#include "bee_util.h"

/* ---- ciclo de vida ---- */
int hw_iniciar(void);   /* abre a ponte e zera os caches; -1 em erro */
void hw_encerrar(void); /* volta camera, esconde tudo e fecha o driver */

/* ---- sprites (so envia comando quando algo mudou) ---- */
int hw_sprite_pos(unsigned id, int x, int y, int visivel, int espelho);
int hw_sprite_padrao(unsigned id, unsigned padrao);
int hw_sprite_esconder(unsigned id);
/* Centrado em (cx,cy); some se nao couber inteiro na tela. */
int hw_sprite_centrado(unsigned id, float cx, float cy, int visivel, int espelho);
int hw_sprites_esconder_faixa(unsigned primeiro, unsigned ultimo);
unsigned hw_sprites_ativos(void); /* IDs com visibilidade comandada pelo C */
int hw_sprites_esconder_todos(void); /* tambem invalida o cache de posicao */

/* ---- poligonos: 2 retangulos + 2 triangulos independentes ---- */
int hw_ret(unsigned slot, int x1, int y1, int x2, int y2, unsigned cor);
int hw_ret_limpar(unsigned slot);
int hw_tri(unsigned slot, unsigned margem, unsigned cor, int x1, int y1,
           int x2, int y2, int x3, int y3);
int hw_tri_limpar(unsigned slot);
/* Retangulo montado com os DOIS triangulos (libera os retangulos). */
int hw_quad_por_triangulos(int x1, int y1, int x2, int y2, unsigned cor);
int hw_poligonos_limpar(void); /* limpa os 4 slots */

/* ---- modo menu (fundo = imagem do menu) ---- */
int hw_modo_menu(int ligado);
/* Fundo reversivel da pausa via opcode TILE. */
int hw_fundo_pausa(int ligado); /* 0 restaura os tiles da pausa */

/* ---- camera (scroll por tiles; o hardware nao devolve a posicao) ---- */
int hw_camera_mover(int dx_tiles, int dy_tiles);
int hw_camera_voltar(void); /* volta a (0,0) pelo caminho mais curto */

/* ---- sincronismo de quadro ---- */
int hw_quadro_iniciar(void);       /* VSYNC: bloqueia ate o inicio do VBlank */
float hw_quadro_dt(void);          /* segundos desde o quadro anterior */
unsigned hw_quadro_contador(void); /* quadros desde o inicio do programa */
void hw_quadro_zerar_relogio(void);/* apos pausas longas: dt volta a 1/60 */
void hw_quadro_fim_envios(void);   /* marca fim dos envios (diagnostico) */

#endif
