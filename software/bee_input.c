#include "bee_input.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <time.h>
#include "bee_monitor.h"
#ifndef EVIOCSCLOCKID
#define EVIOCSCLOCKID _IOW('E', 0xa0, int)
#endif
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "bee_config.h"
#include "bee_util.h"

/* Arquivo do kernel que lista os dispositivos de entrada (sobrescrevivel p/ teste). */
#ifndef BEE_LISTA_ENTRADAS
#define BEE_LISTA_ENTRADAS "/proc/bus/input/devices"
#endif

static int fd_mouse = -1;
static int fd_teclado = -1;
static int mono_mouse, mono_teclado, perda_mouse, perda_teclado;
static int configurar_relogio(int fd) {
    int clk = CLOCK_MONOTONIC;
    return fd >= 0 && ioctl(fd, EVIOCSCLOCKID, &clk) == 0;
}

static int abrir_um(const char *caminho) {
    int fd = open(caminho, O_RDONLY | O_NONBLOCK); /* nao bloqueia o quadro */
    if (fd < 0)
        fprintf(stderr, "Abrir %s: %s\n", caminho, strerror(errno));
    return fd;
}

/* Descobre sozinho o mouse e o teclado lendo /proc/bus/input/devices.
 * Cada dispositivo e um bloco de linhas separado por linha em branco; a linha
 * "H: Handlers=..." diz quais drivers o atendem. Mouse = tem "mouse" e eventN;
 * teclado = tem "kbd" e eventN e a linha "B: EV=" indica teclas com repeticao
 * (EV=120013), o que descarta botoes avulsos e controles.
 * Retorna 0 se achou o mouse (teclado pode ficar vazio); -1 se nao achou mouse. */
int in_detectar(char *mouse, char *teclado, size_t n) {
    FILE *f = fopen(BEE_LISTA_ENTRADAS, "r");
    char linha[512], evento[32] = "";
    int tem_mouse = 0, tem_kbd = 0, ev_teclado = 0;
    mouse[0] = teclado[0] = '\0';
    if (!f) { /* sem /proc: o chamador cai nos caminhos padrao */
        fprintf(stderr, "Nao consegui ler /proc/bus/input/devices: %s\n", strerror(errno));
        return -1;
    }
    for (;;) {
        char *r = fgets(linha, sizeof linha, f);
        if (r && linha[0] != '\n') { /* ainda dentro do bloco de um dispositivo */
            if (strncmp(linha, "H: Handlers=", 12) == 0) {
                char *e = strstr(linha, "event");
                tem_mouse = strstr(linha, "mouse") != NULL;
                tem_kbd = strstr(linha, "kbd") != NULL;
                if (e) { /* copia "eventN" */
                    size_t i = 0;
                    while (e[i] && e[i] != ' ' && e[i] != '\n' && i < sizeof evento - 1) { evento[i] = e[i]; i++; }
                    evento[i] = '\0';
                }
            } else if (strncmp(linha, "B: EV=", 6) == 0) {
                ev_teclado = strstr(linha, "120013") != NULL;
            }
            continue;
        }
        /* fim de bloco (linha em branco ou EOF): decide o que e este dispositivo */
        if (evento[0]) {
            if (tem_mouse && !mouse[0]) snprintf(mouse, n, "/dev/input/%s", evento);
            else if (tem_kbd && ev_teclado && !teclado[0]) snprintf(teclado, n, "/dev/input/%s", evento);
        }
        evento[0] = '\0'; tem_mouse = tem_kbd = ev_teclado = 0;
        if (!r) break;
    }
    fclose(f);
    return mouse[0] ? 0 : -1;
}

int in_abrir(const char *mouse, const char *teclado) {
    fd_mouse = abrir_um(mouse);
    if (fd_mouse < 0)
        return -1; /* sem mouse nao ha menu: erro fatal */
    if (strcmp(teclado, mouse) != 0) {
        fd_teclado = abrir_um(teclado);
        if (fd_teclado < 0) /* nao fatal: so avisa */
            fprintf(stderr, "Sem teclado: WASD e pausa por teclado indisponiveis.\n");
    }
    mono_mouse=mono_teclado=perda_mouse=perda_teclado=0;
    if(mon_entrada_ativa()) {
        mono_mouse=configurar_relogio(fd_mouse);
        mono_teclado=fd_teclado>=0?configurar_relogio(fd_teclado):
            (strcmp(teclado,mouse)==0?mono_mouse:0);
        mon_entrada_relogios(mono_mouse,mono_teclado);
    }
    return 0;
}

void in_fechar(void) {
    if (fd_mouse >= 0) close(fd_mouse);
    if (fd_teclado >= 0) close(fd_teclado);
    fd_mouse = fd_teclado = -1;
}

void in_iniciar(Entrada *e) {
    memset(e, 0, sizeof *e);
    e->cursor_x = TELA_LARGURA / 2;
    e->cursor_y = TELA_ALTURA / 2;
    e->arma_pedida = -1;
}

void in_zerar_pulsos(Entrada *e) {
    e->clique_esq = e->clique_dir = e->pedido_pausa = 0;
    e->pagina_anterior = e->pagina_proxima = 0;
}

void in_bloquear_disparo(Entrada *e) {
    /* O clique que trocou de tela nao pode virar tiro: espera soltar. */
    e->clique_esq = 0;
    e->aguardar_soltar_esq = e->esq_baixo;
}

/* Traduz um evento do kernel para o estado do jogo. */
static void tratar_evento(Entrada *e, const struct input_event *ev) {
    if (ev->type == EV_REL && ev->code == REL_X) {
        e->cursor_x = util_limitar(e->cursor_x + ev->value * MOUSE_SENSIBILIDADE, 0, SPRITE_X_MAX);
    } else if (ev->type == EV_REL && ev->code == REL_Y) {
        e->cursor_y = util_limitar(e->cursor_y + ev->value * MOUSE_SENSIBILIDADE, 0, SPRITE_Y_MAX);
    } else if (ev->type == EV_KEY && ev->code == BTN_LEFT) {
        if (ev->value == 1 && !e->esq_baixo) {
            e->esq_baixo = 1;
            if (!e->aguardar_soltar_esq) e->clique_esq = 1;
        } else if (ev->value == 0) {
            e->esq_baixo = 0;
            e->aguardar_soltar_esq = 0;
        }
    } else if (ev->type == EV_KEY && ev->code == BTN_RIGHT) {
        /* Um pulso por pressionamento; soltar rearma o botao. */
        if (ev->value == 1 && !e->dir_baixo) {
            e->dir_baixo = 1;
            e->clique_dir = 1;
        } else if (ev->value == 0) {
            e->dir_baixo = 0;
        }
    } else if (ev->type == EV_KEY && ev->value != 2) { /* 2 = autorepeat: ignora */
        int baixo = (ev->value == 1);
        switch (ev->code) {
        case KEY_1: case KEY_2: case KEY_3: case KEY_4:
            if (baixo) e->arma_pedida = ev->code - KEY_1;
            break;
        case KEY_KP1: if (baixo) e->arma_pedida = 0; break;
        case KEY_KP2: if (baixo) e->arma_pedida = 1; break;
        case KEY_KP3: if (baixo) e->arma_pedida = 2; break;
        case KEY_KP4: if (baixo) e->arma_pedida = 3; break;
        case KEY_W: e->w = baixo; break;
        case KEY_A: if (baixo && !e->a) e->pagina_anterior = 1; e->a = baixo; break;
        case KEY_S: e->s = baixo; break;
        case KEY_D: if (baixo && !e->d) e->pagina_proxima = 1; e->d = baixo; break;
        case KEY_P:
            if (baixo && !e->p_baixo) e->pedido_pausa = 1;
            e->p_baixo = baixo;
            break;
        case KEY_ESC:
            if (baixo && !e->esc_baixo) e->pedido_pausa = 1;
            e->esc_baixo = baixo;
            break;
        default: break;
        }
    }
}

/* Somente eventos reconhecidos, sem repeticao automatica nem soltura.
 * REL_X/Y do mesmo quadro sao agrupados pelo monitor. */
static int evento_lat(const Entrada *antes, const Entrada *depois,
                      const struct input_event *ev) {
    if (ev->type==EV_REL && (ev->code==REL_X||ev->code==REL_Y))
        return (antes->cursor_x!=depois->cursor_x||antes->cursor_y!=depois->cursor_y)?LAT_MIRA:-1;
    if(ev->type!=EV_KEY||ev->value!=1)return -1;
    switch(ev->code){
    case KEY_W:return antes->w?-1:LAT_W;
    case KEY_A:return antes->a?-1:LAT_A;
    case KEY_S:return antes->s?-1:LAT_S;
    case KEY_D:return antes->d?-1:LAT_D;
    case BTN_LEFT:return !antes->esq_baixo&&depois->clique_esq?LAT_ESQ:-1;
    case BTN_RIGHT:return !antes->dir_baixo&&depois->clique_dir?LAT_DIR:-1;
    case KEY_P:return !antes->p_baixo&&depois->pedido_pausa?LAT_P:-1;
    case KEY_ESC:return !antes->esc_baixo&&depois->pedido_pausa?LAT_ESC:-1;
    case KEY_1:case KEY_KP1:return LAT_ARMA1;
    case KEY_2:case KEY_KP2:return LAT_ARMA2;
    case KEY_3:case KEY_KP3:return LAT_ARMA3;
    case KEY_4:case KEY_KP4:return LAT_ARMA4;
    default:return -1;
    }
}
static int drenar_fd(Entrada *e, int fd, int mono, int *perda) {
    struct input_event ev;
    if (fd < 0)
        return 0; /* dispositivo opcional ausente */
    for (;;) {
        ssize_t n = read(fd, &ev, sizeof ev);
        if (n == (ssize_t)sizeof ev) {
            if(mon_entrada_ativa()) {
                ns_t t1=util_agora_ns();
                Entrada antes=*e;
                int tipo;
                if(ev.type==EV_SYN && ev.code==SYN_DROPPED){*perda=1;mon_entrada_perdida();}
                tratar_evento(e,&ev); /* preserva as regras existentes */
                if(*perda){if(ev.type==EV_SYN&&ev.code==SYN_REPORT)*perda=0;continue;}
                tipo=evento_lat(&antes,e,&ev);
                if(tipo>=0) {
                    ns_t t0=mono?((ns_t)ev.time.tv_sec*1000000000LL+(ns_t)ev.time.tv_usec*1000LL):-1;
                    mon_entrada_evento((LatEvento)tipo,t0,t1);
                }
            } else tratar_evento(e, &ev);
        } else if (n < 0 && errno == EINTR) {
            if (!g_executar) return 0;           /* Ctrl+C: sai sem erro */
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return 0;                            /* fila vazia: normal */
        } else if (n < 0) {
            return util_erro("Ler evento de entrada"); /* dispositivo sumiu? */
        } else {
            fprintf(stderr, "Leitura incompleta do dispositivo de entrada.\n");
            errno = EIO;                         /* leitura parcial = driver estranho */
            return -1;
        }
    }
}

int in_drenar(Entrada *e) {
    if (drenar_fd(e, fd_mouse, mono_mouse, &perda_mouse) != 0) return -1;
    return drenar_fd(e, fd_teclado, mono_teclado, &perda_teclado);
}
