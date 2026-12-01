/* bee_partida.h - laco principal de uma partida (um jogo completo). */
#ifndef BEE_PARTIDA_H
#define BEE_PARTIDA_H
#include "bee_input.h"
#include "bee_config.h"

typedef enum { FIM_VITORIA, FIM_DERROTA, FIM_ABANDONO, FIM_ERRO } FimPartida;
FimPartida partida_executar(Entrada *in, Dificuldade modo, int *pontos);

#endif
