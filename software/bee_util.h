/* bee_util.h - utilidades gerais: tempo, aleatorio, erros. */
#ifndef BEE_UTIL_H
#define BEE_UTIL_H
#include <signal.h>
#include <stdint.h>

typedef int64_t ns_t;

/* Vai a 0 quando o usuario pressiona Ctrl+C / recebe SIGTERM. */
extern volatile sig_atomic_t g_executar;

void util_instalar_sinais(void);      /* liga SIGINT/SIGTERM a g_executar */
int util_limitar(int v, int min, int max);
int util_mod_pos(int v, int m);       /* modulo sempre >= 0 */
ns_t util_agora_ns(void);             /* relogio monotonico */
void util_dormir_ate(ns_t alvo);      /* dorme ate o instante absoluto */
float util_aleatorio(void);           /* [0,1) */
/* Imprime "contexto: erro" em stderr, preserva errno e devolve -1. */
int util_erro(const char *contexto);

#endif
