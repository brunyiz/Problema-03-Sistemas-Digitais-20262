# ISA do coprocessador gráfico — revisão para PBL03

A especificação corresponde à decodificação em [unidade_controle.v](../../src/unidade_controle.v), às rotinas de [gpu_driver_arm.S](../../software/gpu_driver_arm.S) e à interface de [gpu_driver.h](../../software/gpu_driver.h). A [especificação anterior](ISA.txt) permanece disponível para comparação.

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

## Finalidade das extensões

A integração de um jogo exige alterar a apresentação continuamente, reutilizar os IDs disponíveis e manter primitivas independentes. As extensões abaixo disponibilizam esses controles à aplicação. A justificativa descreve a função de cada recurso na arquitetura implementada. Ela não implica que essa seja a única solução possível nem comprova compatibilidade integral com a execução da etapa anterior.

### SPRITE_PATTERN — opcode C

**Limitação atendida.** O comando SPRITE transporta posição e atributos, mas não possui campo para escolher o desenho. Associar o padrão somente ao ID restringe a reutilização de uma instância: trocar a imagem exigiria outra forma de alterar essa associação.

**Extensão.** SPRITE_PATTERN seleciona um dos 64 padrões da ROM para um dos 32 IDs controláveis. A imagem e a posição podem ser atualizadas separadamente, preservando o formato básico de SPRITE. O comando seleciona imagens já armazenadas, sem realizar upload de pixels.

**Uso efetivo.** `hw_sprite_padrao`, em [bee_gpu.c](../../software/bee_gpu.c), transmite o opcode C. Em [bee_tela.c](../../software/bee_tela.c), essa seleção alterna cursor e mira, quadros de animação da abelha e dos inimigos, padrões dos projéteis e imagens de vida e energia. O texto utiliza o mesmo mecanismo para associar letras e dígitos aos IDs disponíveis. O cache evita repetir uma seleção que permaneceu igual.

### MENU — opcode A

**Limitação atendida.** TILE edita uma posição do mapa, e SCROLL modifica seu deslocamento. Nenhum desses comandos básicos seleciona diretamente qual das duas cenas completas armazenadas na ROM de background será exibida.

**Extensão.** MENU controla um bit de seleção do fundo. A troca altera a cena utilizada pelo motor de background, sem transferir seus pixels pelo ARM a cada transição.

**Uso efetivo.** A rotina `gpu_menu_mode`, acionada pela camada de monitoramento e apresentação, seleciona o modo de fundo na preparação das telas. O comando controla o background. Botões, textos, cursor e transições de interface continuam sob controle da aplicação.

### RECT_SLOT — opcode B

**Limitação atendida.** Uma única configuração de retângulo não conserva duas figuras independentes. Reescrever suas coordenadas substitui a figura anterior. Para utilizar os dois conjuntos de atributos existentes no rasterizador, a interface precisa indicar qual receberá a próxima escrita.

**Extensão.** RECT_SLOT seleciona persistentemente o retângulo 0 ou 1. As duas palavras do comando RECT continuam transportando pontos e cor. A seleção permanece ativa até outro RECT_SLOT.

**Uso efetivo.** `hw_ret` seleciona o slot antes de enviar o retângulo. A barra de energia utiliza o slot 0, e a faixa do banner de onda utiliza o slot 1. Os menus também escolhem slots para os botões e painéis. A seleção permite atualizar ou remover uma figura sem sobrescrever os atributos da outra.

### TRI: seleção de slot na terceira palavra

**Limitação atendida.** A STAR exige dois triângulos conservados simultaneamente. Com apenas um destino para os vértices, o segundo triângulo substituiria o primeiro.

**Extensão.** O bit 0 da terceira palavra seleciona o slot 0 ou 1. A primitiva continua ocupando três palavras, sem um opcode adicional para essa seleção.

**Uso efetivo.** `tela_estrela` envia um triângulo para cada slot. As setas do banner e os elementos triangulares dos menus também utilizam esses destinos. Há dois slots de triângulos no total, compartilhados entre as telas e os efeitos.

### TRI: margem de coordenadas na terceira palavra

**Limitação atendida.** Um impacto próximo à borda pode gerar vértices negativos. Os campos básicos X e Y são sem sinal, e não representam diretamente esses valores. Cortar cada vértice na borda também modifica a geometria da figura.

**Extensão.** O bit 1 da terceira palavra ativa uma codificação com deslocamento de oito unidades. A função `hw_tri`, na camada gráfica C, soma oito às coordenadas antes do envio ao driver. O rasterizador aplica a referência correspondente ao avaliar os pixels. Isso permite representar posições de −8 até 503 em X e de −8 até 247 em Y, conforme as larguras de nove e oito bits. A margem não oferece coordenadas com sinal de alcance irrestrito.

**Uso efetivo.** A STAR envia os triângulos com margem ativa. `jogo_estrela_vertices` limita os vértices entre −8 e largura/altura da tela acrescida de sete. A mesma função fornece a geometria utilizada na colisão. Próximo às bordas, esse limite pode modificar a forma, mas mantém a referência geométrica compartilhada entre cálculo e desenho.

### LOADI, operações ALU e SPRITER — opcodes 7, 8 e 9

Essas extensões formam um caminho de execução com registradores gerais. Sua finalidade arquitetural é diferente das extensões de apresentação utilizadas pela partida.

| Extensão | Função na arquitetura | Relação com a execução |
|---|---|---|
| LOADI — 7 | Carrega um imediato de 24 bits, estendido por zeros, em R0–R15. | Disponibiliza operandos para operações e comandos baseados em registradores. |
| ALU — 8 | Executa soma, subtração, AND ou OR entre registradores e grava o resultado em um registrador. | Utiliza leitura de operandos, ULA e writeback sob controle da UC. |
| SPRITER — 9 | Obtém posição e atributos de um registrador e os aplica ao ID indicado. | Conecta o conteúdo do banco à atualização de sprites. O bit de quadro permite aguardar VBlank antes da escrita. |

O fluxo principal do Bee Defense calcula movimento e regras no ARM e envia os atributos por SPRITE imediato. Portanto, LOADI, ALU e SPRITER não são necessários para a gameplay implementada e não são apresentados como responsáveis por sua animação ou combate. O testbench de execução contém cenários para esse caminho. A existência desses cenários não substitui o resultado registrado de sua execução.

### Atualização direta de SPRITE: mudança de execução

A versão anterior descrevia deslocamento interno em passos de um pixel, com bloqueio da fila até alcançar o destino. Em um jogo, as posições das entidades já são calculadas pela aplicação a cada atualização. Percorrer os pixels intermediários dentro da UC acrescenta uma segunda sequência de movimento e prolonga a ocupação do executor.

A revisão atual limita X e Y pelo datapath e grava a posição de destino. Os estados `SPR_X`, `SPR_Y` e `SPR_COMMIT` realizam essa sequência, sem repetir passos até alcançar o alvo. A suavidade do movimento depende das posições produzidas pela aplicação ao longo dos quadros.

Essa alteração preserva os campos do comando SPRITE, mas modifica sua execução. Portanto, não constitui um novo opcode nem permite afirmar que todo o comportamento da versão anterior permaneceu inalterado. A ULA continua participando efetivamente da limitação das coordenadas, mesmo sem o uso das instruções aritméticas pela partida.

## Compatibilidade e alcance das mudanças

Os opcodes básicos 1–6 mantêm seus campos principais. A revisão acrescenta os opcodes 7–C, utiliza dois bits da última palavra de TRI para slot e margem e altera a execução de SPRITE. Em TRI, slot=0 e margem=0 selecionam o primeiro destino e a referência de coordenadas sem margem. Em RECT, a seleção do slot é um estado persistente que precisa ser considerado na sequência de comandos.

O limite de 32 IDs continua determinado pelo campo de cinco bits. Os 64 padrões são imagens selecionáveis na ROM. O aumento da ROM, por si só, não altera o campo de ID nem disponibiliza 64 sprites controláveis. Da mesma forma, possuir dois slots exige armazenamento e lógica no rasterizador, além dos campos ou comandos que os selecionam.

A documentação explicita essas diferenças. A justificativa funcional das extensões não substitui uma regressão de compatibilidade contra a entrega do PBL 2, cujo resultado completo não está registrado.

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

A documentação histórica desta especificação descreve padrões 0–33, um triângulo e outra atribuição de IDs. O RTL da v08 aceita padrões 0–63, mantém dois triângulos e utiliza a alocação de IDs definida no C. O bit de transparência atua na composição com as camadas inferiores. A seleção de padrão escolhe dados já presentes na ROM. As extensões A/B/C e os campos de slot integram a revisão utilizada pelo Bee Defense.


**Atenção:** o `main.v` mantém contador e VBlank internos, porém `DE1_SOC_golden_top.v` expõe somente os cinco bits inferiores e a assinatura 0x4750.
