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

A jogadora controla uma abelha que enfrenta cinco ondas de inimigos. Para avançar, administra vida e energia, alterna entre quatro armas, elimina grupos com a STAR e aproveita coletáveis de vida e energia. As dificuldades LIGHT, NORMAL e NIGHTMARE modificam a quantidade de inimigos e o ritmo da partida. O fluxo inclui menu inicial, tutorial, seleção de dificuldade, pausa, reinício, vitória e derrota com pontuação.

O trabalho integra três responsabilidades. A aplicação C mantém as regras e o estado da partida. O driver Assembly realiza o acesso MMIO e o protocolo de comandos. O coprocessador executa as instruções e combina background, sprites e polígonos na saída VGA. As seções seguintes relacionam cada recurso às funções e aos módulos usados na implementação, aos testes disponíveis e aos resultados registrados na placa.

![Cenário do Bee Defense](media/preview/cenario_exato_ampliado.png)

*Prévia do cenário reconstruída dos arquivos de imagem utilizados nas memórias gráficas. As capturas dos experimentos aparecem na seção de resultados.*

| Característica | Implementação |
|---|---|
| Plataforma | DE1-SoC, ARM Cortex-A9 sob Linux e FPGA Cyclone V |
| Software | C GNU99 e driver Assembly ARMv7-A |
| Hardware | Verilog, projeto Quartus e memórias MIF |
| Vídeo | VGA 640 × 480, coordenadas lógicas 320 × 240 |
| Controles | Teclado USB e mouse USB, conforme escopo orientado pelo professor |
| Recursos do jogo | Cinco ondas, três dificuldades, quatro armas, pontuação e coletáveis |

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
  - [Conceitos aplicados ao funcionamento](#132-conceitos-aplicados-ao-funcionamento)
  - [Aplicação e uso efetivo dos módulos](#14-aplicação-e-uso-efetivo-dos-módulos)
  - [Execução sequencial e ausência de mutex](#141-execução-sequencial-e-ausência-de-mutex)
  - [Tempo, entradas e tratamento de falhas](#142-tempo-entradas-e-tratamento-de-falhas)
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

A jogadora movimenta uma abelha por uma arena, mira e dispara contra inimigos distribuídos em ondas, administra vida e energia e acumula pontos. O jogo oferece menu, escolha de dificuldade, tutorial, pausa, reinício e tela final. Os dispositivos de entrada são teclado e mouse. O acelerômetro não integra esta etapa, conforme orientação do professor.

A integração do jogo utiliza a ISA e as unidades gráficas do Problema 2. A organização da aplicação considera o limite de 32 identificadores de sprites, o sincronismo entre HPS e FPGA e o tempo de processamento das entradas e dos comandos. A versão v08 mantém os formatos básicos dos opcodes 1–6 e utiliza as extensões descritas na especificação da ISA deste repositório. Comandos e campos adicionais permitem selecionar padrões e slots, enquanto a posição do sprite é atualizada diretamente após a limitação das coordenadas. A regressão completa contra a versão entregue no PBL 2 não possui resultado registrado.

#### 1.1.1 Objetivos do projeto

O objetivo geral do projeto é utilizar o coprocessador gráfico desenvolvido nas etapas anteriores como parte de um jogo interativo completo na DE1-SoC. A aplicação transforma entradas de teclado e mouse em alterações do estado da partida e em comandos executados pela FPGA, mantendo a geração contínua do vídeo.

Na implementação do Bee Defense, esse objetivo se desdobra em:

- Organizar as regras em C, separando o estado da partida das rotinas de apresentação e do acesso ao hardware.
- Integrar o teclado e o mouse ao controle de movimento, mira, armas, menus e pausa.
- Construir uma partida com cinco ondas, dificuldades, combate, pontuação, coletáveis e condições de vitória e derrota.
- Utilizar os recursos gráficos em funções observáveis: background e SCROLL no cenário, sprites em personagens e interface, retângulos em elementos de tela e triângulos na STAR.
- Centralizar no driver Assembly ARM o acesso MMIO e a comunicação com o coprocessador, documentando os formatos herdados da ISA e as extensões efetivamente utilizadas.
- Relacionar os testes e as medições às exigências de atualização da lógica, resposta às entradas e funcionamento dos blocos gráficos, distinguindo os resultados disponíveis das validações pendentes.

Esses objetivos descrevem a finalidade da integração. Os resultados e as limitações de cada aspecto são apresentados nas seções de testes, análise e limitações da entrega.

#### 1.1.2 Evolução do Problema 2 para o Problema 3

O Problema 2 concentrou-se na construção do coprocessador e na demonstração de seu acionamento por instruções. No Problema 3, essa infraestrutura atende a uma aplicação cujo estado muda continuamente em função das entradas, dos temporizadores e das colisões. A comparação abaixo relaciona a implementação descrita no [relatório do PBL 2 preservado no histórico do Git](https://github.com/brunyiz/Problema-03-Sistemas-Digitais-20262/blob/986eea0/docs/historico/pbl02/README.md) à entrega desta etapa.

| Aspecto | Registro do Problema 2 | Implementação do Problema 3 |
|---|---|---|
| Aplicação no ARM | Menu de demonstração pelo terminal, com envio de comandos gráficos escolhidos pelo usuário. | Jogo em C com laço de atualização, entidades, combate, menus e encerramento da partida. |
| Entradas e interação | Parâmetros fornecidos pelo menu de demonstração. | Eventos evdev de teclado e mouse controlam deslocamento, mira, disparos, seleção de armas e transições de tela. |
| Organização do software | Menu e driver distribuídos entre arquivos C e Assembly. | Módulos separados para regras, entradas, telas, partida, utilitários, comunicação gráfica e monitoramento. |
| Driver | Inicialização, esperas e envio ainda estavam em C, com rotinas de empacotamento e acesso MMIO em Assembly. | `gpu_driver_arm.S` implementa o mapeamento e o protocolo MMIO. A aplicação C chama essa interface e também monta algumas palavras de comandos nas camadas gráficas. |
| Atualização de sprites | Movimento em malha fechada de aproximadamente um pixel por passo, com demora e bloqueio da fila relatados na entrega anterior. | A UC limita X e Y pelo datapath e grava a posição de destino, sem percorrer os pixels intermediários. O jogo calcula o movimento das entidades em C. |
| ULA e banco de registradores | O relatório descrevia comparações de posição e armazenamento temporário dos vértices, com integração questionada na avaliação. | A ULA compartilhada participa da limitação das coordenadas de SPRITE. O banco mantém operandos de polígonos e registradores acessíveis pelas extensões aritméticas. O jogo não utiliza essas extensões aritméticas em seu fluxo principal. |
| Representação gráfica | Demonstração de tiles, sprites, retângulos, triângulos e scroll. | Esses recursos compõem cenário, câmera, personagens, tiros, HUD, menus e efeito STAR. A seleção de padrões permite alternar imagens de personagens e projéteis. |
| Estado e progressão | A demonstração era orientada ao envio de instruções individuais. | `Jogo` mantém vida, energia, dificuldade, ondas, entidades e temporizadores. Pausa preserva a partida e reinício restaura seu estado inicial. |
| Sincronização | O relatório anterior descrevia VSYNC associado ao pulso de início de VBlank, sem unidade dedicada de controle de quadro. | A revisão possui `unidade_controle_quadro.v`. A aplicação inicia o quadro com VSYNC e envia as alterações em sequência. A cena completa não possui atualização atômica por troca de framebuffer. |
| Evidências | Observações na placa e registros da demora no movimento de sprites. | Testbenches, registros de atualização da aplicação, latência e combate, além de relatórios Quartus de recursos e timing. A seção de testes distingue os cenários implementados dos resultados de execução registrados. |

Os formatos básicos dos opcodes 1–6 são preservados, com extensões de comandos e campos e mudança no posicionamento de sprites. Essas diferenças distinguem a preservação do formato da compatibilidade de todo o comportamento de uma instrução. A regressão completa contra a entrega do PBL 2 não possui resultado registrado.

#### 1.1.3 Finalidade das extensões da ISA

A passagem de demonstrações isoladas para uma partida completa exige reutilizar imagens, conservar figuras independentes e atualizar posições em cada quadro. A revisão da ISA disponibiliza esses controles à aplicação, mantendo os campos principais das instruções básicas. A tabela relaciona cada extensão à função exercida no Bee Defense.

| Extensão | Limitação atendida | Uso na implementação |
|---|---|---|
| SPRITE_PATTERN — C | SPRITE não possui campo para selecionar o desenho associado ao ID. | Troca de quadros de animação, cursor/mira, letras, dígitos, projéteis e indicadores, entre os 64 padrões da ROM. |
| MENU — A | TILE e SCROLL não selecionam diretamente uma cena completa da ROM de fundo. | Seleção do background na preparação das telas, sem retransmissão dos pixels pelo ARM. |
| RECT_SLOT — B | A escrita em um único conjunto de atributos substituiria o retângulo anterior. | Seleção independente dos dois slots. A barra de energia usa o 0, e a faixa do banner usa o 1. |
| Slot de TRI — bit 0 da terceira palavra | A STAR precisa conservar dois triângulos simultaneamente. | Um triângulo em cada slot, também compartilhados com setas e elementos de menus. |
| Margem de TRI — bit 1 da terceira palavra | Vértices próximos às bordas podem assumir coordenadas negativas, ausentes no formato básico sem sinal. | Codificação deslocada em oito unidades e vértices limitados ao intervalo aceito, com geometria compartilhada entre apresentação e colisão da STAR. |

LOADI, ALU e SPRITER, opcodes 7–9, disponibilizam carga de operandos, operações em registradores e atualização de sprite a partir do banco. Esses recursos integram a arquitetura, mas não são necessários para o fluxo principal da partida, que calcula as posições no ARM e transmite SPRITE imediato.

A atualização direta de SPRITE é uma mudança de execução: substitui o percurso interno pixel a pixel pela limitação e escrita do destino calculado pelo jogo. Seu formato básico permanece, mas o comportamento temporal muda. Os estados da UC e o uso da ULA nessa operação estão descritos na seção de hardware.

A [especificação da ISA](docs/isa/ISA.md#finalidade-das-extensões) detalha o problema atendido, os campos, as chamadas e o alcance de cada mudança. As extensões documentadas e a alteração de execução não equivalem à manutenção integral da ISA sem mudanças.

### 1.2 Escopo e dinâmica do jogo

O Problema 3 solicita a integração entre aplicação C, driver Assembly ARM e coprocessador gráfico na DE1-SoC, com entrada por teclado e mouse, partida com pontuação, progressão, pausa, reinício e fim de jogo. Também estabelece pelo menos 30 atualizações da lógica por segundo e resposta às entradas em até 100 ms. No Bee Defense, essas funções são distribuídas entre os módulos descritos a seguir. O escopo desta etapa dispensa o acelerômetro, conforme orientação do professor.

#### Menu, tutorial e início da partida

O programa inicia o acesso à GPU e aos dispositivos de entrada e apresenta o menu principal. PLAY conduz à seleção de dificuldade, HOW TO PLAY abre o tutorial e EXIT encerra a execução. O tutorial apresenta os controles e os recursos da partida em páginas navegadas por A e D. Os botões são descritos por uma estrutura com limites, texto, cor normal e cor de destaque. A posição do cursor define qual botão recebe destaque, e o clique seleciona sua ação.

Ao iniciar uma partida, a função de preparação centraliza a câmera, chama `jogo_reiniciar`, limpa os elementos da tela anterior e monta o HUD. O estado começa com cinco corações completos, energia 100, pontuação zero e primeira onda. O clique de PLAY é consumido, e a aplicação aguarda a liberação do botão antes de aceitar um novo disparo.

#### Movimento e câmera

A abelha permanece no centro lógico da tela, em (160,120). WASD modifica a posição da câmera na arena virtual e desloca o cenário e as entidades em relação à jogadora. A janela visível tem 320 × 240 pixels lógicos, ampliados para 640 × 480 na VGA, e a arena virtual tem 960 × 720. O fundo usa repetição de textura, enquanto o software limita o deslocamento ao espaço da arena.

O movimento ocorre em passos de tile de oito pixels, com cadência de três quadros. Na diagonal, acumuladores e o fator 1/√2 compensam os dois eixos. A função `jogo_planejar_scroll` calcula o passo, e `hw_camera_mover` o traduz em comandos SCROLL. A aplicação mantém o deslocamento acumulado e envia seu inverso ao retornar ao menu ou reiniciar, restaurando a câmera e as cercas da arena.

O mouse controla uma mira independente. O disparo parte do centro da abelha e segue a direção normalizada até o centro do anel da mira. A imagem da abelha alterna padrões para animar as asas e utiliza espelhamento horizontal conforme a direção. Ao receber dano, sua visibilidade é alternada por um intervalo curto para produzir o efeito de piscar.

#### Armas e energia

As teclas 1 a 4 selecionam a arma. O perfil de cada disparo guarda o padrão de imagem, o dano e o custo de energia. O projétil registra a arma no momento em que é criado, preservando seu efeito quando a jogadora troca de arma durante o voo.

| Tecla | Arma | Dano interno | Energia por disparo | Acionamento |
|---|---|---:|---:|---|
| 1 | NORMAL | 2 | 8 | Um disparo por clique |
| 2 | RAPID | 1 | 4 | Disparos enquanto o botão permanece pressionado, com intervalo de 0,12 s |
| 3 | STAR | 6 por alvo | 90 | Um disparo por clique, com impacto em área |
| 4 | STRONG | 4 | 16 | Um disparo por clique |

O dano é contabilizado em unidades inteiras compatíveis com `vida_meios`. Cada coração da jogadora representa duas dessas unidades. Os projéteis da jogadora se deslocam a 240 pixels lógicos/s e são desativados ao sair da tela ou ultrapassar o alcance de 215 pixels a partir da abelha. Um disparo só é criado quando existe slot livre e energia suficiente. O custo é descontado após a obtenção do slot. A energia regenera 22 unidades/s, com atraso de 0,7 s após o último disparo que consumiu energia.

#### Inimigos, ondas e dificuldades

Há três tipos de inimigos. Sua vida inicial é calculada como duas vezes o valor da tabela `TIPO_VIDA`, mantendo a mesma unidade utilizada para o dano dos tiros. As velocidades abaixo são os valores-base da configuração, sujeitos à progressão e ao modo da partida.

| Inimigo | Vida interna inicial | Velocidade-base em pixels lógicos/s | Pontos por eliminação |
|---|---:|---:|---:|
| Abelha verde | 2 | 30 | 1 |
| Vespa | 6 | 72 | 5 |
| Abelha vermelha | 12 | 54 | 10 |

Abelhas verdes e vermelhas produzem projéteis quando estão nas condições de disparo. A vespa se aproxima para contato e não dispara. O tiro verde tem velocidade 110 pixels/s e duração máxima de três segundos. O vermelho tem velocidade 150 pixels/s, acompanha a jogadora por dois segundos e depois conserva a direção, com duração máxima de quatro segundos. Quando os slots reservados a um tipo de projétil estão ocupados, a tentativa de disparo é descartada.

O modo NORMAL utiliza a seguinte sequência de ondas. Os valores indicam o total produzido ao longo da onda, respeitando os slots disponíveis durante a partida.

| Onda | Verdes | Vespas | Vermelhas |
|---|---:|---:|---:|
| 1 | 6 | 0 | 0 |
| 2 | 8 | 2 | 0 |
| 3 | 8 | 4 | 1 |
| 4 | 10 | 6 | 2 |
| 5 | 12 | 8 | 3 |

LIGHT reduz a quantidade de cada tipo para `(quantidade + 2) / 3`, com divisão inteira, e permite um inimigo vivo por vez. NORMAL reserva seis slots de inimigos, dez de projéteis inimigos e cinco de projéteis da jogadora. NIGHTMARE reserva 16 slots de inimigos, dois de projéteis inimigos e três de projéteis da jogadora. Os 11 IDs restantes atendem cursor, corações, energia, abelha e placar.

Em NIGHTMARE, o total de cada tipo é três vezes o valor da onda NORMAL acrescido de oito verdes, cinco vespas ou três vermelhas. A primeira onda contém, portanto, 26 verdes, cinco vespas e três vermelhas ao longo da onda. O modo aumenta a velocidade em 35%, reduz o intervalo de disparo inimigo pelo fator 0,65 e utiliza levas com intervalo de dois segundos após o banner. A geração procura posições de entrada e preenche os slots livres conforme a cota restante.

Cada onda começa com o banner WAVE durante 2,4 s. A progressão considera os inimigos ainda não gerados e os que continuam ativos. Ao terminar uma onda, a partida passa pelo intervalo configurado antes da seguinte. A quinta onda encerra o jogo quando todas as cotas foram consumidas, os inimigos ativos foram eliminados e o efeito visual da estrela terminou.

#### Impacto em agrupamentos e pontuação

A STAR produz uma área formada por dois triângulos. A função `jogo_estrela_vertices` fornece a geometria utilizada tanto no cálculo de colisão quanto nos comandos enviados ao rasterizador. A extensão máxima é de 72 × 72 pixels lógicos e a representação visual dura 0,45 s. A colisão compara a hitbox 16 × 16 de cada inimigo com a união dos triângulos e aplica dano uma vez por alvo em cada impacto.

A eliminação incrementa os abates e soma os pontos do tipo correspondente. Cada evento que reduz a vida da jogadora desconta um ponto, com piso zero, independentemente da quantidade de vida perdida naquele evento. Os registros do monitor guardam vida anterior, vida posterior, dano efetivo e pontos de cada alvo. O HUD apresenta três dígitos de pontuação, e a tela final usa o valor recebido do estado da partida.

#### Coletáveis

Uma eliminação por tiro pode gerar Health Boost ou Infinity Energy no slot liberado pelo inimigo. Há no máximo dois coletáveis simultâneos. Cada item permanece por dez segundos e pisca nos três segundos finais. As chances configuradas de Health são 8%, 12% e 18% para verde, vespa e vermelha. As de Energy são 4%, 8% e 12%, respectivamente.

Health recupera duas unidades de vida, limitado à vida máxima. Infinity Energy permite disparos sem desconto de energia durante cinco segundos, com barra azul e sinalização intermitente no segundo final. Uma nova coleta desse efeito renova o temporizador. Os temporizadores dos itens e dos efeitos pertencem ao estado da partida e deixam de avançar enquanto a aplicação permanece no menu de pausa.

#### Pausa, reinício e fim

O botão direito, P ou ESC abrem a pausa. RESUME reconstrói a apresentação e retorna ao mesmo estado da partida. RESTART centraliza a câmera e reinicializa a estrutura `Jogo`, restaurando vida, energia, onda e pontuação. RETURN TO MENU abandona a partida e devolve o controle ao laço principal.

A derrota ocorre quando `vida_meios` chega a zero. A vitória depende da conclusão da quinta onda e da ausência de inimigos e efeito de estrela ativos. A tela final desenha VICTORY! ou GAME OVER, apresenta SCORE e oferece BACK para retornar ao menu. A geração VGA continua durante menus, pausa e partida.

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

O HPS obtém os eventos dos dispositivos pelo Linux. O programa atualiza o estado do jogo e converte as alterações necessárias em chamadas gráficas. O driver codifica comandos e acessa os registradores MMIO. A fila recebe as palavras e a unidade de controle aciona as unidades funcionais. O compositor combina as camadas e a saída VGA permanece ativa independentemente da chegada de um novo comando.

O protocolo distingue aceitação e conclusão. ACK confirma a entrada da palavra na fila. DONE indica que a fila e o executor estão ociosos. VSYNC aguarda o início de VBlank e fornece uma referência para o início do quadro da aplicação. O diagnóstico mede o tempo entre a observação dessa conclusão e o fim dos envios. A comparação com 1,44 ms representa um orçamento nominal de VBlank. O software não observa diretamente a fase física da VGA.

#### 1.3.1 Fundamentação teórica

A arquitetura do Bee Defense relaciona conceitos de sistemas digitais e programação de sistemas às tarefas executadas durante uma partida. Os conceitos abaixo explicam a divisão entre ARM e FPGA, a execução das instruções e a organização da atualização da cena.

##### Integração entre processador e lógica programável

Em um sistema com CPU e FPGA, o software executa algoritmos e mantém estruturas de dados, enquanto circuitos dedicados realizam funções descritas em hardware. No Bee Defense, o ARM executa colisões, progressão das ondas, temporizadores e decisões de interface. A FPGA mantém os motores gráficos e a temporização VGA. A geração de vídeo prossegue enquanto o programa lê entradas ou calcula o próximo estado da partida, pois os circuitos continuam operando a cada ciclo de clock.

##### MMIO e driver Assembly ARM

MMIO associa registradores de um periférico a endereços acessíveis pelo processador. O driver mapeia a região física da ponte HPS–FPGA e usa os registradores COMMAND, REQUEST e STATUS para transmitir palavras e consultar o receptor. No projeto, esses registradores estão nos deslocamentos `0x00`, `0x10` e `0x20` da base `0xFF200000`. As rotinas de [gpu_driver_arm.S](software/gpu_driver_arm.S) realizam o acesso e as esperas do protocolo. As barreiras de memória ordenam os acessos ao periférico conforme as necessidades da comunicação.

##### ISA e instruções de múltiplas palavras

Uma ISA define as operações reconhecidas e a interpretação dos campos de cada instrução. A ISA gráfica utiliza palavras de 32 bits, com opcode em `[31:28]`. Os demais campos representam coordenadas, cor, identificadores e atributos. A largura de cada campo limita os valores representáveis e deve coincidir entre o empacotamento no ARM e a decodificação na FPGA.

Retângulos recebem dois pontos e triângulos recebem três. Como uma única palavra não transporta todos os operandos desses comandos no formato adotado, eles ocupam duas e três palavras, respectivamente. Os bits de etapa identificam o ponto transmitido. A UC valida a sequência e o banco guarda os operandos intermediários até completar a primitiva. Essa montagem é utilizada pelo efeito STAR, cujos dois triângulos são enviados pela apresentação a partir da geometria calculada pela aplicação. Os campos e as extensões desta revisão estão na [especificação da ISA](docs/isa/ISA.md).

##### Máquinas de estados, controle e datapath

Uma máquina de estados representa a sequência de situações e transições de um sistema. No software, menu, seleção de dificuldade, tutorial, partida, pausa e fim são organizados por funções e seus retornos. Assim, um clique seleciona uma opção quando o menu está ativo e produz um disparo durante a partida.

No hardware, a unidade de controle determina quando capturar operandos, selecionar operações e efetivar escritas. O datapath reúne os elementos que armazenam e transformam esses dados. Em [unidade_controle.v](src/unidade_controle.v), os estados `SPR_X`, `SPR_Y` e `SPR_COMMIT` coordenam a limitação das coordenadas e a atualização de um sprite. O [datapath_grafico.v](src/datapath_grafico.v) utiliza a ULA compartilhada para comparar as coordenadas com os limites de posição. A posição limitada é então enviada ao motor de sprites.

O banco também armazena os pontos recebidos nas instruções de polígonos. As extensões LOADI, ALU e SPRITER disponibilizam operações com registradores, mas não participam do fluxo principal da partida. Seu suporte no RTL é descrito separadamente do uso efetivo pelo jogo.

##### FIFO, handshake e travessia entre clocks

Uma FIFO conserva a ordem de entrada dos dados e desacopla temporariamente o produtor de comandos do executor. A fila de oito palavras recebe instruções do ARM e as entrega ao fluxo de execução na FPGA. A busca é passiva: o ARM produz os comandos conforme o estado da partida, e a GPU os recebe pela fila, sem buscar um programa em uma ROM de instruções com contador de programa. Essa capacidade é herdada da arquitetura. Sua adequação quantitativa à carga do jogo depende de medições de ocupação e de espera.

O protocolo diferencia aceitação de conclusão. O driver mantém a palavra estável, alterna REQUEST e aguarda o ACK correspondente. ACK confirma a captura. READY indica espaço disponível, BUSY informa atividade e DONE indica fila e executor ociosos. Essa distinção impede interpretar uma palavra aceita como uma operação gráfica já concluída.

A integração possui domínios de 50 MHz e 25 MHz. Os sinais de controle atravessam sincronizadores, e a estabilidade da palavra até a confirmação faz parte do contrato da transferência. A FIFO desta revisão opera em um único domínio de clock. Ela não é uma FIFO assíncrona com ponteiros Gray. A implementação da recepção está em [fila_comandos.v](src/fila_comandos.v), e a integração dos sinais está em [DE1_SOC_golden_top.v](src/DE1_SOC_golden_top.v).

##### VGA, VBlank e atualização da cena

A VGA utiliza contadores de posição e sinais de sincronização horizontal e vertical. O circuito representa uma imagem ativa de 640 × 480, com coordenadas lógicas de 320 × 240 ampliadas por dois. Durante o apagamento vertical, ou VBlank, o monitor está fora da região ativa do quadro. A instrução VSYNC aguarda o próximo início desse intervalo e fornece uma referência para os envios da aplicação.

O software envia SCROLL antes das alterações de sprites para manter uma referência comum entre câmera e entidades. Entretanto, os comandos são executados sequencialmente. Começar após VSYNC não garante que todos terminem dentro do VBlank. O projeto compõe as camadas durante a varredura e não possui dois framebuffers completos alternados por quadro. A duração dos envios e a estabilidade visual precisam ser analisadas conforme as evidências disponíveis.

##### Composição, cor e rasterização

O compositor seleciona pixels segundo a prioridade sprites, polígonos e background. Os padrões dos sprites ficam em ROM, e atributos como posição, visibilidade e espelhamento determinam sua apresentação. A separação entre padrão e instância permite reutilizar imagens em vários personagens e trocar o desenho utilizado por um mesmo ID.

RGB332 utiliza três bits de vermelho, três de verde e dois de azul, armazenando uma cor em oito bits. Nesta revisão, o bloco de saída expande esses campos para os sinais RGB. Apesar do nome `ram_paleta.v`, essa conversão não constitui uma paleta de cores programável por comandos do jogo.

Para um triângulo, uma função de borda avalia a posição de um pixel em relação à reta orientada de cada lado. A combinação dos sinais determina sua inclusão, fundamento associado ao trabalho de Pineda (1988). O [rasterizador_poligonos.v](src/rasterizador_poligonos.v) avalia essas expressões com aritmética com sinal. No Bee Defense, os triângulos representam a STAR, e a aplicação utiliza a mesma geometria como referência para a área de dano.

##### Concorrência e exclusão mútua

Threads de um processo podem acessar a mesma memória. Quando acessos simultâneos incluem escritas, é necessário coordená-los para evitar leituras inconsistentes ou perda de atualizações. Um mutex permite restringir o acesso a uma região compartilhada a uma thread por vez.

A aplicação atual utiliza uma única thread e executa leitura de entradas, regras e envio de comandos em sequência. Por isso, não utiliza mutex para as estruturas `Entrada` e `Jogo`. A FPGA opera em paralelo com o ARM, mas essa comunicação é coordenada pelo protocolo MMIO e pela FIFO. A justificativa e as consequências dessa organização são detalhadas na seção seguinte.

#### 1.3.2 Conceitos aplicados ao funcionamento

O jogo utiliza os blocos do coprocessador para apresentar o estado calculado no ARM. A tabela relaciona os conceitos às operações concretas desta revisão e aos limites de cada mecanismo.

| Conceito | Aplicação no Bee Defense | Limite da interpretação |
|---|---|---|
| Máquinas de estados | As transições de telas definem o contexto das entradas. A FSM da UC sequencia execução, montagem de operandos e esperas de quadro. | Os estados de software são organizados por funções e retornos. Não correspondem a uma segunda implementação da FSM da UC. |
| Controle e datapath | A UC seleciona a limitação de X e Y na ULA e habilita a escrita de posição no motor. O banco guarda os vértices de comandos multipartes. | LOADI, ALU e SPRITER estão disponíveis no RTL, mas não são apresentados como instruções utilizadas pela lógica principal da partida. |
| Produtor e consumidor | O ARM produz as palavras, a FIFO preserva sua ordem e o executor consome os comandos. | Esse desacoplamento é entre processador e circuito. A aplicação C possui um único produtor e uma única thread. |
| Controle de fluxo | READY condiciona a aceitação, REQUEST/ACK confirmam a transferência e DONE informa ociosidade do conjunto fila/executor. | ACK não comprova execução concluída nem apresentação do pixel no monitor. |
| Travessia entre clocks | A recepção sincroniza a requisição e captura a palavra mantida estável. O retorno de estado também atravessa registradores de sincronização. | A segurança da transferência depende do contrato de estabilidade. A fila não utiliza ponteiros assíncronos Gray. |
| Ordenação de acessos | O driver usa barreiras `dmb` nos acessos MMIO para ordenar leituras e escritas ao periférico. | Barreiras de memória não substituem o handshake nem constituem um mutex entre threads. |
| Temporização | O tempo monotônico fornece a referência para `dt`, medições e temporizadores. A pausa interrompe as atualizações da partida. | A taxa da lógica, a frequência nominal VGA e a latência de uma entrada são grandezas diferentes. |
| Gestão de recursos | IDs de sprites são distribuídos entre HUD, personagens, projéteis e textos. Slots livres são reutilizados pelas entidades. | Há 32 IDs controláveis e 64 padrões de imagem. A ROM ampliada não aumenta a quantidade de instâncias controláveis. |
| Cache de atributos | A camada gráfica compara posição, atributos e padrão com os últimos valores enviados e evita comandos idênticos. | Esse cache armazena atributos. Ele não é um framebuffer, uma fila de eventos ou uma cópia completa dos pixels da tela. |
| Integração C e Assembly | Os protótipos expõem as rotinas de comunicação, com argumentos, registradores preservados e retorno de erro definidos. | A camada gráfica C ainda conhece o empacotamento de alguns comandos, como TILE e PATTERN. |

As verificações disponíveis e seus resultados são apresentados na seção de testes. Essa associação entre conceito e código descreve o papel dos mecanismos na entrega, sem atribuir aprovação experimental às verificações ainda sem registro.

### 1.4 Aplicação e uso efetivo dos módulos

#### 1.4.1 Execução sequencial e ausência de mutex

A aplicação executa em uma única thread, sem criação de threads com `pthread_create` e sem mutex. Na partida, esse fluxo chama `hw_quadro_iniciar`, recolhe as entradas com `in_drenar`, processa as regras e envia as alterações gráficas. As entradas e a apresentação dos menus também são tratadas sequencialmente. Assim, não há acesso concorrente entre threads da aplicação às estruturas de estado.

Essa organização evita a necessidade de exclusão mútua sobre `Entrada` e `Jogo`: não há uma thread de entrada escrevendo nessas estruturas ao mesmo tempo que outra executa a partida. A geração contínua de VGA é realizada pelo circuito na FPGA. O protocolo de requisição, confirmação e estado coordena a passagem dos comandos do ARM para esse circuito.

As leituras dos dispositivos usam `O_NONBLOCK`. Quando os eventos disponíveis terminam, a função retorna e permite continuar o quadro. Os eventos aguardam nas filas do Linux até a leitura pela aplicação. Isso não elimina a dependência temporal do laço: enquanto a thread principal espera o coprocessador ou processa a cena, ela não recolhe novos eventos. Leituras não bloqueantes evitam esperar por um novo evento, mas não garantem, por si só, resposta em até 100 ms.

A cadência de três quadros para um passo da câmera também participa do intervalo entre a tecla e o deslocamento observado. Os picos registrados nas medições de WASD não permitem atribuir sua causa exclusivamente à ausência de uma thread de entrada. A análise exige separar o instante do evento, sua leitura, a aplicação do movimento e a conclusão dos comandos associados.

Uma possível evolução é dedicar uma thread à leitura dos dispositivos e transferir uma cópia consistente das entradas para a principal, com mutex protegendo apenas essa troca. Nesse caso, seria necessário preservar teclas mantidas, cliques e pedidos de pausa, além de coordenar o encerramento e o monitoramento. Essa alteração não integra a entrega descrita e seu efeito na latência dependeria de comparação experimental. O envio de comandos permaneceria concentrado na thread principal para preservar sua ordem.

#### 1.4.2 Tempo, entradas e tratamento de falhas

**Tempo decorrido.** `hw_quadro_iniciar` envia VSYNC e observa DONE antes de fornecer a referência do quadro. O intervalo entre referências sucessivas forma `dt`, passado a `jogo_atualizar`. As posições dos projéteis usam velocidade multiplicada por esse intervalo. Regeneração, animações e duração dos coletáveis também utilizam tempo decorrido. O primeiro intervalo adota 1/60 s, e os seguintes são limitados entre 1 e 50 ms. O limite superior reduz saltos após uma demora, mas impede interpretar uma atualização atrasada como recuperação integral do tempo real transcorrido.

**Pausa e retomada.** Enquanto o menu de pausa está ativo, a aplicação não chama a atualização das regras. Os temporizadores armazenados em `Jogo` ficam preservados. A retomada reinicia a referência temporal para que a duração da pausa não seja aplicada como um grande passo de simulação. A VGA continua operando durante esse período.

**Estados mantidos e ações pontuais.** WASD representa teclas mantidas. Cliques, troca de arma e pedido de pausa representam ações que precisam ser consumidas pelo contexto correto. O código limpa pulsos nas transições e bloqueia o reaproveitamento do clique de PLAY como tiro. O evdev mantém filas de eventos até a leitura, mas o estado resumido de `Entrada` não constitui um histórico ilimitado de todas as ações. A coleta depende de a thread principal chegar à leitura dos dispositivos.

**Erros de entrada.** O leitor repete a operação após `EINTR`, encerra normalmente ao receber `EAGAIN` ou `EWOULDBLOCK` e retorna falha para erros de leitura. Com o monitor de entradas ativo, `SYN_DROPPED` marca uma perda e suspende o registro de amostras de latência até `SYN_REPORT`. Não há reconstrução completa do estado das teclas por consulta ao dispositivo nesse caminho. Portanto, o registro da perda não comprova recuperação automática de todas as entradas.

**Erros de comunicação.** As rotinas do driver validam argumentos e verificam assinatura, estado de erro e limites de espera. Falhas retornam −1 com `errno`, permitindo ao chamador interromper o fluxo e informar o problema. Os limites de espera são de software e estão sujeitos ao escalonamento Linux. Um timeout impede aguardar indefinidamente, mas não restaura automaticamente o estado da GPU. Se uma transmissão de triângulo ou retângulo falhar após algumas palavras, não existe rollback documentado do comando inteiro. A recuperação dessa sequência exige teste específico.

#### 1.4.3 Percurso completo de um ataque STAR

A STAR relaciona entrada, regra de combate, geometria, driver, execução de instruções e apresentação. O percurso abaixo descreve as chamadas e os efeitos existentes no código.

1. **Entrada e seleção.** O evdev fornece a seleção da arma e o clique. Na atualização da partida, o software verifica direção de mira, slot de tiro e energia. Fora do efeito Infinity Energy, um disparo STAR consome 90 unidades. O projétil registra a arma utilizada na criação.
2. **Deslocamento e impacto.** O C atualiza o projétil com `dt`. Ao detectar uma colisão, `impacto_estrela` determina o centro do efeito e chama `jogo_estrela_vertices`, que produz os vértices dos dois triângulos e limita suas coordenadas ao intervalo aceito pela interface.
3. **Dano em área.** `triangulo_toca_inimigo` aplica o teste de eixos separadores entre cada triângulo e a caixa 16 × 16 do inimigo, incluindo contato nas bordas. Um inimigo ativo atingido por qualquer dos triângulos recebe dano uma vez nesse impacto. O alvo diretamente atingido pelo projétil recebe dano de forma explícita. A regra utiliza as caixas de colisão, sem examinar a transparência dos pixels do padrão do inimigo.
4. **Estado e pontuação.** `ferir_inimigo` atualiza a vida e processa a eliminação. A pontuação é incrementada conforme o tipo eliminado, e os registros de impacto preservam os resultados por alvo. O efeito visual tem temporizador próprio de 0,45 s.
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

A geometria compartilhada vincula a representação do ataque à área usada no cálculo. A verificação de colisão considera hitboxes e a garantia de dano ao alvo direto. O desenho é rasterizado, pode sofrer oclusão por sprites e permanece por um intervalo visual após o cálculo instantâneo do dano. Por isso, essa relação não representa uma comparação pixel a pixel entre a imagem visível e todos os alvos afetados.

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

#### Background e edição de tiles

O motor de background recebe a coordenada lógica de leitura produzida pela temporização VGA. A coordenada identifica o tile 8 × 8 e o deslocamento do pixel dentro dele. O scroll soma a posição da câmera ao índice de tile e aplica retorno circular nos limites de 40 colunas e 30 linhas. A ROM de fundo armazena duas cenas de 320 × 240, selecionadas pelo modo da tela.

Uma instrução TILE escreve uma cor sólida na RAM do mapa e marca a posição correspondente no vetor `tile_editado`. Na leitura de vídeo, essa marca escolhe entre a imagem original e a cor editada do tile. Os sinais de seleção acompanham a latência registrada da memória. Na aplicação, as telas de pausa utilizam esse mecanismo para modificar o fundo e restaurá-lo ao sair. A tabela `TILE_ORIGINAL` identifica tiles uniformes cuja cor pode ser restaurada por comando.

#### Sprites e texto

O motor mantém atributos de posição, visibilidade, espelhamento, transparência e padrão de imagem. A instrução SPRITE atualiza posição e atributos, enquanto SPRITE_PATTERN altera o padrão associado ao ID. A ROM utilizada pelo projeto é `sprite_patterns_v05.mif`, com 64 padrões de 16 × 16 pixels. O campo de ID tem cinco bits e permite controlar 32 instâncias.

Para cada pixel, o motor procura um sprite que cubra a coordenada atual. O menor ID tem prioridade. O espelhamento transforma a coordenada de leitura dentro do padrão. Quando a transparência está ativa, a cor zero permite revelar a camada inferior do compositor. A seleção inicial considera a área do sprite, portanto um pixel transparente do sprite prioritário não leva a uma nova busca entre os demais sprites.

O módulo `bee_texto.c` utiliza padrões de letras e números da mesma ROM. Os textos de menu, os dígitos do placar e as mensagens finais consomem IDs de sprites. A distribuição de IDs muda conforme a tela. No banner entre ondas, a apresentação utiliza IDs disponíveis de inimigos e projéteis para desenhar as mensagens.

#### Polígonos e limites da arena

O rasterizador mantém dois retângulos e dois triângulos. Um retângulo é definido por dois pontos opostos, com limites mínimo e máximo em cada eixo. O teste de inclusão utiliza comparações com esses limites. Cada triângulo mantém três vértices e cor, e a inclusão do pixel utiliza os sinais de três funções de borda. A última palavra do comando de triângulo seleciona o slot e a margem de coordenadas.

Os slots conservam a figura até nova escrita. Cor zero desativa a figura correspondente. Os triângulos têm prioridade sobre os retângulos. Os botões e a barra de energia usam essas primitivas, e a STAR utiliza os dois triângulos simultaneamente. O módulo também acompanha os comandos de scroll para posicionar a cerca amarela da arena. Esse deslocamento é acumulado com sinal e amostrado na referência de VBlank, mantendo os limites da arena relacionados à câmera.

#### Composição e saída VGA

O compositor escolhe a camada do pixel na ordem sprite, polígono e background. A validade do sprite e a cor do polígono determinam se a camada inferior aparece. O bloco `ram_paleta` expande diretamente os componentes RGB332 para os canais de saída RGB888. A representação de cor é fixa nessa revisão.

O controlador VGA mantém contadores horizontal e vertical e produz sincronismo e área visível. São 800 posições por linha e 525 linhas por quadro, com clock de pixel de 25 MHz. A área ativa ocupa 640 × 480. A aplicação utiliza as coordenadas lógicas reduzidas por dois, e a composição acompanha as latências das leituras de memória antes da saída de cor.

Os circuitos estão descritos em [motor_background.v](src/motor_background.v), [motor_sprites.v](src/motor_sprites.v), [rasterizador_poligonos.v](src/rasterizador_poligonos.v), [compositor.v](src/compositor.v) e [controlador_vga.v](src/controlador_vga.v).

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

A compilação de 26/11/2026 foi realizada no Quartus Prime Lite 25.1std.0, build 1129, com relatórios disponíveis nesta entrega. O Fitter informa 6.646 ALMs necessários, 7.356 ALMs no placement final, 7.004 registradores, 239 M10K e 6 DSP. ALMs necessários e ALMs no placement correspondem a métricas distintas do Fitter. A memória útil é de 1.896.064 bits, e o armazenamento físico utiliza 2.447.360 bits, influenciado pela granularidade dos blocos.

No modelo Slow 1100 mV 85 °C, CLOCK_50 apresenta Fmax 62,55 MHz e setup slack +4,013 ns. O clock de vídeo apresenta Fmax 45,91 MHz e setup slack +7,131 ns. O relatório também lista clocks e caminhos sem restrições, incluindo interfaces HPS. Por isso, esses valores demonstram margem nos clocks citados e exigem análise adicional para concluir sobre o sistema inteiro. A identificação dos pontos inicial e final do caminho crítico permanece pendente na análise consolidada.

![Utilização do FPGA no Fitter](docs/resultados/hardware/01_fitter_summary.png)

Figura: Utilização de recursos na compilação de 26/11/2026. A análise completa, os slacks de hold/recovery/removal e os links para relatórios estão em [Hardware e testes](src/README.md#6-resultados-de-compilação-no-quartus).

O projeto utiliza a placa DE1-SoC e uma FPGA Cyclone V, com vídeo configurado para 640 × 480 e coordenadas lógicas de 320 × 240. O cenário utiliza tiles e scroll. Os sprites representam abelha, inimigos, tiros e elementos do HUD. Polígonos são utilizados em elementos da interface e no efeito de impacto. A conversão de cor utiliza RGB332. As imagens e os padrões são disponibilizados em arquivos MIF no projeto Quartus.

A busca de comandos é passiva. O HPS fornece palavras pela interface MMIO, uma FIFO de oito palavras as encaminha ao registrador de instrução e a unidade de controle dirige o datapath e os motores gráficos. O controlador de quadro acompanha VBlank. O projeto e os relatórios registrados identificam o dispositivo Cyclone V 5CSEMA5F31C6 e a compilação Quartus de novembro. A revisão física da placa permanece sem registro nas evidências.

### 1.6 Testes e validação

A validação combina testbenches RTL, testes C com driver simulado e registros da execução na placa. Os scripts compilam os cenários e encerram com falha quando uma asserção não é satisfeita. O roteiro abaixo relaciona procedimentos, comportamento esperado e evidência disponível.

| Validação | Funcionamento | Evidência disponível |
|---|---|---|
| Aplicação com driver simulado | As funções do driver são substituídas por modelos que registram padrões, posições, cores, scroll e palavras da ISA. Asserções verificam entradas, agrupamentos, limites da câmera, orçamento de IDs e telas. | Fontes em `software/tests/teste_aplicacao.c`. Execução da revisão atual sem resultado registrado. |
| Monitor | Um modelo de ACK e DONE verifica a transmissão normal e serial, palavras de polígonos, erros e arquivo CSV. | Fonte em `software/tests/teste_monitor.c`. Execução da revisão atual sem resultado registrado. |
| Execução RTL | Comandos entram pela FIFO e passam por UC, banco, ULA, sprites e rasterizador. O testbench compara saídas e encerra com falha em divergência ou timeout. | `testes/tb_execucao.sv`. O modelo da ROM de sprites limita a cobertura das imagens reais. |
| Controle de quadro | VGA com dimensões reduzidas alimenta a unidade de quadro, verificando VBlank, contagem contínua e conclusão por pulso. | `testes/tb_quadro.sv`. Essa simulação verifica o protocolo. |
| Partida na placa | O monitor registra FPS, comunicação, dano por impacto, vida e coletáveis durante a execução. | CSVs, gráficos e capturas em `docs/resultados/software/`. |
| Síntese e temporização | Quartus sintetiza e ajusta o projeto e produz relatórios por clock e modelo temporal. | Relatórios e SOF da compilação de 26/11/2026 em `src/output_files/`. |

O script `software/tests/rodar.sh` organiza a execução dos testes da aplicação e do monitor e compila com avisos tratados como erro. O teste de modos contém asserções para verificar a distribuição de 16 slots de inimigos, dois projéteis inimigos e três projéteis da jogadora em NIGHTMARE, além dos 11 IDs iniciais do HUD e da jogadora. As expectativas da primeira onda correspondem a 26 verdes, cinco vespas e três vermelhas ao longo da onda. Os testes C utilizam interfaces Linux evdev. A execução da suíte atualizada não possui resultado registrado nesta revisão. O diretório `testes/` contém testbenches de execução e controle de quadro, com asserções e timeout, também sem logs de execução desta revisão.

### Condições de instrumentação

O monitor admite os modos normal, serial e stream, além de off. Em modo serial, a conclusão de comandos inclui espera por DONE e altera a cadência de envio. Os registros de comunicação incluem o campo isolado para identificar medições iniciadas com a GPU ociosa. Uma medição de chamada até ACK inclui o custo do software e das leituras MMIO. DONE é a conclusão observada pelo ARM. Essas medições não determinam o instante físico em que o pixel apareceu na VGA. O campo hz_vga dos CSVs permanece vazio no hardware atual, preservando o formato de arquivo.

### 1.7 Resultados e análise

Os dados de 496 janelas de aproximadamente um segundo, coletadas em versões anteriores à ampliação da STAR, apresentam médias de 59,517 atualizações/s em LIGHT, 59,524 em NORMAL e 59,524 em NIGHTMARE. Nenhuma janela ficou abaixo de 30/s, confirmando o atendimento ao mínimo de atualização da lógica nos ensaios registrados. A medição conta quadros da aplicação e não mede fisicamente a frequência VGA. As alterações posteriores, incluindo o custo de energia 90, exigem nova coleta para validar a versão final.

![Taxa de atualização por dificuldade](docs/resultados/software/grafico_fps.png)

Figura 1: Taxa de atualização registrada pela aplicação nas condições experimentais descritas na documentação de software. Dados disponíveis em [LIGHT](docs/resultados/software/fps_light.csv), [NORMAL](docs/resultados/software/fps_normal.csv) e [NIGHTMARE](docs/resultados/software/fps_nightmare.csv).

Nos dois testes de latência, a medida de WASD entre evento evdev e DONE apresentou máximos de 330,622 ms e 512,113 ms, com 3 de 45 e 10 de 109 amostras acima de 100 ms. Os eventos de mira e disparo listados ficaram abaixo de 100 ms nas amostras consideradas. A medição não inclui o intervalo físico entre a ação no dispositivo e o pixel na tela. A cadência de scroll e a associação de eventos pendentes são hipóteses para os picos de WASD, ainda sem comprovação causal para todos os casos.

![Latência de WASD no segundo teste](docs/resultados/software/grafico_wasd_02.png)

Figura 2: Amostras de latência de WASD no segundo teste. Dados disponíveis nos arquivos [teste 1](docs/resultados/software/latencia_teste01.csv) e [teste 2](docs/resultados/software/latencia_teste02.csv).

Um dos experimentos de STAR registrou sete inimigos atingidos e quatro eliminados. As configurações de inimigos diferem entre os ensaios, de modo que esses números descrevem os cenários observados e não constituem uma comparação controlada de desempenho. As imagens e o histórico de impacto apresentam tipos, dano e pontos por alvo. Não há nova coleta registrada após a alteração do custo de energia para 90.

![Registro do teste da arma STAR](docs/resultados/software/10_star_corrigida_vespas_vermelhas.png)

Figura 3: Registro de um teste da STAR com múltiplos alvos, durante os experimentos na DE1-SoC.

Os relatórios Quartus e o bitstream correspondem à compilação de 26/11/2026. A seção de hardware apresenta recursos, modelos temporais e caminhos sem restrições, com os relatórios originais disponíveis para consulta. O uso de CPU do HPS e a frequência física VGA não possuem medições experimentais registradas.

### 1.8 Limitações da entrega

- A v08 utiliza extensões da ISA e atualização direta de posição de sprite. A regressão completa da versão entregue no PBL 2 permanece sem resultado registrado.
- Paleta RGB332 fixa e padrões inicializados por MIF. O carregamento dinâmico desses recursos pela API não está implementado.
- A latência máxima de 100 ms não foi demonstrada para o teclado nas coletas realizadas. A resposta física até a VGA não foi medida.
- Uso de CPU, entradas simultâneas e fluxo completo da revisão final sem ensaio consolidado.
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

A aplicação detecta automaticamente os dispositivos. Quando necessário, informe os caminhos do mouse e do teclado como argumentos e consulte `/proc/bus/input/devices`. A programação da FPGA e a habilitação da ponte HPS–FPGA dependem do ambiente do laboratório. O registro completo dos passos de boot e habilitação da ponte utilizados na bancada não integra esta entrega.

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

Figura 4: Registro do menu e do monitor de diagnóstico registrado na bancada. Os campos do monitor auxiliam a interpretar o funcionamento do jogo na bancada.

![Tutorial e taxa registrada](docs/resultados/software/02_tutorial_fps.png)

Figura 5: Tutorial e informações de execução. A leitura da taxa corresponde à instrumentação da aplicação.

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

As séries de FPS apresentadas foram filtradas para a janela PARTIDA e agrupadas por dificuldade. Menu, pausa e transições possuem identificação própria no monitor. Os registros de latência relacionam eventos às etapas de leitura, processamento, envio e observação de DONE. Amostras sem evento associado ou sem conclusão têm tratamento próprio e não representam latência zero.

O modo `BEE_DIAG=1` contém a instrumentação da taxa da lógica, da CPU do processo e do maior intervalo entre polling e último envio. O uso de CPU é calculado pela variação de CLOCK_PROCESS_CPUTIME_ID dividida pelo tempo monotônico da janela. Não há série experimental registrada desses valores de CPU. A taxa nominal de vídeo de 59,52 Hz resulta das constantes de temporização.

## 3. Referências

- PATTERSON, David A.; HENNESSY, John L. **Computer Organization and Design ARM Edition: The Hardware/Software Interface**. 1. ed. Morgan Kaufmann, 2016. ISBN 978-0-12-801733-3. [Editora Elsevier](https://shop.elsevier.com/books/computer-organization-and-design-arm-edition/patterson/978-0-12-801733-3).
- TERASIC. **DE1-SoC User Manual**. Documentação da plataforma DE1-SoC. [Página oficial de manuais e recursos](https://www.terasic.com.tw/cgi-bin/page/archive.pl?CategoryNo=165&Language=English&No=836&PartNo=4).
- LINUX KERNEL DOCUMENTATION. **Input event codes**. [Documentação da interface de entrada](https://docs.kernel.org/input/event-codes.html).
- ALTERA. **Quartus Prime Standard Edition User Guide: Timing Analyzer**. [Basic Timing Analysis Flow](https://docs.altera.com/r/docs/683068/18.1/quartus-prime-standard-edition-user-guide-timing-analyzer/basic-timing-analysis-flow).
- PINEDA, Juan. **A parallel algorithm for polygon rasterization**. In: SIGGRAPH 1988. ACM, 1988. p. 17-20. [DOI: 10.1145/54852.378457](https://doi.org/10.1145/54852.378457).
