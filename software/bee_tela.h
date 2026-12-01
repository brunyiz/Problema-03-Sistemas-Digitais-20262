/* bee_tela.h - converte o estado do Jogo em comandos de GPU (so desenho). */
#ifndef BEE_TELA_H
#define BEE_TELA_H
#include "bee_input.h"
#include "bee_jogo.h"

/* Prepara a GPU para uma partida: modo jogo, sprites e poligonos limpos. */
int tela_jogo_preparar(void);
/* Desenha um quadro completo: tiros, inimigos, abelha, HUD e cursor. */
int tela_jogo_desenhar(const Jogo *j, const Entrada *in);
/* Barra de energia (poligono amarelo). forcar=1 redesenha mesmo sem mudanca. */
int tela_barra_energia(const Jogo *j, int forcar);
/* Estrela da arma 3 (os dois triangulos). */
int tela_estrela(Jogo *j);
/* Banner "WAVE n" com faixa, setas e icones (aparece/some sozinho). */
int tela_banner(Jogo *j);
/* Cursor: favo (menus) ou mira (partida). */
int tela_cursor(const Entrada *in, int modo_mira);

#endif
