# ISA do coprocessador gráfico — revisão para PBL03

Fonte primária: `src/unidade_controle.v`, `gpu_driver_arm.S`, `gpu_driver.h` e [ISA original fornecida](ISA.txt). Os originais foram preservados. A revisão abaixo documenta as diferenças verificadas, não altera código nem define um novo protocolo.

Palavra de 32 bits, opcode [31:28]. Busca passiva: HPS envia palavras via MMIO, FIFO → IR → UC. Bits reservados devem ser zero; comandos multipartes precisam chegar na ordem.

| Opcode | Nome | Palavras | Campos (além do opcode) |
|---|---|---:|---|
| 1 | TILE | 1 | X[27:22] 0–39, Y[21:17] 0–29, [16:8]=0, RGB332[7:0] |
| 2 | SPRITE | 1 | ID[27:23] 0–31, X[22:14], Y[13:6], vis[5], V[4], H[3], transp[2], [1:0]=0; X≤304/Y≤224 |
| 3 | RECT | 2 | [27:26] etapa 00/01, X[25:17], Y[16:9]; cor[8:1] no P1, bit0=0; P2 [8:0]=0 |
| 4 | TRI | 3 | etapa 00/01/10, X[25:17], Y[16:9]; P1 cor[8:1], bit0=0; P2 [8:0]=0; P3 [8:2]=0, margem[1], slot[0] |
| 5 | VSYNC | 1 | [27:0]=0; aguarda próximo início de VBlank autorizado |
| 6 | SCROLL | 1 | direção[27:26] 0 direita/1 esquerda/2 cima/3 baixo; quantidade[25:22] 1–15; [21:0]=0 |
| 7 | LOADI | 1 | Rd[27:24], imediato[23:0] extensão por zeros |
| 8 | ADDR/SUBR/ANDR/ORR_G | 1 | função[27:26] 00 soma/01 sub/10 AND/11 OR; Rd[25:22], Ra[21:18], Rb[17:14], [13:0]=0 |
| 9 | SPRITER | 1 | Ra[27:24], ID[23:19], quadro[18], [17:0]=0; posição/flags do registrador |
| A | MENU | 1 | [27:1]=0, bit0 seleciona fundo de menu |
| B | RECT_SLOT | 1 | [27:1]=0, bit0 seleciona retângulo 0/1 |
| C | SPRITE_PATTERN | 1 | ID[27:23] 0–31, [22:6]=0, padrão[5:0] 0–63 |

R0–R15 têm 32 bits, separados dos atributos de sprites. SPRITER pode aguardar VBlank. O jogo usa principalmente 1–6 e A–C. TRI margem=1 codifica vértices com +8 para aceitar coordenadas negativas perto da borda; a cor zero remove o polígono. RECT usa seleção B persistente. Existem dois slots de cada tipo no RTL final. A transparência revela camada inferior do compositor, mas não pesquisa outro sprite.

## Exemplos de palavras

- `0xC380002A`: C, ID 7, padrão 42.
- `0xA0000001`: menu ligado.
- `0xB0000001`: selecionar retângulo 1.
- `0x50000000`: VSYNC.
- `0x60400000`: SCROLL direita, um tile.

## STATUS (32 bits)

| Bit | Nome | Efeito |
|---|---|---|
| 0 | ACK | confirmação da captura do REQ pela FIFO |
| 1 | ERRO | UC rejeitou instrução/etapa |
| 2 | READY | FIFO tem espaço |
| 3 | BUSY | fila ou execução tem trabalho |
| 4 | DONE | fila e UC ociosas |
| 15:5 | Reservado / zero | o topo não expõe VBlank nem contador de quadros ao HPS |
| 31:16 | assinatura | 0x4750 |

## API de C para Assembly

Todas as funções de retorno `int` seguem 0 em sucesso, -1 em falha com errno; `gpu_status` devolve palavra de status (ver código para sentinel), `gpu_close` é void. `gpu_init` inicializa mapeamento; `gpu_send_word(w)` envia palavra; `gpu_wait_done` aguarda conclusão global. `gpu_send_sprite(id,x,y,visivel,espelho,transparente)` posiciona; espelho codifica flags no driver. `gpu_send_scroll(d,q)` desloca; `gpu_send_vsync()` envia barreira; `gpu_send_rectangle(x1,y1,x2,y2,cor)` envia duas palavras; `gpu_send_triangle` ou `gpu_send_triangle_slot(...,cor,flags)` envia três (flags bit0 slot, bit1 margem); `gpu_menu_mode(menu)` e `gpu_rectangle_slot(slot)` selecionam estado. TILE possui a função pública `gpu_send_tile(x,y,cor)` já implementada no Assembly. A camada gráfica atual ainda empacota TILE e PATTERN em C e transmite por `gpu_send_word`. Ver [cabeçalho](../../software/gpu_driver.h) e [Assembly](../../software/gpu_driver_arm.S).

## Retificações do documento original

Na documentação histórica, os padrões eram 0–33, havia um triângulo e outra atribuição de IDs. O RTL fornecido na v08 aceita padrões 0–63, mantém dois triângulos e utiliza a alocação de IDs definida no C. O bit de transparência atua na composição com as camadas inferiores. A seleção de padrão escolhe dados já presentes na ROM. As extensões A/B/C e os campos de slot integram a evolução do coprocessador fornecida na v08.


**Atenção:** o `main.v` mantém contador e VBlank internos, porém `DE1_SOC_golden_top.v` expõe somente os cinco bits inferiores e a assinatura 0x4750.
