# 🐝 Bee Defense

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

Jogo de defesa em arena desenvolvido para a plataforma DE1-SoC, integrando uma aplicação em C, um driver em Assembly ARM e um coprocessador gráfico implementado em Verilog na FPGA Cyclone V. A jogadora controla uma abelha que precisa sobreviver a cinco ondas, eliminar inimigos, administrar energia e utilizar coletáveis. O vídeo é gerado pelo hardware, sem bibliotecas gráficas na aplicação.

![Prévia do cenário](preview/cenario_exato_ampliado.png)

> Prévia do cenário proveniente dos arquivos de arte; não é fotografia da partida na placa.

## Definição do problema

O PBL 3 integra o coprocessador das etapas anteriores a um jogo interativo executado no Linux do HPS. O Bee Defense transforma eventos de teclado e mouse em mudanças de estado, colisões e comandos gráficos, mantendo vida, energia, pontuação e progressão por ondas. A FPGA executa a ISA e compõe a saída VGA. Conforme orientação do professor comunicada pela equipe, os controles adotados são teclado e mouse.


## Funcionalidades

- Três dificuldades: LIGHT, NORMAL e NIGHTMARE.
- Arena virtual de 960 × 720 pixels lógicos; câmera com rolagem e limites.
- Quatro modalidades de disparo, três tipos de inimigos, pontuação e cinco ondas.
- Health Boost e Infinity Energy, menus, tutorial, pausa, reinício, vitória e derrota.
- Monitor de diagnóstico no terminal, com FPS, comunicação, sprites, combate, itens e latência de entrada.

## Arquitetura

```mermaid
flowchart LR
    I[Teclado e mouse USB] --> C[Aplicação C no Linux HPS]
    C --> D[Driver Assembly ARM]
    D -->|MMIO / ISA| F[GPU em Verilog na FPGA]
    F --> V[Monitor VGA 640 × 480]
    F -->|STATUS| D
    C --> M[Monitor de diagnóstico / CSV]
```

O projeto integra a arquitetura desenvolvida nos PBL01 e PBL02 à aplicação do PBL03. A lógica do jogo é executada pelo ARM; a FPGA realiza a geração e composição do vídeo.

## Como jogar

| Controle | Função |
|---|---|
| W, A, S, D | Deslocar-se pela arena |
| Mouse | Posicionar a mira |
| Botão esquerdo | Disparar / selecionar opções |
| 1 / 2 / 3 / 4 | NORMAL / RAPID / STAR / STRONG |
| Botão direito, P ou ESC | Pausar |
| A / D no tutorial | Navegar nas páginas |

A STAR consome 90 unidades da barra de 100, conforme o custo exibido no tutorial. O efeito Infinity Energy dispensa o custo enquanto ativo.

## Executar na DE1-SoC

Programe a FPGA com o [bitstream fornecido](src/output_files/PBL_1-SD_grupo_4.sof), com o sistema Linux do HPS em funcionamento e os periféricos conectados. O procedimento completo está em [Hardware](src/README.md).

```bash
cd software
gcc -std=gnu99 -O2 -Wall *.c gpu_driver_arm.S -o bee_defense -lm -lrt
sudo ./bee_defense
```

Use EXIT para encerrar a aplicação. A compilação é destinada ao ARM da placa, não ao computador x86.

## Relatório do PBL 3

[Leia o relatório técnico e o manual do usuário](docs/README.md). O documento reúne a descrição técnica da v08, os resultados disponíveis e as limitações identificadas.

## Documentação e resultados

O [manual do sistema e manual do usuário](docs/README.md) reúne definição do problema, requisitos, fundamentação, arquitetura, API, sequência de quadro, uso efetivo das unidades e análise dos resultados. O [relatório do PBL 2](docs/historico/pbl02/README.md) permanece como referência da etapa anterior.


| Documento | Conteúdo |
|---|---|
| [Software e testes](software/README.md) | Implementação, execução, mecânicas, FPS, entradas, combate e coletáveis |
| [Hardware e testes](src/README.md) | Arquitetura, ISA, memórias, Quartus, timing e validação da comunicação |
| [ISA revisada](docs/isa/ISA.md) | Formato das instruções e STATUS efetivamente exposto |
| [Evidências de software](docs/resultados/software/) | CSVs, gráficos e capturas dos experimentos |
| [Evidências de hardware](docs/resultados/hardware/) | Capturas do Quartus |
| [Relatórios originais do Quartus](src/output_files/) | Fitter, Analysis & Synthesis, Flow e Timing Analyzer |

Resultados principais: 496 janelas de FPS de versões anteriores à ampliação da STAR, todas acima de 30 FPS; dano em área corrigido validado na placa com até sete alvos e quatro eliminações em um impacto. A latência parcial do mouse permaneceu abaixo de 100 ms nas amostras válidas; a do WASD excedeu a meta em parte dos registros. CPU não avaliada. Os detalhes, versões e limitações estão nos documentos técnicos.

## Estrutura

```text
README.md
software/              # aplicação C, driver ARM e testes locais
  README.md
  tests/
src/                   # projeto Quartus, HDL, MIF, Qsys e relatórios
  README.md
  output_files/
  soc_system/
testes/                # testbenches Verilog/SystemVerilog
assets/                # arte original disponível
preview/               # prévias de arte
converter_artes.py
docs/
  isa/
  historico/
  resultados/
    software/
    hardware/
media/
  fotos/
  videos/
  diagramas/
```

A pasta `media` está preparada para receber as filmagens e fotos da equipe (não fornecidas neste pacote). Os documentos históricos não substituem os READMEs atuais. O repositório existente possui licença MIT; preserve o arquivo LICENSE já publicado e observe as licenças dos componentes/IPs de terceiros.
