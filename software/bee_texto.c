#include "bee_texto.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "bee_config.h"
#include "bee_gpu.h"
#include "bee_util.h"

int texto_padrao(char c) {
    c = (char)toupper((unsigned char)c);
    if (c >= 'A' && c <= 'Z') return PAT_LETRA_A + (c - 'A');
    if (c >= '0' && c <= '9') /* digitos: ordem decrescente na ROM */
        return PAT_DIGITO_0 + PAT_DIGITO_PASSO * (c - '0');
    if (c == '!') return PAT_EXCLAMACAO;
    if (c == ',') return PAT_VIRGULA;
    if (c == '?') return PAT_INTERROGACAO;
    return -1;
}

int texto_largura(const char *s, int passo) {
    int w = 0;
    for (; *s; ++s)
        w += (texto_padrao(*s) >= 0) ? passo : passo / 2;
    return w > 0 ? w - (passo - SPRITE_TAM > 0 ? passo - SPRITE_TAM : 0) : 0;
}

int texto_desenhar(const char *s, int x, int y, int passo, unsigned id_ini,
                   unsigned id_max) {
    unsigned id = id_ini;
    for (; *s; ++s) {
        int pat = texto_padrao(*s);
        if (pat < 0) { x += passo / 2; continue; } /* espaco: so avanca */
        if (id > id_max) {                         /* acabaram os IDs reservados */
            errno = ENOSPC;
            return util_erro("Texto maior que o espaco de sprites");
        }
        if (hw_sprite_padrao(id, (unsigned)pat) != 0 ||
            hw_sprite_pos(id, x, y, 1, 0) != 0)
            return -1; /* erro ja impresso pela camada hw */
        ++id;
        x += passo;
    }
    return (int)(id - id_ini);
}

int texto_centrado(const char *s, int cx, int y, int passo, unsigned id_ini,
                   unsigned id_max) {
    return texto_desenhar(s, cx - texto_largura(s, passo) / 2, y, passo, id_ini, id_max);
}

int texto_esconder(unsigned id_ini, int n) {
    if (n <= 0) return 0;
    return hw_sprites_esconder_faixa(id_ini, id_ini + (unsigned)n - 1);
}

int numero_desenhar(int valor, int x, int y, unsigned id_ini, unsigned id_max) {
    char txt[8];
    valor = util_limitar(valor, 0, 99);
    snprintf(txt, sizeof txt, "%d", valor);
    /* Passo 16 = largura do glifo; erro de IDs e tratado em texto_desenhar. */
    return texto_desenhar(txt, x, y, SPRITE_TAM, id_ini, id_max);
}
