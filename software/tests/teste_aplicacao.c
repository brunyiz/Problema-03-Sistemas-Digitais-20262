/* Testes em PC: usa a aplicacao real e um driver simulado, sem MMIO. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../bee_input.c" /* eventos reais de evdev, sem dispositivo fisico */
#include "../bee_menus.c" /* acessa as paginas e as funcoes de layout */
#include "../gpu_driver.h"
#include "../bee_tiles_rom.h"
#include "../bee_jogo.h"
static int vis[32], pat[32], tiles[1200], escritas;
static int scroll_x, scroll_y;
static unsigned ret_cor[2], tri_cor[2], ret_slot;
int gpu_init(void){return 0;}
void gpu_close(void){}
int gpu_wait_done(void){return 0;}
uint32_t gpu_status(void){return ST_DONE;}
int gpu_send_word(uint32_t w){
    unsigned op=w>>28;
    if(op==1){unsigned x=(w>>22)&63,y=(w>>17)&31; assert(x<40&&y<30&&!(w&0x1ff00)); assert(TILE_ORIGINAL[y*40+x]>=0); tiles[y*40+x]=w&255; escritas++;}
    else if(op==12){unsigned id=(w>>23)&31; assert(!(w&0x7fffc0)); pat[id]=w&63;}
    else assert(0);
    return 0;
}
int gpu_menu_mode(unsigned m){assert(m<=1);return 0;}
int gpu_rectangle_slot(unsigned s){assert(s<2);ret_slot=s;return 0;}
int gpu_send_vsync(void){return 0;}
int gpu_send_scroll(unsigned d,unsigned q){assert(d<4&&q>0&&q<16);
    if(d==0)scroll_x+=(int)q; else if(d==1)scroll_x-=(int)q;
    else if(d==2)scroll_y-=(int)q; else scroll_y+=(int)q;
    return 0;
}
int gpu_send_sprite(unsigned id,unsigned x,unsigned y,unsigned v,unsigned e,unsigned t){assert(id<32&&x<=304&&y<=224&&v<=1&&e<=1&&t<=1);vis[id]=v;return 0;}
int gpu_send_triangle_slot(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f,unsigned g,unsigned h){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;assert(g<=255&&h<=3);tri_cor[h&1]=g;return 0;}
int gpu_send_triangle(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f,unsigned g){return gpu_send_triangle_slot(a,b,c,d,e,f,g,0);}
int gpu_send_rectangle(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e){assert(a<=319&&c<=319&&b<=239&&d<=239&&a!=c&&b!=d&&e<=255);ret_cor[ret_slot]=e;return 0;}
static void testar_mapa(void){
    Jogo j; Entrada in={0}; int dx,dy,i;
    jogo_reiniciar(&j,MODO_NORMAL);
    in.d=in.s=1;
    for(i=0;i<1000;i++) jogo_planejar_scroll(&j,&in,&dx,&dy);
    assert(j.cam_x==CAM_LIM_X&&j.cam_y==CAM_LIM_Y&&dx==0&&dy==0);
    in.d=in.s=0;in.a=in.w=1;
    for(i=0;i<1000;i++) jogo_planejar_scroll(&j,&in,&dx,&dy);
    assert(j.cam_x==-CAM_LIM_X&&j.cam_y==-CAM_LIM_Y&&dx==0&&dy==0);
    jogo_reiniciar(&j,MODO_NORMAL);assert(j.cam_x==0&&j.cam_y==0);
}
static void testar_modos(void){
    Jogo j; Entrada in={.arma_pedida=-1}; int m,i,t;
    for(m=0;m<3;m++){
        jogo_reiniciar(&j,(Dificuldade)m);
        assert(j.n_inimigos+j.n_tiros_inimigos+j.n_tiros_jogadora+ID_INIMIGO_BASE==32);
        assert(j.n_inimigos==(m==MODO_NIGHTMARE?16:6));
        assert(j.n_tiros_jogadora==(m==MODO_NIGHTMARE?3:5));
        assert(j.total_onda[T_VERDE]==(m==MODO_LIGHT?2:m==MODO_NORMAL?6:26));
        assert(j.total_onda[T_VESPA]==(m==MODO_NIGHTMARE?5:0));
        assert(j.total_onda[T_VERMELHA]==(m==MODO_NIGHTMARE?3:0));
        assert(tela_jogo_preparar()==0);
        assert(tela_banner(&j)==0);
        /* Progride o banner e dispara a primeira leva sem mover inimigos. */
        j.anuncio_t=0; j.t_gerar=0;
        jogo_atualizar(&j,&in,0.016f,0,0);
        assert(jogo_inimigos_vivos(&j)==(m==MODO_LIGHT?1:m==MODO_NORMAL?3:16));
        assert(tela_banner(&j)==0);
        for(i=0;i<j.n_inimigos;i++){j.inimigos[i].ativo=1;j.inimigos[i].x=30+i*17;j.inimigos[i].y=50;}
        for(i=0;i<j.n_tiros_inimigos;i++){j.tiros_inimigos[i].ativo=1;j.tiros_inimigos[i].x=30+i*17;j.tiros_inimigos[i].y=100;}
        for(i=0;i<j.n_tiros_jogadora;i++){j.tiros[i].ativo=1;j.tiros[i].x=30+i*17;j.tiros[i].y=160;}
        assert(tela_jogo_desenhar(&j,&in)==0);
        for(i=0;i<32;i++)assert(vis[i]);
        for(i=0;i<j.n_inimigos;i++){t=jogo_tipo(&j,i);assert(pat[ID_INIMIGO_BASE+i]==(int)TIPO_PAT_A[t]||pat[ID_INIMIGO_BASE+i]==(int)TIPO_PAT_B[t]);}
        for(i=0;i<j.n_tiros_inimigos;i++)assert(pat[ID_INIMIGO_BASE+j.n_inimigos+i]==(i<j.n_tiros_verdes?PAT_TIRO_VERDE:PAT_TIRO_VERMELHO));
        /* Forca ultima onda e pontuacao com tres digitos, pior caso de IDs. */
        j.onda=5;j.abates=123;j.anuncio_novo=1;j.anuncio_t=2;
        for(t=0;t<N_TIPOS;t++)j.total_onda[t]=99;
        assert(tela_banner(&j)==0);
    }
}
static void testar_tutorial(void){
    unsigned p; int i, n;
    for(p=0;p<sizeof ajuda/sizeof ajuda[0];p++){
        const Pagina *pg=&ajuda[p];
        assert(texto_largura(pg->a,16)<=320&&texto_largura(pg->b,16)<=320&&texto_largura(pg->c,16)<=320);
        assert(desenhar_ajuda((int)p,p==0)==0);
        n=0;for(i=1;i<32;i++)n+=vis[i];
        assert(n<=31&&ret_cor[0]&&ret_cor[1]&&tri_cor[0]&&tri_cor[1]);
    }
    assert(hw_fundo_pausa(0)==0);
}
static void testar_botoes(void){
    int i;unsigned id=1;Entrada in={0};
    assert(preparar(1)==0&&botoes(principal_b,3)==0);
    assert(ret_cor[0]==principal_b[0].cor&&ret_cor[1]==principal_b[2].cor);
    assert(tri_cor[0]==principal_b[1].cor&&tri_cor[1]==principal_b[1].cor);
    assert(botao_desenhar(&principal_b[1],1)==0);
    assert(tri_cor[0]==principal_b[1].hover&&tri_cor[1]==principal_b[1].hover);
    assert(ret_cor[0]==principal_b[0].cor&&ret_cor[1]==principal_b[2].cor);
    assert(preparar(0)==0&&botoes(modos_b,4)==0&&rotulos(modos_b,4,&id)==0);
    for(i=0;i<4;i++){
        const Botao *b=&modos_b[i];
        in.cursor_x=(b->x1+b->x2)/2-8;
        in.cursor_y=(b->texto_y<0?(b->y1+b->y2)/2:b->texto_y+8)-8;
        assert(sobre(b,&in));
    }
    in.cursor_x=20-8;in.cursor_y=172-8;assert(!sobre(&modos_b[2],&in));
    assert(ret_cor[0]==modos_b[0].cor&&ret_cor[1]==modos_b[2].cor&&tri_cor[0]==modos_b[1].cor&&tri_cor[1]==modos_b[1].cor);
    id=1;assert(preparar(0)==0&&botoes(pausa_b,3)==0&&linha("PAUSED",160,36,&id)==0&&rotulos(pausa_b,3,&id)==0&&id<=32);
    assert(ret_cor[0]==pausa_b[0].cor&&ret_cor[1]==pausa_b[2].cor&&tri_cor[0]==pausa_b[1].cor&&tri_cor[1]==pausa_b[1].cor);
}
static void testar_tiles(void){
    int i;
    for(i=0;i<1200;i++)tiles[i]=TILE_ORIGINAL[i];
    assert(hw_camera_mover(-CAM_LIM_X,CAM_LIM_Y)==0);
    assert(scroll_x==-CAM_LIM_X&&scroll_y==CAM_LIM_Y);
    assert(hw_fundo_pausa(1)==0&&escritas>0);
    assert(hw_fundo_pausa(0)==0);
    for(i=0;i<1200;i++)assert(tiles[i]==TILE_ORIGINAL[i]);
    assert(hw_camera_voltar()==0);
    assert(scroll_x==0&&scroll_y==0);
}
static void testar_entrada(void){
    Entrada in; struct input_event ev={0};
    in_iniciar(&in); ev.type=EV_KEY; ev.code=BTN_RIGHT;ev.value=1;
    tratar_evento(&in,&ev);assert(in.clique_dir);in_zerar_pulsos(&in);
    tratar_evento(&in,&ev);assert(!in.clique_dir);ev.value=0;tratar_evento(&in,&ev);
    ev.value=1;tratar_evento(&in,&ev);assert(in.clique_dir);
    in_zerar_pulsos(&in);ev.code=KEY_D;tratar_evento(&in,&ev);assert(in.pagina_proxima);
    in_zerar_pulsos(&in);ev.value=2;tratar_evento(&in,&ev);assert(!in.pagina_proxima);
    ev.value=0;tratar_evento(&in,&ev);ev.value=1;tratar_evento(&in,&ev);assert(in.pagina_proxima);
    ev.code=KEY_A;tratar_evento(&in,&ev);assert(in.pagina_anterior);
    ev.code=KEY_P;tratar_evento(&in,&ev);assert(in.pedido_pausa);in_zerar_pulsos(&in);
    ev.value=2;tratar_evento(&in,&ev);assert(!in.pedido_pausa);
}
static void testar_agrupamento(void){
    Jogo j;Entrada in={.arma_pedida=-1};int i;
    jogo_reiniciar(&j,MODO_NORMAL);j.anuncio_t=0;j.t_gerar=100;
    for(i=0;i<3;i++){j.inimigos[i].ativo=1;j.inimigos[i].vida=2;j.inimigos[i].x=202+i*5;j.inimigos[i].y=124;}
    j.tiros[0].ativo=1;j.tiros[0].arma=ARMA_ESTRELA;j.tiros[0].x=204;j.tiros[0].y=124;
    jogo_atualizar(&j,&in,0,0,0);assert(j.abates==3&&jogo_inimigos_vivos(&j)==0);
}
int main(void){assert(hw_iniciar()==0);testar_entrada();testar_agrupamento();testar_mapa();testar_modos();testar_tutorial();testar_botoes();testar_tiles();hw_encerrar();puts("OK: limites, modos, 32 IDs, banners, tutorial e restauracao de tiles");return 0;}
