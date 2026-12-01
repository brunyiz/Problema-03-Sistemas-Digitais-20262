#include "bee_util.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

volatile sig_atomic_t g_executar = 1;

static void tratar_sinal(int s) {
    (void)s;
    g_executar = 0; /* os lacos principais testam g_executar a cada quadro */
}

void util_instalar_sinais(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = tratar_sinal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

int util_limitar(int v, int min, int max) {
    return v < min ? min : (v > max ? max : v);
}

int util_mod_pos(int v, int m) {
    int r = v % m;
    return r < 0 ? r + m : r;
}

ns_t util_agora_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (ns_t)t.tv_sec * 1000000000LL + t.tv_nsec;
}

void util_dormir_ate(ns_t alvo) {
    struct timespec t;
    t.tv_sec = (time_t)(alvo / 1000000000LL);
    t.tv_nsec = (long)(alvo % 1000000000LL);
    /* EINTR: um sinal interrompeu o sono; continua, a menos que o usuario
     * tenha pedido para encerrar (Ctrl+C). */
    while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, NULL) == EINTR) {
        if (!g_executar)
            break;
    }
}

float util_aleatorio(void) {
    return (float)(rand() % 10000) / 10000.0f;
}

int util_erro(const char *contexto) {
    int e = errno;                 /* fprintf pode alterar errno */
    fprintf(stderr, "%s: %s\n", contexto, strerror(e));
    errno = e;
    return -1;
}
