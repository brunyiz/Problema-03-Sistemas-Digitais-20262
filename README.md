# 🐝 Bee Defense

*Jogo de defesa em arena com aplicação C, driver Assembly ARM e coprocessador gráfico em FPGA.*

**Universidade Estadual de Feira de Santana — UEFS**

Departamento de Tecnologia — Área de Eletrônica

**Curso** — Bacharelado em Engenharia de Computação  
**Disciplina** — TEC499 — MI Sistemas Digitais  
**Docente** — Angelo Duarte  
**Etapa** — Problema 3 — 2026.2  
**Equipe** — Grupo 04

**Discentes**

- Bruna de Almeida Nascimento
- Carlos Daniel da Silva Jesus
- Diego Mercês Almeida

## Apresentação

Nos problemas anteriores, desenvolvemos os motores gráficos e sua integração em um coprocessador controlado por comandos. No Problema 3, utilizamos essa base para construir o **Bee Defense**, um jogo de defesa em arena executado no Linux do processador ARM da DE1-SoC. O teclado controla o deslocamento pela arena, enquanto o mouse posiciona a mira e comanda os disparos. A FPGA recebe as instruções e produz continuamente a imagem no monitor VGA.

A jogadora controla uma abelha que enfrenta cinco ondas de inimigos. Para avançar, administra vida e energia, alterna entre quatro armas, elimina grupos com a STAR e aproveita coletáveis de vida e energia. As dificuldades LIGHT, NORMAL e NIGHTMARE modificam a quantidade de inimigos e o ritmo da partida. O fluxo inclui menu inicial, tutorial, seleção de dificuldade, pausa, reinício, vitória e derrota com pontuação.

O trabalho integra três responsabilidades. A aplicação C mantém as regras e o estado da partida. O driver Assembly realiza o acesso MMIO e o protocolo de comandos. O coprocessador executa as instruções e combina background, sprites e polígonos na saída VGA. As seções seguintes relacionam cada recurso às funções e aos módulos usados na implementação, aos testes disponíveis e aos resultados registrados na placa.

![Cenário do Bee Defense](preview/cenario_exato_ampliado.png)

*Prévia do cenário reconstruída dos arquivos de imagem utilizados nas memórias gráficas. As capturas dos experimentos aparecem na seção de resultados.*

| Característica | Implementação |
|---|---|
| Plataforma | DE1-SoC, ARM Cortex-A9 sob Linux e FPGA Cyclone V |
| Software | C GNU99 e driver Assembly ARMv7-A |
| Hardware | Verilog, projeto Quartus e memórias MIF |
| Vídeo | VGA 640 × 480, coordenadas lógicas 320 × 240 |
| Controles | Teclado USB e mouse USB, conforme escopo orientado pelo professor |
| Recursos do jogo | Cinco ondas, três dificuldades, quatro armas, pontuação e coletáveis |

## Sumário

- [Manual do sistema](#1-manual-do-sistema)
  - [Definição do problema](#11-definição-do-problema)
  - [Requisitos e rastreabilidade](#12-requisitos-e-rastreabilidade)
  - [Arquitetura e fluxo de dados](#13-arquitetura-e-fluxo-de-dados)
  - [Fundamentação das decisões](#131-fundamentação-das-decisões)
  - [Aplicação e uso efetivo dos módulos](#14-aplicação-e-uso-efetivo-dos-módulos)
  - [Hardware e recursos gráficos](#15-hardware-e-recursos-gráficos)
  - [Plano de testes](#16-plano-de-testes)
  - [Resultados e análise](#17-resultados-e-análise)
  - [Limitações e funcionalidades pendentes](#18-limitações-e-funcionalidades-pendentes-de-confirmação)
  - [Melhorias possíveis](#19-melhorias-possíveis)
- [Manual do usuário](#2-manual-do-usuário)
- [Referências e evidências](#3-referências-e-evidências)

## Documentação de apoio

| Documento | Conteúdo |
|---|---|
| [Software e experimentos](software/README.md) | Regras, organização dos módulos, medições de FPS, entradas, combate e coletáveis |
| [Hardware e testes](src/README.md) | Interface MMIO, memórias, recursos, timing e projeto Quartus |
| [Especificação da ISA](docs/isa/ISA.md) | Campos, instruções, extensões e STATUS da revisão fornecida |
| [Evidências de software](docs/resultados/software/) | Capturas, gráficos e dados CSV |
| [Evidências de hardware](docs/resultados/hardware/) | Capturas de recursos e compilação |
| [Relatórios Quartus](src/output_files/) | Relatórios originais e bitstream fornecido |
| [Relatório do PBL 2](docs/historico/pbl02/README.md) | Documentação da etapa anterior |

## 1. Manual do sistema

### 1.1 Definição do problema

O coprocessador gráfico desenvolvido nas etapas anteriores recebia instruções para controlar elementos gráficos e gerar vídeo VGA. Para formar um console interativo, era necessário integrar esse hardware a uma aplicação que interpretasse entradas, mantivesse o estado de uma partida e atualizasse a cena dentro de um intervalo compatível com a interação humana. O Bee Defense realiza essa integração na DE1-SoC, utilizando o processador ARM sob Linux para as regras do jogo e a FPGA para a execução dos comandos gráficos e a geração de vídeo.

A jogadora movimenta uma abelha por uma arena, mira e dispara contra inimigos distribuídos em ondas, administra vida e energia e acumula pontos. A solução oferece menu, escolha de dificuldade, tutorial, pausa, reinício e tela final. O sistema utiliza teclado e mouse. Conforme orientação do professor informada pela equipe, o acelerômetro não integra a solução.

O sistema herda a ISA e as unidades gráficas do Problema 2. Sua integração exige atenção à compatibilidade das instruções, ao limite de 32 identificadores de sprites, ao sincronismo entre o HPS e a FPGA e ao tempo de processamento das entradas e dos comandos. A versão v08 utiliza também extensões documentadas na ISA do pacote. Os opcodes 1–6 mantêm os formatos básicos da etapa anterior. A v08 acrescenta comandos e campos para padrões e slots, e atualiza a posição de sprite diretamente após limitar as coordenadas. A regressão completa com a versão entregue no PBL 2 permanece sem resultado registrado.

### 1.2 Requisitos e rastreabilidade

#### Requisitos funcionais

| Identificação | Comportamento do Bee Defense | Verificação |
|---|---|---|
| RF01 | Inicializar a GPU e abrir os dispositivos de entrada antes de apresentar o menu | Executar a aplicação após programar a FPGA e observar inicialização e menu. |
| RF02 | Permitir selecionar dificuldade e consultar o tutorial | Percorrer LIGHT, NORMAL, NIGHTMARE e as páginas de instruções. |
| RF03 | Interpretar WASD como deslocamento na arena e mouse como mira e disparo | Observar câmera, alvo e projétil durante uma partida. |
| RF04 | Manter vida, energia, arma, pontuação e progressão por cinco ondas | Comparar alterações do HUD com os eventos de combate. |
| RF05 | Aplicar dano individual e dano em agrupamentos pela arma STAR | Registrar vida dos alvos antes e depois do impacto e conferir pontos de eliminação. |
| RF06 | Suspender a partida, retomar, reiniciar e voltar ao menu | Conferir transições e estado das entidades e temporizadores. |
| RF07 | Exibir vitória ou derrota e a pontuação ao encerrar uma partida | Completar os dois caminhos de encerramento. |
| RF08 | Comandar a cena pela API do driver e pela ISA executada na FPGA | Rastrear chamadas e palavras transmitidas no monitor de comunicação. |
| RF09 | Consultar disponibilidade, aceitação, conclusão e erro de comandos | Observar READY, ACK, BUSY, DONE e ERRO e executar ensaio de comando inválido. |

#### Requisitos não funcionais

| Identificação | Critério | Método de avaliação |
|---|---|---|
| RNF01 | Aplicação em C no Linux do ARM da DE1-SoC e driver de acesso em Assembly ARM | Compilação e execução no HPS e inspeção das funções MMIO. |
| RNF02 | Pelo menos 30 atualizações da lógica por segundo | Contagem de atualizações dividida pelo tempo monotônico real em partida. |
| RNF03 | Resposta a entradas em até 100 ms | Timestamps de entrada, processamento, envio e conclusão, com alcance da medição explicitado. |
| RNF04 | Geração contínua de VGA durante comandos e transições | Ensaio prolongado e observação de sincronismo e artefatos. |
| RNF05 | Preservar compatibilidade com a ISA entregue no PBL 2 | Vetores de regressão e identificação das extensões usadas na v08. |
| RNF06 | Permitir reprodução e manutenção por outra equipe | Fontes, MIFs, projeto Quartus, API, scripts e instruções associados à mesma revisão. |

#### Atendimento e evidências

| Requisito | Solução ou evidência disponível | Situação |
|---|---|---|
| Executar aplicação C no Linux do HPS e gerar vídeo VGA na FPGA | Aplicação modular em `software/`, driver ARM e projeto Quartus em `src/` | Fontes ARM e projeto Quartus disponíveis. Ensaio completo da revisão final sem registro contínuo. |
| Ler teclado e mouse | `bee_input.c` utiliza eventos evdev | Leitura evdev implementada. Ensaio físico de entradas simultâneas sem resultado registrado. |
| Apresentar menu, partida, pausa, reinício e fim | `bee_defense.c`, `bee_menus.c` e `bee_partida.c` | Fluxos implementados em funções de tela e no laço da aplicação. Registro contínuo da revisão final indisponível. |
| Pontuar e eliminar agrupamentos | `bee_jogo.c` calcula dano e pontos. A arma STAR atinge múltiplos alvos | Impactos em grupo registrados nas imagens de combate, com vida e pontuação por alvo. |
| Desenhar por comandos do coprocessador | Aplicação chama a camada gráfica e o driver Assembly | Chamadas gráficas chegam ao Assembly através da camada gráfica e do monitor. TILE e PATTERN ainda são codificados em C. |
| Carregar paleta, tiles e padrões pela API | Recursos gráficos também são inicializados por arquivos MIF, conforme documentação de hardware | Imagens e cor são inicializadas por MIF ou lógica RGB332. A API altera tiles e atributos e seleciona padrões existentes. Carga dinâmica de paleta e padrões não implementada. |
| Atualizar a lógica pelo menos 30 vezes/s | Coletas anteriores à ampliação da STAR, documentadas na seção 1.7 | Todas as janelas documentadas superaram 30/s na versão medida. Coleta da revisão final indisponível. |
| Responder às entradas em até 100 ms | Registros parciais da entrada até DONE | Meta não demonstrada para teclado. Medição não alcança a aparição do pixel. |
| Demonstrar em hardware e documentar desempenho | Arquivos e capturas no pacote | Capturas e relatórios disponíveis. CPU, taxa física VGA e execução contínua final sem medição consolidada. |

### 1.3 Arquitetura e fluxo de dados

```mermaid
flowchart LR
  I[Teclado e mouse USB] --> E[Leitura evdev]
  E --> J[Regras e estados do jogo em C]
  J --> G[Composição e camada gráfica em C]
  G --> D[Driver em Assembly ARM]
  D -->|MMIO: comando e requisição| F[Fila e unidade de controle na FPGA]
  F --> U[Motores de background, sprites e polígonos]
  U --> C[Compositor e conversão de cor]
  C --> V[Controlador VGA e monitor]
  F -->|ACK e STATUS| D
```

O HPS obtém os eventos dos dispositivos pelo Linux. O programa atualiza o estado do jogo e converte as alterações necessárias em chamadas gráficas. O driver codifica comandos e acessa os registradores MMIO. A fila recebe as palavras e a unidade de controle aciona as unidades funcionais. O compositor combina as camadas e a saída VGA permanece ativa independentemente da chegada de um novo comando.

O protocolo distingue aceitação e conclusão. ACK confirma a entrada da palavra na fila. DONE indica que a fila e o executor estão ociosos. VSYNC aguarda o início de VBlank e fornece uma referência para o início do quadro da aplicação. O diagnóstico mede o tempo entre a observação dessa conclusão e o fim dos envios. A comparação com 1,44 ms representa um orçamento nominal de VBlank. O software não observa diretamente a fase física da VGA.

#### 1.3.1 Fundamentação das decisões

**Máquina de estados.** Um sistema interativo precisa associar cada entrada ao contexto em que ela ocorre. Um clique no menu seleciona uma opção, enquanto um clique na partida dispara uma arma. A aplicação organiza esses comportamentos em laços e funções de tela. Menu, seleção de dificuldade, tutorial, partida, pausa e fim representam estados observáveis. A implementação utiliza funções e retornos para conduzir transições. O diagrama de estados da seção seguinte relaciona esses estados às ações de menu e aos resultados da partida.

**Busca passiva e sincronização.** O jogo produz comandos conforme entradas e colisões. Por isso o HPS fornece as palavras à FPGA durante a execução, e a FIFO absorve temporariamente comandos pendentes. Sua profundidade de oito palavras é uma escolha da arquitetura herdada. A taxa de chegada, a ocupação e a duração das esperas ainda precisam ser medidas para fundamentar quantitativamente essa escolha. O protocolo pressupõe que o comando permaneça estável até o ACK. READY indica espaço, BUSY indica atividade e DONE indica que a fila e o executor estão ociosos. VSYNC aguarda o próximo início de VBlank, sem garantir sozinho que todas as atualizações de uma cena sejam atômicas.

**Controle, datapath e ISA.** A unidade de controle decodifica as instruções e seleciona operações e escritas no datapath. Na revisão v08, a ULA é compartilhada pelo limite de coordenadas e pelas extensões aritméticas da ISA. O banco separa registradores visíveis e posições internas de montagem de polígonos. O percurso desses dados e sua utilização na partida são detalhados na seção de hardware.

Na ISA herdada, uma palavra possui 32 bits, com quatro bits de opcode. Retângulos ocupam duas palavras e triângulos três. Os bits de etapa distinguem os pontos e permitem validar sua ordem, enquanto a UC guarda os operandos intermediários. A documentação pública do PBL 2 e a especificação separada divergem sobre o estado de implementação de VSYNC. Essa divergência é uma limitação da referência histórica para os testes de compatibilidade.

**Rasterização e representação de cor.** Uma função de borda compara a posição de um pixel com uma reta orientada entre vértices. Os sinais das três funções permitem determinar a inclusão no triângulo, ideia associada ao algoritmo de Pineda. O rasterizador avalia expressões de borda a partir das diferenças entre posição do pixel e vértices, com aritmética com sinal. A cor RGB332 reserva três bits para vermelho, três para verde e dois para azul, reduzindo o armazenamento de cada pixel para um byte. A conversão para os sinais RGB de saída é realizada pelo hardware.

### 1.4 Aplicação e uso efetivo dos módulos

#### Estado da partida e leitura de entradas

A estrutura `Jogo`, declarada em `bee_jogo.h`, reúne vida, energia, pontuação, onda, dificuldade, posição da câmera, temporizadores e vetores de entidades. `Tiro` mantém posição, velocidade, arma, tempo restante e indicação de atividade. `Inimigo` mantém posição, tipo, vida, animação e tempo até o próximo disparo. O identificador de nascimento distingue entidades diferentes que reutilizam um mesmo slot, o que permite relacionar os registros de dano à entidade correta.

O módulo `bee_input.c` abre os dispositivos evdev com `O_NONBLOCK`. Assim, a leitura consome os eventos disponíveis e permite prosseguir com o quadro. A detecção automática consulta os handlers listados em `/proc/bus/input/devices`; os caminhos também podem ser informados como argumentos. O módulo solicita timestamps monotônicos por `EVIOCSCLOCKID`, necessários para comparar eventos com as marcações de tempo da aplicação.

Teclas mantidas e cliques possuem funções diferentes. O estado mantido de WASD orienta o deslocamento, enquanto pulsos de botão selecionam opções e disparam as armas correspondentes. A transição do menu para a partida bloqueia o reaproveitamento do clique de PLAY como disparo. Na pausa e na retomada, pulsos são limpos e o relógio de quadro é reiniciado.

#### Movimento, colisão e pontuação

A arena virtual ocupa 960 × 720 pixels lógicos, enquanto o monitor apresenta uma janela lógica de 320 × 240. O deslocamento da câmera é armazenado em tiles. A função `jogo_planejar_scroll` mantém uma cadência de três quadros por passo e compensa o deslocamento diagonal com o fator 1/√2. O comando SCROLL desloca o cenário de acordo com essa referência. A aplicação controla os limites da arena e utiliza o mesmo deslocamento na atualização das entidades.

A regra de impacto da STAR utiliza a geometria compartilhada por `jogo_estrela_vertices` e pela apresentação. A hitbox de cada inimigo é comparada à união dos dois triângulos, e cada alvo recebe dano uma vez por impacto. O efeito visual tem duração própria e ocupa os dois slots de triângulos. Impactos posteriores podem substituir a representação visual da estrela, mesmo quando os eventos de dano já foram processados individualmente.

Os inimigos verde, vespa e vermelho concedem respectivamente 1, 5 e 10 pontos por eliminação. O dano à jogadora pode reduzir a pontuação, com limite inferior zero. A apresentação utiliza três dígitos no HUD. A descrição dos experimentos distingue o incremento de um impacto do placar acumulado. Coletáveis reutilizam slots liberados por inimigos e possuem temporizadores de duração e expiração mantidos no estado da partida.

#### Sequência de um quadro

`partida_executar` coordena a partida. A função `hw_quadro_iniciar` envia VSYNC e estabelece o intervalo de tempo do quadro. Em seguida, `in_drenar` lê os eventos disponíveis. O pedido de pausa conduz ao menu e suspende a atualização da partida. Ao retomar, o software restaura a apresentação e reinicia a referência temporal, evitando incluir a duração da pausa no próximo passo de movimento.

Na partida ativa, `jogo_planejar_scroll` calcula o deslocamento da câmera e `jogo_atualizar` aplica as regras. A pontuação é copiada do estado `Jogo` e `jogo_estado` verifica vitória e derrota. A apresentação envia primeiro o deslocamento da câmera, depois sprites, estrela, banner e barra de energia. Essa ordem mantém uma referência comum entre cenário e objetos. Sua execução dentro da janela de VBlank depende do tempo real gasto no processamento e nos envios.

```mermaid
flowchart TD
  A[Inicializar GPU e entradas] --> M[Menu]
  M -->|PLAY| D[Selecionar dificuldade]
  M -->|HOW TO PLAY| T[Tutorial]
  T --> M
  D --> J[Partida]
  J -->|P ou ESC ou botão direito| P[Pausa]
  P -->|RESUME| J
  P -->|RESTART e reinicialização| J
  P -->|RETURN TO MENU| M
  J -->|Vitória ou derrota| F[Tela final e pontuação]
  F --> M
  M -->|EXIT| E[Encerrar]
```

#### Cache e orçamento de sprites

O hardware oferece 32 IDs controláveis, e um padrão de imagem é um recurso distinto do ID. A aplicação mantém em `bee_gpu.c` caches separados para posição/atributos e padrão. A primeira utilização força um envio, pois o estado anterior é desconhecido. Nos quadros seguintes, valores idênticos evitam comandos repetidos. O cache de posição é atualizado após o sucesso do envio. Um sprite oculto recebe uma posição canônica, reduzindo variações desnecessárias.

Menus e textos compartilham os mesmos IDs utilizados pela partida. A camada de apresentação reorganiza esses recursos a cada tela. No banner entre ondas, IDs de inimigos e projéteis podem ser emprestados para texto. NIGHTMARE reserva mais IDs para inimigos e reduz o espaço disponível para projéteis. Os limites e a distribuição completa por dificuldade estão em [Software e experimentos](software/README.md#2-mecânicas-e-restrições).

#### API Assembly e contrato de chamada

O arquivo `gpu_driver_arm.S` centraliza inicialização MMIO, validação, empacotamento, envio e espera. A convenção ARM recebe os primeiros quatro argumentos em r0–r3 e os seguintes na pilha. Rotinas que utilizam registradores preservados os salvam e restauram. A integração C utiliza os protótipos de `gpu_driver.h`. O cabeçalho público declara também `gpu_send_tile(unsigned x, unsigned y, unsigned cor)`, implementada no Assembly, com X 0–39, Y 0–29 e cor RGB332 0–255.

| Função | Parâmetros e efeito | Retorno e restrições |
|---|---|---|
| `gpu_init()` | Abre `/dev/mem`, mapeia 4 KiB a partir de 0xFF200000 e verifica assinatura | 0 ou −1. Exige ponte habilitada e acesso ao dispositivo. |
| `gpu_close()` | Libera mapeamento e descritor | Sem valor de retorno. |
| `gpu_status()` | Lê STATUS com barreiras de memória | Palavra de 32 bits. O chamador interpreta os campos documentados. |
| `gpu_wait_done()` | Espera executor e fila ociosos e verifica erro | 0 ou −1, com `errno`. |
| `gpu_send_word(palavra)` | Transmite uma palavra de 32 bits | Confirma aceitação via ACK. A conclusão deve ser consultada quando necessária. |
| `gpu_send_sprite(id,x,y,visível,espelho,transparente)` | Atualiza posição e atributos | ID 0–31. X/Y lógicos. Espelho combina os eixos. |
| `gpu_send_scroll(direção,quantidade)` | Desloca câmera em tiles | Direção 0–3 e quantidade 1–15. |
| `gpu_send_rectangle(x1,y1,x2,y2,cor)` | Envia os dois pontos e a cor | Duas palavras, limites da tela e cor RGB332. |
| `gpu_send_triangle(x1,y1,x2,y2,x3,y3,cor)` | Envia os vértices em ordem | Três palavras. |
| `gpu_send_triangle_slot(...,flags)` | Seleciona slot e margem na última palavra | Bit 0 seleciona slot, bit 1 ativa margem. |
| `gpu_send_vsync()` | Envia barreira do próximo VBlank | A aceitação da palavra antecede a conclusão da barreira. |
| `gpu_menu_mode(menu)` / `gpu_rectangle_slot(slot)` | Selecionam modo e slot | Parâmetros binários, conforme as extensões documentadas. |

As rotinas de comando retornam 0 ou −1, com erros como EINVAL, ENODEV, ETIMEDOUT e EPROTO. O timeout é implementado por esperas de software, sujeito ao escalonamento Linux. A aplicação utiliza um único produtor de comandos. O envio de polígonos ocupa múltiplas palavras e pode falhar após um envio parcial. A recuperação dessa situação exige um ensaio dirigido, pois não existe rollback documentado da transação completa.

No jogo atual, a seleção de padrões passa por uma palavra crua com opcode C montada na camada gráfica C. O acesso MMIO permanece no Assembly, e a camada gráfica de suporte conhece o formato de TILE e PATTERN. A lógica das regras em bee_jogo.c recebe e atualiza estruturas de jogo. As imagens são preparadas por MIF. A seleção de padrão muda a imagem associada ao ID entre os padrões existentes na ROM.

| Arquivo | Entrada, processamento e saída |
|---|---|
| `bee_defense.c` | Inicializa recursos, conduz a sequência de telas e encerra a aplicação. |
| `bee_input.c` | Lê eventos de teclado e mouse e produz o estado de entrada usado no quadro. |
| `bee_jogo.c` | Recebe entrada e intervalo de tempo. Atualiza movimento, colisões, tiros, energia, inimigos, ondas e pontuação. |
| `bee_partida.c` | Coordena a sequência de sincronização, leitura, atualização das regras e desenho durante a partida. |
| `bee_tela.c`, `bee_menus.c`, `bee_texto.c` | Transformam o estado do jogo em comandos de sprites e polígonos para HUD, menus, texto e efeitos. |
| `bee_gpu.c`, `gpu_driver_arm.S` | A camada C organiza comandos e mantém cache de atributos. O Assembly realiza a comunicação MMIO com a FPGA. |
| `bee_monitor.c` | Reúne medições e histórico de eventos e permite exportar dados para análise. |

Na partida, o disparo STAR conecta as regras ao resultado visual. O C calcula a interseção da área de impacto com as hitboxes dos inimigos e aplica dano uma vez por alvo. O desenho utiliza triângulos enviados ao rasterizador. A pontuação muda quando inimigos são eliminados. A regra da STAR utiliza custo 90 de energia, e o tutorial foi atualizado para apresentar esse mesmo valor.

O fluxo de estados compreende menu, seleção de dificuldade, tutorial, partida, pausa e tela final. Na pausa, RESUME retorna à partida preservando o estado de Jogo. RESTART chama a preparação da câmera, jogo_reiniciar e a reconstrução da tela. RETURN TO MENU encerra o laço da partida. A referência temporal é reiniciada na retomada e no reinício.

### 1.5 Hardware e recursos gráficos

#### Unidade de controle e datapath

A UC da revisão v08 declara os estados IDLE, SPR_X, SPR_Y, SPR_COMMIT, WAIT_QUADRO e WAIT_SPR_QUADRO. Em SPRITE, o datapath seleciona X e o limite 304 para uma subtração na ULA. No ciclo do eixo Y, seleciona Y e 224. A flag de empréstimo determina se o operando está abaixo do limite, e o multiplexador fornece a coordenada limitada. SPR_COMMIT grava posição e atributos no motor. Assim, a mesma ULA participa do caminho de execução das instruções de sprite usadas na partida.

O banco contém 21 palavras de 32 bits. R0–R15 são visíveis às extensões LOADI, ALU e SPRITER. As posições 16–20 guardam operandos de polígonos, com saídas próprias para o rasterizador. A UC seleciona endereço e fonte de escrita, e o datapath escolhe entre imediato e resultado da ULA para writeback. As operações gerais são exercitadas pelo testbench. A partida utiliza principalmente os opcodes 1–6 e A–C, portanto não se atribui à lógica do jogo a execução habitual das extensões aritméticas.

```mermaid
flowchart LR
  IR[IR e campos da instrução] --> UC[Unidade de controle]
  UC -->|endereços e habilitação| B[Banco de registradores]
  B -->|operandos A e B| MX[Seleção de operandos]
  IR -->|X e Y imediatos| MX
  L[Limites 304 e 224] --> MX
  UC -->|operação e eixo| MX
  MX --> U[ULA compartilhada]
  U --> W[Seleção de writeback]
  IR --> W
  W --> B
  U -->|comparação para limite| S[Posição preparada para sprite]
  UC -->|pulso de commit| S
```

#### Síntese e temporização disponíveis

Os relatórios fornecidos são da compilação de 26/11/2026 no Quartus Prime Lite 25.1std.0, build 1129. O Fitter informa 6.646 ALMs necessários, 7.356 ALMs no placement final, 7.004 registradores, 239 M10K e 6 DSP. ALMs necessários e ALMs no placement correspondem a métricas distintas do Fitter. A memória útil é de 1.896.064 bits, e o armazenamento físico utiliza 2.447.360 bits, influenciado pela granularidade dos blocos.

No modelo Slow 1100 mV 85 °C, CLOCK_50 apresenta Fmax 62,55 MHz e setup slack +4,013 ns. O clock de vídeo apresenta Fmax 45,91 MHz e setup slack +7,131 ns. O relatório também lista clocks e caminhos sem restrições, incluindo interfaces HPS. Por isso, esses valores demonstram margem nos clocks citados e exigem análise adicional para concluir sobre o sistema inteiro. A identificação dos pontos inicial e final do caminho crítico permanece pendente na análise consolidada.

![Utilização do FPGA no Fitter](docs/resultados/hardware/01_fitter_summary.png)

Figura — Utilização de recursos na compilação fornecida pela equipe. A análise completa, os slacks de hold/recovery/removal e os links para relatórios estão em [Hardware e testes](src/README.md#6-resultados-de-compilação-no-quartus).

O projeto utiliza a placa DE1-SoC e uma FPGA Cyclone V, com vídeo configurado para 640 × 480 e coordenadas lógicas de 320 × 240. O cenário utiliza tiles e scroll. Os sprites representam abelha, inimigos, tiros e elementos do HUD. Polígonos são utilizados em elementos da interface e no efeito de impacto. A conversão de cor utiliza RGB332. As imagens e os padrões são disponibilizados em arquivos MIF no projeto Quartus.

A busca de comandos é passiva. O HPS fornece palavras pela interface MMIO, uma FIFO de oito palavras as encaminha ao registrador de instrução e a unidade de controle dirige o datapath e os motores gráficos. O controlador de quadro acompanha VBlank. O projeto e os relatórios fornecidos identificam o dispositivo Cyclone V 5CSEMA5F31C6 e a compilação Quartus de novembro. A revisão física da placa permanece sem registro nas evidências.

### 1.6 Plano de testes

A validação combina testbenches RTL, testes C com driver simulado e registros da execução na placa. Os scripts compilam os cenários e encerram com falha quando uma asserção não é satisfeita. O roteiro abaixo relaciona procedimentos, comportamento esperado e evidência disponível.

| Cenário | Procedimento | Resultado esperado | Resultado observado |
|---|---|---|---|
| Inicialização | Programar a FPGA, iniciar Linux e executar o jogo | Menu aparece na VGA e dispositivos respondem | Pendente de registro na versão final |
| Partida e agrupamento | Atingir grupo conhecido com STAR | Dano aplicado uma vez por alvo e pontos correspondentes às eliminações | Pacote relata testes físicos de versão anterior. Repetir na configuração final. |
| Pausa e reinício | Pausar com objetos ativos, retomar e reiniciar | Tempos congelam na pausa. Reinício restaura estado inicial. | Pendente de registro contínuo |
| Entradas simultâneas | Manter WASD, mover mouse e disparar | Deslocamento, mira e disparo respondem durante a mesma partida | Pendente de ensaio específico |
| Comando inválido | Enviar comando inválido em ambiente controlado e consultar status | Erro detectado e comportamento de recuperação documentado | Pendente de registro integrado |
| Desempenho | Registrar timestamps e carga nos três modos | Taxa da lógica ≥ 30/s e resposta ≤ 100 ms | Ver resultados parciais a seguir |

O script `software/tests/rodar.sh` compila os testes da aplicação e do monitor com avisos tratados como erro. O teste de modos utiliza 16 slots de inimigos, dois projéteis inimigos e três projéteis da jogadora em NIGHTMARE, além dos 11 IDs iniciais do HUD e da jogadora. A primeira onda contém 26 verdes, cinco vespas e três vermelhas ao longo da onda. As expectativas foram atualizadas para esses valores. A execução da suíte atualizada permanece sem resultado, pois o ambiente desta revisão é Windows e os testes incluem interfaces Linux evdev. Os testbenches em `testes/` exercitam execução e controle de quadro, com asserções e timeout. Sua aprovação nesta revisão também permanece sem execução registrada.

### Condições de instrumentação

O monitor admite os modos normal, serial e stream, além de off. Em modo serial, a conclusão de comandos inclui espera por DONE e altera a cadência de envio. Os registros de comunicação incluem o campo isolado para identificar medições iniciadas com a GPU ociosa. Uma medição de chamada até ACK inclui o custo do software e das leituras MMIO. DONE é a conclusão observada pelo ARM. Essas medições não determinam o instante físico em que o pixel apareceu na VGA. O campo hz_vga dos CSVs permanece vazio no hardware atual, preservando o formato de arquivo.

### 1.7 Resultados e análise

O README de software da v08 apresenta 496 janelas de aproximadamente um segundo coletadas em versões anteriores à ampliação da STAR. As médias informadas foram 59,517 atualizações/s em LIGHT, 59,524 em NORMAL e 59,524 em NIGHTMARE. Nenhuma janela ficou abaixo de 30/s. A medição conta quadros da aplicação e não mede fisicamente a frequência VGA. As alterações posteriores, incluindo o custo de energia 90, exigem nova coleta para validar a versão final.

![Taxa de atualização por dificuldade](docs/resultados/software/grafico_fps.png)

Figura 1 — Taxa de atualização registrada pela aplicação nas versões e condições descritas no pacote v08. Dados disponíveis em [LIGHT](docs/resultados/software/fps_light.csv), [NORMAL](docs/resultados/software/fps_normal.csv) e [NIGHTMARE](docs/resultados/software/fps_nightmare.csv).

Nos dois testes de latência descritos no pacote, a medida de WASD entre evento evdev e DONE apresentou máximos de 330,622 ms e 512,113 ms, com 3 de 45 e 10 de 109 amostras acima de 100 ms. Os eventos de mira e disparo listados ficaram abaixo de 100 ms nas amostras consideradas. A medição não inclui o intervalo físico entre a ação no dispositivo e o pixel na tela. O documento aponta a cadência de scroll e a associação de eventos pendentes como hipóteses para os picos de WASD, ainda sem prova causal para todos os casos.

![Latência de WASD no segundo teste](docs/resultados/software/grafico_wasd_02.png)

Figura 2 — Amostras de latência de WASD no segundo teste. Dados disponíveis nos arquivos [teste 1](docs/resultados/software/latencia_teste01.csv) e [teste 2](docs/resultados/software/latencia_teste02.csv).

A documentação registra um experimento em que a STAR atingiu sete inimigos e eliminou quatro. As configurações de inimigos diferem entre os ensaios, portanto os números descrevem cenários observados e não uma comparação controlada de desempenho. As imagens e o histórico de impacto registram tipos, dano e pontos observados nos respectivos cenários. A alteração posterior do custo de energia para 90 permanece sem nova coleta identificada.

![Registro do teste da arma STAR](docs/resultados/software/10_star_corrigida_vespas_vermelhas.png)

Figura 3 — Registro de um teste da STAR com múltiplos alvos, conforme documentação fornecida pela equipe.

Os relatórios Quartus e o bitstream fornecidos acompanham a compilação de 26/11/2026. Os recursos, modelos temporais e caminhos sem restrições estão descritos na seção de hardware e nos relatórios originais. O uso de CPU do HPS e a taxa física VGA permanecem sem medição fornecida.

### 1.8 Limitações e funcionalidades pendentes de confirmação

- A v08 utiliza extensões da ISA e atualização direta de posição de sprite. A regressão completa da versão entregue no PBL 2 permanece sem resultado registrado.
- Paleta RGB332 fixa e padrões inicializados por MIF. O carregamento dinâmico desses recursos pela API não está implementado.
- A latência máxima de 100 ms não foi demonstrada para o teclado nas coletas fornecidas. A resposta física até a VGA não foi medida.
- Uso de CPU, entradas simultâneas e fluxo completo da revisão final sem ensaio consolidado fornecido.
- As expectativas da suíte C foram atualizadas. Sua execução em Linux permanece sem resultado registrado.

### 1.9 Melhorias possíveis

Investigar os eventos WASD que excedem a meta com marcações por etapa, repetição de cenários controlados e medição até a VGA. Automatizar a regressão da ISA herdada e a verificação da API. Atualizar os resultados de síntese e desempenho sempre que o bitstream ou a versão da aplicação forem alterados.

## 2. Manual do usuário

### 2.1 Preparação e execução

Conecte monitor VGA, teclado e mouse à DE1-SoC. Programe a FPGA com o bitstream correspondente ao projeto e inicie o Linux no HPS. Na pasta `software`, compile para ARM e execute:

```sh
make
sudo ./bee_defense
```

O pacote informa detecção automática dos dispositivos. Quando necessário, informe os caminhos do mouse e do teclado como argumentos e consulte `/proc/bus/input/devices`. A programação da FPGA e a habilitação da ponte HPS–FPGA dependem do ambiente do laboratório. Os passos específicos de boot e habilitação da ponte utilizados na bancada permanecem pendentes de registro.

### 2.2 Controles

| Controle | Ação |
|---|---|
| W, A, S, D | Movimentar-se pela arena |
| Mouse | Posicionar a mira |
| Botão esquerdo | Disparar e selecionar opções |
| 1, 2, 3, 4 | Selecionar NORMAL, RAPID, STAR e STRONG |
| Botão direito, P ou ESC | Pausar |
| A e D no tutorial | Navegar entre páginas |

No menu, selecione PLAY e uma dificuldade. Durante a partida, acompanhe vida, energia e pontuação na tela. A pausa oferece retomar, reiniciar e retornar ao menu. Ao final, registre a pontuação exibida. Saia pela opção EXIT.

![Menu e diagnóstico da comunicação](docs/resultados/software/01_menu.png)

Figura 4 — Registro do menu e do monitor de diagnóstico fornecido pela equipe. Os campos do monitor auxiliam a interpretar o funcionamento do jogo na bancada.

![Tutorial e taxa registrada](docs/resultados/software/02_tutorial_fps.png)

Figura 5 — Tutorial e informações de execução. A leitura da taxa corresponde à instrumentação da aplicação.

### 2.3 Coleta de resultados na placa

O monitor reúne as informações produzidas durante a execução e pode salvar séries para análise. As variáveis de ambiente permitem selecionar uma visão e um arquivo de saída. Os nomes abaixo identificam coletas distintas, evitando misturar dados de versões ou cenários.

```sh
sudo env BEE_FPS_CSV=fps_normal.csv ./bee_defense
sudo env BEE_MONITOR_VIEW=latencia BEE_INPUT_CSV=latencia_normal.csv ./bee_defense
sudo env BEE_MONITOR_VIEW=isa BEE_TRACE_CSV=comunicacao_normal.csv ./bee_defense
sudo env BEE_MONITOR_VIEW=combate ./bee_defense
sudo env BEE_MONITOR_VIEW=powerups ./bee_defense
```

As séries de FPS apresentadas foram filtradas para a janela PARTIDA e agrupadas por dificuldade. Menu, pausa e transições possuem identificação própria no monitor. Os registros de latência relacionam eventos às etapas de leitura, processamento, envio e observação de DONE. Amostras sem evento associado ou sem conclusão têm tratamento próprio e não representam latência zero.

O modo `BEE_DIAG=1` também contém instrumentação de taxa da lógica, CPU do processo e maior intervalo entre polling e último envio. CPU é calculada pela variação de CLOCK_PROCESS_CPUTIME_ID dividida pelo tempo monotônico da janela. Os valores efetivamente medidos permanecem ausentes nas evidências fornecidas. A taxa de vídeo de 59,52 Hz é calculada pelas constantes de temporização e representa o valor nominal.

## 3. Referências e evidências

- UEFS. Problema 3 — 2026.2, MI Sistemas Digitais.
- Orientações para preparação do relatório, fornecidas pelo professor.
- Repositório do PBL 2: https://github.com/brunyiz/Co-processador-Grafico-em-FPGA-Problema-02
- Pacote Bee_Defense_repositorio_v08.zip, especialmente `README.md`, `software/README.md`, `src/README.md`, `docs/isa/ISA.md` e `docs/resultados/`.
- Avaliação do Grupo A no Problema 2, fornecida pela equipe.
- PINEDA, J. A Parallel Algorithm for Polygon Rasterization. SIGGRAPH, 1988. Referência para as funções de borda utilizadas na fundamentação da rasterização.
