#include "bee_monitor.h"
#include "bee_util.h"
#include "gpu_driver.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <time.h>

#define ACK 1u
#define ERRO 2u
#define READY 4u
#define BUSY 8u
#define DONE 16u
#define NREC 10u
#define NFPS 10u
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
/* A ultima operacao grafica nao e substituida por VSYNC/WAIT_DONE. */
static Registro ultima_grafica;
static int tem_grafica;
/* Telemetria global: nao depende da simulacao de uma partida. */
#define NHIST_IDS 10u
#define NPADROES 64u
typedef struct { double jogo, vga; int vga_ok; unsigned num, telas; } AmostraFPS;
static AmostraFPS fps[NFPS];
static unsigned fps_n, fps_total, fps_quadros, partida_num, fps_telas;
static ns_t fps_inicio;
static uint32_t fps_status;
static int fps_iniciado;
static MonTela tela_atual;
static FILE *fps_csv, *sprites_csv;
static Jogo jogo_obs;
static int tem_jogo;
/* Copia dos ultimos comandos aceitos pela API. Sem leitura direta do RTL. */
static int ids_pat[NUM_SPRITES];
static unsigned char ids_vis[NUM_SPRITES];
static unsigned ids_on, ids_pico, ids_pico_partida;
static uint64_t padroes_usados, sprite_seq;
typedef struct { unsigned id; int pat; MonTela tela; uint64_t seq; } Ativacao;
static Ativacao ativacoes[NHIST_IDS];
static unsigned ativ_n;

static const char *nome_tela(MonTela t){
    static const char *const nomes[]={"INICIO","MENU","MODE","TUTORIAL","PARTIDA","PAUSA","FINAL","SAIDA"};
    return (unsigned)t<sizeof nomes/sizeof nomes[0]?nomes[t]:"?";
}
static const char *nome_janela(unsigned telas){
    unsigned i;
    for(i=0;i<=MON_SAIDA;i++)if(telas==(1u<<i))return nome_tela((MonTela)i);
    return "TRANSICAO";
}
void mon_tela(MonTela tela){if(ligado)tela_atual=tela;}
static void marcar_padrao(unsigned id){
    int p=ids_pat[id];
    if(ids_vis[id] && p>=0 && p<(int)NPADROES)padroes_usados|=UINT64_C(1)<<p;
}
static void sprite_evento(unsigned id,const char *evento){
    ++sprite_seq;
    if(sprites_csv)fprintf(sprites_csv,"%" PRIu64 ",%.3f,%s,%s,%u,%d,%u,%u\n",
        sprite_seq,(double)(util_agora_ns()-inicio)/1000000.0,nome_tela(tela_atual),evento,id,ids_pat[id],ids_vis[id],ids_on);
}
void mon_sprite_vis(unsigned id,int visivel){
    unsigned i;
    if(!ligado || id>=NUM_SPRITES || ids_vis[id]==!!visivel)return;
    ids_vis[id]=!!visivel;
    if(visivel){
        ++ids_on;marcar_padrao(id);sprite_evento(id,"ATIVAR");
        for(i=0;i<ativ_n;i++)if(ativacoes[i].id==id)break;
        if(i==ativ_n){if(ativ_n<NHIST_IDS)++ativ_n;else i=NHIST_IDS-1;}
        if(i)memmove(&ativacoes[1],&ativacoes[0],i*sizeof ativacoes[0]);
        ativacoes[0]=(Ativacao){id,ids_pat[id],tela_atual,sprite_seq};
    }else{--ids_on;sprite_evento(id,"OCULTAR");}
}
void mon_sprite_pat(unsigned id,unsigned padrao){
    if(!ligado || id>=NUM_SPRITES || padrao>=NPADROES || ids_pat[id]==(int)padrao)return;
    ids_pat[id]=(int)padrao;marcar_padrao(id);sprite_evento(id,"PADRAO");
}
void mon_partida_inicio(void){
    if(!ligado)return;
    ++partida_num;tem_jogo=0;ids_pico_partida=0;mon_tela(MON_PARTIDA);
}
void mon_partida_pausa(void){mon_tela(MON_PAUSA);}
void mon_partida_retomar(void){mon_tela(MON_PARTIDA);}
void mon_partida_fim(void){mon_tela(MON_FINAL);}
void mon_estado_jogo(const Jogo *j){if(ligado){jogo_obs=*j;tem_jogo=1;}}
void mon_quadro(void){
    ns_t agora,dt;
    uint32_t st;
    AmostraFPS a;
    unsigned delta_vga;
    if(!ligado)return;
    if(ids_on>ids_pico)ids_pico=ids_on;
    if(tela_atual==MON_PARTIDA && ids_on>ids_pico_partida)ids_pico_partida=ids_on;
    agora=util_agora_ns();
    /* Primeiro quadro define a origem temporal; nao conta o boot como FPS. */
    if(!fps_iniciado){fps_iniciado=1;fps_inicio=agora;fps_status=gpu_status();fps_telas=1u<<tela_atual;return;}
    ++fps_quadros;fps_telas|=1u<<tela_atual;dt=agora-fps_inicio;
    if(dt<1000000000LL)return;
    st=gpu_status();a.jogo=(double)fps_quadros*1e9/dt;
    /* Na ponte atual STATUS[15:5] vale zero: nao existe leitura do VGA. */
    delta_vga=((st>>6)-(fps_status>>6))&1023u;
    a.vga_ok=OK_STATUS(st)&&OK_STATUS(fps_status)&&dt<10000000000LL&&delta_vga!=0;
    a.vga=a.vga_ok?(double)delta_vga*1e9/dt:0.0;
    a.num=++fps_total;a.telas=fps_telas;
    if(fps_n<NFPS)++fps_n;
    memmove(&fps[1],&fps[0],(fps_n-1)*sizeof fps[0]);fps[0]=a;
    if(fps_csv){
        fprintf(fps_csv,"%u,%d,%u,%.3f,%.3f,",partida_num,tem_jogo?(int)jogo_obs.modo:-1,a.num,(double)dt/1e9,a.jogo);
        if(a.vga_ok)fprintf(fps_csv,"%.3f",a.vga);
        fprintf(fps_csv,",%s,%s,%u,%u\n",nome_tela(tela_atual),nome_janela(a.telas),ids_on,ids_pico);
        fflush(fps_csv);
    }
    if(sprites_csv)fflush(sprites_csv);
    fps_inicio=agora;fps_status=st;fps_quadros=0;fps_telas=0;
}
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
/* Latencia opt-in. Um registro por tipo de evento por drenagem/quadro;
 * preserva o primeiro timestamp (mais conservador) e conta coalescencias.
 * A fila permite manter a decisao de uma transicao ate seu quadro final. */
#define LAT_HIST 10u
#define LAT_FILA 128u
typedef struct {
    LatEvento evento;
    MonTela tela;
    ns_t t0,t1,t2,t3,t4;
    uint64_t palavras,falhas,erros;
    unsigned n,efeito,partida;
    int modo,resultado;
} LatAmostra;
enum {LAT_SEM_ACAO,LAT_SO_LOGICA,LAT_DONE,LAT_FALHA,LAT_SEM_CMD,LAT_INCOMPLETA};
typedef struct { uint64_t n; double soma,min,max; } LatEstat;
static LatAmostra lat_fila[LAT_FILA],lat_hist[LAT_HIST];
static LatEstat lat_stats[6]; /* partida: WASD, mira, tiro, pausa, arma; navegacao */
static unsigned lat_n,lat_hn,lat_perdas,lat_nd,lat_sem_acao,lat_falhas;
static int lat_ativa,lat_mouse_ok,lat_teclado_ok;
static FILE *lat_csv;
static const char *lat_nome(LatEvento e){
    static const char *const n[]={"KEY_W","KEY_A","KEY_S","KEY_D","MOUSE_MOVE","BTN_LEFT","BTN_RIGHT","KEY_P","KEY_ESC","KEY_1","KEY_2","KEY_3","KEY_4"};
    return (unsigned)e<LAT_N?n[e]:"?";
}
static const char *lat_resultado(int r){
    static const char *const n[]={"SEM ACAO","SO LOGICA","DONE","FALHA GPU","SEM CMD","INCOMPLETA"};
    return (unsigned)r<sizeof n/sizeof n[0]?n[r]:"?";
}
static int lat_grupo(const LatAmostra *a){LatEvento e=a->evento;return a->tela!=MON_PARTIDA?5:e<=LAT_D?0:e==LAT_MIRA?1:e==LAT_ESQ?2:e<=LAT_ESC?3:4;}
static double lat_ms(ns_t a,ns_t b){return a>=0&&b>=a?(double)(b-a)/1e6:-1.;}
int mon_entrada_ativa(void){return lat_ativa;}
void mon_entrada_relogios(int mouse_ok,int teclado_ok){lat_mouse_ok=mouse_ok;lat_teclado_ok=teclado_ok;}
void mon_entrada_evento(LatEvento evento,ns_t t0,ns_t t1){
    unsigned i;
    if(!lat_ativa||(unsigned)evento>=LAT_N)return;
    if(t0<=0||t0>t1)t0=-1;
    /* Coalescer movimentos do mouse (e pulsos repetidos) do mesmo quadro. */
    for(i=0;i<lat_n;i++)if(lat_fila[i].evento==evento&&lat_fila[i].t2<0){
        ++lat_fila[i].n;
        /* Timestamp do primeiro evento mantido; demais nao sao amostras independentes. */
        return;
    }
    if(lat_n==LAT_FILA){++lat_perdas;return;}
    lat_fila[lat_n++]=(LatAmostra){.evento=evento,.tela=tela_atual,.t0=t0,.t1=t1,
        .t2=-1,.t3=-1,.t4=-1,.n=1,.partida=partida_num,
        .modo=tela_atual==MON_PARTIDA&&tem_jogo?(int)jogo_obs.modo:-1};
}
void mon_entrada_perdida(void){
    unsigned i,n=0;
    if(!lat_ativa)return;
    ++lat_perdas;
    /* SYN_DROPPED: nao usar eventos da drenagem cuja sequencia ficou incerta. */
    for(i=0;i<lat_n;i++)if(lat_fila[i].t2>=0)lat_fila[n++]=lat_fila[i];
    lat_n=n;
}
void mon_entrada_processada_partida(unsigned efeitos,unsigned teclas_mantidas){
    unsigned i;ns_t agora;
    if(!lat_ativa||!lat_n)return;
    agora=util_agora_ns();
    for(i=0;i<lat_n;i++)if(lat_fila[i].t2<0){
        LatAmostra *a=&lat_fila[i];
        /* A espera pela cadencia de scroll faz parte da latencia da acao.
         * Nao confundir tecla mantida, bloqueada pela cerca, com resposta rapida. */
        if(a->tela==MON_PARTIDA&&a->evento<=LAT_D&&
            !(efeitos&LAT_BIT(a->evento))&&(teclas_mantidas&LAT_BIT(a->evento))&&
            agora-a->t1<500000000LL)continue;
        a->t2=agora;a->efeito=!!(efeitos&LAT_BIT(a->evento));
        a->palavras=palavras_ack-por_op[5];a->falhas=falhas;a->erros=obs_erro;
    }
}
void mon_entrada_processada(unsigned efeitos){mon_entrada_processada_partida(efeitos,0);}
static void lat_gravar(LatAmostra *a){
    double total=lat_ms(a->t0,a->resultado==LAT_SO_LOGICA?a->t2:a->t4);
    if(a->t0<0)++lat_nd;
    if(a->resultado==LAT_SEM_ACAO||a->resultado==LAT_SEM_CMD)++lat_sem_acao;
    if(a->resultado==LAT_FALHA||a->resultado==LAT_INCOMPLETA)++lat_falhas;
    if(total>=0&&(a->resultado==LAT_DONE||a->resultado==LAT_SO_LOGICA)){
        LatEstat *s=&lat_stats[lat_grupo(a)];
        if(!s->n||total<s->min)s->min=total;
        if(!s->n||total>s->max)s->max=total;
        ++s->n;s->soma+=total;
    }
    if(lat_hn<LAT_HIST)++lat_hn;
    memmove(lat_hist+1,lat_hist,(lat_hn-1)*sizeof *lat_hist);lat_hist[0]=*a;
    if(lat_csv)fprintf(lat_csv,"%s,%s,%s,%u,%d,%u,%u,%" PRId64 ",%" PRId64 ",%" PRId64 ",%" PRId64 ",%" PRId64 ",%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%s\n",
        lat_nome(a->evento),nome_tela(a->tela),nome_tela(tela_atual),a->partida,a->modo,a->n,a->efeito,
        a->t0,a->t1,a->t2,a->t3,a->t4,
        lat_ms(a->t0,a->t1),lat_ms(a->t1,a->t2),lat_ms(a->t2,a->t3),lat_ms(a->t3,a->t4),
        lat_ms(a->t0,a->t2),total,lat_resultado(a->resultado));
}
void mon_entrada_quadro(void){
    unsigned i,n=0; int precisa=0,ok=0;uint32_t st;ns_t t3,t4=-1;
    if(!lat_ativa||!lat_n)return;
    t3=util_agora_ns();
    for(i=0;i<lat_n;i++)if(lat_fila[i].t2>=0&&lat_fila[i].efeito&&
        lat_fila[i].evento<LAT_ARMA1&&palavras_ack-por_op[5]>lat_fila[i].palavras)precisa=1;
    if(precisa){
        /* Uma barreira por quadro COM entrada efetiva, somente neste modo.
         * Sem acesso MMIO direto e sem esperar individualmente cada palavra. */
        st=gpu_status();
        if(OK_STATUS(st)&&!erro_status(st)){
            if(!OCIOSO(st)){
                /* Limite local de 100 ms: diagnostico nao bloqueia 120 s em falha. */
                ns_t limite=t3+100000000LL;
                do {
                    struct timespec pausa={0,50000};
                    st=gpu_status();if(OCIOSO(st)||!OK_STATUS(st)||erro_status(st))break;
                    nanosleep(&pausa,NULL);
                } while(util_agora_ns()<limite);
            }
            if(OCIOSO(st)&&!erro_status(st)){ok=1;t4=util_agora_ns();}
        }
    }
    for(i=0;i<lat_n;i++){
        LatAmostra *a=&lat_fila[i];
        if(a->t2<0){lat_fila[n++]=*a;continue;}
        else if(!a->efeito){a->resultado=LAT_SEM_ACAO;}
        else if(a->evento>=LAT_ARMA1){a->resultado=LAT_SO_LOGICA;}
        else if(falhas!=a->falhas||obs_erro!=a->erros){a->resultado=LAT_FALHA;}
        else if(palavras_ack-por_op[5]<=a->palavras){a->resultado=LAT_SEM_CMD;}
        else if(!ok){a->resultado=LAT_FALHA;}
        else {a->resultado=LAT_DONE;a->t4=t4;}
        if(a->t2>=0)a->t3=t3;
        lat_gravar(a);
    }
    lat_n=n;
}
static void lat_iniciar(void){
    const char *v=getenv("BEE_MONITOR_VIEW"),*p=getenv("BEE_INPUT_CSV");
    lat_ativa=ligado&&((v&&strcmp(v,"latencia")==0)||(p&&*p));
    lat_n=lat_hn=lat_perdas=lat_nd=lat_sem_acao=lat_falhas=0;
    lat_mouse_ok=lat_teclado_ok=0;memset(lat_stats,0,sizeof lat_stats);
    if(lat_ativa&&p&&*p){lat_csv=fopen(p,"w");if(lat_csv){setvbuf(lat_csv,NULL,_IOFBF,65536);
        fputs("evento,tela_origem,tela_final,partida,modo_0light_1normal_2nightmare,eventos_agrupados,acao,t0_evdev_ns,t1_leitura_ns,t2_logica_ns,t3_envios_ns,t4_done_ns,evdev_leitura_ms,leitura_logica_ms,logica_envios_ms,envios_done_ms,evdev_logica_ms,total_ms,resultado\n",lat_csv);
    }else perror("BEE_INPUT_CSV");}
}
static void lat_encerrar(void){
    unsigned i;
    for(i=0;i<lat_n;i++){lat_fila[i].resultado=LAT_INCOMPLETA;lat_gravar(&lat_fila[i]);}
    lat_n=0;lat_ativa=0;
    if(lat_csv){fclose(lat_csv);lat_csv=NULL;}
}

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
    if(r->n && (r->w[0]>>28)!=5 && r->erro!=EINVAL){ultima_grafica=*r;tem_grafica=1;}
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
/* O painel usa palavras, e nao exige interpretar bits B/D/E de cabeca. */
static const char *resultado_curto(const Registro *r){
    if(r->erro==EINVAL)return "REJEITADA";
    if(r->erro==EPROTO && r->isolado && r->aceito && r->n==1)return "INVALIDA";
    if(r->erro==EPROTO || erro_status(r->ack)||erro_status(r->fim))return "ERRO LOTE";
    if(r->rc!=0)return "FALHA API";
    if(erro_status(r->antes))return "ERRO PREV";
    if(r->total_ns>=0)return "CONCLUIDA";
    return "AGUARDA";
}
/* Apresentacao: apenas formata a telemetria existente. Nenhum acesso MMIO
 * novo, nenhuma espera no handshake, nenhuma alteracao na logica do jogo. */
#include <stdarg.h>

typedef struct { unsigned largura, limite, linhas; int cor, ao_vivo; } Painel;
static Painel ui;
static void ui_linha(const char *cor,const char *fmt,...){
    char texto[512]; va_list ap; size_t n;
    if(ui.linhas>=ui.limite)return;
    va_start(ap,fmt);vsnprintf(texto,sizeof texto,fmt,ap);va_end(ap);
    n=strlen(texto);
    if(n>ui.largura){n=ui.largura;texto[n]='\0';if(n>=3)memcpy(texto+n-3,"...",3);}
    if(ui.cor&&cor)fputs(cor,stdout);
    fputs(texto,stdout);
    if(ui.cor&&cor)fputs("\033[0m",stdout);
    if(ui.ao_vivo)fputs("\033[K",stdout);
    putchar('\n');++ui.linhas;
}
static void ui_secao(const char *fmt,...){
    char texto[512];va_list ap;
    va_start(ap,fmt);vsnprintf(texto,sizeof texto,fmt,ap);va_end(ap);
    if(ui.cor)ui_linha("\033[1;30;46m"," %-*.*s",(int)ui.largura-1,(int)ui.largura-1,texto);
    else ui_linha(NULL,"--- %s",texto);
}
#define VERDE "\033[1;32m"
#define AMARELO "\033[1;33m"
#define VERMELHO "\033[1;31m"
#define CINZA "\033[0;37m"
#define BRANCO "\033[1m"
static void ui_juntar(char *buf,size_t cap,const char *fmt,...){
    size_t n=strlen(buf);va_list ap;
    if(n>=cap-1)return;
    va_start(ap,fmt);vsnprintf(buf+n,cap-n,fmt,ap);va_end(ap);
}
static unsigned ui_restam(void){return ui.limite>ui.linhas?ui.limite-ui.linhas:0;}
static void ui_handshake(uint32_t st){
    const Registro *r=tem_grafica?&ultima_grafica:usados?&recentes[0]:NULL;
    char ta[24],td[24],req[16]="?",ack[24]="?";
    int confirmado=0,diverge=0;
    if(OK_STATUS(st))
        ui_secao("01 HANDSHAKE ARM>FPGA | READY=%u %s BUSY=%u %s DONE=%u ERRO=%u",
            !!(st&READY),st&READY?"VAGA":"CHEIA",!!(st&BUSY),st&BUSY?"OCUP":"LIVRE",!!(st&DONE),!!(st&ERRO));
    else ui_secao("01 HANDSHAKE | STATUS FPGA INDISPONIVEL");
    if(!r){ui_linha(CINZA," Aguardando primeiro comando.");return;}
    if(r->aceito&&OK_STATUS(r->antes)&&OK_STATUS(r->ack)){
        unsigned esperado=(r->antes&ACK)^(r->n&1);
        confirmado=(r->ack&ACK)==esperado;diverge=!confirmado;
        snprintf(req,sizeof req,"%u>%u",r->antes&ACK,esperado);
        snprintf(ack,sizeof ack,"%u>%u %s",r->antes&ACK,r->ack&ACK,confirmado?"OK":"?");
    }else if(r->aceito)snprintf(ack,sizeof ack,"API OK");
    else snprintf(ack,sizeof ack,"INCERTO");
    tempos(r,ta,sizeof ta,td,sizeof td);
    ui_linha(r->rc||erro_observado(r)||diverge?VERMELHO:r->total_ns<0?AMARELO:VERDE,
        " %-14s [REQ* %s] --> [ACK %s] --> [DONE %s]",r->nome,req,ack,r->total_ns>=0?"OBS.":"PEND.");
    ui_linha(NULL," ACK %s us | DONE %s us%s | *REQ inferido; VALID N/D",ta,td,r->n>1?" (lote)":"");
}
static void ui_fps(void){
    char hist[256]="",vga[40];unsigned i;double soma=0,min=0;
    if(!fps_n){ui_secao("02 DESEMPENHO | aguardando FPS | VGA N/D");return;}
    min=fps[0].jogo;
    for(i=0;i<fps_n;i++){soma+=fps[i].jogo;if(fps[i].jogo<min)min=fps[i].jogo;}
    if(fps[0].vga_ok)snprintf(vga,sizeof vga,"VGA %.1f Hz",fps[0].vga);
    else snprintf(vga,sizeof vga,"VGA N/D (59.52 nom.)");
    ui_secao("02 FPS | %.1f atual  %.1f media  %.1f min | %s",fps[0].jogo,soma/fps_n,min,vga);
    /* Cada amostra representa uma janela de aproximadamente um segundo. */
    hist[0]='\0';ui_juntar(hist,sizeof hist," FPS (~1s):");
    for(i=fps_n;i>0;i--)ui_juntar(hist,sizeof hist," %.1f",fps[i-1].jogo);
    ui_juntar(hist,sizeof hist," >");
    if(fps[0].telas==(1u<<MON_PARTIDA))ui_juntar(hist,sizeof hist,"  %s",fps[0].jogo>=30?"30+:OK":"<30!");
    ui_linha(fps[0].telas==(1u<<MON_PARTIDA)?(fps[0].jogo>=30?VERDE:VERMELHO):NULL,"%s",hist);
    if(ui.limite>=32){
        if(fps[0].vga_ok)ui_linha(CINZA," VGA %.1f Hz (medido) | meta partida >=30 FPS: %s",fps[0].vga,fps[0].telas==(1u<<MON_PARTIDA)?(fps[0].jogo>=30?"OK":"ABAIXO"):"N/A");
        else ui_linha(CINZA," Janela %s | meta partida >=30 FPS: %s",nome_janela(fps[0].telas),fps[0].telas==(1u<<MON_PARTIDA)?(fps[0].jogo>=30?"OK":"ABAIXO"):"N/A");
    }
}
static void lat_fmt(char *b,size_t n,double v){if(v<0)snprintf(b,n,"--");else snprintf(b,n,"%.2f",v);}
static void ui_latencia(void){
    static const char *const grupos[]={"WASD","Mira","Disparo","Pausa","Arma (C)","Menus"};
    unsigned i;
    ui_secao("06 LATENCIA | evdev -> C -> comandos -> DONE (ms)");
    ui_linha(NULL," Relogio MONOTONIC: teclado %s | mouse %s",lat_teclado_ok?"OK":"N/D",lat_mouse_ok?"OK":"N/D");
    ui_linha(CINZA," N/D %u | sem acao/cmd %u | falhas %u | perdas %u",lat_nd,lat_sem_acao,lat_falhas,lat_perdas);
    ui_linha(BRANCO," %-14s %5s %8s %8s %8s  %s","ACAO","N","MEDIA","MIN","MAX","<=100ms");
    for(i=0;i<6;i++){
        LatEstat *s=&lat_stats[i];
        if(s->n)ui_linha(i==4?CINZA:s->max>100?VERMELHO:VERDE," %-14s %5" PRIu64 " %8.2f %8.2f %8.2f  %s",grupos[i],s->n,s->soma/s->n,s->min,s->max,i==4?"LOGICA":s->max>100?"ACIMA":"OK*");
        else ui_linha(CINZA," %-14s     0       --       --       --  --",grupos[i]);
    }
    ui_secao("HISTORICO | %u/%u amostras, mais nova primeiro",lat_hn,LAT_HIST);
    ui_linha(BRANCO," %-11s %-8s %6s %6s %6s %6s %7s %s","EVENTO","TELA","LEIT","LOGIC","ENVIO","DONE","TOTAL","ESTADO");
    for(i=0;i<lat_hn&&ui_restam()>2;i++){
        LatAmostra *a=&lat_hist[i];char l[16],p[16],e[16],d[16],t[16];double total=lat_ms(a->t0,a->resultado==LAT_SO_LOGICA?a->t2:a->t4);
        lat_fmt(l,sizeof l,lat_ms(a->t0,a->t1));lat_fmt(p,sizeof p,lat_ms(a->t1,a->t2));
        lat_fmt(e,sizeof e,lat_ms(a->t2,a->t3));lat_fmt(d,sizeof d,lat_ms(a->t3,a->t4));lat_fmt(t,sizeof t,total);
        ui_linha(a->resultado==LAT_FALHA?VERMELHO:a->resultado==LAT_DONE||a->resultado==LAT_SO_LOGICA?(total>100?VERMELHO:total<0?AMARELO:VERDE):CINZA,
            " %-11s %-8s %6s %6s %6s %6s %7s %s",lat_nome(a->evento),nome_tela(a->tela),l,p,e,d,t,lat_resultado(a->resultado));
    }
    if(!lat_hn)ui_linha(CINZA," Pressione WASD, mova a mira, clique ou pause.");
    ui_linha(CINZA," * Meta parcial: ate DONE do quadro, nao resposta fisica do VGA.");
    ui_linha(CINZA," Arma: ate logica C. LEIT=evdev->read; ENVIO=logica->fim envios.");
}
static void ui_sprites(int detalhe){
    char linha[256];unsigned i,n,cols=ui.largura>2?(ui.largura-2)/6:1;
    if(cols>12)cols=12;
    if(cols<1)cols=1;
    ui_secao("03 SPRITES | %u/32 ativos  pico %u  | ID:ROM (-- oculto)",ids_on,ids_pico);
    /* Cada celula tem largura fixa; a cor destaca o padrao superior da ROM. */
    for(i=0;i<NUM_SPRITES && ui_restam();){
        unsigned fim=i+cols;
        if(fim>NUM_SPRITES)fim=NUM_SPRITES;
        putchar(' ');
        for(;i<fim;i++){
            if(ui.cor)fputs(!ids_vis[i]?"\033[2m":ids_pat[i]>=32?AMARELO:VERDE,stdout);
            if(!ids_vis[i])printf("%02u:--",i);
            else if(ids_pat[i]<0)printf("%02u:??",i);
            else printf("%02u:%02d",i,ids_pat[i]);
            if(ui.cor)fputs("\033[0m",stdout);
            putchar(' ');
        }
        if(ui.ao_vivo)fputs("\033[K",stdout);
        putchar('\n');++ui.linhas;
    }
    n=0;strcpy(linha," Ativ. recentes:");
    for(i=0;i<ativ_n;i++){
        if(ativacoes[i].pat<0)ui_juntar(linha,sizeof linha," %02u:??",ativacoes[i].id);
        else ui_juntar(linha,sizeof linha," %02u:%02d",ativacoes[i].id,ativacoes[i].pat);
        if(strlen(linha)+6>ui.largura||i==ativ_n-1){ui_linha(CINZA,"%s",linha);strcpy(linha,"  ");}
    }
    if(!ativ_n)ui_linha(CINZA," Ativacoes (recentes): nenhuma");
    strcpy(linha," ROM 32-63 usados:");
    for(i=32;i<64;){
        unsigned a=i;
        if(!((padroes_usados>>i)&1u)){++i;continue;}
        while(i+1<64&&((padroes_usados>>(i+1))&1u))++i;
        n+=i-a+1;
        if(a==i)ui_juntar(linha,sizeof linha," %u",a);else ui_juntar(linha,sizeof linha," %u-%u",a,i);
        ++i;
    }
    if(!n)ui_juntar(linha,sizeof linha," nenhum");
    ui_linha(AMARELO,"%s",linha);
    if(detalhe){
        ui_linha(CINZA," IDs 0-31 | ROM 0-63 | amarelo: ROM 32+ | pico partida %u",ids_pico_partida);
        ui_linha(CINZA," Ativacoes recentes (mais nova primeiro; atributos comandados):");
        for(i=0;i<ativ_n;i++)ui_linha(NULL," ID %02u  ROM %02d  %-10s  evento #%" PRIu64,ativacoes[i].id,ativacoes[i].pat,nome_tela(ativacoes[i].tela),ativacoes[i].seq);
    }
}
static void ui_impacto(const Impacto *imp,unsigned max_linhas,int detalhe){
    static const char *const nomes[]={"VERDE","VESPA","VERMELHA"};
    static const char *const armas[]={"NORMAL","RAPID","STAR","STRONG"};
    unsigned i=0,mostrados=0;char linha[256];
    if(!max_linhas||!imp->n||!ui_restam())return;
    if(detalhe){
        ui_linha(AMARELO," %s #%u | %d/%d atingidos | HP antes/depois | dano | pontos",armas[imp->arma],imp->numero,imp->atingidos,imp->n);
        for(i=0;i<(unsigned)imp->n&&ui_restam()>1;i++){
            const DanoInimigo *d=&imp->alvos[i];
            ui_linha(d->dano?AMARELO:CINZA," #%03u %-9s HP %2d -> %2d   dano %2d   +%d pt",d->nascimento,nomes[d->tipo],d->antes,d->depois,d->dano,d->pontos);
        }
        if(i<(unsigned)imp->n)ui_linha(CINZA," +%u alvos (amplie o terminal)",(unsigned)imp->n-i);
        return;
    }
    snprintf(linha,sizeof linha," %s #%u (%d/%d) HP:",armas[imp->arma],imp->numero,imp->atingidos,imp->n);
    /* Atingidos primeiro, depois os HP inalterados; nunca confundir dano com HP. */
    for(unsigned fase=0;fase<2;fase++)for(i=0;i<(unsigned)imp->n;i++){
        const DanoInimigo *d=&imp->alvos[i];char alvo[40];
        if((d->dano>0)!=(fase==0))continue;
        snprintf(alvo,sizeof alvo," %03u%c:%d>%d(-%d)",d->nascimento,"GVR"[d->tipo],d->antes,d->depois,d->dano);
        if(strlen(linha)+strlen(alvo)+12>ui.largura){
            if(max_linhas==1)goto fim;
            ui_linha(NULL,"%s",linha);--max_linhas;strcpy(linha,"   ");
        }
        ui_juntar(linha,sizeof linha,"%s",alvo);++mostrados;
    }
fim:
    if(mostrados<(unsigned)imp->n)ui_juntar(linha,sizeof linha," +%u alvos",(unsigned)imp->n-mostrados);
    ui_linha(NULL,"%s",linha);
}
static const char *nome_item(int item){
    return item==ITEM_HEALTH?"HEALTH":item==ITEM_ENERGY?"ENERGY":"NENHUM";
}
static const char *nome_drop_resultado(int r){
    return r==DROP_GERADO?"GERADO":r==DROP_LIMITE?"LIMITE":"SEM ITEM";
}
/* A vista dedicada permite conferir taxas por especie e eventos sem
 * esconder a medicao de FPS e o handshake. Dados vem do estado C. */
static void ui_powerups(int detalhe){
    const Jogo *j=&jogo_obs;
    const EventoDrop *d=&j->ultimo_drop;
    const EventoColeta *c=&j->ultima_coleta;
    static const char *const nomes[]={"VERDE","VESPA","VERMELHA"};
    int i, ativos;
    if(!tem_jogo){if(detalhe)ui_secao("POWER-UPS | nenhuma partida iniciada");return;}
    ativos=jogo_coletaveis_ativos(j);
    if(detalhe)ui_secao("POWER-UPS | %s",tela_atual==MON_PARTIDA?"PARTIDA":tela_atual==MON_PAUSA?"PAUSA - tempo congelado":"ULTIMA PARTIDA");
    ui_linha(j->energia_infinita_t>0?VERDE:NULL,
        " ITENS %d/%d | INFINITY %s %.1fs | energia real %.0f/100",
        ativos,MAX_COLETAVEIS,j->energia_infinita_t>0?"ON":"OFF",j->energia_infinita_t,j->energia);
    if(!detalhe){
        if(j->ultimo_gerado.numero || c->numero){
            char linha[160]=" Ult. drop: ";
            if(j->ultimo_gerado.numero)ui_juntar(linha,sizeof linha,"%s ID%02d",nome_item(j->ultimo_gerado.item),ID_INIMIGO_BASE+j->ultimo_gerado.slot);
            else ui_juntar(linha,sizeof linha,"--");
            if(c->numero)ui_juntar(linha,sizeof linha," | coleta: %s HP %d>%d",nome_item(c->item),c->hp_antes,c->hp_depois);
            ui_linha(CINZA,"%s",linha);
        }
        return;
    }
    ui_linha(BRANCO," INIMIGO  H/E/SEM %%   SORTEIOS   SORTEADOS H/E   GERADOS H/E");
    for(i=0;i<N_TIPOS;i++)
        ui_linha(NULL," %-8s %2d/%2d/%2d        %5u       %4u/%-4u    %4u/%-4u",nomes[i],DROP_HEALTH[i],DROP_ENERGY[i],100-DROP_HEALTH[i]-DROP_ENERGY[i],j->drop_tentativas[i],j->drop_sorteados[i][ITEM_HEALTH],j->drop_sorteados[i][ITEM_ENERGY],j->drop_gerados[i][ITEM_HEALTH],j->drop_gerados[i][ITEM_ENERGY]);
    ui_linha(BRANCO," ID  ITEM     MUNDO X,Y       RESTA     ESTADO");
    for(i=0;i<j->n_inimigos;i++){
        const Coletavel *it=&j->coletaveis[i];float x,y;
        if(it->tipo==ITEM_NENHUM)continue;
        jogo_coletavel_posicao(j,it,&x,&y);
        ui_linha(AMARELO," %02d  %-7s  %5.0f,%5.0f    %4.1fs   %s",ID_INIMIGO_BASE+i,nome_item(it->tipo),it->x_mundo,it->y_mundo,it->restante,
            tela_atual==MON_PAUSA?"PAUSA":j->anuncio_t>0?"BANNER":x<SPRITE_TAM/2||x>TELA_LARGURA-SPRITE_TAM/2||y<SPRITE_TAM/2||y>TELA_ALTURA-SPRITE_TAM/2?"FORA DA TELA":it->restante<=DROP_PISCAR_S?"PISCANDO":"VISIVEL");
    }
    if(!ativos)ui_linha(CINZA," Nenhum item no mapa.");
    if(d->numero)ui_linha(NULL," Ult. sorteio #%u %s #%u: %d/100 => %s %s",d->numero,nomes[d->tipo_inimigo],d->origem,d->sorteio,nome_item(d->item),nome_drop_resultado(d->resultado));
    else ui_linha(CINZA," Ult. sorteio: nenhum.");
    d=&j->ultimo_gerado;
    if(d->numero)ui_linha(AMARELO," Ult. drop #%u: %s | ID %02d do inimigo #%u",d->numero,nome_item(d->item),ID_INIMIGO_BASE+d->slot,d->origem);
    if(c->numero)ui_linha(VERDE," Ult. coleta #%u: %s ID %02d | HP %d>%d | efeito %.1f>%.1fs",c->numero,nome_item(c->item),ID_INIMIGO_BASE+c->slot,c->hp_antes,c->hp_depois,c->efeito_antes,c->efeito_depois);
    else ui_linha(CINZA," Ult. coleta: nenhuma.");
    for(i=ITEM_HEALTH;i<N_ITENS;i++)ui_linha(NULL," %-7s coletados %u | expirados %u | bloqueados %u",nome_item(i),j->drop_coletados[i],j->drop_expirados[i],j->drop_bloqueados[i]);
    ui_linha(CINZA," H=Health Boost | E=Infinity Energy | energia sem custo por 5s");
}
static void ui_combate(int detalhe,unsigned reserva){
    const Jogo *j=&jogo_obs;int i,vivos=0,pendentes=0,total=0;
    if(!tem_jogo){ui_secao("04 COMBATE | nenhuma partida iniciada");return;}
    ui_secao("04 COMBATE | %s%s W%d | HP %d/%d | PTS %03d | abates %d",tela_atual==MON_PARTIDA?"":"ULT. ", (const char*[]){"LIGHT","NORMAL","NIGHTMARE"}[j->modo],j->onda,j->vida_meios,VIDA_MEIOS,j->pontos,j->abates);
    for(i=0;i<j->n_inimigos;i++)vivos+=!!j->inimigos[i].ativo;
    for(i=0;i<N_TIPOS;i++){pendentes+=j->restam[i];total+=j->total_onda[i];}
    ui_linha(NULL," Onda: %d vivos / %d a nascer / %d total | dano jog.: -%d HP -%d pt%s%s",vivos,pendentes,total,j->danos_jogadora?j->hp_antes-j->hp_depois:0,j->danos_jogadora?j->perda_pontos:0,j->modo==MODO_NIGHTMARE&&j->fuga_spawn>=0&&j->fuga_spawn<4?" | fuga ":"",j->modo==MODO_NIGHTMARE&&j->fuga_spawn>=0&&j->fuga_spawn<4?(const char*[]){"D","A","W","S"}[j->fuga_spawn]:"");
    ui_powerups(0);
    if(!j->ultimo_impacto.n){ui_linha(CINZA," Nenhum impacto registrado.");return;}
    if(detalhe){
        if(j->ultima_estrela.n)ui_impacto(&j->ultima_estrela,ui_restam(),1);
        if(j->ultima_estrela.numero!=j->ultimo_impacto.numero||!j->ultima_estrela.n)ui_impacto(&j->ultimo_impacto,ui_restam(),1);
    }else{
        const Impacto *imp=j->ultima_estrela.n?&j->ultima_estrela:&j->ultimo_impacto;
        unsigned espaco=ui_restam()>reserva?ui_restam()-reserva:1;
        ui_impacto(imp,espaco>3?3:espaco,0);
        if(ui_restam()>reserva&&imp->numero!=j->ultimo_impacto.numero)ui_impacto(&j->ultimo_impacto,1,0);
        if(ui_restam()>reserva)ui_linha(CINZA," G=verde V=vespa R=vermelha | ID:HP antes>depois(-dano)");
    }
}
static void ui_isa(void){
    unsigned i,n=usados,espaco=ui_restam();
    if(espaco<2)return;
    if(n>espaco-2)n=espaco-2;
    ui_secao("05 ISA | %u/%u tipos recentes | * lote | -- nao observado",n,usados);
    ui_linha(BRANCO," %-14s %-9s %7s %7s %8s  %s","INSTRUCAO","HEX","TOTAL","ACK us","DONE us","RESULTADO");
    for(i=0;i<n;i++){
        const Registro *r=&recentes[i];unsigned op=r->w[0]>>28;char ta[24],td[24];
        tempos(r,ta,sizeof ta,td,sizeof td);
        ui_linha(r->rc||erro_observado(r)?VERMELHO:r->total_ns<0?AMARELO:NULL,
            " %-14s %08" PRIX32 "%c %7" PRIu64 " %7s %8s  %s",nome_op(op),r->w[r->n-1],r->n>1?'*':r->aceito?' ':'?',por_op[op],ta,td,resultado_curto(r));
    }
}
static void painel(int final){
    ns_t agora=util_agora_ns();double seg=(double)(agora-ultima_tela)/1e9;
    uint32_t st=gpu_status();struct winsize ws={0};
    const char *view=getenv("BEE_MONITOR_VIEW");
    int combate=view&&strcmp(view,"combate")==0, sprites=view&&strcmp(view,"sprites")==0, isa=view&&strcmp(view,"isa")==0;
    int powerups=view&&strcmp(view,"powerups")==0;
    int latencia=view&&strcmp(view,"latencia")==0;
    ui=(Painel){96,1000,0,0,0};
    if(tty){
        ui.ao_vivo=1;ui.cor=getenv("NO_COLOR")==NULL;
        if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)==0){if(ws.ws_col>1)ui.largura=ws.ws_col-1;if(ws.ws_row>1)ui.limite=ws.ws_row-1;}
        if(ui.largura>104)ui.largura=104;
        if(final&&ui.limite>1)--ui.limite;
        
        fputs("\033[H",stdout);
    }
    {char titulo[256];
    snprintf(titulo,sizeof titulo," BEE DEFENSE | %s | %s | ACK %" PRIu64 " (%.0f/s) | falhas %" PRIu64 " | inv. %" PRIu64,nome_tela(tela_atual),serial?"SERIAL":"FIFO",palavras_ack,seg>0?(palavras_ack-anterior_palavras)/seg:0.,falhas,invalidas);
    ui_linha(ui.cor?"\033[1;30;43m":BRANCO,"%-*s",(int)ui.largura,titulo);}

    ui_handshake(st);
    if(tem_erro)ui_linha(VERMELHO," ULTIMO ERRO: %s %s | HEX %08" PRIX32 " | errno=%d",ultimo_erro.nome,resultado_curto(&ultimo_erro),ultimo_erro.n?ultimo_erro.w[ultimo_erro.n-1]:0,ultimo_erro.erro);
    if(ui.limite>=40)ui_linha(CINZA," ARM -> FPGA | ACK med/max %.1f/%.1f us | DONE med/max %.1f/%.1f us",amostras_ack?us(soma_ack)/amostras_ack:0.,us(max_ack),amostras_done?us(soma_done)/amostras_done:0.,us(max_done));
    ui_fps();
    if(latencia){ui_latencia();}
    else if(powerups){ui_powerups(1);}
    else if(combate){ui_combate(1,0);}
    else if(sprites){ui_sprites(1);}
    else if(isa){ui_isa();}
    else{
        ui_sprites(0);
        ui_combate(0,usados+2);
        ui_isa();
    }
    if(ui_restam()>0&&ui.limite>=32&&!combate&&!sprites&&!isa&&!powerups&&!latencia)ui_linha(CINZA," Detalhes: BEE_MONITOR_VIEW=combate/sprites/isa/powerups/latencia");
    if(ui.ao_vivo)fputs("\033[J",stdout);
    if(final)puts("=== FIM DA CAPTURA ===");
    fflush(stdout);if(csv)fflush(csv);if(lat_csv)fflush(lat_csv);
    ultima_tela=agora;anterior_palavras=palavras_ack;
}
void mon_iniciar(void){
    const char *m=getenv("BEE_MONITOR"),*path=getenv("BEE_TRACE_CSV");
    ligado=!(m&&strcmp(m,"off")==0);serial=m&&strcmp(m,"serial")==0;stream=m&&strcmp(m,"stream")==0;tty=isatty(STDOUT_FILENO)&&!stream;
    usados=tem_erro=vsync_pendente=0;chamadas=palavras_ack=amostras_ack=amostras_done=falhas=obs_erro=invalidas=locais=anterior_palavras=0;
    soma_ack=max_ack=soma_done=max_done=0;memset(por_op,0,sizeof por_op);
    inicio=ultima_tela=util_agora_ns();
    tem_grafica=tem_jogo=0; fps_n=fps_total=fps_quadros=partida_num=fps_telas=0;
    fps_iniciado=0;tela_atual=MON_INICIO;
    ids_on=ids_pico=ids_pico_partida=ativ_n=0;padroes_usados=sprite_seq=0;
    memset(ids_vis,0,sizeof ids_vis);
    {unsigned i;for(i=0;i<NUM_SPRITES;i++)ids_pat[i]=-1;}
    const char *spath=getenv("BEE_SPRITES_CSV");
    if(ligado&&spath&&*spath){
        sprites_csv=fopen(spath,"w");
        if(sprites_csv){setvbuf(sprites_csv,NULL,_IOFBF,65536);fputs("seq,t_ms,tela,evento,id,padrao,visivel,ids_ativos\n",sprites_csv);}
        else perror("BEE_SPRITES_CSV");
    }
    const char *fpath=getenv("BEE_FPS_CSV");
    if(ligado&&fpath&&*fpath){
        fps_csv=fopen(fpath,"w");
        if(fps_csv)fputs("partida,modo_0light_1normal_2nightmare,amostra,janela_s,fps_jogo,hz_vga,tela_atual,janela,ids_ativos,pico_ids\n",fps_csv);
        else perror("BEE_FPS_CSV");
    }
    if(ligado&&path&&*path){csv=fopen(path,"w");if(csv){setvbuf(csv,NULL,_IOFBF,65536);fputs("id,t_us,operacao,n_palavras,w1,w2,w3,status_pre,status_ack,status_fim,ack_us,done_us,ack_confirmado,isolado,errno,resultado\n",csv);}else perror("BEE_TRACE_CSV");}
    lat_iniciar();
    if(ligado)puts("Monitor ARM-FPGA iniciado (BEE_MONITOR=off/serial/stream; BEE_TRACE_CSV=arquivo.csv).");
}
void mon_atualizar(void){if(ligado&&util_agora_ns()-ultima_tela>=1000000000LL)painel(0);}
void mon_encerrar(void){lat_encerrar();if(ligado)painel(1);if(csv){fclose(csv);csv=NULL;}if(fps_csv){fclose(fps_csv);fps_csv=NULL;}if(sprites_csv){fclose(sprites_csv);sprites_csv=NULL;}ligado=0;}
