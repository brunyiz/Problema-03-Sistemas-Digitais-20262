/* Teste host sem MMIO. O mock representa ACK toggle e DONE/ERRO. */
#include "../bee_monitor.h"
#include "../gpu_driver.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static uint32_t st=0x47500014u, words[32];
static unsigned sent, waits, rect_calls, tri_calls;
static int pending, reject;
uint32_t gpu_status(void){return st;}
int gpu_send_word(uint32_t w){assert(sent<32);words[sent++]=w;st^=1;st&=~2u;if(pending)st=(st&~16u)|8u;else st=(st&~8u)|16u;if(reject)st|=2;return 0;}
int gpu_wait_done(void){++waits;st=(st&~8u)|16u;if(st&2){errno=EPROTO;return -1;}return 0;}
int gpu_menu_mode(unsigned m){if(m>1){errno=EINVAL;return -1;}return gpu_send_word(0xA0000000u|m);}
int gpu_rectangle_slot(unsigned s){return gpu_send_word(0xB0000000u|s);}
int gpu_send_scroll(unsigned d,unsigned q){return gpu_send_word(0x60000000u|(d<<26)|(q<<22));}
int gpu_send_sprite(unsigned id,unsigned x,unsigned y,unsigned v,unsigned e,unsigned t){return gpu_send_word(0x20000000u|(id<<23)|(x<<14)|(y<<6)|(v<<5)|(e<<3)|(t<<2));}
int gpu_send_vsync(void){return gpu_send_word(0x50000000u);}
int gpu_send_rectangle(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e){(void)a;(void)b;(void)c;(void)d;(void)e;++rect_calls;return 0;}
int gpu_send_triangle_slot(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f,unsigned g,unsigned h){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;++tri_calls;return 0;}
int main(void){
    setenv("BEE_MONITOR","normal",1);unsetenv("BEE_TRACE_CSV");mon_iniciar();
    assert(mon_sprite(7,10,20,1,3,1)==0&&words[0]==(0x20000000u|(7u<<23)|(10u<<14)|(20u<<6)|0x3cu));
    assert(mon_ret(10,20,30,40,0xE0)==0&&rect_calls==1&&sent==1);
    assert(mon_tri(10,20,30,40,50,60,0xE0,3)==0&&tri_calls==1&&sent==1);
    pending=1;assert(mon_vsync()==0);st=(st&~8u)|16u;mon_vsync_fim(st,0,0);
    assert(waits==0);assert(mon_menu(2)==-1&&errno==EINVAL);mon_encerrar();
    char path[]="/tmp/bee-csv-XXXXXX", line[1024];int fd=mkstemp(path),found=0;FILE *fp;
    assert(fd>=0);close(fd);setenv("BEE_TRACE_CSV",path,1);
    setenv("BEE_MONITOR","serial",1);mon_iniciar();pending=0;sent=waits=0;
    assert(mon_ret(10,20,30,40,0xE0)==0&&sent==2&&waits==2&&rect_calls==1);
    assert(words[0]==0x301429C0u&&words[1]==0x343C5000u);
    assert(mon_tri(10,20,30,40,50,60,0xE0,3)==0&&sent==5&&waits==5&&tri_calls==1);
    assert(words[2]==0x401429C0u&&words[3]==0x443C5000u&&words[4]==0x48647803u);
    reject=1;assert(mon_word(0xF0000000u)==-1&&errno==EPROTO&&sent==6&&waits==6);
    mon_encerrar();fp=fopen(path,"r");assert(fp);while(fgets(line,sizeof line,fp))if(strstr(line,"F0000000")&&strstr(line,"INVALIDA FPGA"))found=1;
    fclose(fp);unlink(path);assert(found);puts("OK: monitor normal sem barreiras extras; serial por palavra; EINVAL/EPROTO; VSYNC; CSV.");return 0;
}
