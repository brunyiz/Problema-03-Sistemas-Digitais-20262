#ifndef BEE_MENUS_H
#define BEE_MENUS_H
#include "bee_input.h"
#include "bee_config.h"
typedef enum { MENU_JOGAR, MENU_SAIR, MENU_ERRO } ResultadoMenu;
typedef enum { PAUSA_RETOMAR, PAUSA_REINICIAR, PAUSA_MENU, PAUSA_ERRO } ResultadoPausa;
ResultadoMenu menu_principal(Entrada *in, Dificuldade *modo);
ResultadoPausa menu_pausa(Entrada *in);
int tela_final(Entrada *in, int vitoria, int pontos);
#endif
