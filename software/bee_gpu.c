#include "bee_gpu.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#include "bee_config.h"
#include "gpu_driver.h"
#include "bee_monitor.h"
#include "bee_tiles_rom.h"

/* ====================================================================== */
/* Estado interno (caches espelham o que ja esta na FPGA)                  */
/* ====================================================================== */
typedef struct { int valido, x, y, vis, esp; } CachePos;
static CachePos cache_pos[NUM_SPRITES];
static int cache_pat[NUM_SPRITES];   /* -1 = desconhecido (forca o envio) */
static int ret_slot_atual = -1;      /* slot de retangulo selecionado na UC */
static unsigned char tiles_pausa[MAPA_TILES_X * MAPA_TILES_Y];
static int limpar_tiles_antigos(void);
/* Deslocamento TOTAL, assinado, desde o reset da FPGA (em tiles).
 * O background aplica modulo 40/30, mas rasterizador_poligonos.v acumula
 * o mesmo SCROLL sem modulo para posicionar as cercas da arena.
 * So reduzir por modulo ao consultar um endereco de tile (hw_fundo_pausa). */
static int cam_tx = 0, cam_ty = 0;

static ns_t t_vblank = 0, t_vblank_ant = 0;
static float dt_quadro = 1.0f / 60.0f;
static unsigned contador_quadros = 0;

/* Diagnostico (ativado com a variavel de ambiente BEE_DIAG=1). */
static int diag_ligado = 0;
static unsigned diag_cmds = 0, diag_cmds_max = 0;
static unsigned diag_fora_vblank = 0, diag_quadros_perdidos = 0, diag_total = 0;
static ns_t diag_envio_max = 0;
static ns_t diag_video_inicio;
static unsigned diag_video_ant, diag_video_quadros;

/* Contabiliza um comando enviado ao driver (para o diagnostico). */
#define CONTA_CMD() (diag_cmds++)

/* ====================================================================== */
/* Ciclo de vida                                                           */
/* ====================================================================== */
int hw_iniciar(void) {
    int i;
    /* gpu_init falha com ENODEV/EACCES sem a ponte HPS-FPGA ou sem sudo. */
    if (gpu_init() != 0)
        return util_erro("Inicializar GPU (verifique a ponte e use sudo)");
    mon_iniciar();
    for (i = 0; i < NUM_SPRITES; ++i) {
        cache_pos[i].valido = 0;
        cache_pat[i] = -1; /* padrao desconhecido: o primeiro uso sempre envia */
    }
    ret_slot_atual = -1;
    /* A FPGA conserva tiles editados entre execucoes da aplicacao.
     * Limpa inclusive as placas de titulo de versoes anteriores. */
    if (limpar_tiles_antigos() != 0) {
        int e = errno; mon_encerrar(); gpu_close(); errno = e; return -1;
    }
    diag_ligado = (getenv("BEE_DIAG") != NULL);
    if (diag_ligado) {
        /* Uma escrita de padrao valida, repetida em ID invisivel. Mede
         * chamada + ACK + DONE, sem modificar o estado visual da partida. */
        ns_t soma = 0, max = 0;
        for (i = 0; i < 100; ++i) {
            ns_t t = util_agora_ns(), d;
            if (mon_word(0xC0000000u | PAT_FAVO) != 0 || mon_wait_done() != 0) {
                int e = errno; mon_encerrar(); gpu_close(); errno = e; return util_erro("Benchmark do comando");
            }
            d = util_agora_ns() - t;
            soma += d; if (d > max) max = d;
        }
        fprintf(stderr, "[PBL] opcode C ACK+DONE 100 amostras media=%.3f ms max=%.3f ms\n",
                (double)soma/100e6, (double)max/1e6);
    }
    return 0;
}

void hw_encerrar(void) {
    mon_tela(MON_SAIDA);
    /* Limpeza "melhor esforco": erros aqui sao ignorados de proposito, pois
     * o programa ja esta saindo e nao ha como recuperar. */
    (void)hw_fundo_pausa(0);
    (void)mon_menu(0);
    (void)hw_camera_voltar();
    (void)hw_sprites_esconder_todos();
    (void)hw_poligonos_limpar();
    (void)mon_wait_done();
    mon_encerrar();
    gpu_close();
}

/* ====================================================================== */
/* Sprites                                                                 */
/* ====================================================================== */
int hw_sprite_pos(unsigned id, int x, int y, int visivel, int espelho) {
    CachePos *c;
    if (id >= NUM_SPRITES) { /* protege o vetor e o driver (EINVAL) */
        errno = EINVAL;
        mon_rejeitado("SPRITE_ID");
        return util_erro("ID de sprite invalido");
    }
    c = &cache_pos[id];
    if (!visivel) { /* escondido: posicao canonica evita comandos repetidos */
        x = 0; y = 0; espelho = 0;
    } else {
        x = util_limitar(x, 0, SPRITE_X_MAX);
        y = util_limitar(y, 0, SPRITE_Y_MAX);
    }
    if (c->valido && c->x == x && c->y == y && c->vis == visivel && c->esp == espelho)
        return 0; /* nada mudou: poupa um comando */
    CONTA_CMD();
    if (mon_sprite(id, (unsigned)x, (unsigned)y, (unsigned)visivel,
                        (unsigned)espelho, 1) != 0)
        return util_erro("Enviar sprite");
    c->valido = 1; c->x = x; c->y = y; c->vis = visivel; c->esp = espelho;
    mon_sprite_vis(id, visivel);
    return 0;
}

int hw_sprite_padrao(unsigned id, unsigned padrao) {
    if (id >= NUM_SPRITES || padrao > 63) { /* campo da ISA: 6 bits */
        errno = EINVAL;
        mon_rejeitado("PATTERN_ID");
        return util_erro("Padrao/ID de sprite invalido");
    }
    if (cache_pat[id] == (int)padrao)
        return 0;
    CONTA_CMD();
    /* Opcode C: [31:28]=C, [27:23]=ID, [5:0]=padrao. */
    if (mon_word(0xC0000000u | (id << 23) | padrao) != 0)
        return util_erro("Selecionar padrao de sprite");
    cache_pat[id] = (int)padrao;
    mon_sprite_pat(id, padrao);
    return 0;
}

unsigned hw_sprites_ativos(void) {
    unsigned i,n=0;
    for(i=0;i<NUM_SPRITES;i++)if(cache_pos[i].valido&&cache_pos[i].vis)++n;
    return n;
}

int hw_sprite_esconder(unsigned id) { return hw_sprite_pos(id, 0, 0, 0, 0); }

int hw_sprite_centrado(unsigned id, float cx, float cy, int visivel, int espelho) {
    int x = (int)(cx - SPRITE_TAM / 2.0f + (cx >= 0 ? 0.5f : -0.5f));
    int y = (int)(cy - SPRITE_TAM / 2.0f + (cy >= 0 ? 0.5f : -0.5f));
    /* Sprites nao entram parcialmente: fora da area valida, so esconde. */
    if (x < 0 || x > SPRITE_X_MAX || y < 0 || y > SPRITE_Y_MAX)
        visivel = 0;
    return hw_sprite_pos(id, x, y, visivel, espelho);
}

int hw_sprites_esconder_faixa(unsigned primeiro, unsigned ultimo) {
    unsigned id;
    for (id = primeiro; id <= ultimo && id < NUM_SPRITES; ++id)
        if (hw_sprite_esconder(id) != 0)
            return -1; /* o erro ja foi impresso em hw_sprite_pos */
    return 0;
}

int hw_sprites_esconder_todos(void) {
    unsigned id;
    for (id = 0; id < NUM_SPRITES; ++id) {
        cache_pos[id].valido = 0; /* garante o envio, mesmo apos reset da FPGA */
        if (hw_sprite_esconder(id) != 0)
            return -1;
    }
    return 0;
}

/* ====================================================================== */
/* Poligonos                                                               */
/* ====================================================================== */
int hw_ret(unsigned slot, int x1, int y1, int x2, int y2, unsigned cor) {
    if (slot > 1) { errno = EINVAL; mon_rejeitado("RECT_SLOT"); return util_erro("Slot de retangulo invalido"); }
    /* Mantem dentro da tela e garante cantos diferentes (exigencia do driver). */
    x1 = util_limitar(x1, 0, TELA_LARGURA - 1); x2 = util_limitar(x2, 0, TELA_LARGURA - 1);
    y1 = util_limitar(y1, 0, TELA_ALTURA - 1);  y2 = util_limitar(y2, 0, TELA_ALTURA - 1);
    if (x1 == x2) x2 = (x2 < TELA_LARGURA - 1) ? x2 + 1 : x2 - 1;
    if (y1 == y2) y2 = (y2 < TELA_ALTURA - 1) ? y2 + 1 : y2 - 1;
    if ((int)slot != ret_slot_atual) { /* troca de slot so quando preciso */
        CONTA_CMD();
        if (mon_slot(slot) != 0)
            return util_erro("Selecionar slot de retangulo");
        ret_slot_atual = (int)slot;
    }
    CONTA_CMD();
    if (mon_ret((unsigned)x1, (unsigned)y1, (unsigned)x2, (unsigned)y2, cor) != 0)
        return util_erro("Desenhar retangulo");
    return 0;
}

int hw_ret_limpar(unsigned slot) { return hw_ret(slot, 0, 0, 1, 1, 0); /* cor 0 apaga */ }

int hw_tri(unsigned slot, unsigned margem, unsigned cor, int x1, int y1,
           int x2, int y2, int x3, int y3) {
    int ajuste = margem ? 8 : 0; /* margem codifica vertices com +8 (permite negativos) */
    if (slot > 1) { errno = EINVAL; mon_rejeitado("TRI_SLOT"); return util_erro("Slot de triangulo invalido"); }
    CONTA_CMD();
    if (mon_tri((unsigned)(x1 + ajuste), (unsigned)(y1 + ajuste),
                               (unsigned)(x2 + ajuste), (unsigned)(y2 + ajuste),
                               (unsigned)(x3 + ajuste), (unsigned)(y3 + ajuste),
                               cor, (margem << 1) | slot) != 0)
        return util_erro("Desenhar triangulo");
    return 0;
}

int hw_tri_limpar(unsigned slot) { return hw_tri(slot, 0, 0, 0, 0, 1, 0, 0, 1); }

int hw_quad_por_triangulos(int x1, int y1, int x2, int y2, unsigned cor) {
    /* Diagonal (x2,y1)-(x1,y2): os dois triangulos cobrem o retangulo todo. */
    if (hw_tri(0, 0, cor, x1, y1, x2, y1, x1, y2) != 0) return -1;
    return hw_tri(1, 0, cor, x2, y1, x2, y2, x1, y2);
}

int hw_poligonos_limpar(void) {
    if (hw_tri_limpar(0) != 0 || hw_tri_limpar(1) != 0 ||
        hw_ret_limpar(0) != 0 || hw_ret_limpar(1) != 0)
        return -1;
    return 0;
}

/* ====================================================================== */
/* Modo menu                                                               */
/* ====================================================================== */
int hw_modo_menu(int ligado) {
    CONTA_CMD();
    if (mon_menu(ligado ? 1u : 0u) != 0)
        return util_erro("Alternar modo menu");
    return 0;
}

/* Edita apenas blocos uniformes, e apenas na moldura visivel fora do painel.
 * O hardware conserva o bit tile_editado ate reset; a cor original exata
 * permite restaurar a imagem sem reset e sem degradar o cenario. */
static int tile_escrever(unsigned x, unsigned y, unsigned cor) {
    CONTA_CMD();
    if (mon_word(0x10000000u | (x << 22) | (y << 17) | cor) != 0)
        return util_erro("Alterar tile");
    return 0;
}

int hw_fundo_pausa(int ligado) {
    int x, y, i;
    for (y = 0; y < MAPA_TILES_Y; ++y) for (x = 0; x < MAPA_TILES_X; ++x) {
        int tx = util_mod_pos(x + cam_tx, MAPA_TILES_X);
        int ty = util_mod_pos(y + cam_ty, MAPA_TILES_Y);
        i = ty * MAPA_TILES_X + tx;
        if (ligado) {
            if (x >= 4 && x < 36 && y >= 3 && y < 27) continue;
            if (TILE_ORIGINAL[i] < 0 || tiles_pausa[i]) continue;
            if (tile_escrever(tx, ty, ((x+y)&1) ? 0x25u : 0x48u) != 0) return -1;
            tiles_pausa[i] = 1;
        } else if (tiles_pausa[i]) {
            if (tile_escrever(tx, ty, (unsigned)TILE_ORIGINAL[i]) != 0) return -1;
            tiles_pausa[i] = 0;
        }
    }
    return mon_wait_done();
}

/* Recupera somente tiles originalmente uniformes, sem alterar os detalhes
 * da ROM. Enderecos absolutos: independe da posicao atual da camera. */
static int limpar_tiles_antigos(void) {
    int i;
    for (i = 0; i < MAPA_TILES_X * MAPA_TILES_Y; ++i) {
        if (TILE_ORIGINAL[i] < 0) continue;
        if (tile_escrever((unsigned)(i % MAPA_TILES_X),
                          (unsigned)(i / MAPA_TILES_X),
                          (unsigned)TILE_ORIGINAL[i]) != 0) return -1;
        tiles_pausa[i] = 0;
    }
    return mon_wait_done();
}

/* ====================================================================== */
/* Camera                                                                  */
/* ====================================================================== */
/* Envia SCROLLs de no maximo 15 tiles (limite do campo de 4 bits). */
static int scroll_eixo(int dir_pos, int dir_neg, int tiles, int *camera) {
    while (tiles != 0) {
        int n = tiles > 0 ? tiles : -tiles;
        if (n > 15) n = 15;
        CONTA_CMD();
        if (mon_scroll((unsigned)(tiles > 0 ? dir_pos : dir_neg), (unsigned)n) != 0)
            return util_erro("Enviar SCROLL");
        /* Registra cada bloco aceito, inclusive se o proximo envio falhar. */
        *camera += tiles > 0 ? n : -n;
        tiles += tiles > 0 ? -n : n;
    }
    return 0;
}

int hw_camera_mover(int dx, int dy) {
    if (scroll_eixo(SCR_DIREITA, SCR_ESQUERDA, dx, &cam_tx) != 0) return -1;
    if (scroll_eixo(SCR_BAIXO, SCR_CIMA, dy, &cam_ty) != 0) return -1;
    return 0;
}

int hw_camera_voltar(void) {
    /* Cancela o deslocamento REAL, nao apenas a fase da textura circular.
     * Ex.: +40 tiles em X deixa a textura em zero, mas a cerca em +320 px.
     * Enviar -40 restaura ambos os motores ao centro da arena.
     * PLAY/RESTART chamam esta funcao antes de jogo_reiniciar (cam_x/y=0).
     * O proximo VSYNC dos lacos de tela aplica a camera de desenho. */
    if (hw_camera_mover(-cam_tx, -cam_ty) != 0) return -1;
    if (mon_wait_done() != 0) return util_erro("Centralizar camera (DONE)");
    return 0;
}

/* ====================================================================== */
/* Quadros                                                                 */
/* ====================================================================== */
/* Imprime o resumo de diagnostico a cada ~2 s (somente com BEE_DIAG=1). */
static void diag_relatorio(void) {
    if (!diag_ligado || diag_total < 120)
        return;
    fprintf(stderr,
            "[diag] %u quadros: %u com envios fora do VBlank (pior %.2f ms, "
            "VBlank=1.44 ms), %u quadros perdidos, max %u cmds/quadro\n",
            diag_total, diag_fora_vblank, (double)diag_envio_max / 1e6,
            diag_quadros_perdidos, diag_cmds_max);
    if (diag_video_inicio && t_vblank > diag_video_inicio) {
        if (diag_video_quadros) fprintf(stderr, "[PBL] video=%.2f Hz (contador FPGA)\n",
                (double)diag_video_quadros * 1e9 / (t_vblank - diag_video_inicio));
        else fprintf(stderr, "[PBL] video=N/D (contador nao observado; nominal 59.52 Hz)\n");
    }
    diag_video_inicio = t_vblank;
    diag_video_quadros = 0;
    diag_total = diag_fora_vblank = diag_quadros_perdidos = diag_cmds_max = 0;
    diag_envio_max = 0;
}

int hw_quadro_iniciar(void) {
    ns_t limite;
    ns_t antes = util_agora_ns();

    /* Quadro perdido: o trabalho anterior demorou mais de 1,5 quadro. */
    if (t_vblank_ant != 0 && antes - t_vblank_ant > QUADRO_NS * 3 / 2)
        diag_quadros_perdidos++;

    CONTA_CMD();
    if (mon_vsync() != 0)
        return util_erro("Enviar VSYNC");
    limite = util_agora_ns() + 300000000LL; /* 300 ms sem VBlank = FPGA travada */
    for (;;) {
        uint32_t st = gpu_status();
        if (st & ST_DONE) {
            if (st & ST_ERRO) { /* a UC rejeitou alguma instrucao anterior */
                mon_vsync_fim(st, -1, EPROTO);
                errno = EPROTO;
                return util_erro("FPGA rejeitou uma instrucao");
            }
            mon_vsync_fim(st, 0, 0);
            break;
        }
        if (util_agora_ns() > limite) {
            mon_vsync_fim(st, -1, ETIMEDOUT);
            errno = ETIMEDOUT;
            return util_erro("Aguardar VBlank");
        }
        util_dormir_ate(util_agora_ns() + 50000LL); /* 50 us entre leituras */
    }
    t_vblank = util_agora_ns();
    if (diag_ligado) {
        unsigned q = (gpu_status() >> 6) & 1023u;
        if (diag_video_inicio) diag_video_quadros += (q - diag_video_ant) & 1023u;
        else diag_video_inicio = t_vblank;
        diag_video_ant = q;
    }
    if (t_vblank_ant == 0) {
        dt_quadro = 1.0f / 60.0f;
    } else {
        dt_quadro = (float)(t_vblank - t_vblank_ant) / 1e9f;
        if (dt_quadro > 0.05f) dt_quadro = 0.05f;   /* evita saltos apos travadas */
        if (dt_quadro < 0.001f) dt_quadro = 0.001f;
    }
    t_vblank_ant = t_vblank;
    contador_quadros++;
    diag_cmds = 0;
    return 0;
}

float hw_quadro_dt(void) { return dt_quadro; }
unsigned hw_quadro_contador(void) { return contador_quadros; }
void hw_quadro_zerar_relogio(void) {
    t_vblank_ant = 0;
    diag_video_inicio = 0;
    diag_video_quadros = diag_total = diag_fora_vblank = diag_quadros_perdidos = diag_cmds_max = 0;
    diag_envio_max = 0;
}

void hw_quadro_fim_envios(void) {
    ns_t gasto = util_agora_ns() - t_vblank;
    mon_entrada_quadro(); /* somente no diagnostico opt-in de latencia */
    mon_quadro(); /* todos os lacos (menus, tutorial, pausa, partida e final) */
    mon_atualizar();
    if (!diag_ligado)
        return;
    diag_total++;
    if (gasto > diag_envio_max) diag_envio_max = gasto;
    if (gasto > VBLANK_NS) diag_fora_vblank++;
    if (diag_cmds > diag_cmds_max) diag_cmds_max = diag_cmds;
    diag_relatorio();
}
