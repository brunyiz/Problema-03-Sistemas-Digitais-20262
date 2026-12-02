/* gpu_driver.h - prototipos das funcoes de gpu_driver_arm.S (Assembly ARM).
 * As funcoes de comando e inicializacao devolvem 0 em sucesso e -1 em erro.
 * gpu_status devolve a palavra STATUS e gpu_close nao devolve valor.
 * Nas falhas de comando, errno e preenchido
 * (EINVAL argumento invalido, ENODEV FPGA ausente, ETIMEDOUT, EPROTO). */
#ifndef GPU_DRIVER_H
#define GPU_DRIVER_H
#include <stdint.h>

int gpu_init(void);
void gpu_close(void);
int gpu_wait_done(void);
uint32_t gpu_status(void);
int gpu_send_word(uint32_t palavra);          /* palavra crua da ISA */
int gpu_menu_mode(unsigned menu);             /* opcode A */
int gpu_rectangle_slot(unsigned slot);        /* opcode B */
int gpu_send_vsync(void);
int gpu_send_scroll(unsigned direcao, unsigned quantidade);
/* Coordenadas de tile: x 0..39, y 0..29; cor RGB332 0..255. */
int gpu_send_tile(unsigned x, unsigned y, unsigned cor);
int gpu_send_sprite(unsigned id, unsigned x, unsigned y, unsigned visivel,
                    unsigned espelho, unsigned transparente);
int gpu_send_triangle(unsigned x1, unsigned y1, unsigned x2, unsigned y2,
                      unsigned x3, unsigned y3, unsigned cor);
/* flags: bit0 = slot do triangulo (0/1); bit1 = margem (+8 nas coordenadas). */
int gpu_send_triangle_slot(unsigned x1, unsigned y1, unsigned x2, unsigned y2,
                           unsigned x3, unsigned y3, unsigned cor,
                           unsigned flags);
int gpu_send_rectangle(unsigned x1, unsigned y1, unsigned x2, unsigned y2,
                       unsigned cor);
#endif
