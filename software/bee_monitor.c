#include "bee_monitor.h"
#include "bee_util.h"
#include "gpu_driver.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ACK 1u
#define ERRO 2u
#define READY 4u
#define BUSY 8u
#define DONE 16u
#define NREC 10u
#define OK_STATUS(s) (((s)>>16)==0x4750u)
#define OCIOSO(s) (OK_STATUS(s) && ((s)&(BUSY|DONE))==DONE)

typedef struct {
    uint64_t seq;
    ns_t inicio, ack_ns, total_ns;
    uint32_t w[3], antes, ack, fim;
    unsigned n;
    int rc, erro, aceito, isolado;
    char nome[24];
} Registro;
/* Historico por opcode, ordenado pela ultima atualizacao (MRU).
 * Uma nova chamada do mesmo opcode substitui a anterior, sem duplicar linhas.
 * Poligonos permanecem em uma unica linha, com a ultima palavra do lote. */
static Registro recentes[NREC];
static Registro ultimo_erro, vsync;
static unsigned usados;
static int ligado, serial, stream, tty, vsync_pendente, tem_erro;
static FILE *csv;
static ns_t inicio, ultima_tela, soma_ack, max_ack, soma_done, max_done;
static uint64_t chamadas, palavras_ack, amostras_ack, amostras_done, falhas, obs_erro, invalidas, locais;
static uint64_t por_op[16];
static uint64_t anterior_palavras;
static const char *nome_op(unsigned op) {
    switch(op) {case 1:return "TILE";case 2:return "SPRITE";case 3:return "RECT";
    case 4:return "TRI";case 5:return "VSYNC";case 6:return "SCROLL";
    case 7:return "LOADI";case 8:return "ULA";case 9:return "SPRITER";
    case 10:return "MENU";case 11:return "RECT_SLOT";case 12:return "SPRITE_PATTERN";default:return "UNKNOWN";}
}
static const char *acao_op(unsigned op) {
    switch(op) {
    case 1:return "Alterar tile"; case 2:return "Posicionar sprite";
    case 3:return "Desenhar retangulo"; case 4:return "Desenhar triangulo";
    case 5:return "Sincronizar quadro"; case 6:return "Mover background";
    case 7:return "Carregar imediato"; case 8:return "Operacao ULA";
    case 9:return "Sprite por registrador"; case 10:return "Modo de exibicao";
    case 11:return "Selecionar retangulo"; case 12:return "Trocar desenho sprite";
    default:return "Opcode desconhecido";
    }
}
static double us(ns_t t) {return (double)t/1000.0;}
static void decodificar(uint32_t w,char *s,size_t n) {
    unsigned op=w>>28;
    switch(op) {
    case 1:snprintf(s,n,"tile=%u,%u RGB332=%02X",(w>>22)&63,(w>>17)&31,w&255);break;
    case 2:snprintf(s,n,"id=%u xy=%u,%u vis=%u esp=%u tr=%u",(w>>23)&31,(w>>14)&511,(w>>6)&255,(w>>5)&1,(w>>3)&3,(w>>2)&1);break;
    case 3:case 4: {
        unsigned etapa=(w>>26)&3,x=(w>>17)&511,y=(w>>9)&255;
        if(etapa==0)snprintf(s,n,"P1 xy=%u,%u RGB332=%02X",x,y,(w>>1)&255);
        else if(op==4&&etapa==2)snprintf(s,n,"P3 xy=%u,%u slot=%u margem=%u",x,y,w&1,(w>>1)&1);
        else snprintf(s,n,"P%u xy=%u,%u",etapa+1,x,y);
        break;
    }
    case 6:snprintf(s,n,"dir=%s tiles=%u",(const char*[]){"direita","esquerda","cima","baixo"}[(w>>26)&3],(w>>22)&15);break;
    case 10:snprintf(s,n,"menu=%u%s",w&1,(w&0x0ffffffeu)?" (bits reservados nao zero)":"");break;
    case 11:snprintf(s,n,"slot=%u%s",w&1,(w&0x0ffffffeu)?" (bits reservados nao zero)":"");break;
    case 12:snprintf(s,n,"id=%u padrao=%u",(w>>23)&31,w&63);break;
    case 5:snprintf(s,n,"aguardar inicio do VBlank");break;
    default:snprintf(s,n,"payload=%07" PRIX32,w&0xfffffff);break;
    }
}
static void status_nome(uint32_t st,char *s,size_t n) {
    if(!OK_STATUS(st)){snprintf(s,n,"STATUS indisponivel (0x%08" PRIX32 ")",st);return;}
    snprintf(s,n,"ACK=%u READY=%u BUSY=%u DONE=%u ERRO=%u",!!(st&ACK),!!(st&READY),!!(st&BUSY),!!(st&DONE),!!(st&ERRO));
}
static int erro_status(uint32_t st) {return OK_STATUS(st) && (st&ERRO);}
static int erro_observado(const Registro *r) {return erro_status(r->antes)||erro_status(r->ack)||erro_status(r->fim);}
static const char *resultado(const Registro *r) {
    if(r->erro==EINVAL)return "REJEITADO C/API";
    if(r->erro==EPROTO && r->isolado && r->aceito && r->n==1)return "INVALIDA FPGA";
    if(r->erro==EPROTO)return "ERRO FPGA/LOTE";
    if(r->rc!=0)return "FALHA API";
    if(erro_status(r->ack)||erro_status(r->fim))return "ERRO OBS./LOTE";
    if(erro_status(r->antes))return "ERRO PREVIO OBS.";
    if(!r->n)return "DONE FILA";
    if(r->total_ns>=0)return r->isolado?"DONE ISOLADO":"DONE OBS.";
    return "ACK / PENDENTE";
}
static void linha(const Registro *r);
static void atualizar_historico(const Registro *r){
    unsigned i, op;
    if(!r->n || r->erro==EINVAL)return;
    op=r->w[0]>>28;
    for(i=0;i<usados;i++)if((recentes[i].w[0]>>28)==op)break;
    if(i==usados){
        if(usados<NREC)++usados;
        else i=NREC-1;
    }
    if(i)memmove(&recentes[1],&recentes[0],i*sizeof recentes[0]);
    recentes[0]=*r;
}
static void gravar(Registro *r) {
    unsigned i;
    r->seq=++chamadas;
    if(r->aceito && r->n) {
        palavras_ack+=r->n; ++amostras_ack; soma_ack+=r->ack_ns;
        if(r->ack_ns>max_ack)max_ack=r->ack_ns;
        for(i=0;i<r->n;i++)por_op[r->w[i]>>28]++;
    }
    if(r->total_ns>=0 && r->rc==0){++amostras_done;soma_done+=r->total_ns;if(r->total_ns>max_done)max_done=r->total_ns;}
    if(r->rc!=0)++falhas;
    if(erro_observado(r))++obs_erro;
    if(r->erro==EPROTO && r->isolado && r->aceito && r->n==1)++invalidas;
    if(r->erro==EINVAL)++locais;
    if(r->rc!=0 || (!tem_erro && erro_observado(r)) ||
       (tem_erro && ultimo_erro.rc==0 && erro_observado(r))){ultimo_erro=*r;tem_erro=1;}
    atualizar_historico(r);
    if(stream){linha(r);fflush(stdout);}
    if(csv) {
        fprintf(csv,"%" PRIu64 ",%.3f,%s,%u,%08" PRIX32 ",%08" PRIX32 ",%08" PRIX32 ",%08" PRIX32 ",%08" PRIX32 ",%08" PRIX32 ",%.3f,%.3f,%d,%d,%d,%s\n",
            r->seq,us(r->inicio-inicio),r->nome,r->n,r->w[0],r->w[1],r->w[2],r->antes,r->ack,r->fim,r->ack_ns<0?-1.0:us(r->ack_ns),r->total_ns<0?-1.0:us(r->total_ns),r->aceito,r->isolado,r->erro,resultado(r));
        if(r->rc!=0)fflush(csv);
    }
}
static Registro comecar(const char *nome,unsigned n,uint32_t a,uint32_t b,uint32_t c) {
    Registro r={0};
    r.n=n;r.w[0]=a;r.w[1]=b;r.w[2]=c;r.ack_ns=r.total_ns=-1;
    snprintf(r.nome,sizeof r.nome,"%s",nome);
    r.antes=gpu_status();r.inicio=util_agora_ns();r.isolado=serial&&OCIOSO(r.antes);
    return r;
}
static int concluir(Registro *r,int rc,int aguardar) {
    int e=rc?errno:0;
    ns_t t=util_agora_ns();
    r->ack_ns=r->n&&rc==0?t-r->inicio:-1;
    r->aceito=rc==0&&r->n!=0;
    r->ack=r->fim=gpu_status();
    if(rc==0 && serial && aguardar && r->n) {
        rc=gpu_wait_done();e=rc?errno:0;r->fim=gpu_status();
    }
    if(OCIOSO(r->fim) && (r->aceito || !r->n))r->total_ns=util_agora_ns()-r->inicio;
    /* No modo normal, ERRO pertence ao lote; nao modifica o retorno do driver. */
    r->rc=rc;r->erro=e;gravar(r);errno=e;return rc;
}
#define ENVIO(nome,n,a,b,c,call) do { \
    if(!ligado)return (call); \
    Registro r=comecar(nome,n,a,b,c);int rc=(call);return concluir(&r,rc,1); \
} while(0)
int mon_word(uint32_t w){ENVIO(nome_op(w>>28),1,w,0,0,gpu_send_word(w));}
int mon_menu(unsigned m){ENVIO("MENU",1,0xA0000000u|m,0,0,gpu_menu_mode(m));}
int mon_slot(unsigned s){ENVIO("RECT_SLOT",1,0xB0000000u|s,0,0,gpu_rectangle_slot(s));}
int mon_scroll(unsigned d,unsigned q){ENVIO("SCROLL",1,0x60000000u|((d&3)<<26)|((q&15)<<22),0,0,gpu_send_scroll(d,q));}
int mon_sprite(unsigned id,unsigned x,unsigned y,unsigned v,unsigned e,unsigned t){
    uint32_t w=0x20000000u|((id&31)<<23)|((x&511)<<14)|((y&255)<<6)|((v&1)<<5)|((e&3)<<3)|((t&1)<<2);
    ENVIO("SPRITE",1,w,0,0,gpu_send_sprite(id,x,y,v,e,t));
}
static uint32_t vert(unsigned op,unsigned etapa,unsigned x,unsigned y,unsigned c){
    return (op<<28)|(etapa<<26)|((x&511)<<17)|((y&255)<<9)|((c&255)<<1);
}
/* Modo serial somente: usa a API publica de palavra crua para isolar cada
 * etapa. Mesma codificacao e faixas do Assembly; nunca toca registradores. */
int mon_ret(unsigned x1,unsigned y1,unsigned x2,unsigned y2,unsigned c){
    uint32_t a=vert(3,0,x1,y1,c),b=vert(3,1,x2,y2,0);
    if(ligado&&serial&&x1<=319&&x2<=319&&y1<=239&&y2<=239&&x1!=x2&&y1!=y2&&c<=255){
        if(mon_word(a)!=0)return -1;
        return mon_word(b);
    }
    ENVIO("RECT",2,a,b,0,gpu_send_rectangle(x1,y1,x2,y2,c));
}
int mon_tri(unsigned x1,unsigned y1,unsigned x2,unsigned y2,unsigned x3,unsigned y3,unsigned c,unsigned f){
    uint32_t a=vert(4,0,x1,y1,c),b=vert(4,1,x2,y2,0),d=vert(4,2,x3,y3,0)|(f&3);
    unsigned xmax=(f&2)?511:319,ymax=(f&2)?255:239;
    if(ligado&&serial&&f<=3&&c<=255&&x1<=xmax&&x2<=xmax&&x3<=xmax&&y1<=ymax&&y2<=ymax&&y3<=ymax){
        if(mon_word(a)!=0||mon_word(b)!=0)return -1;
        return mon_word(d);
    }
    ENVIO("TRI",3,a,b,d,gpu_send_triangle_slot(x1,y1,x2,y2,x3,y3,c,f));
}
int mon_vsync(void){
    int rc,e;
    if(!ligado)return gpu_send_vsync();
    vsync=comecar("VSYNC",1,0x50000000u,0,0);
    rc=gpu_send_vsync();e=rc?errno:0;
    vsync.ack_ns=rc==0?util_agora_ns()-vsync.inicio:-1;vsync.ack=vsync.fim=gpu_status();vsync.aceito=rc==0;
    if(rc){vsync.rc=rc;vsync.erro=e;gravar(&vsync);}else vsync_pendente=1;
    errno=e;return rc;
}
void mon_vsync_fim(uint32_t st,int rc,int e){
    if(!ligado||!vsync_pendente)return;
    vsync_pendente=0;vsync.fim=st;vsync.rc=rc;vsync.erro=e;
    if(OCIOSO(st))vsync.total_ns=util_agora_ns()-vsync.inicio;
    gravar(&vsync);
}
int mon_wait_done(void){
    if(!ligado)return gpu_wait_done();
    Registro r=comecar("WAIT_DONE",0,0,0,0);int rc=gpu_wait_done();return concluir(&r,rc,0);
}
void mon_rejeitado(const char *desc){
    int e=errno;
    if(ligado){Registro r=comecar(desc,0,0,0,0);r.fim=r.ack=r.antes;r.rc=-1;r.erro=e;gravar(&r);}
    errno=e;
}
static void tempos(const Registro *r,char *ta,size_t na,char *td,size_t nd){
    if(r->ack_ns>=0)snprintf(ta,na,"%.1f",us(r->ack_ns));else snprintf(ta,na,"--");
    if(r->total_ns>=0)snprintf(td,nd,"%.1f",us(r->total_ns));else snprintf(td,nd,"--");
}
static void linha(const Registro *r){
    char a[100],b[100],c[100],campos[100],ta[24],td[24];unsigned i;
    status_nome(r->antes,a,sizeof a);status_nome(r->ack,b,sizeof b);status_nome(r->fim,c,sizeof c);
    tempos(r,ta,sizeof ta,td,sizeof td);
    printf("#%" PRIu64 "  %s",r->seq,r->nome);
    if(r->n)printf(" [0x%X] - %s",r->w[0]>>28,acao_op(r->w[0]>>28));
    printf(" | %s%s\n",resultado(r),r->n>1?" (lote)":"");
    for(i=0;i<r->n;i++){decodificar(r->w[i],campos,sizeof campos);printf("   %s %u/%u: 0x%08" PRIX32 "  %s\n",r->aceito?"Palavra confirmada":r->erro==EINVAL?"Palavra prevista (nao enviada)":"Palavra prevista (ACK incerto)",i+1,r->n,r->w[i],campos);}
    printf("   Antes:       %s\n   Apos chamada: %s\n   Ultima obs.: %s\n",a,b,c);
    if(r->aceito&&OK_STATUS(r->antes)&&OK_STATUS(r->ack))
        printf("   REQ esperado*=%u | ACK observado=%u\n",(r->antes&1)^(r->n&1),r->ack&1);
    printf("   Envio/ACK: %s us | Ate DONE: %s us",ta,td);
    if(r->erro)printf(" | errno=%d (%s)",r->erro,strerror(r->erro));
    puts("");
}
static char bit_status(uint32_t st,unsigned mascara){
    return OK_STATUS(st)?((st&mascara)?'1':'0'):'?';
}
/* Rotulos compactos para caber em um terminal comum de 80 colunas. */
static const char *resultado_curto(const Registro *r){
    if(r->erro==EINVAL)return "REJEITADA";
    if(r->erro==EPROTO && r->isolado && r->aceito && r->n==1)return "INVALIDA";
    if(r->erro==EPROTO || erro_status(r->ack)||erro_status(r->fim))return "ERRO LOTE";
    if(r->rc!=0)return "FALHA API";
    if(erro_status(r->antes))return "ERRO PREV";
    if(r->total_ns>=0)return "DONE obs.";
    return "PENDENTE";
}
static void historico(void){
    unsigned i;
    printf("\n HISTORICO | %u/%u tipos | mais recente no topo\n",usados,NREC);
    printf(" %-2s %-14s %-9s %8s  %-3s  %-5s %7s %7s %s\n",
        "OP","INSTRUCAO","ULT. HEX","TOTAL","ACK","B/D/E","ACK us","DONE us","RESULTADO");
    puts(" -----------------------------------------------------------------------");
    for(i=0;i<usados;i++){
        const Registro *r=&recentes[i];
        unsigned op=r->w[0]>>28;
        char ta[24],td[24];
        tempos(r,ta,sizeof ta,td,sizeof td);
        printf(" %-2X %-14s %08" PRIX32 "%c %8" PRIu64 "  %c>%c  %c/%c/%c %7s %7s %s\n",
            op,nome_op(op),r->w[r->n-1],r->n>1?'*':r->aceito?' ':'?',por_op[op],
            bit_status(r->antes,ACK),bit_status(r->ack,ACK),
            bit_status(r->fim,BUSY),bit_status(r->fim,DONE),bit_status(r->fim,ERRO),
            ta,td,resultado_curto(r));
    }
    if(!usados)puts(" Nenhuma instrucao registrada.");
    puts(" -----------------------------------------------------------------------");
    puts(" TOTAL = palavras com ACK; B/D/E = BUSY/DONE/ERRO.");
    puts(" * = ultima palavra do lote; tempos/status da chamada completa.");
    puts(" ? = ACK incerto; -- = tempo nao observado; DONE obs. = fila concluida.");
}
static void painel(int final){
    char estado[100];
    ns_t agora=util_agora_ns();double seg=(double)(agora-ultima_tela)/1e9;
    uint32_t st=gpu_status();
    status_nome(st,estado,sizeof estado);
    if(tty&&!final)fputs("\033[2J\033[H",stdout);
    printf("\n BEE DEFENSE | ARM -> FPGA | %s\n",serial?"SERIAL":"FIFO NORMAL");
    puts("=======================================================================");
    printf(" FPGA: %s\n",estado);
    printf(" ACK: %" PRIu64 " palavras | %.0f/s | Falhas: %" PRIu64 " | Invalidas isol.: %" PRIu64 "\n",
        palavras_ack,seg>0?(palavras_ack-anterior_palavras)/seg:0.0,falhas,invalidas);
    printf(" Erros observados: %" PRIu64 " | Rejeicoes locais: %" PRIu64 "\n",obs_erro,locais);
    printf(" ACK media/max: %.1f/%.1f us | DONE media/max: %.1f/%.1f us\n",
        amostras_ack?us(soma_ack)/amostras_ack:0.0,us(max_ack),
        amostras_done?us(soma_done)/amostras_done:0.0,us(max_done));
    historico();
    if(tem_erro){
        printf(" ULTIMO ERRO: %s | %s",ultimo_erro.nome,resultado(&ultimo_erro));
        if(ultimo_erro.n)printf(" | 0x%08" PRIX32,ultimo_erro.w[ultimo_erro.n-1]);
        if(ultimo_erro.erro)printf(" | errno=%d",ultimo_erro.erro);
        puts("");
    }else puts(" ULTIMO ERRO: nenhum.");
    puts(" REQ/VALID internos nao expostos; tempos incluem chamada/polling.");
    if(final)puts("=== FIM DA CAPTURA ===");
    fflush(stdout);if(csv)fflush(csv);
    ultima_tela=agora;anterior_palavras=palavras_ack;
}
void mon_iniciar(void){
    const char *m=getenv("BEE_MONITOR"),*path=getenv("BEE_TRACE_CSV");
    ligado=!(m&&strcmp(m,"off")==0);serial=m&&strcmp(m,"serial")==0;stream=m&&strcmp(m,"stream")==0;tty=isatty(STDOUT_FILENO)&&!stream;
    usados=tem_erro=vsync_pendente=0;chamadas=palavras_ack=amostras_ack=amostras_done=falhas=obs_erro=invalidas=locais=anterior_palavras=0;
    soma_ack=max_ack=soma_done=max_done=0;memset(por_op,0,sizeof por_op);
    inicio=ultima_tela=util_agora_ns();
    if(ligado&&path&&*path){csv=fopen(path,"w");if(csv){setvbuf(csv,NULL,_IOFBF,65536);fputs("id,t_us,operacao,n_palavras,w1,w2,w3,status_pre,status_ack,status_fim,ack_us,done_us,ack_confirmado,isolado,errno,resultado\n",csv);}else perror("BEE_TRACE_CSV");}
    if(ligado)puts("Monitor ARM-FPGA iniciado (BEE_MONITOR=off/serial/stream; BEE_TRACE_CSV=arquivo.csv).");
}
void mon_atualizar(void){if(ligado&&util_agora_ns()-ultima_tela>=1000000000LL)painel(0);}
void mon_encerrar(void){if(ligado)painel(1);if(csv){fclose(csv);csv=NULL;}ligado=0;}
