/* bee_input.h - mouse e teclado (Linux evdev) reduzidos a uma struct. */
#include <stddef.h>
#ifndef BEE_INPUT_H
#define BEE_INPUT_H

typedef struct {
    int cursor_x, cursor_y;   /* posicao do cursor (canto sup. esq. do sprite) */
    int esq_baixo;            /* botao esquerdo pressionado agora */
    int clique_esq;           /* pulso: clique novo (consumir apos usar) */
    int clique_dir;           /* pulso: clique direito */
    int dir_baixo;            /* estado do botao direito */
    int p_baixo, esc_baixo;   /* estado das teclas de pausa */
    int pedido_pausa;         /* pulso: ESC ou P */
    int aguardar_soltar_esq;  /* ignora o botao ate ser solto (apos transicao) */
    int pagina_anterior, pagina_proxima; /* pulsos A/D */
    int w, a, s, d;           /* estado das teclas de movimento */
    int arma_pedida;          /* -1 = nenhuma; 0..3 = tecla 1..4 apertada */
} Entrada;

/* Abre mouse e teclado. Se forem o mesmo caminho abre uma vez so.
 * O teclado e opcional (sem ele WASD/pausa por teclado ficam indisponiveis). */
/* Procura mouse e teclado em /proc/bus/input/devices e escreve os caminhos
 * (ex.: "/dev/input/event2") nos buffers. -1 se nao achou mouse. */
int in_detectar(char *mouse, char *teclado, size_t n);
int in_abrir(const char *mouse, const char *teclado);
void in_fechar(void);
/* Le todos os eventos pendentes (nao bloqueia). -1 em erro de leitura. */
int in_drenar(Entrada *e);
/* Zera os pulsos; o botao esquerdo so volta a valer depois de solto. */
void in_bloquear_disparo(Entrada *e);
void in_zerar_pulsos(Entrada *e);
void in_iniciar(Entrada *e);

#endif
