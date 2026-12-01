/* bee_jogo.h - REGRAS do jogo (sem nenhuma chamada a hardware).
 * Como nao toca a GPU, esta camada pode ser testada em qualquer PC. */
#ifndef BEE_JOGO_H
#define BEE_JOGO_H
#include "bee_config.h"
#include "bee_input.h"

typedef struct {
    float x, y, vx, vy, guia, tempo_restante;
    int ativo, arma;
} Tiro;

typedef struct {
    float x, y, anim, flash, ate_disparo;
    int ativo, vida; /* vida em meios pontos */
} Inimigo;

typedef struct {
    /* ---- jogadora ---- */
    int vida_meios;
    float energia, atraso_regen, t_tiro, abelha_anim, abelha_flash;
    int olha_direita, arma_sel;
    /* ---- ondas ---- */
    int onda, abates, entre_ondas;
    Dificuldade modo;
    int n_inimigos, n_tiros_inimigos, n_tiros_verdes;
    int cam_x, cam_y; /* tiles relativos ao centro da arena */
    int total_onda[N_TIPOS];
    float invulneravel;
    int restam[N_TIPOS];
    float t_gerar, t_pausa;
    float anuncio_t;      /* > 0 enquanto o banner "WAVE n" esta na tela */
    int anuncio_novo;     /* pulso: o banner acabou de comecar */
    /* ---- scroll por WASD ---- */
    int quadros_scroll;   /* quadros desde o ultimo passo */
    float acum_x, acum_y; /* fracao de passo por eixo (diagonal) */
    /* ---- estrela (arma 3) ---- */
    int estrela_x, estrela_y, estrela_suja;
    float estrela_t;
    /* ---- entidades ---- */
    Tiro tiros[MAX_TIROS];
    Tiro tiros_inimigos[TIROS_INIMIGOS];
    Inimigo inimigos[N_INIMIGOS];
} Jogo;

typedef enum { PARTIDA_ANDAMENTO, PARTIDA_VITORIA, PARTIDA_DERROTA } EstadoPartida;

void jogo_reiniciar(Jogo *j, Dificuldade modo);
int jogo_tipo(const Jogo *j, int i);
/* Decide, pela cadencia fixa de quadros, quantos tiles a camera anda agora
 * (dx,dy em {-1,0,1}). Na diagonal usa norma 1/raiz2: velocidade igual. */
void jogo_planejar_scroll(Jogo *j, const Entrada *in, int *dx, int *dy);
/* Avanca a simulacao um quadro. dx/dy = tiles de scroll deste quadro. */
void jogo_atualizar(Jogo *j, Entrada *in, float dt, int dx_tiles, int dy_tiles);
EstadoPartida jogo_estado(const Jogo *j);
int jogo_inimigos_vivos(const Jogo *j);
int jogo_restantes_onda(const Jogo *j);
/* Estado do coracao i: 2 cheio, 1 meio, 0 vazio (o da direita cai primeiro). */
int jogo_coracao_estado(const Jogo *j, int i);

#endif
