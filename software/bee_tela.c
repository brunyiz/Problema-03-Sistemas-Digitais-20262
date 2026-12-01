#include "bee_tela.h"

#include <stdio.h>
#include <string.h>

#include "bee_config.h"
#include "bee_gpu.h"
#include "bee_texto.h"
#include "bee_util.h"

/* Estado do que ja esta desenhado (evita reenviar o que nao mudou). */
static int barra_w_desenhada = -1;
static int estrela_visivel = 0;
static int banner_visivel = 0;
static int score_desenhado = -1;
static int banner_ids = 0;     /* quantos IDs o banner esta usando */

/* ====================================================================== */
/* Cursor                                                                  */
/* ====================================================================== */
int tela_cursor(const Entrada *in, int modo_mira) {
    if (hw_sprite_padrao(ID_CURSOR, modo_mira ? PAT_MIRA : PAT_FAVO) != 0)
        return -1;
    return hw_sprite_pos(ID_CURSOR, in->cursor_x, in->cursor_y, 1, 0);
}

/* ====================================================================== */
/* Preparacao                                                              */
/* ====================================================================== */
int tela_jogo_preparar(void) {
    barra_w_desenhada = -1;
    score_desenhado = -1;
    estrela_visivel = 0;
    banner_visivel = 0;
    banner_ids = 0;
    if (hw_fundo_pausa(0) != 0) return -1;          /* nao leva tiles da pausa para a partida */
    if (hw_modo_menu(0) != 0) return -1;            /* fundo do jogo */
    if (hw_sprites_esconder_todos() != 0) return -1;
    return hw_poligonos_limpar();
}

/* ====================================================================== */
/* HUD                                                                     */
/* ====================================================================== */
static int hud_desenhar(const Jogo *j) {
    int i, e = (int)(j->energia + 0.5f);
    for (i = 0; i < NUM_CORACOES; ++i) {
        unsigned id = ID_CORACAO_BASE + (unsigned)i;
        /* 2 meios = cheio, 1 = meio, 0 = vazio (padroes 42/43/44). */
        unsigned pat = PAT_CORACAO_VAZIO - (unsigned)jogo_coracao_estado(j, i);
        if (hw_sprite_padrao(id, pat) != 0 ||
            hw_sprite_pos(id, HUD_CORACAO_X + i * HUD_CORACAO_PASSO, HUD_CORACAO_Y, 1, 0) != 0)
            return -1;
    }
    /* Placar fixo no canto superior direito; IDs exclusivos, acima dos inimigos. */
    if (score_desenhado != j->abates) {
        char score[4];
        snprintf(score, sizeof score, "%03d", util_limitar(j->abates, 0, 999));
        if (texto_desenhar(score, TELA_LARGURA - 6 - SCORE_DIGITOS * SPRITE_TAM,
                           HUD_CORACAO_Y, SPRITE_TAM, ID_SCORE_BASE,
                           ID_SCORE_BASE + SCORE_DIGITOS - 1) != SCORE_DIGITOS) return -1;
        score_desenhado = j->abates;
    }
    /* Raio: amarelo (>=66), laranja (>=33), vazio (abaixo). */
    if (hw_sprite_padrao(ID_RAIO, e >= 66 ? PAT_RAIO_CHEIO : e >= 33 ? PAT_RAIO_MEIO : PAT_RAIO_VAZIO) != 0)
        return -1;
    return hw_sprite_pos(ID_RAIO, HUD_RAIO_X, HUD_RAIO_Y, 1, 0);
}

int tela_barra_energia(const Jogo *j, int forcar) {
    int w = (int)(j->energia * HUD_BARRA_PX / ENERGIA_MAX + 0.5f);
    w = util_limitar(w, 0, HUD_BARRA_PX);
    if (!forcar && w == barra_w_desenhada) return 0; /* mesma largura: nada a enviar */
    barra_w_desenhada = w;
    if (w < 1) return hw_ret_limpar(0);              /* energia zero: sem barra */
    return hw_ret(0, HUD_BARRA_X, HUD_BARRA_Y1, HUD_BARRA_X + w - 1, HUD_BARRA_Y2, COR_ENERGIA);
}

/* ====================================================================== */
/* Estrela (arma 3): dois triangulos sobrepostos                            */
/* ====================================================================== */
static int estrela_limpar(Jogo *j) {
    if (hw_tri_limpar(0) != 0 || hw_tri_limpar(1) != 0) return -1;
    estrela_visivel = 0;
    j->estrela_suja = 1;
    return 0;
}

int tela_estrela(Jogo *j) {
    int x = j->estrela_x, y = j->estrela_y;
    if (j->estrela_t <= 0 || x < 0 || x >= TELA_LARGURA || y < 0 || y >= TELA_ALTURA) {
        return estrela_visivel ? estrela_limpar(j) : 0; /* expirou ou saiu da tela */
    }
    if (j->estrela_suja) {
        /* margem=1: vertices codificados com +8 permitem pontas fora da tela. */
        if (hw_tri(0, 1, COR_ESTRELA, x, y - 11, x - 11, y + 6, x + 11, y + 6) != 0 ||
            hw_tri(1, 1, COR_ESTRELA, x, y + 11, x - 11, y - 6, x + 11, y - 6) != 0)
            return -1;
        j->estrela_suja = 0;
        estrela_visivel = 1;
    }
    return 0;
}

/* ====================================================================== */
/* Banner de onda: faixa (retangulo 1) + setas (triangulos) + letras       */
/* ====================================================================== */
static int banner_desenhar(const Jogo *j) {
    char texto[24];
    int usados, n_ids = 0, t, x;

    /* Poligonos: faixa escura e duas setas amarelas apontando para o texto. */
    if (hw_ret(1, BANNER_X1, BANNER_Y1, BANNER_X2, BANNER_Y2, COR_BANNER) != 0) return -1;
    if (!estrela_visivel) { /* a estrela tem prioridade sobre os triangulos */
        if (hw_tri(0, 0, COR_ENERGIA, BANNER_X1 + 8, BANNER_Y1 + 12, BANNER_X1 + 8, BANNER_Y2 - 12, BANNER_X1 + 24, (BANNER_Y1 + BANNER_Y2) / 2) != 0 ||
            hw_tri(1, 0, COR_ENERGIA, BANNER_X2 - 8, BANNER_Y1 + 12, BANNER_X2 - 8, BANNER_Y2 - 12, BANNER_X2 - 24, (BANNER_Y1 + BANNER_Y2) / 2) != 0)
            return -1;
    }
    /* Linha 1: "WAVE 3" (letras e digito em sprites). */
    snprintf(texto, sizeof texto, "WAVE %d", util_limitar(j->onda, 1, NUM_ONDAS));
    usados = texto_centrado(texto, TELA_LARGURA / 2, BANNER_LETRA_Y, BANNER_PASSO_LETRA,
                            ID_BANNER_BASE, ID_BANNER_FIM);
    if (usados < 0) return -1;
    n_ids = usados;

    /* Linha 2: para cada tipo que vem nesta onda, o icone do inimigo e a
     * quantidade (1 ou 2 digitos). Primeiro mede a largura para centralizar. */
    {
        int largura = 0, n_tipos = 0;
        for (t = 0; t < N_TIPOS; ++t) {
            int q = j->total_onda[t];
            if (q <= 0) continue;
            largura += SPRITE_TAM + 4 + SPRITE_TAM * (q >= 10 ? 2 : 1);
            n_tipos++;
        }
        largura += (n_tipos - 1) * BANNER_GAP_TIPOS;
        x = TELA_LARGURA / 2 - largura / 2;
    }
    for (t = 0; t < N_TIPOS; ++t) {
        int q = j->total_onda[t];
        unsigned id;
        int add;
        if (q <= 0) continue;
        id = ID_BANNER_BASE + (unsigned)n_ids;
        if (id > ID_BANNER_FIM) break; /* sem IDs: omite o resto da linha */
        if (hw_sprite_padrao(id, TIPO_PAT_A[t]) != 0 ||
            hw_sprite_pos(id, x, BANNER_ICONE_Y, 1, 0) != 0)
            return -1;
        n_ids++;
        x += SPRITE_TAM + 4;
        add = numero_desenhar(q, x, BANNER_ICONE_Y, ID_BANNER_BASE + (unsigned)n_ids, ID_BANNER_FIM);
        if (add < 0) return -1; /* faltaram IDs ou GPU falhou */
        n_ids += add;
        x += SPRITE_TAM * add + BANNER_GAP_TIPOS;
    }
    banner_ids = n_ids;
    banner_visivel = 1;
    return 0;
}

static int banner_remover(void) {
    if (texto_esconder(ID_BANNER_BASE, banner_ids) != 0) return -1;
    banner_ids = 0;
    banner_visivel = 0;
    if (hw_ret_limpar(1) != 0) return -1;
    if (!estrela_visivel && (hw_tri_limpar(0) != 0 || hw_tri_limpar(1) != 0)) return -1;
    return 0;
}

int tela_banner(Jogo *j) {
    if (j->anuncio_novo) { /* comecou uma onda: desenha o banner */
        j->anuncio_novo = 0;
        return banner_desenhar(j);
    }
    if (banner_visivel && j->anuncio_t <= 0.0f) return banner_remover();
    return 0;
}

/* ====================================================================== */
/* Quadro de jogo                                                          */
/* ====================================================================== */
static int desenhar_tiros(const Jogo *j) {
    int i;
    for (i = 0; i < MAX_TIROS; ++i) {
        const Tiro *t = &j->tiros[i];
        if (t->ativo && hw_sprite_padrao(ID_TIRO_BASE + (unsigned)i, PERFIL_TIRO[t->arma].padrao) != 0)
            return -1;
        if (hw_sprite_centrado(ID_TIRO_BASE + (unsigned)i, t->x, t->y, t->ativo, 0) != 0)
            return -1;
    }
    /* Durante o banner os IDs dos tiros inimigos pertencem as letras. */
    if (banner_visivel) return 0;
    for (i = 0; i < j->n_tiros_inimigos; ++i) {
        const Tiro *t = &j->tiros_inimigos[i];
        unsigned id = ID_INIMIGO_BASE + (unsigned)j->n_inimigos + (unsigned)i;
        if (t->ativo && hw_sprite_padrao(id, i < j->n_tiros_verdes ? PAT_TIRO_VERDE : PAT_TIRO_VERMELHO) != 0)
            return -1;
        if (hw_sprite_centrado(id, t->x, t->y, t->ativo, 0) != 0) return -1;
    }
    return 0;
}

static int desenhar_inimigos(const Jogo *j) {
    int i;
    if (banner_visivel) return 0; /* IDs emprestados ao banner */
    for (i = 0; i < j->n_inimigos; ++i) {
        const Inimigo *e = &j->inimigos[i];
        int tipo = jogo_tipo(j, i);
        int quadro = ((int)(e->anim * FLAP_HZ)) & 1;
        int vindo_da_esq = e->x < ABELHA_CX;
        int esp = (vindo_da_esq != TIPO_ARTE_DIR[tipo]) ? 1 : 0; /* olha para a abelha */
        int vis = e->ativo;
        unsigned id = ID_INIMIGO_BASE + (unsigned)i;
        if (e->flash > 0.0f && (hw_quadro_contador() & 1u)) vis = 0; /* pisca ao ser ferido */
        if (vis && hw_sprite_padrao(id, quadro ? TIPO_PAT_B[tipo] : TIPO_PAT_A[tipo]) != 0)
            return -1;
        if (hw_sprite_centrado(id, e->x, e->y, vis, esp) != 0) return -1;
    }
    return 0;
}

static int desenhar_abelha(const Jogo *j) {
    int quadro = ((int)(j->abelha_anim * FLAP_HZ)) & 1;
    int esp = (j->olha_direita != ARTE_ABELHA_OLHA_DIREITA) ? 1 : 0;
    int vis = 1;
    if (j->abelha_flash > 0.0f && (hw_quadro_contador() & 2u)) vis = 0; /* pisca no dano */
    if (vis && hw_sprite_padrao(ID_ABELHA, quadro ? PAT_ABELHA_B : PAT_ABELHA_A) != 0)
        return -1;
    return hw_sprite_centrado(ID_ABELHA, ABELHA_CX, ABELHA_CY, vis, esp);
}

int tela_jogo_desenhar(const Jogo *j, const Entrada *in) {
    if (desenhar_tiros(j) != 0) return -1;
    if (desenhar_inimigos(j) != 0) return -1;
    if (desenhar_abelha(j) != 0) return -1;
    if (hud_desenhar(j) != 0) return -1;
    return tela_cursor(in, 1);
}
