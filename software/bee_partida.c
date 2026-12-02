#include "bee_partida.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "bee_config.h"
#include "bee_gpu.h"
#include "bee_jogo.h"
#include "bee_monitor.h"
#include "bee_menus.h"
#include "bee_tela.h"
#include "bee_util.h"

/* Medicoes da aplicacao: periodo real, CPU do processo e tempo do
 * polling ate o ultimo envio. Nao confundir com latencia fisica VGA. */
static ns_t cpu_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return (ns_t)t.tv_sec * 1000000000LL + t.tv_nsec;
}
static Jogo jg; /* estado da partida (grande demais para a pilha) */

/* Prepara GPU e estado para comecar (ou recomecar) a partida. */
static int comecar(Entrada *in, Dificuldade modo) {
    if (hw_camera_voltar() != 0) return -1;
    jogo_reiniciar(&jg, modo);
    in->arma_pedida = -1;
    if (tela_jogo_preparar() != 0) return -1;
    if (tela_barra_energia(&jg, 1) != 0) return -1;
    hw_quadro_zerar_relogio();
    in_bloquear_disparo(in);   /* o clique do PLAY nao vira tiro */
    in->clique_dir = in->pedido_pausa = 0;
    return 0;
}

/* Volta da pausa: refaz modo, poligonos e deixa o desenho repor os sprites. */
static int retomar(Entrada *in) {
    if (tela_jogo_preparar() != 0) return -1;
    if (tela_barra_energia(&jg, 1) != 0) return -1;
    if (jg.anuncio_t > 0.0f) jg.anuncio_novo = 1; /* banner reaparece */
    jg.estrela_suja = 1;
    hw_quadro_zerar_relogio();
    in_bloquear_disparo(in);
    in->clique_dir = in->pedido_pausa = 0;
    return 0;
}

static FimPartida executar(Entrada *in, Dificuldade modo, int *pontos) {
    EstadoPartida fim;
    int dx, dy;
    int medir = getenv("BEE_DIAG") != NULL;
    unsigned atualizacoes = 0;
    ns_t janela = 0, cpu_inicio = 0, pior = 0;

    mon_partida_inicio();
    if (comecar(in, modo) != 0) return FIM_ERRO; /* erro de GPU ja impresso */

    *pontos = 0;
    mon_estado_jogo(&jg);
    janela = util_agora_ns(); cpu_inicio = cpu_ns();
    while (g_executar) {
        ns_t inicio_entrada;
        int mx=in->cursor_x, my=in->cursor_y;
        unsigned tiros_antes=jg.disparos_jogadora, efeitos=0;
        int arma_antes=jg.arma_sel;
        if (hw_quadro_iniciar() != 0) return FIM_ERRO;
        inicio_entrada = util_agora_ns();
        if (in_drenar(in) != 0) return FIM_ERRO;

        if (in->clique_dir || in->pedido_pausa) { /* ---- pausa ---- */
            ResultadoPausa p;
            /* A decisao ja ocorreu; o primeiro quadro da pausa fecha a amostra. */
            mon_entrada_processada((in->clique_dir?LAT_BIT(LAT_DIR):0)|
                (in->pedido_pausa?(LAT_BIT(LAT_P)|LAT_BIT(LAT_ESC)):0));
            in_zerar_pulsos(in);
            mon_partida_pausa();
            p = menu_pausa(in);
            if (p == PAUSA_ERRO) return FIM_ERRO;
            if (p == PAUSA_MENU) return FIM_ABANDONO;
            if (p == PAUSA_REINICIAR) {
                mon_partida_inicio();
                if (comecar(in, modo) != 0) return FIM_ERRO;
                *pontos = 0;
                mon_estado_jogo(&jg);
            } else {
                mon_partida_retomar();
                if (retomar(in) != 0) return FIM_ERRO;
            }
            janela = util_agora_ns(); cpu_inicio = cpu_ns(); atualizacoes = 0; pior = 0;
            continue;
        }

        /* 1) toda a logica primeiro (so CPU, sem tocar a GPU) */
        jogo_planejar_scroll(&jg, in, &dx, &dy);
        jogo_atualizar(&jg, in, hw_quadro_dt(), dx, dy);
        *pontos = jg.pontos;
        mon_estado_jogo(&jg);
        fim = jogo_estado(&jg);
        if (fim == PARTIDA_DERROTA || fim == PARTIDA_VITORIA) {
            mon_entrada_processada(0);
            return fim==PARTIDA_DERROTA?FIM_DERROTA:FIM_VITORIA;
        }
        if(dx<0)efeitos|=LAT_BIT(LAT_A);
        if(dx>0)efeitos|=LAT_BIT(LAT_D);
        if(dy<0)efeitos|=LAT_BIT(LAT_W);
        if(dy>0)efeitos|=LAT_BIT(LAT_S);
        if(mx!=in->cursor_x||my!=in->cursor_y)efeitos|=LAT_BIT(LAT_MIRA);
        if(tiros_antes!=jg.disparos_jogadora)efeitos|=LAT_BIT(LAT_ESQ);
        if(arma_antes!=jg.arma_sel)efeitos|=LAT_BIT(LAT_ARMA1+jg.arma_sel);
        mon_entrada_processada_partida(efeitos,
            (in->w?LAT_BIT(LAT_W):0)|(in->a?LAT_BIT(LAT_A):0)|
            (in->s?LAT_BIT(LAT_S):0)|(in->d?LAT_BIT(LAT_D):0));

        /* 2) rajada de comandos logo apos o VBlank: scroll PRIMEIRO e, em
         * seguida, todos os sprites, para fundo e personagens se moverem
         * juntos (antes o scroll ia no meio e a tela "tremia"). */
        if ((dx != 0 || dy != 0) && hw_camera_mover(dx, dy) != 0) return FIM_ERRO;
        if (tela_jogo_desenhar(&jg, in) != 0) return FIM_ERRO;
        if (tela_estrela(&jg) != 0) return FIM_ERRO;
        if (tela_banner(&jg) != 0) return FIM_ERRO;
        if (tela_barra_energia(&jg, 0) != 0) return FIM_ERRO;
        hw_quadro_fim_envios();
        if (medir) {
            ns_t agora = util_agora_ns(), gasto = agora - inicio_entrada;
            ++atualizacoes;
            if (gasto > pior) pior = gasto;
            if (agora - janela >= 2000000000LL) {
                double seg = (double)(agora - janela) / 1e9;
                fprintf(stderr, "[PBL] modo=%d logica=%.2f Hz CPU=%.1f%% polling-ultimo-envio max=%.3f ms\n",
                        modo, atualizacoes / seg, 100.0 * (double)(cpu_ns()-cpu_inicio)/(agora-janela), (double)pior/1e6);
                janela = agora; cpu_inicio = cpu_ns(); atualizacoes = 0; pior = 0;
            }
        }
    }
    return FIM_ABANDONO; /* Ctrl+C */
}

FimPartida partida_executar(Entrada *in, Dificuldade modo, int *pontos) {
    FimPartida fim = executar(in, modo, pontos);
    mon_partida_fim();
    return fim;
}
