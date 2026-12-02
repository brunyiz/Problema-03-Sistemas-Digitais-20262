/* bee_texto.h - texto feito de sprites (letras A-Z, digitos 0-9, ! , ?). */
#ifndef BEE_TEXTO_H
#define BEE_TEXTO_H

/* Padrao da letra, ou -1 se nao existe (espaco e desconhecidos). */
int texto_padrao(char c);
/* Largura em pixels de `s` com o passo dado (espaco = meio passo). */
int texto_largura(const char *s, int passo);
/* Desenha `s` com o canto esquerdo em x. Usa IDs de id_ini ate id_max.
 * Devolve quantos sprites usou, ou -1 (errno=ENOSPC se faltarem IDs). */
int texto_desenhar(const char *s, int x, int y, int passo, unsigned id_ini,
                   unsigned id_max);
/* Igual, centralizado horizontalmente em cx. */
int texto_centrado(const char *s, int cx, int y, int passo, unsigned id_ini,
                   unsigned id_max);
int texto_esconder(unsigned id_ini, int n);
/* Numero 0..99 em sprites de digito. Devolve quantos sprites usou. */
int numero_desenhar(int valor, int x, int y, unsigned id_ini, unsigned id_max);

#endif
