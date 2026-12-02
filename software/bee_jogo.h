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
    int ativo, vida, tipo; /* tipo dinamico no NIGHTMARE; HP: 1 unidade = meio coracao */
    unsigned nascimento; /* identifica a entidade mesmo apos reutilizar o slot */
} Inimigo;

/* Um impacto pode atingir ate N_INIMIGOS; guarda os valores reais antes/depois. */
typedef struct {
    unsigned nascimento;
    int slot, tipo, antes, depois, dano, pontos;
} DanoInimigo;
typedef struct {
    unsigned numero;
    int arma, n, atingidos;
    DanoInimigo alvos[N_INIMIGOS];
} Impacto;
/* Coordenadas de mundo em pixels; origem no canto da tela inicial.
 * O indice do vetor e o slot do inimigo (ID_INIMIGO_BASE + slot). */
typedef struct {
    float x_mundo, y_mundo, restante;
    int tipo;
    unsigned origem;
} Coletavel;

enum { DROP_SEM_ITEM, DROP_GERADO, DROP_LIMITE };
typedef struct {
    unsigned numero, origem;
    int tipo_inimigo, slot, sorteio, item, resultado;
} EventoDrop;
typedef struct {
    unsigned numero, origem;
    int item, slot, hp_antes, hp_depois;
    float efeito_antes, efeito_depois;
} EventoColeta;

typedef struct {
    /* ---- jogadora ---- */
    int vida_meios;
    float energia, atraso_regen, t_tiro, abelha_anim, abelha_flash;
    int olha_direita, arma_sel;
    /* ---- ondas ---- */
    int onda, abates, pontos, entre_ondas;
    Dificuldade modo;
    int n_inimigos, n_tiros_inimigos, n_tiros_verdes, n_tiros_jogadora;
    int fuga_spawn; /* ultimo lado livre na geracao NIGHTMARE: 0 D, 1 E, 2 C, 3 B */
    int cam_x, cam_y; /* tiles relativos ao centro da arena */
    int total_onda[N_TIPOS];
    /* Telemetria da logica; nao depende do driver nem do terminal. */
    unsigned nascimentos, impactos, danos_jogadora, disparos_jogadora;
    int hp_antes, hp_depois, perda_pontos;
    Impacto ultimo_impacto, ultima_estrela;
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
    /* ---- power-ups (estado e telemetria, congelados na pausa) ---- */
    float energia_infinita_t;
    Coletavel coletaveis[N_INIMIGOS];
    unsigned drop_tentativas[N_TIPOS], drop_sorteados[N_TIPOS][N_ITENS];
    unsigned drop_gerados[N_TIPOS][N_ITENS], drop_bloqueados[N_ITENS];
    unsigned drop_coletados[N_ITENS], drop_expirados[N_ITENS];
    unsigned n_sorteios, n_coletas;
    EventoDrop ultimo_drop, ultimo_gerado;
    EventoColeta ultima_coleta;
    /* ---- entidades ---- */
    Tiro tiros[MAX_TIROS];
    Tiro tiros_inimigos[TIROS_INIMIGOS];
    Inimigo inimigos[N_INIMIGOS];
} Jogo;

typedef enum { PARTIDA_ANDAMENTO, PARTIDA_VITORIA, PARTIDA_DERROTA } EstadoPartida;

/* Geometria compartilhada pela colisao e pelo desenho; 2 triangulos, 3 vertices, x/y. */
void jogo_estrela_vertices(int cx, int cy, int v[2][3][2]);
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
int jogo_coletaveis_ativos(const Jogo *j);
int jogo_coletavel_visivel(const Coletavel *c);
void jogo_coletavel_posicao(const Jogo *j, const Coletavel *c, float *x, float *y);
/* Estado do coracao i: 2 cheio, 1 meio, 0 vazio (o da direita cai primeiro). */
int jogo_coracao_estado(const Jogo *j, int i);

#endif
