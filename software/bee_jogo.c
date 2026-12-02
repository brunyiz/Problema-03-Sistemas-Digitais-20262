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

/* ====================================================================== */
/* Power-ups: dados de mundo, sorteio e reutilizacao do ID do inimigo       */
/* ====================================================================== */
int jogo_coletaveis_ativos(const Jogo *j) {
    int i, n = 0;
    for (i = 0; i < j->n_inimigos; ++i) n += j->coletaveis[i].tipo != ITEM_NENHUM;
    return n;
}

int jogo_coletavel_visivel(const Coletavel *c) {
    if (c->tipo == ITEM_NENHUM || c->restante <= 0.0f) return 0;
    if (c->restante > DROP_PISCAR_S) return 1;
    /* 4 ciclos/s nos ultimos 3 s; a colisao continua ativa no piscar. */
    return ((int)(c->restante * (2.0f * DROP_PISCAR_HZ)) & 1) == 0;
}

void jogo_coletavel_posicao(const Jogo *j, const Coletavel *c, float *x, float *y) {
    *x = c->x_mundo - j->cam_x * TILE_PX;
    *y = c->y_mundo - j->cam_y * TILE_PX;
}

/* rand() produz 0..RAND_MAX inclusive. Rejeitar a cauda evita vies de modulo. */
static int sortear_drop(void) {
    const unsigned long faixa = (unsigned long)RAND_MAX + 1UL;
    const unsigned long limite = faixa - faixa % 100UL;
    unsigned long r;
    do { r = (unsigned long)rand(); } while (r >= limite);
    return (int)(r % 100UL);
}

/* Sorteio injetavel para testar os 100 resultados sem depender de rand(). */
static void gerar_drop(Jogo *j, int slot, int tipo, int sorteio) {
    const Inimigo *e = &j->inimigos[slot];
    Coletavel *c = &j->coletaveis[slot];
    int item = sorteio < DROP_HEALTH[tipo] ? ITEM_HEALTH :
               sorteio < DROP_HEALTH[tipo] + DROP_ENERGY[tipo] ? ITEM_ENERGY : ITEM_NENHUM;
    EventoDrop ev = {++j->n_sorteios, e->nascimento, tipo, slot, sorteio, item, DROP_SEM_ITEM};
    ++j->drop_tentativas[tipo];
    ++j->drop_sorteados[tipo][item];
    if (item != ITEM_NENHUM) {
        if (jogo_coletaveis_ativos(j) >= MAX_COLETAVEIS || c->tipo != ITEM_NENHUM) {
            ++j->drop_bloqueados[item];
            ev.resultado = DROP_LIMITE;
        } else {
            /* Local do abate no mundo; se alem da cerca, aproxima para a
             * area alcancavel pela abelha (sem atravessar a cerca). */
            c->x_mundo = fmaxf(ABELHA_CX - CAM_LIM_X*TILE_PX,
                            fminf(ABELHA_CX + CAM_LIM_X*TILE_PX,
                                  e->x + j->cam_x*TILE_PX));
            c->y_mundo = fmaxf(ABELHA_CY - CAM_LIM_Y*TILE_PX,
                            fminf(ABELHA_CY + CAM_LIM_Y*TILE_PX,
                                  e->y + j->cam_y*TILE_PX));
            c->tipo = item; c->origem = e->nascimento; c->restante = DROP_DURACAO_S;
            ++j->drop_gerados[tipo][item];
            ev.resultado = DROP_GERADO;
            j->ultimo_gerado = ev;
        }
    }
    j->ultimo_drop = ev;
}

static void atualizar_coletaveis(Jogo *j, float dt) {
    int i;
    if (j->anuncio_t > 0.0f) return; /* banner empresta IDs; itens aguardam */
    for (i = 0; i < j->n_inimigos; ++i) {
        Coletavel *c = &j->coletaveis[i];
        float x, y, dx, dy;
        EventoColeta ev;
        if (c->tipo == ITEM_NENHUM) continue;
        c->restante -= dt;
        if (c->restante <= 0.0f) {
            ++j->drop_expirados[c->tipo];
            memset(c, 0, sizeof *c);
            continue;
        }
        jogo_coletavel_posicao(j, c, &x, &y);
        dx = x - ABELHA_CX; dy = y - ABELHA_CY;
        if (dx*dx + dy*dy > DROP_RAIO_COLETA*DROP_RAIO_COLETA || j->vida_meios <= 0) continue;
        if (c->tipo == ITEM_HEALTH && j->vida_meios >= VIDA_MEIOS) continue;
        ev = (EventoColeta){++j->n_coletas, c->origem, c->tipo, i, j->vida_meios,
                            j->vida_meios, j->energia_infinita_t, j->energia_infinita_t};
        if (c->tipo == ITEM_HEALTH) {
            j->vida_meios = util_limitar(j->vida_meios + HEALTH_HP, 0, VIDA_MEIOS);
        } else {
            j->energia_infinita_t = INFINITY_ENERGY_S; /* renova, nao acumula */
            j->atraso_regen = 0.0f; /* energia real continua regenerando */
        }
        ev.hp_depois = j->vida_meios;
        ev.efeito_depois = j->energia_infinita_t;
        j->ultima_coleta = ev;
        ++j->drop_coletados[c->tipo];
        memset(c, 0, sizeof *c); /* libera o ID para o proximo inimigo */
    }
}

static int tipo_preferido(int i) {
    return i < NIGHTMARE_VERDES ? T_VERDE :
           i < NIGHTMARE_VERDES + NIGHTMARE_VESPAS ? T_VESPA : T_VERMELHA;
}
int jogo_tipo(const Jogo *j, int i) {
    return j->modo == MODO_NIGHTMARE ? j->inimigos[i].tipo : ENM_TIPO[i];
}

static float velocidade_tipo(const Jogo *j, int t) {
    float v = TIPO_VEL[t] + 2.5f * j->onda;
    return v * (j->modo == MODO_NIGHTMARE ? 1.35f : 1.0f);
}

static float intervalo_disparo(const Jogo *j, int tipo) {
    if (tipo == T_VERDE) return TIRO_VERDE_S * (j->modo == MODO_NIGHTMARE ? 0.65f : 1.0f);
    if (tipo == T_VERMELHA) return TIRO_VERMELHO_S * (j->modo == MODO_NIGHTMARE ? 0.65f : 1.0f);
    return 0.0f; /* vespas nao atiram */
}

/* Comeca a onda n: define quantos inimigos de cada tipo, abre o banner e
 * limpa tiros (os IDs deles sao emprestados ao banner). */
static void iniciar_onda(Jogo *j, int n) {
    int t;
    j->onda = n;
    j->fuga_spawn = -1;
    for (t = 0; t < N_TIPOS; ++t) {
        int q = ONDAS[n - 1][t];
        if (j->modo == MODO_LIGHT) q = (q + 2) / 3;
        if (j->modo == MODO_NIGHTMARE) q = q * 3 + (t == T_VERDE ? NIGHTMARE_VERDES :
                                t == T_VESPA ? NIGHTMARE_VESPAS : NIGHTMARE_VERMELHAS);
        j->total_onda[t] = j->restam[t] = q;
    }
    memset(j->tiros_inimigos, 0, sizeof j->tiros_inimigos);
    memset(j->tiros, 0, sizeof j->tiros);
    j->anuncio_t = ANUNCIO_ONDA_S;
    j->anuncio_novo = 1;
    j->t_gerar = j->modo == MODO_NIGHTMARE ? NIGHTMARE_SPAWN_S : ANUNCIO_ONDA_S + 0.2f; /* ninguem nasce durante o banner */
    j->entre_ondas = 0;
}

static int espacos_livres(const Jogo *j, int tipo) {
    int i, n = 0;
    for (i = 0; i < j->n_inimigos; ++i)
        if (jogo_tipo(j, i) == tipo && !j->inimigos[i].ativo &&
            j->coletaveis[i].tipo == ITEM_NENHUM) n++;
    return n;
}

/* Escolhe uma saida com espaco no mundo e menos inimigos no corredor.
 * A selecao nao muda a perseguicao; apenas impede novos spawns nesse lado. */
static int escolher_fuga(const Jogo *j) {
    const int room[4] = {CAM_LIM_X-j->cam_x, CAM_LIM_X+j->cam_x,
                         CAM_LIM_Y+j->cam_y, CAM_LIM_Y-j->cam_y};
    int lado, melhor=0;
    float maior=-1e9f;
    for(lado=0;lado<4;lado++) {
        float score=(float)room[lado]*TILE_PX;
        int i;
        if(room[lado]<=0) continue; /* nao oferecer a parede da arena */
        for(i=0;i<j->n_inimigos;i++) {
            const Inimigo *e=&j->inimigos[i];
            float dx=e->x-ABELHA_CX, dy=e->y-ABELHA_CY;
            float frente=lado==0?dx:lado==1?-dx:lado==2?-dy:dy;
            float lateral=lado<2?fabsf(dy):fabsf(dx);
            if(e->ativo && frente>0 && lateral<56 && frente<180)
                score-=240.0f/(1.0f+frente/40.0f);
        }
        if(score>maior){maior=score;melhor=lado;}
    }
    return melhor;
}

/* Espalha os novos inimigos em tres lados, deixando a quarta borda e
 * 64 px de folga nos cantos adjacentes. Topo abaixo do HUD. */
static int posicao_nightmare(const Jogo *j,int slot,int fuga,float *x,float *y) {
    float x0=8,x1=TELA_LARGURA-8,y0=42,y1=TELA_ALTURA-8;
    float comp[4], total=0, acum=0;
    int n_lado[4], anterior=0, lado, tentativa;
    if(fuga==0)x1-=64; else if(fuga==1)x0+=64;
    else if(fuga==2)y0+=64; else y1-=64;
    for(lado=0;lado<4;lado++) {
        comp[lado]=lado==fuga?0:(lado<2?y1-y0:x1-x0);
        total+=comp[lado];
    }
    /* Distribui a contagem por comprimento e centraliza cada celula no
     * proprio lado, evitando dois spawns colados nos cantos. */
    for(lado=0;lado<4;lado++) {
        int ate;
        acum+=comp[lado];
        ate=(int)(acum*j->n_inimigos/total+0.5f);
        n_lado[lado]=ate-anterior;
        anterior=ate;
    }
    for(tentativa=0;tentativa<j->n_inimigos;tentativa++) {
        int pos_slot=(slot+tentativa)%j->n_inimigos;
        float pos;
        int i, livre=1;
        for(lado=0;lado<4;lado++) {
            if(pos_slot<n_lado[lado])break;
            pos_slot-=n_lado[lado];
        }
        if(lado>=4)continue;
        pos=(pos_slot+0.5f)*comp[lado]/n_lado[lado];
        switch(lado) {
            case 0:*x=x1;*y=y0+pos;break;
            case 1:*x=x0;*y=y1-pos;break;
            case 2:*x=x0+pos;*y=y0;break;
            default:*x=x1-pos;*y=y1;break;
        }
        for(i=0;i<j->n_inimigos;i++) {
            const Inimigo *e=&j->inimigos[i];
            float dx=e->x-*x,dy=e->y-*y;
            if(e->ativo&&dx*dx+dy*dy<18.0f*18.0f){livre=0;break;}
        }
        if(livre)return 1;
    }
    return 0; /* sem posicao livre: tenta novamente na proxima leva */
}

static void ativar_inimigo(Jogo *j, Inimigo *e, int tipo) {
    e->tipo = tipo;
    e->ativo = 1;
    e->vida = 2 * TIPO_VIDA[tipo];
    e->nascimento = ++j->nascimentos;
    e->ate_disparo = intervalo_disparo(j, tipo);
    e->flash = 0.0f;
    e->anim = util_aleatorio();
    j->restam[tipo]--;
}

/* Gera todos os slots livres na mesma leva. Se acabou a cota de um tipo,
 * reutiliza o ID para outro desenho: nao desperdiça slots no fim da onda. */
static void gerar_nightmare(Jogo *j) {
    int i,t;
    j->fuga_spawn = escolher_fuga(j);
    for(i=0;i<j->n_inimigos;i++) {
        Inimigo *e=&j->inimigos[i];
        int tipo=tipo_preferido(i);
        if(e->ativo || j->coletaveis[i].tipo != ITEM_NENHUM)continue;
        if(j->restam[tipo]<=0) {
            for(t=0;t<N_TIPOS;t++)if(j->restam[t]>j->restam[tipo])tipo=t;
        }
        if(j->restam[tipo]<=0)break;
        if(posicao_nightmare(j,i,j->fuga_spawn,&e->x,&e->y))ativar_inimigo(j,e,tipo);
    }
}

/* NORMAL e LIGHT mantem a geracao original. */
static void gerar_grupo(Jogo *j, int tipo) {
    float ang = util_aleatorio() * 6.2831853f;
    int quer = j->modo == MODO_LIGHT ? 1 : TIPO_GRUPO[tipo], i;
    if (quer > j->restam[tipo]) quer = j->restam[tipo];
    if (quer > espacos_livres(j, tipo)) quer = espacos_livres(j, tipo);
    for (i = 0; i < j->n_inimigos && quer > 0; ++i) {
        Inimigo *e = &j->inimigos[i];
        float a, r;
        if (jogo_tipo(j, i) != tipo || e->ativo ||
            j->coletaveis[i].tipo != ITEM_NENHUM) continue;
        a = ang + (util_aleatorio() - 0.5f) * 0.5f;
        r = 205.0f + util_aleatorio() * 30.0f;
        e->x = ABELHA_CX + cosf(a) * r;
        e->y = ABELHA_CY + sinf(a) * r;
        ativar_inimigo(j,e,tipo);
        quer--;
    }
}

/* Escolhe qual tipo chega agora. A vermelha ataca sozinha. */
static void escolher_grupo(Jogo *j) {
    int cand[N_TIPOS], nc = 0, t;
    float iv;
    if (j->modo == MODO_NIGHTMARE) {
        gerar_nightmare(j);
        j->t_gerar = NIGHTMARE_SPAWN_S;
        return;
    }
    if (j->modo == MODO_LIGHT && jogo_inimigos_vivos(j) > 0) { j->t_gerar = 0.3f; return; }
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
    gerar_grupo(j, t);
    iv = 2.6f - 0.25f * j->onda;
    j->t_gerar = iv < 1.2f ? 1.2f : iv;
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
    int antes = j->vida_meios;
    if (antes <= 0 || meios <= 0) return;
    j->vida_meios = util_limitar(antes - meios, 0, VIDA_MEIOS);
    if (j->vida_meios == antes) return;
    /* Cada evento que efetivamente reduz HP desconta UM ponto, nao um por HP. */
    j->hp_antes = antes;
    j->hp_depois = j->vida_meios;
    j->perda_pontos = j->pontos > 0;
    if (j->perda_pontos) --j->pontos;
    ++j->danos_jogadora;
    j->abelha_flash = 0.4f;
}

static void iniciar_impacto(Jogo *j, int arma) {
    j->ultimo_impacto.numero = ++j->impactos;
    j->ultimo_impacto.arma = arma;
    j->ultimo_impacto.n = j->ultimo_impacto.atingidos = 0;
}

static void ferir_inimigo(Jogo *j, Inimigo *e, int dano_meios) {
    int slot = (int)(e - j->inimigos), tipo = jogo_tipo(j, slot);
    int antes = e->vida, ganho = 0;
    Impacto *imp = &j->ultimo_impacto;
    e->vida = util_limitar(antes - dano_meios, 0, antes);
    e->flash = 0.12f;
    if (e->vida == 0) {
        e->ativo = 0;
        ++j->abates;
        ganho = TIPO_PONTOS[tipo];
        j->pontos += ganho;
        /* Apenas abates por tiro geram drop, uma vez por inimigo. */
        gerar_drop(j, slot, tipo, sortear_drop());
    }
    if (imp->n < N_INIMIGOS) {
        DanoInimigo *d = &imp->alvos[imp->n++];
        ++imp->atingidos;
        *d = (DanoInimigo){e->nascimento, slot, tipo, antes, e->vida,
                          antes - e->vida, ganho};
    }
}

/* Mesma geometria usada pelo VGA e pela colisao. A margem da ISA permite
 * coordenadas negativas ate -8; Y tem 8 bits depois de somar 8.
 * Limitar os vertices evita EINVAL nas bordas com a estrela maior. */
void jogo_estrela_vertices(int cx, int cy, int v[2][3][2]) {
    int k, i;
    for (k = 0; k < 2; ++k) {
        int sinal = k ? -1 : 1;
        v[k][0][0] = cx;
        v[k][0][1] = cy - sinal * ESTRELA_PONTA_PX;
        v[k][1][0] = cx - ESTRELA_PONTA_PX;
        v[k][1][1] = cy + sinal * ESTRELA_BASE_PX;
        v[k][2][0] = cx + ESTRELA_PONTA_PX;
        v[k][2][1] = v[k][1][1];
        for (i = 0; i < 3; ++i) {
            v[k][i][0] = util_limitar(v[k][i][0], -8, TELA_LARGURA + 7);
            v[k][i][1] = util_limitar(v[k][i][1], -8, TELA_ALTURA + 7);
        }
    }
}

/* SAT: a caixa 16x16 e o triangulo se intersectam se nao houver eixo
 * separador. Testa os eixos X/Y e as normais das tres arestas.
 * Inclui contato nas bordas, sem depender do tipo nem do centro do sprite. */
static int triangulo_toca_inimigo(int v[3][2], float cx, float cy) {
    int eixo, i;
    const float meia = SPRITE_TAM / 2.0f;
    for (eixo = 0; eixo < 5; ++eixo) {
        float ax, ay, centro, raio, lo, hi;
        if (eixo == 0) { ax = 1; ay = 0; }
        else if (eixo == 1) { ax = 0; ay = 1; }
        else {
            int a = eixo - 2, b = (a + 1) % 3;
            ax = (float)(v[b][1] - v[a][1]);
            ay = (float)(v[a][0] - v[b][0]);
        }
        lo = hi = ax * v[0][0] + ay * v[0][1];
        for (i = 1; i < 3; ++i) {
            float proj = ax * v[i][0] + ay * v[i][1];
            if (proj < lo) lo = proj;
            if (proj > hi) hi = proj;
        }
        centro = ax * cx + ay * cy;
        raio = meia * (fabsf(ax) + fabsf(ay));
        if (centro + raio < lo || centro - raio > hi) return 0;
    }
    return 1;
}

/* Impacto instantaneo: cada inimigo recebe dano no maximo uma vez por
 * projetil, inclusive se tocar os dois triangulos ao mesmo tempo. */
static void impacto_estrela(Jogo *j, const Tiro *t, int alvo) {
    int i, v[2][3][2];
    const int cx = util_limitar((int)floorf(t->x + 0.5f), 0, TELA_LARGURA - 1);
    const int cy = util_limitar((int)floorf(t->y + 0.5f), 0, TELA_ALTURA - 1);
    jogo_estrela_vertices(cx, cy, v);
    for (i = 0; i < j->n_inimigos; ++i) {
        Inimigo *e = &j->inimigos[i];
        if (!e->ativo) continue;
        if (i == alvo || triangulo_toca_inimigo(v[0], e->x, e->y) ||
            triangulo_toca_inimigo(v[1], e->x, e->y)) {
            ferir_inimigo(j, e, PERFIL_TIRO[ARMA_ESTRELA].dano_meios);
        } else {
            /* Um controle negativo no mesmo impacto: HP realmente inalterado. */
            Impacto *imp = &j->ultimo_impacto;
            if (imp->n < N_INIMIGOS)
                imp->alvos[imp->n++] = (DanoInimigo){e->nascimento, i,
                    jogo_tipo(j, i), e->vida, e->vida, 0, 0};
        }
    }
    j->ultima_estrela = j->ultimo_impacto; /* preserva evidencias do dano em area */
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
    if (d < 1.0f || (j->energia_infinita_t <= 0.0f && j->energia < p->energia)) return;
    for (i = 0; i < j->n_tiros_jogadora; ++i) {
        Tiro *t = &j->tiros[i];
        if (t->ativo) continue;
        if (dx > 0.0f) j->olha_direita = 1; else if (dx < 0.0f) j->olha_direita = 0;
        t->x = ABELHA_CX; t->y = ABELHA_CY;
        t->vx = VELOCIDADE_TIRO * dx / d; t->vy = VELOCIDADE_TIRO * dy / d;
        t->ativo = 1;
        t->arma = j->arma_sel; /* trocar de arma nao altera tiros em voo */
        if (j->energia_infinita_t <= 0.0f) {
            j->energia -= p->energia;
            j->atraso_regen = ENERGIA_ATRASO_S;
        }
        j->t_tiro = TIRO_RAJADA_S;
        ++j->disparos_jogadora; /* telemetria: apenas disparos efetivamente criados */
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
    int i;
    memset(j, 0, sizeof *j);
    j->modo = modo;
    j->n_inimigos = modo == MODO_NIGHTMARE ? N_INIMIGOS : N_INIMIGOS_NORMAL;
    j->n_tiros_jogadora = modo == MODO_NIGHTMARE ? NIGHTMARE_TIROS_JOGADORA : MAX_TIROS;
    j->fuga_spawn = -1;
    if(modo==MODO_NIGHTMARE)
        for(i=0;i<j->n_inimigos;i++)j->inimigos[i].tipo=tipo_preferido(i);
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
    for (i = 0; i < j->n_tiros_jogadora; ++i) {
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
    for (i = 0; i < j->n_tiros_jogadora; ++i) {
        Tiro *t = &j->tiros[i];
        if (!t->ativo) continue;
        for (k = 0; k < j->n_inimigos; ++k) {
            Inimigo *e = &j->inimigos[k];
            float dx, dy, r;
            if (!e->ativo) continue;
            dx = t->x - e->x; dy = t->y - e->y; r = RAIO_TIRO + 7.0f;
            if (dx * dx + dy * dy < r * r) {
                t->ativo = 0;
                iniciar_impacto(j, t->arma);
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
        j->energia += ENERGIA_REGEN * dt;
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
    for (i = 0; i < j->n_tiros_jogadora; ++i) { j->tiros[i].x += desl_x; j->tiros[i].y += desl_y; }
    for (i = 0; i < j->n_tiros_inimigos; ++i) {
        if (j->tiros_inimigos[i].ativo) { j->tiros_inimigos[i].x += desl_x; j->tiros_inimigos[i].y += desl_y; }
    }
    for (i = 0; i < j->n_inimigos; ++i) { j->inimigos[i].x += desl_x; j->inimigos[i].y += desl_y; }

    /* dt so avanca durante a partida; pausa/menus nao chamam esta funcao. */
    j->energia_infinita_t = fmaxf(0.0f, j->energia_infinita_t - dt);
    atualizar_coletaveis(j, dt);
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
