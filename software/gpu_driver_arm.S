/* =====================================================================
 * gpu_driver_arm.S  -  DRIVER DA GPU EM ASSEMBLY (ARM Cortex-A9, ARMv7-A)
 * ---------------------------------------------------------------------
 * VERSAO COMENTADA. O codigo (instrucoes, rotulos, diretivas) e IDENTICO ao
 * gpu_driver_arm.S original; so foram acrescentados comentarios.
 *
 * ONDE ESTE ARQUIVO SE ENCAIXA
 *   jogo em C  ->  [ESTE DRIVER]  ->  ponte HPS-FPGA  ->  PIOs  ->  FIFO  ->  UC
 *   O ARM enxerga a FPGA como memoria: abre /dev/mem e mapeia (mmap) a
 *   "lightweight HPS-to-FPGA bridge", que comeca no endereco fisico
 *   0xFF200000. Escrever/ler nessa janela e escrever/ler nos PIOs da FPGA.
 *
 * REGISTRADORES (offsets a partir de LW_BASE = 0xFF200000)
 *   +0x00 REG_COMMAND  (ARM escreve)  palavra de 32 bits da ISA grafica
 *   +0x10 REG_REQUEST  (ARM escreve)  bit 0 = REQ, alternado a cada comando
 *   +0x20 REG_STATUS   (ARM le)       bits abaixo; bits 31..16 = 0x4750 ("GP")
 *
 * BITS DO STATUS
 *   bit 0 ACK   (0x01) a FPGA copia aqui o REQ quando consome a palavra
 *   bit 1 ERRO  (0x02) a unidade de controle rejeitou uma instrucao
 *   bit 2 READY (0x04) ha espaco na FIFO para uma nova palavra
 *   bit 3 BUSY  (0x08) a GPU ainda esta processando
 *   bit 4 DONE  (0x10) a fila esvaziou e a GPU terminou tudo
 *
 * PROTOCOLO DE ENVIO (handshake REQ/ACK por alternancia, ver .Lenviar_palavra)
 *   1. espera ACK == REQ atual      (o comando anterior ja foi consumido)
 *   2. espera READY                 (a FIFO de 8 palavras tem vaga)
 *   3. escreve a palavra em REG_COMMAND
 *   4. inverte REQ e escreve em REG_REQUEST   (isto "dispara" o comando)
 *   5. espera ACK == novo REQ       (a FPGA leu a palavra)
 *
 * ISA GRAFICA (opcode nos bits [31:28] da palavra)
 *   0x1 TILE      0x2 SPRITE    0x3 RETANGULO (2 palavras)   0x4 TRIANGULO (3)
 *   0x5 VSYNC     0x6 SCROLL    0xA MODO MENU   0xB SLOT DE RETANGULO
 *   0xC PADRAO DE SPRITE (nao tem funcao propria: use gpu_send_word)
 *
 * API EXPORTADA (convencao ARM AAPCS: args em r0-r3, depois pilha; retorno
 * em r0; 0 = sucesso, -1 = erro com errno preenchido)
 *   gpu_init gpu_close gpu_status gpu_wait_done gpu_send_word
 *   gpu_send_scroll gpu_send_tile gpu_send_sprite gpu_send_vsync
 *   gpu_send_triangle gpu_send_triangle_slot gpu_send_rectangle
 *   gpu_menu_mode gpu_rectangle_slot gpu_mmio_write32 gpu_mmio_read32
 *
 * CODIGOS DE ERRO (errno)
 *   EINVAL(22) argumento fora da faixa   ENODEV(19) ponte/FPGA ausente
 *   ETIMEDOUT(110) a FPGA nao respondeu  EPROTO(71) a FPGA marcou ERRO
 *
 * CONVENCAO AAPCS USADA NAS ROTINAS
 *   r0-r3 argumentos/retorno (podem ser destruidos por chamadas)
 *   r4-r11 "callee-saved": quem usa precisa salvar no inicio (push) e
 *          restaurar no fim (pop) - por isso todo push/pop abaixo
 *   r12 (ip) registrador temporario;  lr = endereco de retorno;  sp = pilha
 *   Argumentos 5+ ficam na pilha: depois de um push de N registradores, o
 *   quinto argumento esta em [sp, #4*N].
 * ===================================================================== */
/* Driver de baixo nivel da GPU para ARM Cortex-A9 (ARMv7-A, Linux EABI).
 * A aplicacao/menu em C chama esta API. Este arquivo faz validacao,
 * codificacao da ISA grafica, MMIO e handshake REQ/ACK com a FIFO.
 */
/* Diretivas do montador: sintaxe unificada ARM/Thumb, alvo ARMv7-A (Cortex-A9),
 * codigo gerado em modo ARM (instrucoes de 32 bits), secao de codigo (.text). */
.syntax unified
.arch armv7-a
.arm
.text

/* Constantes (.equ): endereco fisico da ponte, tamanho da janela mapeada,
 * deslocamentos dos registradores (ver quadro no topo) e mascaras do STATUS. */
.equ LW_BASE,       0xFF200000
.equ LW_SPAN,       0x1000
.equ REG_COMMAND,   0x00
.equ REG_REQUEST,   0x10
.equ REG_STATUS,    0x20
.equ ACK,           0x01
.equ ERRO,          0x02
.equ READY,         0x04
.equ BUSY,          0x08
.equ DONE,          0x10
.equ GPU_ID,        0x4750

/* MACRO SET_ERRNO n: grava o codigo de erro n em errno.
 * __errno_location() devolve em r0 o ENDERECO da variavel errno da thread;
 * o str guarda o numero la. Destroi r0, r1 (e r2/r3/r12 por causa da chamada). */
/* Define errno sem precisar manter uma camada de driver em C. */
.macro SET_ERRNO number
    bl __errno_location
    mov r1, #\number
    str r1, [r0]
.endm

/* MACRO LOAD32 reg,valor: carrega constante de 32 bits (que nao cabe num
 * imediato de mov). movw poe os 16 bits baixos (zerando os altos), movt os altos. */
.macro LOAD32 reg, value
    movw \reg, #(\value & 0xffff)
    movt \reg, #((\value >> 16) & 0xffff)
.endm

/* MACRO CMP_CONST reg,valor: compara com constante grande; usa r12 como auxiliar. */
.macro CMP_CONST reg, value
    movw r12, #\value
    cmp \reg, r12
.endm

/* ---------------------------------------------------------------------
 * int gpu_init(void)
 * Abre /dev/mem, mapeia a ponte (0xFF200000, 4 KiB) e confere se a FPGA
 * responde com a assinatura 0x4750. Idempotente: se ja mapeado, retorna 0.
 * Retorno: 0 ok; -1 com errno (EACCES sem sudo, ENODEV, ETIMEDOUT...).
 * Registradores: r4 = descritor de arquivo; r5 = temporario do mmap; r8 = errno salvo.
 * --------------------------------------------------------------------- */
.global gpu_init
.type gpu_init, %function
gpu_init:
    push {r4-r8, lr}             /* salva callee-saved + endereco de retorno */
    ldr r0, =gpu_mmio_base       /* r0 = &gpu_mmio_base */
    ldr r1, [r0]                 /* r1 = base ja mapeada (0 = ainda nao) */
    cmp r1, #0
    bne .Linit_ok                /* ja mapeado: nada a fazer, vai para o sucesso */

    ldr r0, =.Ldevmem_path       /* arg1 = caminho "/dev/mem" */
    movw r1, #0x1002          /* O_RDWR | O_SYNC em Linux ARM */
    movt r1, #0x10               /* arg2 = O_RDWR|O_SYNC (0x101002): O_SYNC evita cache/reordenacao no MMIO */
    bl open                      /* open("/dev/mem", flags) -> r0 = fd (negativo em erro) */
    cmp r0, #0
    blt .Linit_fail              /* open falhou: errno ja preenchido por open */
    mov r4, r0                   /* r4 = fd */
    ldr r1, =gpu_mem_fd          /* r1 = &gpu_mem_fd */
    str r4, [r1]                 /* guarda o fd para o gpu_close */

    /* mmap64(NULL, 0x1000, PROT_READ|PROT_WRITE, MAP_SHARED, fd,
     *        (off64_t)0xFF200000). O argumento de 64 bits comeca em sp+8. */
    sub sp, sp, #16              /* reserva 16 bytes: argumentos 5 e 6 do mmap64 vao na pilha */
    str r4, [sp]                 /* [sp+0] = fd (arg 5) */
    mov r0, #0                   /* arg1 = addr NULL: o kernel escolhe o endereco virtual */
    mov r1, #LW_SPAN             /* arg2 = tamanho 0x1000 */
    mov r2, #3                   /* arg3 = PROT_READ|PROT_WRITE */
    mov r3, #1                   /* arg4 = MAP_SHARED: as escritas chegam ao hardware */
    movw r5, #(LW_BASE & 0xffff) /* offset fisico 0xFF200000 (parte baixa)... */
    movt r5, #((LW_BASE >> 16) & 0xffff)
    str r5, [sp, #8]             /* [sp+8]  = offset, palavra baixa (64 bits alinhados em 8) */
    mov r5, #0                   /* r5 = 0 */
    str r5, [sp, #12]            /* [sp+12] = offset, palavra alta = 0 */
    bl mmap64                    /* r0 = endereco virtual da ponte (ou MAP_FAILED) */
    add sp, sp, #16              /* libera os 16 bytes de pilha */
    cmn r0, #1               /* MAP_FAILED == -1 */
    beq .Linit_map_failed

    ldr r1, =gpu_mmio_base       /* r1 = &gpu_mmio_base */
    str r0, [r1]                 /* guarda o endereco mapeado: a ponte esta valida a partir daqui */
    /* Sincroniza o estado inicial do ACK com o REQ atual. */
    ldr r1, [r0, #REG_REQUEST]   /* r1 = REQ atual lido do PIO REQUEST (r0 = base mapeada) */
    and r1, r1, #ACK             /* r1 = bit 0 = valor que o ACK deve ter */
    mov r0, #ACK                 /* r0 = mascara do bit ACK */
    LOAD32 r2, 5000              /* r2 = timeout 5000 ms */
    bl .Lwait_bits               /* espera STATUS.ACK == REQ e confere a assinatura 0x4750 */
    cmp r0, #0
    bne .Linit_wait_failed       /* falhou (ETIMEDOUT ou ENODEV): desfaz tudo */
/* Sucesso: retorna 0 (tambem e o destino quando a ponte ja estava mapeada). */
.Linit_ok:
    mov r0, #0
    pop {r4-r8, pc}

/* ---- Caminhos de erro de gpu_init. close()/munmap() podem sobrescrever errno,
 * entao cada um guarda o errno original em r8 e o restaura no fim. ---- */
.Linit_map_failed:
    /* Guarda errno antes de fechar o descritor. */
    bl __errno_location          /* r0 = &errno */
    ldr r8, [r0]                 /* r8 = errno do mmap (r8 sobrevive as chamadas) */
    mov r0, r4                   /* r0 = fd aberto */
    bl close                     /* fecha o descritor */
    ldr r1, =gpu_mem_fd
    mvn r2, #0                   /* r2 = -1 */
    str r2, [r1]                 /* marca gpu_mem_fd como fechado */
    bl __errno_location
    str r8, [r0]                 /* restaura o errno do mmap */
    b .Linit_fail
.Linit_wait_failed:
    bl __errno_location
    ldr r8, [r0]                 /* r8 = errno de wait_bits (ETIMEDOUT/ENODEV) */
    bl gpu_close                 /* desfaz mapeamento e fecha o fd */
    bl __errno_location
    str r8, [r0]                 /* restaura o errno original */
/* Saida de erro comum de gpu_init: retorna -1. */
.Linit_fail:
    mvn r0, #0
    pop {r4-r8, pc}
.size gpu_init, .-gpu_init       /* tamanho da funcao (para depuradores/ferramentas) */
.ltorg                           /* despeja aqui o literal pool dos ldr r,=rotulo (alcance do pc-relativo) */

/* ---------------------------------------------------------------------
 * int gpu_close(void)
 * Desfaz o mapeamento (munmap) e fecha /dev/mem. Seguro de chamar varias
 * vezes: so age sobre o que estiver aberto. Sempre retorna 0.
 * --------------------------------------------------------------------- */
.global gpu_close
.type gpu_close, %function
gpu_close:
    push {r4-r6, lr}
    ldr r4, =gpu_mmio_base       /* r4 = &gpu_mmio_base */
    ldr r5, [r4]                 /* r5 = endereco mapeado */
    cmp r5, #0
    beq .Lclose_fd               /* nada mapeado: pula para o close do fd */
    mov r0, r5
    mov r1, #LW_SPAN             /* arg2 = tamanho da janela */
    bl munmap                    /* munmap(base, 0x1000) */
    mov r0, #0
    str r0, [r4]                 /* marca como desmapeado */
.Lclose_fd:
    ldr r4, =gpu_mem_fd          /* r4 = &gpu_mem_fd */
    ldr r5, [r4]                 /* r5 = fd */
    cmp r5, #0
    blt .Lclose_done             /* fd < 0: ja estava fechado */
    mov r0, r5
    bl close                     /* close(fd) */
    mvn r0, #0
    str r0, [r4]                 /* gpu_mem_fd = -1 */
.Lclose_done:
    mov r0, #0
    pop {r4-r6, pc}
.size gpu_close, .-gpu_close
.ltorg

/* ---------------------------------------------------------------------
 * uint32_t gpu_status(void)
 * Le o registrador STATUS (bits no topo do arquivo). Devolve 0 se a ponte
 * ainda nao foi mapeada. O 'b' final (em vez de 'bl') e uma tail call: a
 * rotina gpu_mmio_read32 retorna direto para quem chamou gpu_status.
 * --------------------------------------------------------------------- */
.global gpu_status
.type gpu_status, %function
gpu_status:
    ldr r1, =gpu_mmio_base
    ldr r1, [r1]                 /* r1 = base mapeada */
    cmp r1, #0
    moveq r0, #0                 /* sem ponte: retorna 0 */
    bxeq lr
    add r0, r1, #REG_STATUS      /* r0 = endereco do STATUS (base + 0x20) */
    b gpu_mmio_read32            /* le e retorna o valor */
.size gpu_status, .-gpu_status
.ltorg

/* ---------------------------------------------------------------------
 * .Lwait_bits (interno)
 * Aguarda ate que (STATUS & mascara) == esperado, por no maximo N ms.
 * entrada: r0 = mascara, r1 = valor esperado, r2 = timeout em ms
 * saida:   r0 = 0 ok | -1 com errno = ENODEV (assinatura errada/ponte ausente)
 *          ou ETIMEDOUT (estourou o tempo)
 * A cada volta le o STATUS (com dmb) e dorme 1 ms para nao ocupar a CPU.
 * --------------------------------------------------------------------- */
/* Interno: espera (STATUS & r0) == r1, por ate r2 milissegundos.
 * Tambem confere a assinatura do periférico para detectar MMIO incorreto.
 */
.type .Lwait_bits, %function
.Lwait_bits:
    push {r4-r8, lr}
    mov r4, r0                 /* mascara */
    mov r5, r1                 /* valor esperado */
    mov r6, r2                 /* timeout em ms */
.Lwait_loop:
    ldr r8, =gpu_mmio_base       /* recarrega a base a cada volta (gpu_close pode te-la zerado) */
    ldr r8, [r8]
    cmp r8, #0
    beq .Lwait_no_device         /* sem base: ENODEV */
    dmb sy                       /* barreira: ordena o acesso ao periferico */
    ldr r7, [r8, #REG_STATUS]    /* r7 = STATUS lido da FPGA */
    dmb sy                       /* barreira apos a leitura */
    lsr r0, r7, #16              /* r0 = bits 31..16 (assinatura) */
    movw r1, #GPU_ID             /* r1 = 0x4750 esperado */
    cmp r0, r1
    bne .Lwait_no_device         /* assinatura errada: nao e a GPU -> ENODEV */
    and r0, r7, r4               /* r0 = STATUS & mascara */
    cmp r0, r5                   /* igual ao esperado? */
    beq .Lwait_ok                /* sim: sucesso */
    cmp r6, #0                   /* ainda nao: sobrou tempo? */
    beq .Lwait_timeout           /* nao: estourou o timeout */
    movw r0, #1000             /* usleep(1000) */
    bl usleep
    sub r6, r6, #1               /* 1 ms a menos no orcamento */
    b .Lwait_loop                /* tenta de novo */
.Lwait_no_device:
    SET_ERRNO 19               /* ENODEV */
    mvn r0, #0
    pop {r4-r8, pc}
.Lwait_timeout:
    SET_ERRNO 110              /* ETIMEDOUT */
    mvn r0, #0
    pop {r4-r8, pc}
.Lwait_ok:
    mov r0, #0
    pop {r4-r8, pc}
.size .Lwait_bits, .-.Lwait_bits
.ltorg

/* ---------------------------------------------------------------------
 * .Lenviar_palavra (interno)
 * Envia UMA palavra de 32 bits pelo handshake REQ/ACK do topo do arquivo.
 * entrada: r0 = palavra   saida: r0 = 0 ok | -1 com errno
 * Todas as funcoes gpu_send_* terminam chamando esta rotina.
 * r4 = palavra; r5 = bit REQ (0/1); r8 = base mapeada.
 * --------------------------------------------------------------------- */
/* Interno: envia uma palavra e espera ACK alternar. r0 = palavra. */
.type .Lenviar_palavra, %function
.Lenviar_palavra:
    push {r4-r8, lr}
    mov r4, r0                   /* r4 = palavra a enviar */
    ldr r8, =gpu_mmio_base
    ldr r8, [r8]                 /* r8 = base mapeada */
    cmp r8, #0
    beq .Lsend_no_device         /* sem ponte: ENODEV */
    add r0, r8, #REG_REQUEST     /* r0 = endereco do registrador REQUEST */
    bl gpu_mmio_read32           /* le o REQ atual */
    mov r5, r0
    and r5, r5, #ACK             /* r5 = bit REQ atual (0 ou 1) */
/* Passo 1: espera ACK == REQ (o comando anterior ja foi consumido). */
    mov r0, #ACK
    mov r1, r5
    LOAD32 r2, 30000             /* timeout 30000 ms */
    bl .Lwait_bits
    cmp r0, #0
    bne .Lsend_return            /* erro (ETIMEDOUT/ENODEV): propaga */
/* Passo 2: espera READY (ha vaga na FIFO). */
    mov r0, #READY
    mov r1, #READY
    LOAD32 r2, 30000
    bl .Lwait_bits
    cmp r0, #0
    bne .Lsend_return

/* Passo 3: escreve a palavra em REG_COMMAND (com barreiras e readback). */
    ldr r8, =gpu_mmio_base
    ldr r8, [r8]
    add r0, r8, #REG_COMMAND
    mov r1, r4
    bl gpu_mmio_write32
/* Passo 4: inverte o bit REQ (toggle) e escreve em REG_REQUEST: isto
 * dispara o comando; a FPGA so le COMMAND quando o REQ muda. */
    eor r5, r5, #ACK
    ldr r8, =gpu_mmio_base
    ldr r8, [r8]
    add r0, r8, #REG_REQUEST
    mov r1, r5
    bl gpu_mmio_write32
/* Passo 5: espera ACK == novo REQ (a FPGA leu a palavra). O resultado de
 * wait_bits (0 ok / -1 erro) fica em r0 e e devolvido ao chamador. */
    mov r0, #ACK
    mov r1, r5
    LOAD32 r2, 30000
    bl .Lwait_bits
.Lsend_return:
    pop {r4-r8, pc}
.Lsend_no_device:
    SET_ERRNO 19               /* ENODEV */
    mvn r0, #0
    pop {r4-r8, pc}
.size .Lenviar_palavra, .-.Lenviar_palavra
.ltorg

/* ---------------------------------------------------------------------
 * int gpu_send_word(uint32_t palavra)
 * Envia uma palavra crua da ISA. E a forma de usar instrucoes sem funcao
 * propria (ex.: opcode 0xC, padrao do sprite: 0xC0000000 | id<<23 | padrao).
 * Tail call: o retorno e o de .Lenviar_palavra.
 * --------------------------------------------------------------------- */
/* Envia uma palavra da ISA grafica pela mesma FIFO/handshake. */
.global gpu_send_word
.type gpu_send_word, %function
gpu_send_word:
    b .Lenviar_palavra
.size gpu_send_word, .-gpu_send_word

/* ---------------------------------------------------------------------
 * int gpu_wait_done(void)
 * Espera a GPU terminar TUDO (BUSY=0 e DONE=1, ate 120 s). Depois confere o
 * bit ERRO: se a FPGA rejeitou alguma instrucao, retorna -1 com EPROTO.
 * --------------------------------------------------------------------- */
.global gpu_wait_done
.type gpu_wait_done, %function
gpu_wait_done:
    push {r4-r6, lr}
    mov r0, #(BUSY | DONE)       /* mascara: so BUSY e DONE */
    mov r1, #DONE                /* esperado: BUSY=0, DONE=1 */
    LOAD32 r2, 120000            /* timeout 120000 ms */
    bl .Lwait_bits
    cmp r0, #0
    bne .Ldone_return            /* timeout/ENODEV: propaga o erro */
    bl gpu_status                /* r0 = STATUS */
    tst r0, #ERRO                /* o bit ERRO esta ligado? */
    beq .Ldone_success           /* nao: sucesso */
    SET_ERRNO 71               /* EPROTO: FPGA rejeitou instrucao */
    mvn r0, #0
    b .Ldone_return
.Ldone_success:
    mov r0, #0
.Ldone_return:
    pop {r4-r6, pc}
.size gpu_wait_done, .-gpu_wait_done
.ltorg

/* ---------------------------------------------------------------------
 * CODIFICADORES PRIVADOS DA ISA (.Lpack_*)
 * Montam a palavra de 32 bits de cada instrucao: mascaram cada campo ao seu
 * tamanho, deslocam para a posicao e juntam com orr. O opcode vai em [31:28].
 * Nao enviam nada; so devolvem a palavra em r0. r12 e temporario.
 * --------------------------------------------------------------------- */
/* Codificadores privados da ISA grafica. */
/* .Lpack_scroll: r0 = direcao (0 dir, 1 esq, 2 cima, 3 baixo), r1 = quantidade.
 *   palavra = 0x6<<28 | dir[27:26] | qtd[25:22] */
.type .Lpack_scroll, %function
.Lpack_scroll:
    and r0, r0, #3
    lsl r0, r0, #26
    and r1, r1, #15
    lsl r1, r1, #22
    orr r0, r0, r1
    mov r12, #6                  /* r12 = 6 ... */
    lsl r12, r12, #28            /* ... << 28 = opcode SCROLL */
    orr r0, r0, r12
    bx lr
.size .Lpack_scroll, .-.Lpack_scroll
.ltorg

/* .Lpack_tile: r0 = x (0..39), r1 = y (0..29), r2 = cor RGB332.
 *   palavra = 0x1<<28 | x[27:22] | y[21:17] | cor[7:0] */
.type .Lpack_tile, %function
.Lpack_tile:
    and r0, r0, #63
    lsl r0, r0, #22
    and r1, r1, #31
    lsl r1, r1, #17
    orr r0, r0, r1
    and r2, r2, #255
    orr r0, r0, r2
    mov r12, #1
    lsl r12, r12, #28
    orr r0, r0, r12
    bx lr
.size .Lpack_tile, .-.Lpack_tile
.ltorg

/* .Lpack_sprite: r0 = id, r1 = x, r2 = y, r3 = visivel; pilha: espelho, transp.
 *   palavra = 0x2<<28 | id[27:23] | x[22:14] | y[13:6] | vis[5] | mirV[4] | mirH[3] | transp[2]
 *   Os dois ultimos argumentos ficam em [sp,#12] e [sp,#16] apos o push de 3 regs. */
.type .Lpack_sprite, %function
.Lpack_sprite:
    push {r4, r5, lr}
    ldr r4, [sp, #12]           /* espelhamento, argumento 5 */
    ldr r5, [sp, #16]           /* transparencia, argumento 6 */
    and r0, r0, #31
    lsl r0, r0, #23
    ubfx r1, r1, #0, #9        /* X: 9 bits; evita AND #511 invalido */
    lsl r1, r1, #14
    orr r0, r0, r1
    and r2, r2, #255
    lsl r2, r2, #6
    orr r0, r0, r2
    and r3, r3, #1
    lsl r3, r3, #5
    orr r0, r0, r3
    and r1, r4, #2
    lsl r1, r1, #3             /* bit 1 -> espelho vertical no bit 4 */
    orr r0, r0, r1
    and r1, r4, #1
    lsl r1, r1, #3             /* bit 0 -> espelho horizontal no bit 3 */
    orr r0, r0, r1
    and r1, r5, #1
    lsl r1, r1, #2             /* transparencia no bit 2 */
    orr r0, r0, r1
    mov r12, #2
    lsl r12, r12, #28
    orr r0, r0, r12
    pop {r4, r5, pc}
.size .Lpack_sprite, .-.Lpack_sprite
.ltorg

/* .Lpack_vsync: palavra = 0x5<<28 (sem campos; a UC espera o VBlank). */
.type .Lpack_vsync, %function
.Lpack_vsync:
    mov r0, #5
    lsl r0, r0, #28
    bx lr
.size .Lpack_vsync, .-.Lpack_vsync
.ltorg

/* .Lpack_triangle: r0 = etapa (0,1,2), r1 = x, r2 = y, r3 = cor (so na etapa 0).
 *   palavra = 0x4<<28 | etapa[27:26] | x[25:17] | y[16:9] | cor[8:1]
 *   Um triangulo sao 3 palavras (um vertice por etapa). */
.type .Lpack_triangle, %function
.Lpack_triangle:
    and r0, r0, #3
    lsl r0, r0, #26
    ubfx r1, r1, #0, #9
    lsl r1, r1, #17
    orr r0, r0, r1
    and r2, r2, #255
    lsl r2, r2, #9
    orr r0, r0, r2
    and r3, r3, #255
    lsl r3, r3, #1
    orr r0, r0, r3
    mov r12, #4
    lsl r12, r12, #28
    orr r0, r0, r12
    bx lr
.size .Lpack_triangle, .-.Lpack_triangle
.ltorg

/* .Lpack_rectangle: mesmo formato do triangulo com opcode 0x3, em 2 etapas
 *   (etapa 0 = canto 1 + cor; etapa 1 = canto 2). */
.type .Lpack_rectangle, %function
.Lpack_rectangle:
    and r0, r0, #3
    lsl r0, r0, #26
    ubfx r1, r1, #0, #9
    lsl r1, r1, #17
    orr r0, r0, r1
    and r2, r2, #255
    lsl r2, r2, #9
    orr r0, r0, r2
    and r3, r3, #255
    lsl r3, r3, #1
    orr r0, r0, r3
    mov r12, #3
    lsl r12, r12, #28
    orr r0, r0, r12
    bx lr
.size .Lpack_rectangle, .-.Lpack_rectangle
.ltorg

/* ---------------------------------------------------------------------
 * int gpu_send_scroll(unsigned direcao, unsigned quantidade)
 * Rola o fundo em tiles de 8 px, com volta (wrap). direcao 0..3, quantidade 1..15.
 * Fora da faixa: -1 com EINVAL e NADA e enviado. Comparacoes sem sinal (bhi/blo).
 * --------------------------------------------------------------------- */
.global gpu_send_scroll
.type gpu_send_scroll, %function
gpu_send_scroll:
    push {r4, lr}
    cmp r0, #3                   /* direcao > 3 ? */
    bhi .Lbad_arg_scroll
    cmp r1, #1                   /* quantidade < 1 ? */
    blo .Lbad_arg_scroll
    cmp r1, #15                  /* quantidade > 15 ? */
    bhi .Lbad_arg_scroll
    bl .Lpack_scroll             /* r0 = palavra montada */
    bl .Lenviar_palavra          /* envia; r0 = resultado */
    pop {r4, pc}
.Lbad_arg_scroll:
    SET_ERRNO 22               /* EINVAL */
    mvn r0, #0
    pop {r4, pc}
.size gpu_send_scroll, .-gpu_send_scroll
.ltorg

/* ---------------------------------------------------------------------
 * int gpu_send_tile(unsigned x, unsigned y, unsigned cor)
 * Pinta um tile 8x8 do fundo. x 0..39, y 0..29, cor 0..255 (RGB332).
 * --------------------------------------------------------------------- */
.global gpu_send_tile
.type gpu_send_tile, %function
gpu_send_tile:
    push {r4, lr}
    cmp r0, #39
    bhi .Lbad_arg_tile
    cmp r1, #29
    bhi .Lbad_arg_tile
    cmp r2, #255
    bhi .Lbad_arg_tile
    bl .Lpack_tile
    bl .Lenviar_palavra
    pop {r4, pc}
.Lbad_arg_tile:
    SET_ERRNO 22
    mvn r0, #0
    pop {r4, pc}
.size gpu_send_tile, .-gpu_send_tile
.ltorg

/* ---------------------------------------------------------------------
 * int gpu_send_sprite(id, x, y, visivel, espelho, transparente)
 * Posiciona um dos 32 sprites 16x16: id 0..31 | x 0..304 | y 0..224 |
 * visivel 0/1 | espelho 0..3 (bit0 horizontal, bit1 vertical) | transp. 0/1.
 * O padrao desenhado NAO e escolhido aqui (use gpu_send_word, opcode 0xC).
 * Args 5 e 6 na pilha: apos push de 8 regs ficam em [sp,#32] e [sp,#36].
 * Tudo e validado antes de enviar; erro -> -1 com EINVAL.
 * --------------------------------------------------------------------- */
.global gpu_send_sprite
.type gpu_send_sprite, %function
gpu_send_sprite:
    push {r4-r10, lr}
    mov r4, r0                 /* id */
    mov r5, r1                 /* x */
    mov r6, r2                 /* y */
    mov r7, r3                 /* visible */
    ldr r8, [sp, #32]          /* espelho */
    ldr r9, [sp, #36]          /* transparente */
    cmp r4, #31
    bhi .Lbad_arg_sprite
    CMP_CONST r5, 304
    bhi .Lbad_arg_sprite
    CMP_CONST r6, 224
    bhi .Lbad_arg_sprite
    cmp r7, #1
    bhi .Lbad_arg_sprite
    cmp r8, #3
    bhi .Lbad_arg_sprite
    cmp r9, #1
    bhi .Lbad_arg_sprite
/* Repassa espelho e transparente pela pilha (args 5 e 6 de .Lpack_sprite). */
    sub sp, sp, #8
    str r8, [sp]
    str r9, [sp, #4]
    mov r0, r4
    mov r1, r5
    mov r2, r6
    mov r3, r7
    bl .Lpack_sprite
    add sp, sp, #8
    bl .Lenviar_palavra
    pop {r4-r10, pc}
.Lbad_arg_sprite:
    SET_ERRNO 22
    mvn r0, #0
    pop {r4-r10, pc}
.size gpu_send_sprite, .-gpu_send_sprite
.ltorg

/* ---------------------------------------------------------------------
 * int gpu_send_vsync(void)
 * Instrucao VSYNC (0x5<<28): a unidade de controle so a conclui no inicio do
 * proximo VBlank. Depois use gpu_status()/gpu_wait_done() para esperar.
 * --------------------------------------------------------------------- */
.global gpu_send_vsync
.type gpu_send_vsync, %function
gpu_send_vsync:
    mov r0, #5
    lsl r0, r0, #28
    b .Lenviar_palavra
.size gpu_send_vsync, .-gpu_send_vsync
.ltorg

/* ---------------------------------------------------------------------
 * gpu_send_triangle_slot(x1,y1,x2,y2,x3,y3,cor,flags) / gpu_send_triangle(...,cor)
 * Triangulo preenchido em 3 palavras (um vertice por palavra). O 8o argumento
 * de ..._slot (flags, na pilha) escolhe o SLOT do triangulo (bit0: 0 ou 1) e a
 * MARGEM (bit1: coordenadas com folga, permite pontas fora da tela). Os flags
 * vao nos bits [1:0] da 3a palavra. gpu_send_triangle e o caso flags = 0.
 * Faixas: sem margem x 0..319, y 0..239; com margem x 0..511, y 0..255; cor 0..255.
 * Pilha: x3 [sp,#40], y3 [sp,#44], cor [sp,#48] (9 regs + 4 de alinhamento).
 * --------------------------------------------------------------------- */
.global gpu_send_triangle_slot
.type gpu_send_triangle_slot, %function
gpu_send_triangle_slot:
    ldr r12, [sp, #12]         /* bit 0 = slot; bit 1 = margem (+8) */
    b .Ltriangle_inicio          /* compartilha o corpo com gpu_send_triangle */
.size gpu_send_triangle_slot, .-gpu_send_triangle_slot

.global gpu_send_triangle
.type gpu_send_triangle, %function
gpu_send_triangle:
    mov r12, #0                  /* sem flags: slot 0, sem margem */
.Ltriangle_inicio:
    push {r4-r11, lr}
    sub sp, sp, #4               /* alinhamento da pilha em 8 bytes (AAPCS) */
    mov r11, r12                 /* r11 = flags */
    mov r4, r0                 /* x1 */
    mov r5, r1                 /* y1 */
    mov r6, r2                 /* x2 */
    mov r7, r3                 /* y2 */
    ldr r8, [sp, #40]          /* x3 */
    ldr r9, [sp, #44]          /* y3 */
    ldr r10, [sp, #48]         /* cor */
/* Valida flags (0..3) e as coordenadas conforme a margem. */
    cmp r11, #3                  /* flags > 3 ? */
    bhi .Lbad_arg_triangle
    tst r11, #2                  /* bit 1 (margem) ligado? */
    bne .Ltriangle_com_margem
/* Limites SEM margem (tela logica 320x240). */
    CMP_CONST r4, 319
    bhi .Lbad_arg_triangle
    CMP_CONST r6, 319
    bhi .Lbad_arg_triangle
    CMP_CONST r8, 319
    bhi .Lbad_arg_triangle
    CMP_CONST r5, 239
    bhi .Lbad_arg_triangle
    CMP_CONST r7, 239
    bhi .Lbad_arg_triangle
    CMP_CONST r9, 239
    bhi .Lbad_arg_triangle
    b .Ltriangle_cor
/* Limites COM margem. */
.Ltriangle_com_margem:
    CMP_CONST r4, 511
    bhi .Lbad_arg_triangle
    CMP_CONST r6, 511
    bhi .Lbad_arg_triangle
    CMP_CONST r8, 511
    bhi .Lbad_arg_triangle
    cmp r5, #255
    bhi .Lbad_arg_triangle
    cmp r7, #255
    bhi .Lbad_arg_triangle
    cmp r9, #255
    bhi .Lbad_arg_triangle
/* Cor 0..255. */
.Ltriangle_cor:
    cmp r10, #255
    bhi .Lbad_arg_triangle
/* Palavra 1/3: vertice 1 + cor (etapa 0). */
    mov r0, #0
    mov r1, r4
    mov r2, r5
    mov r3, r10
    bl .Lpack_triangle
    bl .Lenviar_palavra
    cmp r0, #0
    bne .Ltriangle_return
/* Palavra 2/3: vertice 2 (etapa 1). */
    mov r0, #1
    mov r1, r6
    mov r2, r7
    mov r3, #0
    bl .Lpack_triangle
    bl .Lenviar_palavra
    cmp r0, #0
    bne .Ltriangle_return
/* Palavra 3/3: vertice 3 (etapa 2) + flags nos bits [1:0]. */
    mov r0, #2
    mov r1, r8
    mov r2, r9
    mov r3, #0
    bl .Lpack_triangle
    orr r0, r0, r11              /* injeta SLOT e MARGEM na ultima palavra */
    bl .Lenviar_palavra
.Ltriangle_return:
    add sp, sp, #4               /* devolve a reserva de alinhamento */
    pop {r4-r11, pc}
.Lbad_arg_triangle:
    SET_ERRNO 22
    mvn r0, #0
    b .Ltriangle_return
.size gpu_send_triangle, .-gpu_send_triangle
.ltorg

/* ---------------------------------------------------------------------
 * int gpu_send_rectangle(x1, y1, x2, y2, cor)
 * Retangulo preenchido em 2 palavras (cantos opostos). x 0..319, y 0..239,
 * cor 0..255. Cantos com x1==x2 ou y1==y2 dao EINVAL (area zero).
 * O slot (0/1) e escolhido antes por gpu_rectangle_slot.
 * 5o argumento (cor) na pilha: apos push de 6 regs, em [sp,#24].
 * --------------------------------------------------------------------- */
.global gpu_send_rectangle
.type gpu_send_rectangle, %function
gpu_send_rectangle:
    push {r4-r8, lr}
    mov r4, r0                 /* x1 */
    mov r5, r1                 /* y1 */
    mov r6, r2                 /* x2 */
    mov r7, r3                 /* y2 */
    ldr r8, [sp, #24]          /* cor */
    CMP_CONST r4, 319
    bhi .Lbad_arg_rectangle
    CMP_CONST r6, 319
    bhi .Lbad_arg_rectangle
    CMP_CONST r5, 239
    bhi .Lbad_arg_rectangle
    CMP_CONST r7, 239
    bhi .Lbad_arg_rectangle
    cmp r4, r6                   /* x1 == x2: area zero */
    beq .Lbad_arg_rectangle
    cmp r5, r7                   /* y1 == y2: area zero */
    beq .Lbad_arg_rectangle
    cmp r8, #255
    bhi .Lbad_arg_rectangle
    mov r0, #0
    mov r1, r4
    mov r2, r5
    mov r3, r8
    bl .Lpack_rectangle
    bl .Lenviar_palavra
    cmp r0, #0
    bne .Lrectangle_return
    mov r0, #1
    mov r1, r6
    mov r2, r7
    mov r3, #0
    bl .Lpack_rectangle
    bl .Lenviar_palavra
.Lrectangle_return:
    pop {r4-r8, pc}
.Lbad_arg_rectangle:
    SET_ERRNO 22
    mvn r0, #0
    pop {r4-r8, pc}
.size gpu_send_rectangle, .-gpu_send_rectangle
.ltorg

/* ---------------------------------------------------------------------
 * gpu_mmio_write32(endereco, valor)  /  gpu_mmio_read32(endereco)
 * Acesso de 32 bits ao periferico com barreiras (dmb sy) antes e depois, para
 * o ARM nao reordenar nem fundir acessos. A escrita faz READBACK: ler de volta o
 * mesmo endereco obriga a escrita a terminar no barramento antes de continuar.
 * --------------------------------------------------------------------- */
.global gpu_mmio_write32
.type gpu_mmio_write32, %function
gpu_mmio_write32:
    dmb sy
    str r1, [r0]
    dmb sy
    ldr r2, [r0]               /* readback: conclui a escrita no barramento */
    dmb sy
    bx lr
.size gpu_mmio_write32, .-gpu_mmio_write32

.global gpu_mmio_read32
.type gpu_mmio_read32, %function
gpu_mmio_read32:
    dmb sy
    ldr r0, [r0]
    dmb sy
    bx lr
.size gpu_mmio_read32, .-gpu_mmio_read32

/* ---------------------------------------------------------------------
 * DADOS
 * Rodata: .Ldevmem_path = "/dev/mem" (terminado em zero).
 * bss:    gpu_mmio_base = endereco virtual da ponte (0 = nao mapeada).
 * data:   gpu_mem_fd    = descritor de /dev/mem (-1 = fechado).
 * --------------------------------------------------------------------- */
.section .rodata
.Ldevmem_path:
    .asciz "/dev/mem"

.bss
.align 2
gpu_mmio_base:
    .word 0
.data
.align 2
gpu_mem_fd:
    .word -1

/* Marca a pilha como NAO executavel (exigencia do linker no Linux). */
.section .note.GNU-stack,"",%progbits

/* ---------------------------------------------------------------------
 * EXTENSOES DA ISA BEE DEFENSE (1 palavra cada, mesmo handshake)
 * gpu_menu_mode(menu)    opcode 0xA: bit 0 = 1 modo menu (imagem), 0 = jogo.
 * gpu_rectangle_slot(s)  opcode 0xB: escolhe o retangulo 0/1 dos proximos
 *                        gpu_send_rectangle.
 * Argumento fora de 0..1 -> -1 com EINVAL (.Lbee_bad). Opcode somado ao arg.
 * O padrao do sprite (opcode 0xC) usa gpu_send_word.
 * --------------------------------------------------------------------- */
/* Extensoes da ISA Bee Defense: 1 palavra; caminho MMIO/FIFO normal. */
.text
.align 2
.global gpu_menu_mode
.type gpu_menu_mode, %function
gpu_menu_mode:
    cmp r0, #1
    bhi .Lbee_bad
    orr r0, r0, #0xA0000000
    b .Lenviar_palavra
.global gpu_rectangle_slot
.type gpu_rectangle_slot, %function
gpu_rectangle_slot:
    cmp r0, #1
    bhi .Lbee_bad
    orr r0, r0, #0xB0000000
    b .Lenviar_palavra
.Lbee_bad:
    push {r4, lr}
    SET_ERRNO 22
    mvn r0, #0
    pop {r4, pc}
.ltorg
