# 🐝 Bee Defense

*Jogo de defesa em arena com aplicação C, driver Assembly ARM e coprocessador gráfico em FPGA.*

**Universidade Estadual de Feira de Santana (UEFS)**

Departamento de Tecnologia: Área de Eletrônica

**Curso**: Bacharelado em Engenharia de Computação  
**Disciplina**: TEC499 (MI Sistemas Digitais)  
**Docente**: Angelo Duarte  
**Etapa**: Problema 3 (2026.2)  
**Equipe**: Grupo 04

**Autores (Grupo 04)**

- Bruna de Almeida Nascimento
- Carlos Daniel da Silva Jesus
- Diego Mercês Almeida

## Apresentação

O **Bee Defense** é um jogo de defesa em arena executado no Linux do processador ARM da DE1-SoC. O projeto utiliza os motores gráficos e o coprocessador controlado por comandos desenvolvidos nas etapas anteriores. O teclado controla o deslocamento pela arena, enquanto o mouse posiciona a mira e comanda os disparos. A FPGA recebe as instruções e produz continuamente a imagem no monitor VGA.

O jogador controla uma abelha em uma partida de sobrevivência com ondas de inimigos, armas e coletáveis. A descrição a seguir apresenta as regras, a implementação e as evidências da entrega.

![Cenário do Bee Defense](media/preview/cenario_exato_ampliado.png)

*Prévia do cenário reconstruída dos arquivos de imagem utilizados nas memórias gráficas. As capturas dos experimentos aparecem na seção de resultados.*

## Demonstração do projeto

![Bancada com a DE1-SoC, teclado e mouse](media/fotos/de1_soc_teclado_mouse.jpeg)

*Bancada utilizada nos experimentos físicos do Bee Defense.*

![Tela inicial do jogo no monitor VGA](media/fotos/tela_inicial.jpeg)

*Tela inicial registrada durante a execução na placa.*

### Gameplay

| Demonstração | Registro |
|---|---|
| LIGHT | [Vídeo do modo LIGHT](https://github.com/user-attachments/assets/7cf9c1b6-2515-47ce-aa78-c1ce3653766e) |
| NORMAL | [Vídeo do modo NORMAL](https://github.com/user-attachments/assets/94093d4d-33eb-4b25-8ef2-79472b618312) |
| NIGHTMARE | [Vídeo do modo NIGHTMARE](https://github.com/user-attachments/assets/8d5dd6fa-67b2-41cf-85bc-d26515e1ad19) |
| HOW TO PLAY | [Vídeo do tutorial](https://github.com/user-attachments/assets/0c779b07-998d-413a-96ad-4bbd449e2aca) |
| STAR | [Vídeo da correção do dano em área](https://github.com/user-attachments/assets/7de86bf6-b291-45f7-9cd3-94e4f2f6a029) |

https://github.com/user-attachments/assets/8d5dd6fa-67b2-41cf-85bc-d26515e1ad19

*Demonstração do modo NIGHTMARE.*

As cinco gravações estão reunidas na [galeria de vídeos](media/videos/README.md). O [atlas dos 64 padrões](media/fotos/sprites/atlas_64_sprites.png) reúne os elementos gráficos armazenados na ROM de sprites.

## Sumário

- [Manual do sistema](#1-manual-do-sistema)
  - [Definição do problema](#11-definição-do-problema)
  - [Objetivos do projeto](#111-objetivos-do-projeto)
  - [Evolução do Problema 2 para o Problema 3](#112-evolução-do-problema-2-para-o-problema-3)
  - [Finalidade das extensões da ISA](#113-finalidade-das-extensões-da-isa)
  - [Escopo e dinâmica do jogo](#12-escopo-e-dinâmica-do-jogo)
  - [Arquitetura e fluxo de dados](#13-arquitetura-e-fluxo-de-dados)
  - [Fundamentação teórica](#131-fundamentação-teórica)
  - [Aplicação e uso efetivo dos módulos](#14-aplicação-e-uso-efetivo-dos-módulos)
  - [Execução sequencial e ausência de mutex](#141-execução-sequencial-e-ausência-de-mutex)
  - [Tempo, entradas e tratamento de falhas](#142-tempo-entradas-e-tratamento-de-falhas)
  - [Sequência de um quadro](#sequência-de-um-quadro)
  - [Cache e orçamento de sprites](#cache-e-orçamento-de-sprites)
  - [API Assembly e contrato de chamada](#api-assembly-e-contrato-de-chamada)
  - [Percurso completo de um ataque STAR](#143-percurso-completo-de-um-ataque-star)
  - [Hardware e recursos gráficos](#15-hardware-e-recursos-gráficos)
  - [Testes e validação](#16-testes-e-validação)
  - [Resultados e análise](#17-resultados-e-análise)
  - [Limitações da entrega](#18-limitações-da-entrega)
  - [Melhorias possíveis](#19-melhorias-possíveis)
- [Manual do usuário](#2-manual-do-usuário)
- [Referências](#3-referências)

## Documentação de apoio

| Documento | Conteúdo |
|---|---|
| [Software e experimentos](software/README.md) | Regras, organização dos módulos, medições de FPS, entradas, combate e coletáveis |
| [Hardware e testes](src/README.md) | Interface MMIO, memórias, recursos, timing e projeto Quartus |
| [Especificação da ISA](docs/isa/ISA.md) | Campos, instruções, extensões e STATUS implementados nesta revisão |
| [Evidências de software](docs/resultados/software/) | Capturas, gráficos e dados CSV |
| [Evidências de hardware](docs/resultados/hardware/) | Capturas de recursos e compilação |
| [Relatórios Quartus](src/output_files/) | Relatórios de compilação e bitstream do projeto |
| [Histórico do desenvolvimento](docs/historico/) | Notas e documentação das revisões anteriores |
| [Galeria de vídeos](media/videos/README.md) | Demonstrações do jogo e dos testes |
| [Texto do capítulo para o site](docs/TEXTO_SITE_PBL03.md) | Apresentação do Bee Defense com as mesmas definições e limites do relatório técnico |

## 1. Manual do sistema

### 1.1 Definição do problema

O coprocessador gráfico desenvolvido nas etapas anteriores recebia instruções para controlar elementos gráficos e gerar vídeo VGA. Para formar um console interativo, era necessário integrar esse hardware a uma aplicação que interpretasse entradas, mantivesse o estado de uma partida e atualizasse a cena dentro de um intervalo compatível com a interação humana. O Bee Defense realiza essa integração na DE1-SoC, utilizando o processador ARM sob Linux para as regras do jogo e a FPGA para a execução dos comandos gráficos e a geração de vídeo.

O Problema 3 solicita aplicação C integrada ao driver Assembly ARM e ao coprocessador, com teclado e mouse, pontuação, progressão, pausa, reinício e fim de jogo. Estabelece pelo menos 30 atualizações da lógica por segundo e resposta às entradas em até 100 ms. O acelerômetro não integra esta etapa, conforme orientação do professor.

A integração precisa conciliar a quantidade limitada de instâncias gráficas, a comunicação HPS–FPGA e o tempo gasto para ler entradas, processar regras e enviar comandos. Essas condições orientam a distribuição dos sprites, a organização do laço e a seleção das alterações transmitidas a cada quadro.

#### 1.1.1 Objetivos do projeto

O objetivo geral do projeto é utilizar o coprocessador gráfico desenvolvido nas etapas anteriores como parte de um jogo interativo completo na DE1-SoC. A aplicação transforma entradas de teclado e mouse em alterações do estado da partida e em comandos executados pela FPGA, mantendo a geração contínua do vídeo.

Na implementação do Bee Defense, esse objetivo se desdobra em:

- Organizar as regras em C, separando o estado da partida das rotinas de apresentação e do acesso ao hardware.
- Integrar o teclado e o mouse ao controle de movimento, mira, armas, menus e pausa.
- Construir uma partida com cinco ondas, dificuldades, combate, pontuação, coletáveis e condições de vitória e derrota.
- Utilizar os recursos gráficos em funções observáveis: background e SCROLL no cenário, sprites em personagens e interface, retângulos em elementos de tela e triângulos no efeito de ataque em área.
- Centralizar no driver Assembly ARM o acesso MMIO e a comunicação com o coprocessador, documentando os formatos herdados da ISA e as extensões efetivamente utilizadas.
- Relacionar os testes e as medições às exigências de atualização da lógica, resposta às entradas e funcionamento dos blocos gráficos, distinguindo os resultados disponíveis das validações pendentes.

#### 1.1.2 Evolução do Problema 2 para o Problema 3

O Problema 2 concentrou-se na construção do coprocessador e na demonstração de seu acionamento por instruções. No Problema 3, essa infraestrutura atende a uma aplicação cujo estado muda continuamente em função das entradas, dos temporizadores e das colisões. A comparação abaixo relaciona a implementação descrita no [relatório do PBL 2 preservado no histórico do Git](https://github.com/brunyiz/Problema-03-Sistemas-Digitais-20262/blob/986eea0/docs/historico/pbl02/README.md) à entrega desta etapa.

| Aspecto | Registro do Problema 2 | Implementação do Problema 3 |
|---|---|---|
| Aplicação no ARM | Menu de demonstração pelo terminal, com envio de comandos gráficos escolhidos pelo usuário. | Jogo em C com laço de atualização, entidades, combate, menus e encerramento da partida. |
| Entradas e interação | Parâmetros fornecidos pelo menu de demonstração. | Eventos evdev de teclado e mouse controlam deslocamento, mira, disparos, seleção de armas e transições de tela. |
| Organização do software | Menu e driver distribuídos entre arquivos C e Assembly. | Módulos separados para regras, entradas, telas, partida, utilitários, comunicação gráfica e monitoramento. |
| Driver | Inicialização, esperas e envio ainda estavam em C, com rotinas de empacotamento e acesso MMIO em Assembly. | Mapeamento e protocolo MMIO concentrados em `gpu_driver_arm.S`; a divisão do empacotamento entre C e Assembly está descrita na seção da API. |
| Atualização de sprites | Movimento em malha fechada de aproximadamente um pixel por passo, com demora e bloqueio da fila relatados na entrega anterior. | A UC limita X e Y pelo datapath e grava a posição de destino, sem percorrer os pixels intermediários. O jogo calcula o movimento das entidades em C. |
| ULA e banco de registradores | O relatório descrevia comparações de posição e armazenamento temporário dos vértices, com integração questionada na avaliação. | Limitação das coordenadas de SPRITE pelo datapath compartilhado, além do armazenamento dos operandos de polígonos. |
| Representação gráfica | Demonstração de tiles, sprites, retângulos, triângulos e scroll. | Esses recursos compõem cenário, câmera, personagens, tiros, HUD, menus e efeitos de combate. A seleção de padrões permite alternar imagens de personagens e projéteis. |
| Estado e progressão | A demonstração era orientada ao envio de instruções individuais. | `Jogo` mantém vida, energia, dificuldade, ondas, entidades e temporizadores. Pausa preserva a partida e reinício restaura seu estado inicial. |
| Sincronização | O relatório anterior descrevia VSYNC associado ao pulso de início de VBlank, sem unidade dedicada de controle de quadro. | Inclusão de `unidade_controle_quadro.v` e organização dos envios a partir da referência de quadro. |
| Evidências | Observações na placa e registros da demora no movimento de sprites. | Inclusão de testes automatizados, instrumentação de software e relatórios de síntese e temporização. |

#### 1.1.3 Finalidade das extensões da ISA

A ISA utiliza palavras de 32 bits, com opcode em `[31:28]`. A revisão v08 preserva os formatos básicos dos opcodes 1–6 e acrescenta comandos e campos para reutilizar imagens e conservar figuras independentes. A tabela relaciona as extensões às necessidades da partida.

| Extensão | Limitação atendida | Uso na implementação |
|---|---|---|
| SPRITE_PATTERN — C | SPRITE não possui campo para selecionar o desenho associado ao ID. | Troca de quadros de animação, cursor/mira, letras, dígitos, projéteis e indicadores, entre os 64 padrões da ROM. |
| MENU — A | TILE e SCROLL não selecionam diretamente uma cena completa da ROM de fundo. | Seleção do background na preparação das telas, sem retransmissão dos pixels pelo ARM. |
| RECT_SLOT — B | A escrita em um único conjunto de atributos substituiria o retângulo anterior. | Seleção independente dos dois slots. A barra de energia usa o 0, e a faixa do banner usa o 1. |
| Slot de TRI — bit 0 da terceira palavra | A STAR precisa conservar dois triângulos simultaneamente. | Um triângulo em cada slot, também compartilhados com setas e elementos de menus. |
| Margem de TRI — bit 1 da terceira palavra | Vértices próximos às bordas podem assumir coordenadas negativas, ausentes no formato básico sem sinal. | Codificação deslocada em oito unidades e vértices limitados ao intervalo aceito. |

LOADI, ALU e SPRITER, opcodes 7–9, disponibilizam carga de operandos, operações em registradores e atualização de sprite a partir do banco. Esses recursos integram a arquitetura, mas não são necessários para o fluxo principal da partida, que calcula as posições no ARM e transmite SPRITE imediato.

Além dos campos adicionais, SPRITE passou a atualizar diretamente o destino, em lugar do movimento interno pixel a pixel da entrega anterior. A preservação do formato básico não implica preservação integral do comportamento. O caminho de execução está detalhado em [Unidade de controle e datapath](#unidade-de-controle-e-datapath), e os campos e chamadas constam na [especificação da ISA](docs/isa/ISA.md#finalidade-das-extensões).

### 1.2 Escopo e dinâmica do jogo

A partida organiza os recursos gráficos em personagens, projéteis, interface e cenário. As regras abaixo definem a experiência do jogador; a seção de aplicação descreve como elas são processadas.

#### Menu, tutorial e início da partida

O programa inicia o acesso à GPU e aos dispositivos de entrada e apresenta o menu principal. PLAY conduz à seleção de dificuldade, HOW TO PLAY abre o tutorial e EXIT encerra a execução. O tutorial apresenta os controles e os recursos da partida em páginas navegadas por A e D. Os botões são descritos por uma estrutura com limites, texto, cor normal e cor de destaque. A posição do cursor define qual botão recebe destaque, e o clique seleciona sua ação.

Ao iniciar uma partida, a função de preparação centraliza a câmera, chama `jogo_reiniciar`, limpa os elementos da tela anterior e monta o HUD. O estado começa com cinco corações completos, energia 100, pontuação zero e primeira onda.

#### Movimento e câmera

A abelha permanece no centro lógico da tela, em (160,120). WASD modifica a posição da câmera na arena virtual de 960 × 720 pixels e desloca o cenário e as entidades em relação ao jogador. O fundo usa repetição de textura, enquanto o software limita o deslocamento ao espaço da arena. A relação entre coordenadas lógicas e saída do monitor está descrita em [Composição e saída VGA](#composição-e-saída-vga).

O movimento ocorre em passos de tile de oito pixels, com cadência de três quadros. Na diagonal, acumuladores e o fator 1/√2 compensam os dois eixos. A função `jogo_planejar_scroll` calcula o passo, e `hw_camera_mover` o traduz em comandos SCROLL. A aplicação mantém o deslocamento acumulado e envia seu inverso ao retornar ao menu ou reiniciar, restaurando a câmera e as cercas da arena.

O mouse controla uma mira independente. O disparo parte do centro da abelha e segue a direção normalizada até o centro do anel da mira. A imagem da abelha alterna padrões para animar as asas e utiliza espelhamento horizontal conforme a direção. Ao receber dano, sua visibilidade é alternada por um intervalo curto para produzir o efeito de piscar.

#### Armas e energia

As teclas 1 a 4 selecionam a arma. O perfil de cada disparo guarda o padrão de imagem, o dano e o custo de energia. O projétil registra a arma no momento em que é criado, preservando seu efeito quando o jogador troca de arma durante o voo.

| Tecla | Arma | Dano interno | Energia por disparo | Acionamento |
|---|---|---:|---:|---|
| 1 | NORMAL | 2 | 8 | Um disparo por clique |
| 2 | RAPID | 1 | 4 | Disparos enquanto o botão permanece pressionado, com intervalo de 0,12 s |
| 3 | STAR | 6 por alvo | 90 | Um disparo por clique, com impacto em área |
| 4 | STRONG | 4 | 16 | Um disparo por clique |

O dano é contabilizado em unidades inteiras compatíveis com `vida_meios`. Cada coração do jogador representa duas dessas unidades. Os projéteis do jogador se deslocam a 240 pixels lógicos/s e são desativados ao sair da tela ou ultrapassar o alcance de 215 pixels a partir da abelha. Um disparo só é criado quando existe slot livre e energia suficiente. O custo é descontado após a obtenção do slot. A energia regenera 22 unidades/s, com atraso de 0,7 s após o último disparo que consumiu energia.

#### Inimigos, ondas e dificuldades

Há três tipos de inimigos. Sua vida inicial é calculada como duas vezes o valor da tabela `TIPO_VIDA`, mantendo a mesma unidade utilizada para o dano dos tiros. As velocidades abaixo são os valores-base da configuração, sujeitos à progressão e ao modo da partida.

| Inimigo | Vida interna inicial | Velocidade-base em pixels lógicos/s | Pontos por eliminação |
|---|---:|---:|---:|
| Abelha verde | 2 | 30 | 1 |
| Vespa | 6 | 72 | 5 |
| Abelha vermelha | 12 | 54 | 10 |

Abelhas verdes e vermelhas produzem projéteis quando estão nas condições de disparo. A vespa se aproxima para contato e não dispara. O tiro verde tem velocidade 110 pixels/s e duração máxima de três segundos. O vermelho tem velocidade 150 pixels/s, acompanha o jogador por dois segundos e depois conserva a direção, com duração máxima de quatro segundos. Quando os slots reservados a um tipo de projétil estão ocupados, a tentativa de disparo é descartada.

O modo NORMAL utiliza a seguinte sequência de ondas. Os valores indicam o total produzido ao longo da onda, respeitando os slots disponíveis durante a partida.

| Onda | Verdes | Vespas | Vermelhas |
|---|---:|---:|---:|
| 1 | 6 | 0 | 0 |
| 2 | 8 | 2 | 0 |
| 3 | 8 | 4 | 1 |
| 4 | 10 | 6 | 2 |
| 5 | 12 | 8 | 3 |

LIGHT reduz a quantidade de cada tipo para `(quantidade + 2) / 3`, com divisão inteira, e permite um inimigo vivo por vez. NORMAL reserva seis slots de inimigos, dez de projéteis inimigos e cinco de projéteis do jogador. NIGHTMARE reserva 16 slots de inimigos, dois de projéteis inimigos e três de projéteis do jogador. Os 11 IDs restantes atendem cursor, corações, energia, abelha e placar.

Em NIGHTMARE, o total de cada tipo é três vezes o valor da onda NORMAL acrescido de oito verdes, cinco vespas ou três vermelhas. A primeira onda contém, portanto, 26 verdes, cinco vespas e três vermelhas ao longo da onda. O modo aumenta a velocidade em 35%, reduz o intervalo de disparo inimigo pelo fator 0,65 e utiliza levas com intervalo de dois segundos após o banner. A geração procura posições de entrada e preenche os slots livres conforme a cota restante.

Cada onda começa com o banner WAVE durante 2,4 s. A progressão considera os inimigos ainda não gerados e os que continuam ativos. Ao terminar uma onda, a partida passa pelo intervalo configurado antes da seguinte.

#### Pontuação

A eliminação incrementa os abates e soma os pontos do tipo correspondente. Cada evento que reduz a vida do jogador desconta um ponto, com piso zero, independentemente da quantidade de vida perdida naquele evento. O HUD apresenta três dígitos de pontuação, e a tela final usa o valor recebido do estado da partida.

#### Coletáveis

Uma eliminação por tiro pode gerar Health Boost ou Infinity Energy no slot liberado pelo inimigo. Há no máximo dois coletáveis simultâneos. Cada item permanece por dez segundos e pisca nos três segundos finais. As chances configuradas de Health são 8%, 12% e 18% para verde, vespa e vermelha. As de Energy são 4%, 8% e 12%, respectivamente.

Health recupera duas unidades de vida, limitado à vida máxima. Infinity Energy permite disparos sem desconto de energia durante cinco segundos, com barra azul e sinalização intermitente no segundo final. Uma nova coleta desse efeito renova o temporizador.

#### Pausa, reinício e fim

O botão direito, P ou ESC abrem a pausa. RESUME reconstrói a apresentação e retorna ao mesmo estado da partida, preservando vida, posições e temporizadores. RESTART centraliza a câmera e reinicializa a estrutura `Jogo`, restaurando vida, energia, onda e pontuação. RETURN TO MENU abandona a partida e devolve o controle ao laço principal.

A derrota ocorre quando `vida_meios` chega a zero. A vitória depende da conclusão da quinta onda e da ausência de inimigos e efeito de estrela ativos. A tela final desenha VICTORY! ou GAME OVER, apresenta SCORE e oferece BACK para retornar ao menu. A geração VGA continua durante menus, pausa e partida.

O fluxo de telas resume essas transições:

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

As regras estão em [bee_jogo.c](software/bee_jogo.c), os valores em [bee_config.h](software/bee_config.h), as transições em [bee_partida.c](software/bee_partida.c) e as telas em [bee_menus.c](software/bee_menus.c).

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

O fluxo divide as responsabilidades entre aplicação, comunicação e geração de imagem. As seções de software e hardware detalham os módulos de cada parte; a fundamentação apresenta os conceitos utilizados nessa integração.

#### 1.3.1 Fundamentação teórica

A arquitetura do Bee Defense relaciona conceitos de sistemas digitais e programação de sistemas às tarefas executadas durante uma partida. Os conceitos abaixo explicam a divisão entre ARM e FPGA, a execução das instruções e a organização da atualização da cena.

##### Integração entre processador e lógica programável

Em um sistema com CPU e FPGA, o software executa algoritmos e mantém estruturas de dados, enquanto circuitos dedicados realizam funções descritas em hardware. Essa divisão permite que a varredura do vídeo continue enquanto o processador lê entradas ou calcula o próximo estado da partida.

##### MMIO e driver Assembly ARM

MMIO associa registradores de um periférico a endereços acessíveis pelo processador. Leituras e escritas nesses endereços permitem transmitir comandos e consultar estado. As instruções `dmb` do ARM ordenam esses acessos; o handshake entre produtor e receptor determina quando a transferência foi aceita. Ordenação de memória e confirmação de transferência cumprem funções distintas.

##### ISA e instruções de múltiplas palavras

Uma ISA define as operações reconhecidas e a interpretação dos campos de cada instrução. A largura dos campos limita coordenadas, cores e identificadores, e deve coincidir entre o empacotamento no ARM e a decodificação na FPGA.

Retângulos recebem dois pontos e triângulos recebem três. Como uma palavra não transporta todos os operandos no formato adotado, esses comandos ocupam duas e três palavras, respectivamente. Os bits de etapa identificam o ponto transmitido. A unidade de controle valida a sequência, enquanto os operandos intermediários permanecem armazenados até completar a primitiva.

##### Máquinas de estados, controle e datapath

Uma máquina de estados representa situações de um sistema e as condições de transição entre elas. Na interface do jogo, o estado da tela determina o significado das entradas. Na execução de uma instrução, os estados coordenam a captura de operandos, as operações e a efetivação das escritas.

A unidade de controle produz os sinais que sequenciam essas ações. O datapath reúne os elementos que armazenam e transformam os dados: banco de registradores, seleção de operandos, ULA e seleção do resultado. A utilidade dessa separação depende de as operações do datapath integrarem o caminho de execução, como ocorre na limitação das posições descrita na seção de hardware.

##### FIFO, handshake e travessia entre clocks

Uma FIFO conserva a ordem de entrada dos dados e permite desacoplar temporariamente o produtor do executor. Quando o receptor não pode aceitar outra palavra, o produtor precisa aguardar, preservando a ordem dos comandos.

No protocolo do projeto, o driver mantém a palavra estável, alterna REQUEST e aguarda o ACK correspondente. READY indica espaço disponível, ACK confirma a captura, BUSY informa atividade e DONE indica fila e executor ociosos. Uma palavra aceita pode continuar aguardando execução na fila.

Na passagem entre domínios de clock, registradores de sincronização reduzem o risco de propagação de metastabilidade. A transferência de uma palavra de vários bits também exige que os dados permaneçam estáveis enquanto a requisição é reconhecida. A implementação desses estágios e o clock da fila estão descritos em [Recepção e fila de comandos](#recepção-e-fila-de-comandos).

##### VGA, VBlank e atualização da cena

A VGA utiliza contadores de posição e sinais de sincronização horizontal e vertical. O quadro inclui a região ativa e intervalos de apagamento. Durante o apagamento vertical, ou VBlank, a varredura está fora da região ativa; VSYNC fornece à aplicação uma referência para iniciar a atualização da cena nesse intervalo.

##### Composição, cor e rasterização

A composição escolhe, para cada coordenada, qual camada fornece a cor de saída. A transparência permite revelar camadas inferiores. Padrões guardados em ROM e atributos de instância separam a imagem de um objeto de sua posição e apresentação.

RGB332 representa uma cor em oito bits: três para vermelho, três para verde e dois para azul. A rasterização determina quais pixels pertencem às primitivas geométricas antes dessa composição.

Para um triângulo, uma função de borda avalia a posição de um pixel em relação à reta orientada de cada lado. A combinação dos sinais determina sua inclusão, fundamento associado ao trabalho de Pineda (1988). O [rasterizador_poligonos.v](src/rasterizador_poligonos.v) avalia essas expressões com aritmética com sinal.

##### Concorrência e exclusão mútua

Threads de um processo podem acessar a mesma memória. Quando acessos simultâneos incluem escritas, é necessário coordená-los para evitar leituras inconsistentes ou perda de atualizações. Um mutex permite restringir o acesso a uma região compartilhada a uma thread por vez.

### 1.4 Aplicação e uso efetivo dos módulos

A aplicação é organizada em C GNU99, com uma interface para o driver Assembly ARMv7-A. A separação dos arquivos acompanha as responsabilidades do fluxo apresentado na arquitetura.

| Arquivo | Entrada, processamento e saída |
|---|---|
| `bee_defense.c` | Inicializa recursos, conduz a sequência de telas e encerra a aplicação. |
| `bee_input.c` | Lê eventos de teclado e mouse e produz o estado de entrada usado no quadro. |
| `bee_jogo.c` | Recebe entrada e intervalo de tempo. Atualiza movimento, colisões, tiros, energia, inimigos, ondas e pontuação. |
| `bee_partida.c` | Coordena a sequência de sincronização, leitura, atualização das regras e desenho durante a partida. |
| `bee_tela.c`, `bee_menus.c`, `bee_texto.c` | Transformam o estado do jogo em comandos de sprites e polígonos para HUD, menus, texto e efeitos. |
| `bee_gpu.c`, `gpu_driver_arm.S` | A camada C organiza comandos e mantém cache de atributos. O Assembly realiza a comunicação MMIO com a FPGA. |
| `bee_monitor.c` | Reúne medições e histórico de eventos e permite exportar dados para análise. |

#### 1.4.1 Execução sequencial e ausência de mutex

A aplicação executa em uma única thread, sem `pthread_create` e sem mutex. Leitura de entradas, atualização das regras e envio dos comandos ocorrem em sequência. Dessa forma, `Entrada` e `Jogo` não recebem acessos simultâneos de threads distintas, dispensando exclusão mútua sobre essas estruturas.

A geração contínua de VGA ocorre no circuito da FPGA. O paralelismo entre ARM e FPGA é coordenado pelo protocolo de comandos descrito na fundamentação. Há um único produtor de comandos no software, o que preserva a sequência das palavras de cada instrução.

Enquanto a thread principal processa a cena ou aguarda o coprocessador, os eventos permanecem nas filas do Linux até a próxima leitura. A relação entre essa organização e os intervalos de resposta é analisada na seção de resultados.

#### 1.4.2 Tempo, entradas e tratamento de falhas

**Estruturas de estado.** `Jogo`, declarada em `bee_jogo.h`, reúne vida, energia, pontuação, onda, dificuldade, câmera, temporizadores e vetores de entidades. `Tiro` guarda posição, velocidade, arma, tempo restante e atividade. `Inimigo` guarda posição, tipo, vida, animação e tempo até o próximo disparo. Um identificador de nascimento distingue entidades que reutilizam um slot e permite associar os registros de dano ao alvo correto.

**Leitura dos dispositivos.** `bee_input.c` abre os dispositivos evdev com `O_NONBLOCK` e consome os eventos disponíveis sem aguardar um novo evento. A detecção automática consulta `/proc/bus/input/devices`; os caminhos também podem ser informados na execução. O módulo solicita timestamps monotônicos por `EVIOCSCLOCKID` para relacionar os eventos às marcações de tempo da aplicação.

Eventos `EV_REL` dos eixos X e Y deslocam o cursor, com sensibilidade e limites de posição. Eventos `EV_KEY` atualizam as teclas e os botões. WASD mantém o estado de pressionamento; seleção de arma, cliques e pausa produzem ações pontuais. A repetição automática do teclado é ignorada. O código limpa pulsos nas transições. Ao iniciar ou retomar a partida, bloqueia o disparo até a liberação do botão esquerdo, evitando reaproveitar o clique de PLAY.

**Tempo decorrido.** `hw_quadro_iniciar` envia VSYNC e observa DONE antes de fornecer a referência do quadro. O intervalo entre referências sucessivas forma `dt`, passado a `jogo_atualizar`. Movimento de projéteis, regeneração, animações e duração dos efeitos utilizam esse intervalo. O primeiro passo adota 1/60 s; os seguintes são limitados entre 1 e 50 ms para reduzir saltos após uma demora. Na pausa, a atualização das regras deixa de ser chamada. A retomada reinicia a referência temporal para excluir a duração da pausa do próximo passo.

**Erros de leitura.** O leitor repete a operação após `EINTR`, retorna normalmente quando a fila termina com `EAGAIN` ou `EWOULDBLOCK` e sinaliza falha nos demais erros. Com o monitor de entradas ativo, `SYN_DROPPED` registra perda de eventos e suspende as amostras de latência até `SYN_REPORT`. Esse caminho não reconstrói o estado das teclas por consulta ao dispositivo.

#### Sequência de um quadro

Em `partida_executar`, a atualização segue esta ordem:

1. `hw_quadro_iniciar` estabelece a referência temporal, e `in_drenar` recolhe as entradas.
2. Um pedido de pausa desvia o fluxo para o menu correspondente.
3. `jogo_planejar_scroll` calcula o passo da câmera, e `jogo_atualizar` aplica as regras com `dt`.
4. A pontuação é copiada de `Jogo`, e `jogo_estado` verifica o encerramento da partida.
5. A apresentação envia SCROLL antes dos sprites, seguido do efeito de impacto, banner e barra de energia. Essa ordem mantém a câmera e os objetos na mesma referência.
6. `hw_quadro_fim_envios` marca o término do lote para a instrumentação.

#### Cache e orçamento de sprites

A aplicação mantém em `bee_gpu.c` caches separados para posição/atributos e padrão, utilizando a distinção entre instância controlável e imagem armazenada na ROM. A primeira utilização força um envio, pois o estado anterior é desconhecido. Nos quadros seguintes, valores idênticos evitam comandos repetidos. O cache de posição é atualizado após o sucesso do envio. Um sprite oculto recebe uma posição canônica, reduzindo variações desnecessárias.

A apresentação reorganiza os IDs a cada tela, conforme o orçamento por dificuldade descrito na dinâmica do jogo. Menus, textos e partida reutilizam as mesmas instâncias. Durante o banner entre ondas, IDs de inimigos e projéteis podem ser emprestados para as letras. Esse cache guarda atributos enviados, sem armazenar uma imagem completa da tela.

#### API Assembly e contrato de chamada

O arquivo `gpu_driver_arm.S` centraliza inicialização MMIO, validação, envio, espera e rotinas de empacotamento. COMMAND, REQUEST e STATUS ficam nos deslocamentos `0x00`, `0x10` e `0x20` da região mapeada. A convenção ARM recebe os primeiros quatro argumentos em r0–r3 e os seguintes na pilha. Rotinas que utilizam registradores preservados os salvam e restauram. A integração C utiliza os protótipos de `gpu_driver.h`. O cabeçalho público declara também `gpu_send_tile(unsigned x, unsigned y, unsigned cor)`, implementada no Assembly, com X 0–39, Y 0–29 e cor RGB332 0–255.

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

As rotinas de comando retornam 0 ou −1, com `errno` como EINVAL, ENODEV, ETIMEDOUT e EPROTO. Os limites de espera são implementados em software e estão sujeitos ao escalonamento Linux. Um timeout encerra a espera, mas não reinicializa automaticamente a GPU. Nos polígonos, uma falha após algumas palavras pode deixar um comando parcial, sem rollback da transação completa.

Na implementação atual, `bee_gpu.c` monta as palavras de TILE e PATTERN em C e as encaminha a `gpu_send_word`. O monitor também reconstrói palavras para diagnóstico e, no modo serial, monta e envia individualmente as etapas de retângulos e triângulos. O acesso MMIO e o handshake permanecem no Assembly, mas o empacotamento não está integralmente encapsulado no driver.

#### 1.4.3 Percurso completo de um ataque STAR

A STAR relaciona entrada, regra de combate, geometria, driver, execução de instruções e apresentação. O percurso abaixo descreve as chamadas e os efeitos existentes no código.

1. **Entrada e seleção.** O evdev fornece a seleção da arma e o clique. Na atualização da partida, o software verifica direção de mira, slot de tiro e energia. O custo segue o perfil da arma apresentado na seção de gameplay, exceto durante Infinity Energy. O projétil registra a arma utilizada na criação.
2. **Deslocamento e impacto.** O C atualiza o projétil com `dt`. Ao detectar uma colisão, `impacto_estrela` determina o centro do efeito e chama `jogo_estrela_vertices`, que produz os vértices dos dois triângulos e limita suas coordenadas ao intervalo aceito pela interface. A extensão máxima é de 72 × 72 pixels lógicos.
3. **Dano em área.** `triangulo_toca_inimigo` aplica o teste de eixos separadores entre cada triângulo e a caixa 16 × 16 do inimigo, incluindo contato nas bordas. Um inimigo ativo atingido por qualquer dos triângulos recebe dano uma vez nesse impacto. O alvo diretamente atingido pelo projétil recebe dano de forma explícita. A regra utiliza as caixas de colisão, sem examinar a transparência dos pixels do padrão do inimigo.
4. **Estado e pontuação.** `ferir_inimigo` atualiza a vida e processa a eliminação. A pontuação é incrementada conforme o tipo eliminado, e os registros de impacto preservam os resultados por alvo. O efeito visual tem temporizador próprio de 0,45 s. Impactos posteriores podem substituir sua representação visual, embora o dano de cada impacto seja processado individualmente.
5. **Comandos gráficos.** `tela_estrela` utiliza `jogo_estrela_vertices` para obter a mesma geometria de referência e envia os triângulos aos dois slots do rasterizador. O driver transmite as palavras com o protocolo de aceitação. A fila mantém sua ordem, e a UC reúne as etapas de cada comando antes de habilitar sua atualização.
6. **Imagem.** O rasterizador avalia as funções de borda para os pixels da varredura. O compositor combina o resultado com sprites e background. A prioridade dos sprites pode encobrir parte do efeito. Quando sua duração termina, a apresentação limpa os slots utilizados.

```mermaid
flowchart LR
  I[Seleção e clique] --> J[Criação e movimento do projétil]
  J --> G[Vértices dos dois triângulos]
  G --> H[Interseção com hitboxes]
  H --> P[Vida e pontuação]
  G --> T[Comandos de triângulos]
  T --> D[Driver e FIFO]
  D --> U[UC e operandos]
  U --> R[Rasterizador e compositor]
  R --> V[VGA]
```

A geometria compartilhada relaciona a apresentação à área de dano. A colisão utiliza hitboxes e ocorre no instante do impacto; a figura permanece pelo temporizador visual. Essa relação não corresponde a uma comparação pixel a pixel com a imagem exibida.

### 1.5 Hardware e recursos gráficos

O hardware utiliza Verilog na FPGA Cyclone V `5CSEMA5F31C6` da DE1-SoC. O projeto Quartus integra o sistema HPS, a interface de comandos e as unidades gráficas, com imagens inicializadas por arquivos MIF.

#### Recepção e fila de comandos

A busca é passiva: o HPS fornece comandos por MMIO, sem um programa em ROM de instruções e contador de programa na GPU. A FIFO de oito palavras de 32 bits, herdada da arquitetura anterior, entrega os comandos ao registrador de instrução e à UC.

Os PIOs operam a 50 MHz. Em [fila_comandos.v](src/fila_comandos.v), requisição e comando passam por dois estágios de registradores a 25 MHz antes da inserção na fila, com a palavra mantida estável pelo driver até o ACK. Escrita, leitura e ponteiros utilizam esse mesmo clock: a FIFO é síncrona. No retorno, os cinco bits de estado atravessam três estágios a 50 MHz em [DE1_SOC_golden_top.v](src/DE1_SOC_golden_top.v).

#### Background e edição de tiles

O motor de background recebe a coordenada lógica de leitura produzida pela temporização VGA. A coordenada identifica o tile 8 × 8 e o deslocamento do pixel dentro dele. O scroll soma a posição da câmera ao índice de tile e aplica retorno circular nos limites de 40 colunas e 30 linhas. A ROM de fundo armazena duas cenas, selecionadas pelo modo da tela.

Uma instrução TILE escreve uma cor sólida na RAM do mapa e marca a posição correspondente no vetor `tile_editado`. Na leitura de vídeo, essa marca escolhe entre a imagem original e a cor editada do tile. Os sinais de seleção acompanham a latência registrada da memória. Na aplicação, as telas de pausa utilizam esse mecanismo para modificar o fundo e restaurá-lo ao sair. A tabela `TILE_ORIGINAL` identifica tiles uniformes cuja cor pode ser restaurada por comando.

#### Sprites e texto

O motor mantém atributos de posição, visibilidade, espelhamento, transparência e padrão de imagem. A instrução SPRITE atualiza posição e atributos, enquanto SPRITE_PATTERN altera o padrão associado ao ID. A ROM utilizada pelo projeto é `sprite_patterns_v05.mif`, com 64 padrões de 16 × 16 pixels. O campo de ID tem cinco bits e permite controlar 32 instâncias.

Para cada pixel, o motor procura um sprite que cubra a coordenada atual. O menor ID tem prioridade. O espelhamento transforma a coordenada de leitura dentro do padrão. Quando a transparência está ativa, a cor zero permite revelar a camada inferior do compositor. A seleção inicial considera a área do sprite, portanto um pixel transparente do sprite prioritário não leva a uma nova busca entre os demais sprites.

O módulo `bee_texto.c` utiliza padrões de letras e números da mesma ROM para os textos de menu, os dígitos do placar e as mensagens finais. Esses elementos consomem IDs de sprites, conforme a estratégia de reutilização descrita na seção de cache.

#### Polígonos e limites da arena

O rasterizador mantém dois retângulos e dois triângulos. Para retângulos, compara a coordenada do pixel com os limites mínimo e máximo dos pontos recebidos. Para triângulos, aplica as funções de borda descritas na fundamentação. Os atributos permanecem em slots independentes, selecionados pelas extensões da ISA.

Os slots conservam a figura até nova escrita. Cor zero desativa a figura correspondente. Os triângulos têm prioridade sobre os retângulos. Os botões e a barra de energia usam essas primitivas. O módulo também acompanha os comandos de scroll para posicionar a cerca amarela da arena. Esse deslocamento é acumulado com sinal e amostrado na referência de VBlank, mantendo os limites da arena relacionados à câmera.

#### Composição e saída VGA

O compositor escolhe a camada do pixel na ordem sprite, polígono e background. A validade do sprite e a cor do polígono determinam se a camada inferior aparece. O bloco `ram_paleta` expande diretamente os componentes RGB332 para os canais de saída RGB888. Apesar do nome, realiza conversão fixa, sem uma paleta programável por comandos.

O controlador VGA mantém contadores horizontal e vertical e produz sincronismo e área visível. São 800 posições por linha e 525 linhas por quadro, com clock de pixel de 25 MHz derivado da divisão de CLOCK_50 por dois. A área ativa ocupa 640 × 480, correspondente às coordenadas lógicas de 320 × 240 ampliadas por dois. A frequência nominal é `25.000.000 / (800 × 525) ≈ 59,52 Hz`. A composição acompanha as latências das leituras de memória antes da saída de cor.

A unidade `unidade_controle_quadro.v` acompanha o início de VBlank e conclui a espera da instrução VSYNC. A composição ocorre durante a varredura, sem troca de dois framebuffers completos. Os comandos do lote são executados em sequência, portanto sua conclusão dentro do apagamento depende da duração do processamento e dos envios.

Os circuitos estão descritos em [motor_background.v](src/motor_background.v), [motor_sprites.v](src/motor_sprites.v), [rasterizador_poligonos.v](src/rasterizador_poligonos.v), [compositor.v](src/compositor.v) e [controlador_vga.v](src/controlador_vga.v).

#### Unidade de controle e datapath

A UC da revisão v08 declara os estados IDLE, SPR_X, SPR_Y, SPR_COMMIT, WAIT_QUADRO e WAIT_SPR_QUADRO. Em SPRITE, o datapath seleciona X e o limite 304 para uma subtração na ULA. No ciclo do eixo Y, seleciona Y e 224. A flag de empréstimo determina se o operando está abaixo do limite, e o multiplexador fornece a coordenada limitada. SPR_COMMIT grava posição e atributos no motor. Assim, a mesma ULA participa do caminho de execução das instruções de sprite usadas na partida.

O banco contém 21 palavras de 32 bits. R0–R15 são visíveis às extensões LOADI, ALU e SPRITER. As posições 16–20 guardam operandos de polígonos, com saídas próprias para o rasterizador. A UC seleciona endereço e fonte de escrita, e o datapath escolhe entre imediato e resultado da ULA para writeback. As operações gerais estão contempladas no testbench de execução; o uso das extensões pela partida está delimitado na seção da ISA.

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

### 1.6 Testes e validação

A validação está organizada em testes automatizados de software, simulação RTL e ensaios na placa. A tabela descreve os procedimentos e os critérios codificados; os resultados experimentais são apresentados na seção seguinte.

| Ensaio | Procedimento e critério de aprovação | Fonte ou registro |
|---|---|---|
| Aplicação com driver simulado | Modelos registram comandos no lugar do driver real. Asserções verificam eventos de entrada, colisões em agrupamento, limites da câmera, orçamento de IDs e composição das telas conforme a configuração. | [teste_aplicacao.c](software/tests/teste_aplicacao.c) |
| Monitor | Um modelo de ACK e DONE exercita transmissão normal e serial. Asserções conferem palavras de polígonos, retornos de erro e exportação CSV. | [teste_monitor.c](software/tests/teste_monitor.c) |
| Execução RTL | Comandos passam pela FIFO, UC, banco, ULA, motor de sprites e rasterizador. As saídas são comparadas aos valores esperados; divergência ou timeout encerra com falha. A ROM de sprites é modelada, limitando a cobertura das imagens reais. | [tb_execucao.sv](testes/tb_execucao.sv) |
| Controle de quadro | Temporização VGA reduzida alimenta a unidade de quadro. Asserções verificam VBlank, contagem contínua e conclusão por pulso. O ensaio verifica o protocolo de sincronização. | [tb_quadro.sv](testes/tb_quadro.sv) |
| Partida na placa | O monitor registra atualização da lógica, resposta às entradas, comunicação e eventos de combate. As taxas e os intervalos são comparados às metas definidas no problema. | [CSVs, gráficos e capturas](docs/resultados/software/) |
| Síntese e temporização | Quartus sintetiza e ajusta o projeto. A análise utiliza recursos do Fitter e margens de timing por clock e modelo temporal. | [Relatórios de compilação](src/output_files/) |

O script [software/tests/rodar.sh](software/tests/rodar.sh) compila os testes C com avisos tratados como erro e executa as asserções da aplicação e do monitor. Requer ambiente Linux por utilizar evdev. O script [testes/rodar.sh](testes/rodar.sh) compila os testbenches com Icarus Verilog e os executa com `vvp`. O estado dos registros de execução desta revisão está reunido em [Limitações da entrega](#18-limitações-da-entrega).

#### Condições de instrumentação

O monitor oferece modos normal, serial, stream e off. No modo serial, a espera por DONE altera a cadência de envio. O campo `isolado` identifica medições iniciadas com a GPU ociosa. Os tempos de chamada até ACK incluem software e leituras MMIO; DONE representa a conclusão observada pelo ARM, sem determinar o instante físico em que o pixel apareceu no monitor.

As séries de FPS consideram a janela PARTIDA e são agrupadas por dificuldade. Menu, pausa e transições possuem identificação própria. Nos registros de latência, eventos são associados às etapas de leitura, processamento, envio e observação de DONE. Amostras sem evento associado ou sem conclusão têm tratamento próprio e não representam latência zero.

O diagnóstico compara o intervalo entre a observação da conclusão de VSYNC e o fim do lote com o orçamento nominal de VBlank de 1,44 ms. Essa comparação é uma estimativa temporal do software. O campo `hz_vga` permanece vazio nos CSVs, pois não há medição física da frequência de vídeo disponível.

### 1.7 Resultados e análise

As coletas de FPS e latência antecedem a ampliação do ataque em área. A validação ampliada de combate ocorreu depois, com custo de energia 60; a configuração atual utiliza o custo definido na tabela de armas. Não há nova coleta consolidada após esse último ajuste. Os registros abaixo mantêm a distinção entre as versões medidas.

#### Atualização da lógica

Os dados de 496 janelas de aproximadamente um segundo apresentam médias de 59,517 atualizações/s em LIGHT, 59,524 em NORMAL e 59,524 em NIGHTMARE. Nenhuma janela ficou abaixo de 30/s, confirmando o atendimento ao mínimo de atualização da lógica nos ensaios registrados. Essa taxa corresponde aos quadros da aplicação.

![Taxa de atualização por dificuldade](docs/resultados/software/grafico_fps.png)

Figura 1: Taxa de atualização registrada pela aplicação nas condições experimentais descritas na documentação de software. Dados disponíveis em [LIGHT](docs/resultados/software/fps_light.csv), [NORMAL](docs/resultados/software/fps_normal.csv) e [NIGHTMARE](docs/resultados/software/fps_nightmare.csv).

#### Resposta às entradas

Nos dois testes de latência, a medida de WASD entre evento evdev e DONE apresentou máximos de 330,622 ms e 512,113 ms, com 3 de 45 e 10 de 109 amostras acima de 100 ms. Os eventos de mira e disparo listados ficaram abaixo de 100 ms nas amostras consideradas. A cadência de scroll, a espera no laço sequencial e a associação de eventos pendentes precisam ser separadas para identificar a origem dos picos. Os dados não permitem atribuí-los exclusivamente à ausência de uma thread de entrada.

![Latência de WASD no segundo teste](docs/resultados/software/grafico_wasd_02.png)

Figura 2: Amostras de latência de WASD no segundo teste. Dados disponíveis nos arquivos [teste 1](docs/resultados/software/latencia_teste01.csv) e [teste 2](docs/resultados/software/latencia_teste02.csv).

#### Combate em área

Um dos experimentos de STAR registrou sete inimigos atingidos e quatro eliminados. As configurações de inimigos diferem entre os ensaios, de modo que esses números descrevem os cenários observados e não constituem uma comparação controlada de desempenho. As imagens e o histórico de impacto apresentam tipos, dano e pontos por alvo.

![Registro do teste da arma STAR](docs/resultados/software/10_star_corrigida_vespas_vermelhas.png)

Figura 3: Registro de um teste da STAR com múltiplos alvos, durante os experimentos na DE1-SoC.

#### Síntese e temporização

A compilação de 26/11/2026 foi realizada no Quartus Prime Lite 25.1std.0, build 1129, com relatórios disponíveis nesta entrega. O Fitter informa 6.646 ALMs necessários, 7.356 ALMs no placement final, 7.004 registradores, 239 M10K e 6 DSP. ALMs necessários e ALMs no placement correspondem a métricas distintas do Fitter. A memória útil é de 1.896.064 bits, e o armazenamento físico utiliza 2.447.360 bits, influenciado pela granularidade dos blocos.

No modelo Slow 1100 mV 85 °C, CLOCK_50 apresenta Fmax 62,55 MHz e setup slack +4,013 ns. O clock de vídeo apresenta Fmax 45,91 MHz e setup slack +7,131 ns. O relatório também lista clocks e caminhos sem restrições, incluindo interfaces HPS. Os valores demonstram margem nos clocks citados, sem concluir a análise temporal de todas as interfaces do sistema.

![Utilização do FPGA no Fitter](docs/resultados/hardware/01_fitter_summary.png)

Figura 4: Utilização de recursos no Fitter. A análise completa, os slacks de hold/recovery/removal e os links para relatórios estão em [Hardware e testes](src/README.md#6-resultados-de-compilação-no-quartus).

### 1.8 Limitações da entrega

- **Regressão e execução dos testes:** a regressão completa contra a entrega do PBL 2 e a execução da suíte C e dos testbenches RTL desta revisão não possuem resultados registrados.
- **Abrangência das medições:** não há ensaio consolidado de entradas simultâneas. O uso de CPU do HPS e a resposta física até o monitor não possuem séries experimentais.
- **Recursos gráficos:** a API não implementa carregamento dinâmico de padrões de imagem.
- **Análise temporal:** a identificação dos pontos inicial e final do caminho crítico permanece pendente na análise consolidada. Não há medição de ocupação da FIFO que quantifique sua adequação à carga do jogo.
- **Reprodução da bancada:** os passos de boot e habilitação da ponte HPS–FPGA e a revisão física da placa utilizada não foram registrados integralmente.

### 1.9 Melhorias possíveis

A prioridade é investigar os picos de WASD com marcações por etapa e cenários controlados. Uma alternativa a comparar é uma thread dedicada à leitura, transferindo uma cópia consistente das entradas por uma região curta protegida por mutex. Essa organização precisaria preservar teclas mantidas, cliques e pausa, além de coordenar encerramento e monitoramento; o envio de comandos permaneceria na thread principal.

Outras melhorias são encapsular no Assembly os empacotamentos ainda presentes em C, definir recuperação para comandos de múltiplas palavras interrompidos, reconstruir o estado das teclas após perda de eventos e integrar a regressão da ISA à automação. Novas coletas devem identificar a revisão do software e o bitstream utilizados.

## 2. Manual do usuário

### 2.1 Preparação e execução

Conecte monitor VGA, teclado e mouse à DE1-SoC. Programe a FPGA com o bitstream correspondente ao projeto e inicie o Linux no HPS. Na pasta `software`, compile para ARM e execute:

```sh
make
sudo ./bee_defense
```

A aplicação detecta automaticamente os dispositivos. Quando necessário, informe os caminhos do mouse e do teclado como argumentos e consulte `/proc/bus/input/devices`. A programação da FPGA e a habilitação da ponte HPS–FPGA dependem do ambiente do laboratório.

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

Figura 5: Menu e monitor de diagnóstico durante a execução na bancada.

![Tutorial e taxa registrada](docs/resultados/software/02_tutorial_fps.png)

Figura 6: Tutorial e informações de execução. A leitura da taxa corresponde à instrumentação da aplicação.

### 2.3 Coleta de resultados na placa

O monitor reúne as informações produzidas durante a execução e pode salvar séries para análise. As variáveis de ambiente permitem selecionar uma visão e um arquivo de saída. Os nomes abaixo identificam coletas distintas, evitando misturar dados de versões ou cenários.

```sh
sudo env BEE_FPS_CSV=fps_normal.csv ./bee_defense
sudo env BEE_MONITOR_VIEW=latencia BEE_INPUT_CSV=latencia_normal.csv ./bee_defense
sudo env BEE_MONITOR_VIEW=isa BEE_TRACE_CSV=comunicacao_normal.csv ./bee_defense
sudo env BEE_MONITOR_VIEW=combate ./bee_defense
sudo env BEE_MONITOR_VIEW=powerups ./bee_defense
sudo env BEE_MONITOR_VIEW=sprites ./bee_defense
```

As cinco visualizações estão descritas com capturas na seção [Telas de diagnóstico](software/README.md#31-telas-de-diagnóstico-do-terminal).

O modo `BEE_DIAG=1` exibe a taxa da lógica, o uso de CPU do processo e o maior intervalo entre polling e último envio. O uso de CPU é calculado pela variação de `CLOCK_PROCESS_CPUTIME_ID` dividida pelo tempo monotônico da janela. A interpretação das amostras e os limites das medições estão em [Condições de instrumentação](#condições-de-instrumentação).

## 3. Referências

- PATTERSON, David A.; HENNESSY, John L. **Computer Organization and Design ARM Edition: The Hardware/Software Interface**. 1. ed. Morgan Kaufmann, 2016. ISBN 978-0-12-801733-3. [Editora Elsevier](https://shop.elsevier.com/books/computer-organization-and-design-arm-edition/patterson/978-0-12-801733-3).
- TERASIC. **DE1-SoC User Manual**. Documentação da plataforma DE1-SoC. [Página oficial de manuais e recursos](https://www.terasic.com.tw/cgi-bin/page/archive.pl?CategoryNo=165&Language=English&No=836&PartNo=4).
- LINUX KERNEL DOCUMENTATION. **Input event codes**. [Documentação da interface de entrada](https://docs.kernel.org/input/event-codes.html).
- ALTERA. **Quartus Prime Standard Edition User Guide: Timing Analyzer**. [Basic Timing Analysis Flow](https://docs.altera.com/r/docs/683068/18.1/quartus-prime-standard-edition-user-guide-timing-analyzer/basic-timing-analysis-flow).
- PINEDA, Juan. **A parallel algorithm for polygon rasterization**. In: SIGGRAPH 1988. ACM, 1988. p. 17-20. [DOI: 10.1145/54852.378457](https://doi.org/10.1145/54852.378457).
