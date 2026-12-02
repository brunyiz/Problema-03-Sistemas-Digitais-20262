/* Monitor da aplicacao. Nao acessa MMIO: usa exclusivamente gpu_driver.h. */
#ifndef BEE_MONITOR_H
#define BEE_MONITOR_H
#include <stdint.h>
#include "bee_jogo.h"
/* Apenas telemetria da aplicacao. Nenhuma escrita na GPU. */
void mon_partida_inicio(void);
void mon_partida_pausa(void);
void mon_partida_retomar(void);
void mon_partida_fim(void);
void mon_estado_jogo(const Jogo *j);
void mon_quadro(void);
/* Telas da aplicacao (nao confundir com estados da UC da FPGA). */
typedef enum { MON_INICIO, MON_MENU, MON_MODE, MON_TUTORIAL, MON_PARTIDA,
               MON_PAUSA, MON_FINAL, MON_SAIDA } MonTela;
void mon_tela(MonTela tela);
/* Chamados somente apos sucesso da API; sao atributos comandados, nao readback. */
void mon_sprite_vis(unsigned id, int visivel);
void mon_sprite_pat(unsigned id, unsigned padrao);
void mon_iniciar(void);
void mon_encerrar(void);
void mon_atualizar(void);
int mon_word(uint32_t w);
int mon_menu(unsigned m);
int mon_slot(unsigned s);
int mon_scroll(unsigned d, unsigned q);
int mon_sprite(unsigned id,unsigned x,unsigned y,unsigned v,unsigned e,unsigned t);
int mon_ret(unsigned x1,unsigned y1,unsigned x2,unsigned y2,unsigned c);
int mon_tri(unsigned x1,unsigned y1,unsigned x2,unsigned y2,unsigned x3,unsigned y3,unsigned c,unsigned f);
int mon_vsync(void);
void mon_vsync_fim(uint32_t status,int rc,int erro);
int mon_wait_done(void);
void mon_rejeitado(const char *descricao);

/* Diagnostico opt-in de entrada. Tempos em CLOCK_MONOTONIC (ns).
 * T0 = evento evdev; T1 = leitura; T2 = decisao da logica;
 * T3 = fim dos envios; T4 = DONE observado do quadro, nao do pixel VGA. */
typedef enum {
    LAT_W, LAT_A, LAT_S, LAT_D, LAT_MIRA, LAT_ESQ, LAT_DIR,
    LAT_P, LAT_ESC, LAT_ARMA1, LAT_ARMA2, LAT_ARMA3, LAT_ARMA4, LAT_N
} LatEvento;
#define LAT_BIT(e) (1u << (e))
int mon_entrada_ativa(void);
void mon_entrada_relogios(int mouse_ok, int teclado_ok);
void mon_entrada_evento(LatEvento evento, int64_t t0, int64_t t1);
void mon_entrada_perdida(void);
/* efeitos: bits das entradas que realmente provocaram uma acao na logica.
 * Armas selecionadas sao logica somente (nao ha indicador grafico de arma). */
void mon_entrada_processada(unsigned efeitos);
/* WASD mantido pode aguardar o proximo passo de scroll (ate 500 ms). */
void mon_entrada_processada_partida(unsigned efeitos, unsigned teclas_mantidas);
void mon_entrada_quadro(void);
#endif
