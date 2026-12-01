#include "bee_jogo.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bee_util.h"

/* ====================================================================== */
/* Ondas e inimigos                                                        */
/* ====================================================================== */
int jogo_inimigos_vivos(const Jogo *j) {
    int i, n = 0;
    for (i = 0; i < j->n_inimigos; ++i) n += j->inimigos[i].ativo;
    return n;
}

int jogo_restantes_onda(const Jogo *j) {
    return j->restam[T_VERDE] + j->restam[T_VESPA] + j->restam[T_VERMELHA];
}

int jogo_tipo(const Jogo *j, int i) {
    if (j->modo != MODO_NIGHTMARE) return ENM_TIPO[i];
    return i < 7 ? T_VERDE : i < 11 ? T_VESPA : T_VERMELHA;
}

static float velocidade_tipo(const Jogo *j, int t) {
    float v = TIPO_VEL[t] + 2.5f * j->onda;
    return v * (j->modo == MODO_LIGHT ? 0.55f : j->modo == MODO_NIGHTMARE ? 1.35f : 1.0f);
}

static float intervalo_disparo(const Jogo *j, int tipo) {
    if (tipo == T_VERDE) return TIRO_VERDE_S * (j->modo == MODO_LIGHT ? 2.5f : j->modo == MODO_NIGHTMARE ? 0.65f : 1.0f);
    if (tipo == T_VERMELHA) return TIRO_VERMELHO_S * (j->modo == MODO_LIGHT ? 2.5f : j->modo == MODO_NIGHTMARE ? 0.65f : 1.0f);
    return 0.0f; /* vespas nao atiram */
}

/* Comeca a onda n: define quantos inimigos de cada tipo, abre o banner e
 * limpa tiros (os IDs deles sao emprestados ao banner). */
static void iniciar_onda(Jogo *j, int n) {
    int t;
    j->onda = n;
    for (t = 0; t < N_TIPOS; ++t) {
        int q = ONDAS[n - 1][t];
        if (j->modo == MODO_LIGHT) q = (q + 2) / 3;
        if (j->modo == MODO_NIGHTMARE) q = q * 3 + (t == T_VERDE ? 7 : t == T_VESPA ? 4 : 3);
        j->total_onda[t] = j->restam[t] = q;
    }
    memset(j->tiros_inimigos, 0, sizeof j->tiros_inimigos);
    memset(j->tiros, 0, sizeof j->tiros);
    j->anuncio_t = ANUNCIO_ONDA_S;
    j->anuncio_novo = 1;
    j->t_gerar = j->modo == MODO_NIGHTMARE ? NIGHTMARE_SPAWN_S : j->modo == MODO_LIGHT ? 1.0f : ANUNCIO_ONDA_S + 0.2f; /* ninguem nasce durante o banner */
    j->entre_ondas = 0;
}

static int espacos_livres(const Jogo *j, int tipo) {
    int i, n = 0;
    for (i = 0; i < j->n_inimigos; ++i)
        if (jogo_tipo(j, i) == tipo && !j->inimigos[i].ativo) n++;
    return n;
}

/* Gera uma horda: todos vem do mesmo lado, em volta da abelha, fora da tela. */
static void gerar_grupo(Jogo *j, int tipo, float fase) {
    float ang = util_aleatorio() * 6.2831853f;
    int quer = j->modo == MODO_LIGHT ? 1 : j->modo == MODO_NIGHTMARE ? espacos_livres(j, tipo) : TIPO_GRUPO[tipo], i;
    if (quer > j->restam[tipo]) quer = j->restam[tipo];
    if (quer > espacos_livres(j, tipo)) quer = espacos_livres(j, tipo);
    for (i = 0; i < j->n_inimigos && quer > 0; ++i) {
        Inimigo *e = &j->inimigos[i];
        float a, r;
        if (jogo_tipo(j, i) != tipo || e->ativo) continue;
        if (j->modo == MODO_NIGHTMARE) {
            /* Distribuicao uniforme ao longo do perimetro visivel. O centro
             * de cada sprite fica a 8 px da borda, nunca perto da jogadora. */
            const float w = TELA_LARGURA - SPRITE_TAM;
            const float h = TELA_ALTURA - SPRITE_TAM;
            const float per = 2.0f * (w + h);
            float pos = fmodf(fase + (float)i * per / j->n_inimigos, per);
            if (pos < w) { e->x = 8 + pos; e->y = 8; }
            else if ((pos -= w) < h) { e->x = 8 + w; e->y = 8 + pos; }
            else if ((pos -= h) < w) { e->x = 8 + w - pos; e->y = 8 + h; }
            else { pos -= w; e->x = 8; e->y = 8 + h - pos; }
        } else {
            a = ang + (util_aleatorio() - 0.5f) * 0.5f;
            r = 205.0f + util_aleatorio() * 30.0f;
            e->x = ABELHA_CX + cosf(a) * r;
            e->y = ABELHA_CY + sinf(a) * r;
        }
        e->ativo = 1;
        e->vida = j->modo == MODO_LIGHT ? TIPO_VIDA[tipo] : 2 * TIPO_VIDA[tipo];
        e->ate_disparo = intervalo_disparo(j, tipo);
        e->flash = 0.0f;
        e->anim = util_aleatorio();
        j->restam[tipo]--;
        quer--;
    }
}

/* Escolhe qual tipo chega agora. A vermelha ataca sozinha. */
static void escolher_grupo(Jogo *j) {
    int cand[N_TIPOS], nc = 0, t;
    float iv;
    if (j->modo == MODO_NIGHTMARE) {
        float fase = util_aleatorio() * 2.0f * (TELA_LARGURA + TELA_ALTURA - 2 * SPRITE_TAM);
        for (t = 0; t < N_TIPOS; ++t) gerar_grupo(j, t, fase);
        j->t_gerar = NIGHTMARE_SPAWN_S;
        return;
    }
    if (j->modo == MODO_LIGHT && jogo_inimigos_vivos(j) > 0) { j->t_gerar = 0.4f; return; }
    for (t = 0; t < N_TIPOS; ++t) {
        if (j->restam[t] <= 0 || espacos_livres(j, t) <= 0) continue;
        if (t == T_VERMELHA && jogo_inimigos_vivos(j) > 0 &&
            j->restam[T_VERDE] + j->restam[T_VESPA] > 0)
            continue;
        cand[nc++] = t;
    }
    if (nc == 0) { j->t_gerar = 0.3f; return; } /* nada elegivel: tenta de novo */
    t = cand[rand() % nc];
    if (t == T_VERMELHA && jogo_inimigos_vivos(j) > 0) { j->t_gerar = 0.3f; return; }
    gerar_grupo(j, t, 0.0f);
    iv = 2.6f - 0.25f * j->onda;
    j->t_gerar = j->modo == MODO_LIGHT ? 4.0f : (iv < 1.2f ? 1.2f : iv);
}

/* ====================================================================== */
/* Tiros                                                                   */
/* ====================================================================== */
static void atirar_inimigo(Jogo *j, Inimigo *e, int tipo, float dx, float dy, float d) {
    const int verm = (tipo == T_VERMELHA);
    const int ini = verm ? j->n_tiros_verdes : 0;
    const int fim = verm ? j->n_tiros_inimigos : j->n_tiros_verdes;
    const float vel = verm ? VEL_TIRO_VERMELHO : VEL_TIRO_VERDE;
    int i;
    for (i = ini; i < fim; ++i) {
        Tiro *t = &j->tiros_inimigos[i];
        if (t->ativo) continue;
        t->x = e->x; t->y = e->y;
        t->vx = vel * dx / d; t->vy = vel * dy / d;
        t->guia = verm ? GUIA_VERMELHO_S : 0.0f;
        t->tempo_restante = verm ? 4.0f : 3.0f;
        t->ativo = 1;
        return;
    }
    /* Sem espaco: o disparo e simplesmente perdido (limite de IDs). */
}

static void aplicar_dano(Jogo *j, int meios) {
    if (j->modo == MODO_LIGHT) {
        if (j->invulneravel > 0.0f) return;
        meios = 1;
        j->invulneravel = 2.0f;
    }
    j->vida_meios = util_limitar(j->vida_meios - meios, 0, VIDA_MEIOS);
    j->abelha_flash = 0.4f;
}

static void ferir_inimigo(Jogo *j, Inimigo *e, int dano_meios) {
    e->vida -= dano_meios;
    e->flash = 0.12f;
    if (e->vida <= 0) { e->ativo = 0; ++j->abates; }
}

/* Arma 3: o tile do impacto e seus 8 vizinhos levam o dano, uma vez cada. */
static void impacto_estrela(Jogo *j, const Tiro *t, int alvo) {
    int i;
    const int cx = (int)floorf(t->x / TILE_PX) * TILE_PX + TILE_PX / 2;
    const int cy = (int)floorf(t->y / TILE_PX) * TILE_PX + TILE_PX / 2;
    const int raio = 3 * TILE_PX / 2;
    for (i = 0; i < j->n_inimigos; ++i) {
        Inimigo *e = &j->inimigos[i];
        if (e->ativo && (i == alvo || (e->x >= cx - raio && e->x < cx + raio &&
                                       e->y >= cy - raio && e->y < cy + raio)))
            ferir_inimigo(j, e, PERFIL_TIRO[ARMA_ESTRELA].dano_meios);
    }
    j->estrela_x = cx; j->estrela_y = cy;
    j->estrela_t = DURACAO_ESTRELA_S;
    j->estrela_suja = 1;
}

/* Dispara um tiro da jogadora. So gasta energia se de fato sair um tiro
 * (antes, sem ID livre, o custo era cobrado em vao). */
static void atirar(Jogo *j, const Entrada *in) {
    const PerfilTiro *p = &PERFIL_TIRO[j->arma_sel];
    float dx = (float)(in->cursor_x + SPRITE_TAM / 2) - ABELHA_CX; /* mira no centro do anel */
    float dy = (float)(in->cursor_y + SPRITE_TAM / 2) - ABELHA_CY;
    float d = sqrtf(dx * dx + dy * dy);
    int i;
    if (d < 1.0f || j->energia < p->energia) return; /* sem direcao ou sem energia */
    for (i = 0; i < MAX_TIROS; ++i) {
        Tiro *t = &j->tiros[i];
        if (t->ativo) continue;
        if (dx > 0.0f) j->olha_direita = 1; else if (dx < 0.0f) j->olha_direita = 0;
        t->x = ABELHA_CX; t->y = ABELHA_CY;
        t->vx = VELOCIDADE_TIRO * dx / d; t->vy = VELOCIDADE_TIRO * dy / d;
        t->ativo = 1;
        t->arma = j->arma_sel; /* trocar de arma nao altera tiros em voo */
        j->energia -= p->energia;
        j->atraso_regen = j->modo == MODO_LIGHT ? 0.25f : ENERGIA_ATRASO_S; /* a barra desce e fica um instante */
        j->t_tiro = TIRO_RAJADA_S;
        return;
    }
}

/* Clique (ou segurar, na rajada) -> disparo. */
static void processar_disparo(Jogo *j, Entrada *in) {
    if (in->arma_pedida >= 0 && in->arma_pedida < N_ARMAS)
        j->arma_sel = in->arma_pedida;
    in->arma_pedida = -1;
    if (!in->aguardar_soltar_esq) {
        if (j->arma_sel == ARMA_RAJADA) {
            if ((in->clique_esq || in->esq_baixo) && j->t_tiro <= 0.0f) atirar(j, in);
        } else if (in->clique_esq) {
            atirar(j, in);
        }
    }
    in->clique_esq = 0;
}

/* ====================================================================== */
/* Scroll por WASD                                                         */
/* ====================================================================== */
void jogo_planejar_scroll(Jogo *j, const Entrada *in, int *dx, int *dy) {
    int dir_x = in->d - in->a, dir_y = in->s - in->w;
    float norma;
    *dx = 0; *dy = 0;
    /* A abelha olha para onde anda (exceto durante rajada: mantem a mira). */
    if (!in->esq_baixo) {
        if (dir_x > 0) j->olha_direita = 1; else if (dir_x < 0) j->olha_direita = 0;
    }
    if (dir_x == 0 && dir_y == 0) {   /* parada: proximo passo sai imediato */
        j->quadros_scroll = SCROLL_QUADROS;
        j->acum_x = j->acum_y = 0.0f;
        return;
    }
    if (++j->quadros_scroll < SCROLL_QUADROS) return; /* cadencia fixa */
    j->quadros_scroll = 0;
    /* Diagonal: cada eixo anda 0,707 tile por passo, assim a velocidade ao
     * longo da diagonal fica igual a dos eixos (antes era 1,41x). */
    norma = (dir_x != 0 && dir_y != 0) ? DIAGONAL_NORMA : 1.0f;
    j->acum_x += norma; j->acum_y += norma;
    if (dir_x != 0 && j->acum_x >= 1.0f) { *dx = dir_x; j->acum_x -= 1.0f; }
    if (dir_y != 0 && j->acum_y >= 1.0f) { *dy = dir_y; j->acum_y -= 1.0f; }
    if (dir_x == 0) j->acum_x = 0.0f;
    if (dir_y == 0) j->acum_y = 0.0f;
    *dx = util_limitar(j->cam_x + *dx, -CAM_LIM_X, CAM_LIM_X) - j->cam_x;
    *dy = util_limitar(j->cam_y + *dy, -CAM_LIM_Y, CAM_LIM_Y) - j->cam_y;
    j->cam_x += *dx; j->cam_y += *dy;
}

/* ====================================================================== */
/* Atualizacao por quadro                                                  */
/* ====================================================================== */
void jogo_reiniciar(Jogo *j, Dificuldade modo) {
    memset(j, 0, sizeof *j);
    j->modo = modo;
    j->n_inimigos = modo == MODO_NIGHTMARE ? 14 : N_INIMIGOS_NORMAL;
    j->n_tiros_inimigos = modo == MODO_NIGHTMARE ? NIGHTMARE_TIROS_INIMIGOS : TIROS_INIMIGOS;
    j->n_tiros_verdes = modo == MODO_NIGHTMARE ? 1 : TIROS_VERDES;
    j->vida_meios = VIDA_MEIOS;
    j->energia = ENERGIA_MAX;
    j->olha_direita = 1;
    j->quadros_scroll = SCROLL_QUADROS;
    iniciar_onda(j, 1);
}

static void atualizar_tiros_jogadora(Jogo *j, float dt) {
    int i;
    for (i = 0; i < MAX_TIROS; ++i) {
        Tiro *t = &j->tiros[i];
        float dx, dy;
        if (!t->ativo) continue;
        t->x += t->vx * dt; t->y += t->vy * dt;
        dx = t->x - ABELHA_CX; dy = t->y - ABELHA_CY;
        if (dx * dx + dy * dy > TIRO_ALCANCE * TIRO_ALCANCE ||
            t->x < 0 || t->x >= TELA_LARGURA || t->y < 0 || t->y >= TELA_ALTURA)
            t->ativo = 0; /* saiu do alcance ou da tela */
    }
}

static void atualizar_tiros_inimigos(Jogo *j, float dt, float desl_x, float desl_y) {
    int i;
    for (i = 0; i < j->n_tiros_inimigos; ++i) {
        Tiro *t = &j->tiros_inimigos[i];
        float dx, dy;
        if (!t->ativo) continue;
        t->tempo_restante -= dt;
        if (t->tempo_restante <= 0.0f) { t->ativo = 0; continue; }
        if (t->guia > 0.0f) { /* tiro vermelho persegue por GUIA_VERMELHO_S */
            float mx = ABELHA_CX - t->x, my = ABELHA_CY - t->y;
            float d = sqrtf(mx * mx + my * my);
            if (d > 0.01f) { t->vx = VEL_TIRO_VERMELHO * mx / d; t->vy = VEL_TIRO_VERMELHO * my / d; }
            t->guia -= dt;
            if (t->guia < 0.00001f) t->guia = 0.0f;
        }
        t->x += t->vx * dt; t->y += t->vy * dt;
        (void)desl_x; (void)desl_y; /* deslocamento do mundo ja aplicado antes */
        if (t->x < 0 || t->x >= TELA_LARGURA || t->y < 0 || t->y >= TELA_ALTURA) {
            t->ativo = 0; continue;
        }
        dx = t->x - ABELHA_CX; dy = t->y - ABELHA_CY;
        if (dx * dx + dy * dy <= RAIO_HIT_TIRO_INIMIGO * RAIO_HIT_TIRO_INIMIGO) {
            t->ativo = 0;
            aplicar_dano(j, i < j->n_tiros_verdes ? 1 : 2);
        }
    }
}

static void atualizar_inimigos(Jogo *j, float dt) {
    int i;
    for (i = 0; i < j->n_inimigos; ++i) {
        Inimigo *e = &j->inimigos[i];
        float dx, dy, d, iv;
        int tipo = jogo_tipo(j, i);
        if (!e->ativo) continue;
        e->anim += dt;
        if (e->flash > 0.0f) e->flash -= dt;
        dx = ABELHA_CX - e->x; dy = ABELHA_CY - e->y;
        d = sqrtf(dx * dx + dy * dy);
        if (d <= RAIO_CONTATO) { e->ativo = 0; aplicar_dano(j, 1); continue; } /* contato */
        iv = intervalo_disparo(j, tipo);
        if (iv > 0.0f && e->x >= 8 && e->x <= TELA_LARGURA - 8 &&
            e->y >= 8 && e->y <= TELA_ALTURA - 8) { /* so atira se visivel */
            e->ate_disparo -= dt;
            if (e->ate_disparo <= 0.00001f) {
                atirar_inimigo(j, e, tipo, dx, dy, d);
                e->ate_disparo += iv;
            }
        }
        e->x += dx / d * velocidade_tipo(j, tipo) * dt;
        e->y += dy / d * velocidade_tipo(j, tipo) * dt;
    }
}

static void colidir_tiros_com_inimigos(Jogo *j) {
    int i, k;
    for (i = 0; i < MAX_TIROS; ++i) {
        Tiro *t = &j->tiros[i];
        if (!t->ativo) continue;
        for (k = 0; k < j->n_inimigos; ++k) {
            Inimigo *e = &j->inimigos[k];
            float dx, dy, r;
            if (!e->ativo) continue;
            dx = t->x - e->x; dy = t->y - e->y; r = RAIO_TIRO + 7.0f;
            if (dx * dx + dy * dy < r * r) {
                t->ativo = 0;
                if (t->arma == ARMA_ESTRELA) impacto_estrela(j, t, k);
                else ferir_inimigo(j, e, PERFIL_TIRO[t->arma].dano_meios);
                break;
            }
        }
    }
}

static void progredir_ondas(Jogo *j, float dt) {
    if (jogo_restantes_onda(j) > 0) {
        if (j->anuncio_t > 0.0f) return; /* banner na tela: ninguem nasce */
        j->t_gerar -= dt;
        if (j->t_gerar <= 0.0f) escolher_grupo(j);
    } else if (jogo_inimigos_vivos(j) == 0 && j->vida_meios > 0) {
        if (!j->entre_ondas) {
            j->entre_ondas = 1;
            j->t_pausa = PAUSA_ENTRE_ONDAS_S;
        } else {
            j->t_pausa -= dt;
            if (j->t_pausa <= 0.0f && j->onda < NUM_ONDAS) iniciar_onda(j, j->onda + 1);
        }
    }
}

void jogo_atualizar(Jogo *j, Entrada *in, float dt, int dx_tiles, int dy_tiles) {
    int i;
    float dt_onda = dt;
    /* O mundo anda no sentido OPOSTO ao da camera. */
    float desl_x = -(float)(dx_tiles * TILE_PX), desl_y = -(float)(dy_tiles * TILE_PX);

    j->abelha_anim += dt;
    if (j->invulneravel > 0.0f) j->invulneravel -= dt;
    if (j->abelha_flash > 0.0f) j->abelha_flash -= dt;
    if (j->t_tiro > 0.0f) j->t_tiro -= dt;
    if (j->anuncio_t > 0.0f) {
        /* NIGHTMARE: o intervalo de 2 s comeca APOS o banner sumir. */
        if (j->modo == MODO_NIGHTMARE)
            dt_onda = fmaxf(0.0f, dt - j->anuncio_t);
        j->anuncio_t -= dt;
    }
    /* Energia: so regenera depois de um atraso sem atirar -> a queda aparece. */
    if (j->atraso_regen > 0.0f) {
        j->atraso_regen -= dt;
    } else {
        j->energia += ENERGIA_REGEN * dt * (j->modo == MODO_LIGHT ? 2.0f : 1.0f);
        if (j->energia > ENERGIA_MAX) j->energia = ENERGIA_MAX;
    }

    if (j->estrela_t > 0.0f) {
        j->estrela_t -= dt;
        if (dx_tiles != 0 || dy_tiles != 0) {
            j->estrela_x += (int)desl_x; j->estrela_y += (int)desl_y;
            j->estrela_suja = 1;
        }
    }
    /* Mundo acompanha o scroll do background. */
    for (i = 0; i < MAX_TIROS; ++i) { j->tiros[i].x += desl_x; j->tiros[i].y += desl_y; }
    for (i = 0; i < j->n_tiros_inimigos; ++i) {
        if (j->tiros_inimigos[i].ativo) { j->tiros_inimigos[i].x += desl_x; j->tiros_inimigos[i].y += desl_y; }
    }
    for (i = 0; i < j->n_inimigos; ++i) { j->inimigos[i].x += desl_x; j->inimigos[i].y += desl_y; }

    processar_disparo(j, in);
    atualizar_tiros_jogadora(j, dt);
    atualizar_tiros_inimigos(j, dt, desl_x, desl_y);
    atualizar_inimigos(j, dt);
    colidir_tiros_com_inimigos(j);
    progredir_ondas(j, dt_onda);
}

EstadoPartida jogo_estado(const Jogo *j) {
    if (j->vida_meios <= 0) return PARTIDA_DERROTA;
    if (j->onda >= NUM_ONDAS && jogo_restantes_onda(j) == 0 &&
        jogo_inimigos_vivos(j) == 0 && j->estrela_t <= 0.0f)
        return PARTIDA_VITORIA;
    return PARTIDA_ANDAMENTO;
}

int jogo_coracao_estado(const Jogo *j, int i) {
    return util_limitar(j->vida_meios - MEIOS_POR_CORACAO * i, 0, MEIOS_POR_CORACAO);
}
