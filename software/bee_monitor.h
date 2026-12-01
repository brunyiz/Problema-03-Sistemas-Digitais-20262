/* Monitor da aplicacao. Nao acessa MMIO: usa exclusivamente gpu_driver.h. */
#ifndef BEE_MONITOR_H
#define BEE_MONITOR_H
#include <stdint.h>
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
#endif
