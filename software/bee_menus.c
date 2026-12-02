#include "bee_menus.h"
#include <stdio.h>
#include "bee_gpu.h"
#include "bee_monitor.h"
#include "bee_tela.h"
#include "bee_texto.h"
#include "bee_util.h"

/* Quatro slots fisicos: dois retangulos e dois triangulos. Cada botao
 * tem cor propria; hover altera SOMENTE sua cor, nunca apaga os demais. */
typedef enum { RET0, RET1, QUAD, TRI0_BAIXO, TRI1_CIMA, TRI0_ESQ, TRI1_DIR, TEXTO } Forma;
typedef struct {
    int x1,y1,x2,y2; const char *texto;
    Forma forma; unsigned cor, hover;
    int texto_y; /* -1 = centro vertical */
} Botao;
static void vertices(const Botao *b,int *x,int *y) {
    int cx=(b->x1+b->x2)/2, cy=(b->y1+b->y2)/2;
    switch(b->forma) {
    case TRI0_BAIXO: x[0]=b->x1;y[0]=b->y1;x[1]=b->x2;y[1]=b->y1;x[2]=cx;y[2]=b->y2;break;
    case TRI1_CIMA: x[0]=b->x1;y[0]=b->y2;x[1]=b->x2;y[1]=b->y2;x[2]=cx;y[2]=b->y1;break;
    case TRI0_ESQ: x[0]=b->x1;y[0]=cy;x[1]=b->x2;y[1]=b->y1;x[2]=b->x2;y[2]=b->y2;break;
    default: x[0]=b->x2;y[0]=cy;x[1]=b->x1;y[1]=b->y1;x[2]=b->x1;y[2]=b->y2;break;
    }
}
static int sobre(const Botao *b,const Entrada *in) {
    int x=in->cursor_x+8,y=in->cursor_y+8;
    if(x<b->x1||x>b->x2||y<b->y1||y>b->y2) return 0;
    if(b->forma>=TRI0_BAIXO && b->forma<=TRI1_DIR) {
        int vx[3],vy[3],i,pos=0,neg=0;
        vertices(b,vx,vy);
        for(i=0;i<3;i++) {
            int j=(i+1)%3, a=(vx[j]-vx[i])*(y-vy[i])-(vy[j]-vy[i])*(x-vx[i]);
            pos|=a>0; neg|=a<0;
        }
        return !(pos&&neg);
    }
    return 1;
}
static int botao_desenhar(const Botao *b,int destaque) {
    unsigned cor=destaque?b->hover:b->cor;
    int x[3],y[3];
    if(b->forma==RET0||b->forma==RET1) return hw_ret((unsigned)b->forma,b->x1,b->y1,b->x2,b->y2,cor);
    if(b->forma==QUAD) return hw_quad_por_triangulos(b->x1,b->y1,b->x2,b->y2,cor);
    if(b->forma==TEXTO) {
        /* BACK e uma acao de navegacao, com favos no hover. Nao consome
         * poligonos, nem escreve tiles. Os rotulos do MODE usam IDs 1..28. */
        if(!destaque) return hw_sprites_esconder_faixa(29,30);
        if(hw_sprite_padrao(29,PAT_FAVO)!=0||hw_sprite_padrao(30,PAT_FAVO)!=0) return -1;
        if(hw_sprite_pos(29,b->x1+5,(b->y1+b->y2+1)/2-8,1,0)!=0) return -1;
        return hw_sprite_pos(30,b->x2-20,(b->y1+b->y2+1)/2-8,1,0);
    }
    vertices(b,x,y);
    return hw_tri(b->forma==TRI0_BAIXO||b->forma==TRI0_ESQ?0:1,0,cor,x[0],y[0],x[1],y[1],x[2],y[2]);
}
static int linha(const char *s,int cx,int y,unsigned *id) {
    int n;
    if(!s||!*s) return 0;
    n=texto_centrado(s,cx,y,16,*id,NUM_SPRITES-1);
    if(n<0) return -1;
    *id+=(unsigned)n;
    return 0;
}
static int preparar(int menu) {
    if(hw_fundo_pausa(0)!=0||hw_modo_menu(menu)!=0||hw_sprites_esconder_todos()!=0||hw_poligonos_limpar()!=0) return -1;
    return 0;
}
static int rotulos(const Botao *b,int n,unsigned *id) {
    int i;
    for(i=0;i<n;i++) if(linha(b[i].texto,(b[i].x1+b[i].x2)/2,
        b[i].texto_y<0?(b[i].y1+b[i].y2+1)/2-8:b[i].texto_y,id)!=0) return -1;
    return 0;
}
static int botoes(const Botao *b,int n) {
    int i; for(i=0;i<n;i++) if(botao_desenhar(&b[i],0)!=0) return -1;
    return 0;
}
/* -2 voltar; -1 erro; -3/-4 paginas. Hover nao consome slot extra. */
static int interagir(Entrada *in,const Botao *b,int n,int voltar,int paginas) {
    int ant=-1,i,h;
    ns_t inicio=util_agora_ns();
    /* O corpo da nova tela ja foi enviado; fecha a medicao da transicao. */
    mon_entrada_quadro();
    in_zerar_pulsos(in);
    hw_quadro_zerar_relogio();
    while(g_executar) {
        int mx=in->cursor_x,my=in->cursor_y;
        if(hw_quadro_iniciar()!=0||in_drenar(in)!=0) return -1;
        h=-1;
        for(i=0;i<n;i++) if(sobre(&b[i],in)) { h=i;break; }
        if(paginas&&in->pagina_anterior) {mon_entrada_processada(LAT_BIT(LAT_A));return -3;}
        if(paginas&&in->pagina_proxima) {mon_entrada_processada(LAT_BIT(LAT_D));return -4;}
        if(util_agora_ns()-inicio>=GRACA_CLIQUE_NS) {
            if(voltar&&(in->clique_dir||in->pedido_pausa)) {
                mon_entrada_processada((in->clique_dir?LAT_BIT(LAT_DIR):0)|
                    (in->pedido_pausa?(LAT_BIT(LAT_P)|LAT_BIT(LAT_ESC)):0));return -2;
            }
            if(h>=0&&in->clique_esq) {mon_entrada_processada(LAT_BIT(LAT_ESQ));return h;}
        }
        mon_entrada_processada(mx!=in->cursor_x||my!=in->cursor_y?LAT_BIT(LAT_MIRA):0);
        in_zerar_pulsos(in);
        if(tela_cursor(in,0)!=0) return -1;
        if(h!=ant) {
            if(ant>=0&&botao_desenhar(&b[ant],0)!=0) return -1;
            if(h>=0&&botao_desenhar(&b[h],1)!=0) return -1;
            ant=h;
        }
        hw_quadro_fim_envios();
    }
    return -1;
}

/* Uma unidade de HP = meio coracao. Cada pagina usa <=31 IDs + cursor. */
typedef struct { const char *a,*b,*c; int icone; } Pagina;
static const Pagina ajuda[]={
    {"HOW TO PLAY","SURVIVE 5 WAVES","",PAT_ABELHA_A},
    {"WASD TO MOVE","MOUSE TO AIM","",PAT_MIRA},
    {"LEFT CLICK","TO FIRE","",PAT_TIRO_NORMAL},
    {"RIGHT CLICK","P OR ESC TO PAUSE","",-1},
    {"5 HEARTS","10 HP","HALF HEART HP",-1},
    {"GREEN BEE","HP 2","SHOT DAMAGE 1",PAT_VERDE_A},
    {"WASP","HP 6","CONTACT ONLY",PAT_VESPA_A},
    {"RED BEE","HP 12","HOMING DMG 2",PAT_VERMELHA_A},
    {"ALL ENEMIES","CONTACT DMG 1","",-1},
    {"KEY 1 NORMAL","DAMAGE 2","COST 8",PAT_TIRO_NORMAL},
    {"KEY 2 RAPID","DMG 1 COST 4","",PAT_TIRO_RAJADA},
    {"RAPID FIRE","HOLD LEFT CLICK","",PAT_TIRO_RAJADA},
    {"KEY 3 STAR","DMG 6 COST 90","",PAT_TIRO_ESTRELA},
    {"STAR BLAST","ALL TYPES","ONCE",PAT_TIRO_ESTRELA},
    {"KEY 4 STRONG","DMG 4 COST 16","",PAT_TIRO_FORTE},
    {"ENERGY 100","STOP TO REFILL","",PAT_RAIO_CHEIO},
    {"SCORE TOP RIGHT","MIN SCORE 0","",-1},
    {"GREEN BEE","1 POINT","",PAT_VERDE_A},
    {"WASP 5 POINTS","FASTEST","",PAT_VESPA_A},
    {"RED BEE","10 POINTS","",PAT_VERMELHA_A},
    {"WHEN HIT","LOSE 1 POINT","",-1},
    {"LIGHT","FEWER FOES","SAME RULES",-1},
    {"NORMAL","5 WAVES","BASE RULES",-1},
    {"NORMAL","FULL HP","BASE SPEED",-1},
    {"NIGHTMARE","BIG HORDES","",-1},
    {"NIGHTMARE","SPAWN 2 S","OPEN GAP",-1},
    {"MAP 3 BY 3","STAY INSIDE","",-1},
    {"HEALTH BOOST","HEAL 2 HP","",PAT_CORACAO_CHEIO},
    {"HEALTH BOOST","MAX 10 HP","",PAT_CORACAO_CHEIO},
    {"INFINITY ENERGY","NO COST 5 S","",PAT_RAIO_CHEIO},
    {"BLUE BAR","NO ENERGY COST","",PAT_RAIO_CHEIO},
    {"DROPS","TOUCH TO PICK UP","",PAT_CORACAO_CHEIO},
    {"DROPS","LAST 10 S","BLINK 3 S",-1},
    {"DROPS","AFTER A KILL","",PAT_VERDE_A},
    {"GREEN DROP","HP 8 EN 4","PERCENT",-1},
    {"WASP DROP","HP 12 EN 8","PERCENT",-1},
    {"RED DROP","HP 18 EN 12","PERCENT",-1}
};
static const Botao ajuda_b[]={
    {8,153,64,191,"",TRI0_ESQ,0x2B,0x57,-1},
    {255,153,311,191,"",TRI1_DIR,0x2B,0x57,-1},
    {104,200,215,231,"BACK",RET1,0x64,0xD0,-1}
};
static int desenhar_ajuda(int p,int nova_tela) {
    unsigned id=1;
    char num[12];
    const Pagina *pg=&ajuda[p];
    if(nova_tela) {
        if(preparar(0)!=0||hw_ret(0,4,52,315,148,0x25)!=0) return -1;
    } else if(hw_sprites_esconder_faixa(1,NUM_SPRITES-1)!=0) return -1;
    if(botoes(ajuda_b,3)!=0) return -1;
    if(linha(pg->a,160,20,&id)!=0||linha(pg->b,160,61,&id)!=0||linha(pg->c,160,93,&id)!=0) return -1;
    if(pg->icone>=0) {
        if(hw_sprite_padrao(id,(unsigned)pg->icone)!=0||hw_sprite_pos(id,152,125,1,0)!=0) return -1;
        id++;
    }
    snprintf(num,sizeof num,"%d",p+1);
    if(linha("A",48,164,&id)!=0||linha(num,160,164,&id)!=0||linha("D",272,164,&id)!=0||rotulos(&ajuda_b[2],1,&id)!=0) return -1;
    return 0;
}
static int tutorial(Entrada *in) {
    int p=0,r,n=(int)(sizeof ajuda/sizeof ajuda[0]),nova_tela=1;
    mon_tela(MON_TUTORIAL);
    while(g_executar) {
        if(desenhar_ajuda(p,nova_tela)!=0) return -1;
        nova_tela=0;
        r=interagir(in,ajuda_b,3,1,1);
        if(r==2||r==-2) return hw_fundo_pausa(0);
        if(r==0||r==-3) p=(p+n-1)%n;
        else if(r==1||r==-4) p=(p+1)%n;
        else return -1;
    }
    return -1;
}
static const Botao modos_b[]={
    /* Tres retangulos do mesmo tamanho; NORMAL usa os dois triangulos. */
    {48,48,271,83,"LIGHT",RET0,0x10,0x1C,-1},
    {48,93,271,128,"NORMAL",QUAD,0x2B,0x57,-1},
    {48,138,271,173,"NIGHTMARE",RET1,0xA4,0xE9,-1},
    {96,188,223,224,"BACK",TEXTO,0,0,-1}
};
static int dificuldades(Entrada *in,Dificuldade *modo) {
    unsigned id=1; int r;
    mon_tela(MON_MODE);
    if(preparar(0)!=0||linha("MODE",160,20,&id)!=0||botoes(modos_b,4)!=0||rotulos(modos_b,4,&id)!=0) return -1;
    r=interagir(in,modos_b,4,1,0);
    if(hw_fundo_pausa(0)!=0) return -1;
    if(r==3||r==-2) return 0;
    if(r<0) return -1;
    *modo=(Dificuldade)r;
    return 1;
}
static const Botao principal_b[]={
    {8,176,111,231,"PLAY",RET0,0x10,0x1C,-1},
    {116,176,211,231,"",QUAD,0x2B,0x57,-1},
    {216,176,311,231,"EXIT",RET1,0xA0,0xE4,-1}
};
ResultadoMenu menu_principal(Entrada *in,Dificuldade *modo) {
    while(g_executar) {
        unsigned id=1; int r;
        mon_tela(MON_MENU);
        /* Modo menu usa o logo da ROM, que ignora as escritas TILE. */
        if(preparar(1)!=0||botoes(principal_b,3)!=0||rotulos(principal_b,3,&id)!=0||
           linha("HOW TO",164,182,&id)!=0||linha("PLAY",164,204,&id)!=0) return MENU_ERRO;
        r=interagir(in,principal_b,3,0,0);
        if(r==2) return MENU_SAIR;
        if(r==1) { if(tutorial(in)!=0) return MENU_ERRO; }
        else if(r==0) { r=dificuldades(in,modo);if(r<0)return MENU_ERRO;if(r>0)return MENU_JOGAR; }
        else return MENU_ERRO;
    }
    return MENU_ERRO;
}
static const Botao pausa_b[]={
    {40,72,279,103,"RESUME",RET0,0x10,0x1C,-1},
    {40,114,279,145,"RESTART",QUAD,0x88,0xD0,-1},
    {40,156,279,187,"RETURN TO MENU",RET1,0xA0,0xE4,-1}
};
ResultadoPausa menu_pausa(Entrada *in) {
    unsigned id=1;int r;
    mon_tela(MON_PAUSA);
    if(preparar(0)!=0||hw_fundo_pausa(1)!=0||
       linha("PAUSED",160,36,&id)!=0||botoes(pausa_b,3)!=0||rotulos(pausa_b,3,&id)!=0) {
        (void)hw_fundo_pausa(0);return PAUSA_ERRO;
    }
    r=interagir(in,pausa_b,3,1,0);
    if(hw_fundo_pausa(0)!=0) return PAUSA_ERRO;
    in_zerar_pulsos(in);
    if(r==0||r==-2)return PAUSA_RETOMAR;
    if(r==1)return PAUSA_REINICIAR;
    if(r==2)return PAUSA_MENU;
    return PAUSA_ERRO;
}
int tela_final(Entrada *in,int vitoria,int pontos) {
    const Botao b={100,180,219,218,"BACK",RET1,0x64,0xD0,-1};
    unsigned id=1;char score[24];int r;
    mon_tela(MON_FINAL);
    snprintf(score,sizeof score,"SCORE %d",pontos);
    if(preparar(0)!=0||hw_ret(0,32,100,287,144,0x25)!=0||
       linha(vitoria?"VICTORY!":"GAME OVER",160,64,&id)!=0||linha(score,160,112,&id)!=0||
       botoes(&b,1)!=0||rotulos(&b,1,&id)!=0)return -1;
    r=interagir(in,&b,1,1,0);
    if(hw_fundo_pausa(0)!=0)return -1;
    return r==-1?-1:0;
}
