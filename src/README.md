# Bee Defense: Hardware e validação do coprocessador

[← Projeto principal](../README.md) · [Software](../software/README.md) · [ISA](../docs/isa/ISA.md)

**TEC499 | Sistemas Digitais | PBL03 | Grupo 04 | DE1-SoC**

## 1. Plataforma e projeto

O coprocessador gráfico é implementado em Verilog na FPGA Cyclone V `5CSEMA5F31C6`. O HPS ARM Cortex-A9 executa Linux e envia instruções pela ponte Lightweight HPS-to-FPGA. A FPGA produz continuamente os sinais VGA, de modo independente da lógica do jogo. A arquitetura amplia a implementação dos PBL01/PBL02 e aplica os conceitos de ISA, unidade de controle, datapath e interface hardware/software discutidos por Patterson e Hennessy (2016). A alteração mais recente de balanceamento da STAR é exclusivamente de software.

| Item | Configuração |
|---|---|
| Placa | DE1-SoC (revisão física da placa sem registro) |
| FPGA | Cyclone V 5CSEMA5F31C6 |
| Quartus | Prime Lite 25.1std.0, build 1129 |
| Projeto/revisão | `PBL_1-SD_grupo_4.qpf` / `.qsf` |
| Entidade de topo | `DE1_SOC_golden_top` |
| Sistema HPS | `soc_system.qsys` e IP gerado |
| Restrições | `clocks.sdc` |
| Bitstream | [PBL_1-SD_grupo_4.sof](output_files/PBL_1-SD_grupo_4.sof) |

![DE1-SoC e dispositivos de entrada utilizados na bancada](../media/fotos/de1_soc_teclado_mouse_2.jpeg)

*Plataforma de execução utilizada nos experimentos físicos.*

## 2. Arquitetura

```mermaid
flowchart LR
    H[ARM / driver Assembly] -->|COMMAND e REQ| P[Bridge / PIO / sincronização]
    P --> F[FIFO 8 × 32 bits]
    F --> U[IR / Unidade de controle]
    F --> S[STATUS]
    U --> S
    S -->|ACK READY BUSY DONE ERRO| H
    U --> B[Motor background]
    U --> M[Motor sprites]
    U --> R[Rasterizador]
    U <--> A[ULA / banco R0 a R15]
    V[Clock / controlador VGA] --> B
    V --> M
    V --> R
    V --> Q[Controle de quadro]
    Q --> U
    B --> C[Compositor]
    M --> C
    R --> C
    C --> L[Paleta RGB332]
    L --> O[VGA]
```

| Módulo | Função |
|---|---|
| `DE1_SOC_golden_top.v` | Integra placa, HPS, PIOs e GPU, sincronização |
| `main.v` | Integra os blocos internos da GPU |
| `fila_comandos.v` | Buffer FIFO, captura e ACK |
| `unidade_controle.v` | Busca/decodificação, validação, instruções multipartes |
| `datapath_grafico.v`, `ula_grafica.v`, `banco_registradores_graficos.v` | Datapath e operações de registradores |
| `unidade_controle_quadro.v` | Sincronização da execução com o quadro |
| `motor_background.v`, `mapa_ram.v` | Fundo, tiles e scroll |
| `motor_sprites.v`, `sprite_rom.v` | Atributos, seleção de padrão e pixels |
| `rasterizador_poligonos.v` | Dois retângulos e dois triângulos |
| `compositor.v`, `ram_paleta.v` | Prioridade das camadas e conversão de cor |
| `clock_reset.v`, `controlador_vga.v` | Clock de vídeo, temporização e reset |

A prioridade é sprites > polígonos > background. O sprite de menor ID tem prioridade na seleção do motor. A transparência pode revelar a camada inferior do compositor, mas o motor não pesquisa outro sprite atrás de um pixel transparente do sprite selecionado. O jogo contorna os limites de slots pelo planejamento em software.

## 3. Vídeo, armazenamento e capacidade

Clock de sistema 50 MHz e clock de vídeo 25 MHz (divisor por dois). VGA ativo de 640 × 480, com 800 × 525 posições totais por quadro; coordenadas lógicas 320 × 240 ampliadas por dois. Frequência nominal = 25.000.000/(800×525) = **59,52 Hz**. A frequência física não foi medida. O software mantém as coordenadas do mundo virtual. A FPGA reutiliza a textura de fundo durante o scroll.

| Memória | Profundidade × largura | Capacidade útil | Fonte |
|---|---|---:|---|
| FIFO | 8 × 32 | 32 B | `fila_comandos.v` |
| Background ROM | 153.600 × 8 | 150 KiB | `background_pixels.mif` |
| Mapa RAM | 1.200 × 8 | 1.200 B | `background_map.mif` |
| Sprite ROM | 16.384 × 8 | 16 KiB | `sprite_patterns_v05.mif` |

A ROM de fundo contém duas cenas de 320 × 240. O mapa tem 40 × 30 tiles de 8 × 8. A ROM contém 64 padrões de 16 × 16 pixels. A ISA usa 5 bits para IDs e 6 para padrões: **32 instâncias controláveis, 64 padrões selecionáveis**. O RTL declara 64 conjuntos de atributos (27 bits por conjunto, 1.728 bits declarados), mas IDs 32–63 não são endereçáveis e são desabilitados no reset; isso não equivale a 64 sprites utilizáveis nem a 1.728 bits necessariamente sintetizados.

| Padrões | Uso |
|---|---|
| 0–1 | Cursor e mira |
| 2–27 | Letras A–Z |
| 28–30 | Pontuação textual |
| 31–40 | Dígitos 9–0 |
| 41–51 | Jogador e inimigos |
| 52–57 | Corações e raios |
| 58–63 | Projéteis |

A revisão do opcode C em `unidade_controle.v` aceita o campo de seis bits inteiro (0–63), preservando a validação dos bits reservados. Isso resolve a restrição histórica aos padrões 0–33. A ROM efetivamente usada é `sprite_patterns_v05.mif`, não as MIF antigas também presentes no projeto. Não é necessária alteração de RTL para ampliar a STAR via polígonos e colisão C.

![Atlas de padrões de sprites](../media/fotos/sprites/atlas_64_sprites.png)

*Atlas dos 64 padrões gráficos utilizados pelo projeto.*

![RAM Summary](../docs/resultados/hardware/03_ram_summary.png)

## 4. Comunicação ARM–FPGA e ISA

Palavras de 32 bits, opcode [31:28]. O driver mapeia `/dev/mem` com base física `0xFF200000`: COMMAND +0x00, REQUEST +0x10, STATUS +0x20. Espera ACK igual ao REQ anterior e READY; escreve a palavra, alterna REQ e aguarda o ACK correspondente. ACK confirma a captura na FIFO, não a execução final. DONE indica fila e unidade de controle ociosas.

| Opcode | Instrução | Palavras |
|---|---|---:|
| 0x1 | TILE | 1 |
| 0x2 | SPRITE | 1 |
| 0x3 | RECT | 2 |
| 0x4 | TRI | 3 |
| 0x5 | VSYNC | 1 |
| 0x6 | SCROLL | 1 |
| 0x7 | LOADI | 1 |
| 0x8 | ALU (ADD/SUB/AND/OR) | 1 |
| 0x9 | SPRITER | 1 |
| 0xA | MENU | 1 |
| 0xB | RECT_SLOT | 1 |
| 0xC | SPRITE_PATTERN | 1 |

O jogo usa principalmente 1–6 e A–C. Consulte os formatos completos na [ISA revisada](../docs/isa/ISA.md), e a API no [cabeçalho](../software/gpu_driver.h) e no [driver](../software/gpu_driver_arm.S).

| STATUS bit | Significado |
|---|---|
| 0 | ACK |
| 1 | ERRO |
| 2 | READY |
| 3 | BUSY |
| 4 | DONE |
| 15:5 | Zero na interface HPS desta revisão |
| 31:16 | Assinatura 0x4750 |

Embora `main.v` possua contador de quadro e VBlank internos, o topo expõe `assign gpu_status_hps = {16'h4750, 11'd0, status_s3};`. Portanto não se deve interpretar bits 5–15 como contagem de quadros medida pelo ARM. REQ exibido pelo monitor é inferido, VALID interno não está exposto.

## 5. Resultados físicos da comunicação

Capturas de menu e tutorial mostram READY=1, BUSY=0, DONE=1, ERRO=0, ACK alternando e contadores de falhas/inválidas em zero. A tabela registra as últimas medições exibidas por opcode (µs), não médias nem máximos.

| Instrução | ACK menu | DONE menu | ACK tutorial | DONE tutorial |
|---|---:|---:|---:|---:|
| VSYNC | 4,5 | 16.853,6 | 4,2 | 16.084,5 |
| SPRITE | 4,4 | 5,6 | 4,2 | 5,3 |
| SPRITE_PATTERN | 4,7 | 5,9 | 4,1 | 5,2 |
| RECT (lote) | 7,3 | 8,5 | 7,4 | 8,6 |
| RECT_SLOT | 4,1 | 5,3 | 4,2 | 5,4 |
| TRI (lote) | 10,6 | 11,8 | 10,7 | 11,8 |
| MENU | 4,2 | 5,4 | 4,3 | 5,5 |
| TILE | 4,1 | 5,2 | 4,1 | 5,2 |

VSYNC aguarda o período vertical; RECT e TRI são lotes multipartes. O DONE é observado pelo software. O tutorial exibiu 27 IDs ativos e pico global de 32, usando padrões acima de 33. Isso comprova a utilização de parte da ROM ampliada, não o teste exaustivo de todos os padrões.

[Menu](../docs/resultados/software/01_menu.png) · [Tutorial](../docs/resultados/software/02_tutorial_fps.png). Após a correção da STAR, as capturas físicas registraram 40.838 e 68.774 ACKs acumulados, sem falhas ou inválidas observadas. Não há ensaio físico de injeção de opcode inválido e recuperação; contadores zero em operação normal não comprovam rejeição de erros. Para coletar nova série: `sudo env BEE_MONITOR_VIEW=isa BEE_TRACE_CSV=comunicacao.csv ./bee_defense` dentro de `software/`.

## 6. Resultados de compilação no Quartus

A compilação de **26/11/2026** apresenta o estado Successful no Flow Summary. Os relatórios originais estão disponíveis em `output_files/`. Esse resultado indica conclusão do fluxo de compilação, mas não certifica integralmente o timing. Os dados apresentados correspondem a `output_files/PBL_1-SD_grupo_4.flow.rpt`, `.fit.rpt`, `.map.rpt` e `.sta.rpt`, acompanhados das respectivas capturas.

| Recurso | Utilizado / disponível | Ocupação |
|---|---:|---:|
| ALMs necessários | 6.646 / 32.070 | 21% |
| ALMs no placement final | 7.356 / 32.070 | 23% |
| LABs | 1.268 / 3.207 | 40% |
| Registradores (Fitter) | 7.004 | Não se aplica |
| Registradores lógicos dedicados | 6.778 | Não se aplica |
| Registradores de I/O | 226 | Não se aplica |
| Pinos | 368 / 457 | 81% |
| Bits de memória úteis | 1.896.064 / 4.065.280 | 47% |
| Bits de implementação física | 2.447.360 / 4.065.280 | 60% |
| M10K | 239 / 397 | 60% |
| DSP | 6 / 87 | 7% |
| PLL | 0 / 6 | 0% |
| DLL | 1 / 4 | 25% |
| Clocks globais | 4 / 16 | 25% |

Analysis & Synthesis reporta 6.729 registradores; Fitter 7.004, diferença de 275 entre etapas, não entre PBL02 e PBL03. Bits úteis e blocos físicos diferem pela granularidade das memórias. A maior ocupação percentual dos recursos listados está nos pinos. Não existe aqui uma síntese PBL02 comparável para atribuir a diferença quantitativa à evolução do hardware.

![Fitter Summary](../docs/resultados/hardware/01_fitter_summary.png)

![Analysis & Synthesis](../docs/resultados/hardware/02_analysis_synthesis.png)

[Fitter report](output_files/PBL_1-SD_grupo_4.fit.rpt) · [Map report](output_files/PBL_1-SD_grupo_4.map.rpt).

| Etapa | Tempo de compilação |
|---|---:|
| Analysis & Synthesis | 40 s |
| Fitter | 2 min 31 s |
| Assembler | 9 s |
| Timing Analyzer | 28 s |
| Total | 3 min 48 s |

Host de compilação: Ubuntu 24, x86_64. Esses tempos e recursos do host não representam utilização de CPU do HPS. 

![Tempos de compilação](../docs/resultados/hardware/04_flow_elapsed_time.png)

![Ambiente de compilação](../docs/resultados/hardware/05_flow_os_summary.png)

[Flow report](output_files/PBL_1-SD_grupo_4.flow.rpt).

## 7. Análise temporal (Timing Analyzer)

A v08 contém o relatório completo, permitindo extrair os valores que não estavam nas capturas. Modelo Slow 1100 mV 85 °C:

| Clock | Nominal | Fmax | Setup slack | Hold slack | Recovery slack | Removal slack |
|---|---:|---:|---:|---:|---:|---:|
| CLOCK_50 | 50 MHz | 62,55 MHz | +4,013 ns | +0,270 ns | +12,306 ns | +0,563 ns |
| clock_vga | 25 MHz | 45,91 MHz | +7,131 ns | +0,375 ns | +31,208 ns | +4,680 ns |

TNS zero para esses clocks no modelo indicado. Conforme a metodologia do Timing Analyzer (Altera), o slack expressa a margem temporal em relação à restrição analisada. Fmax caracteriza caminhos síncronos do mesmo clock, não garante temporização de todo o sistema. Os valores correspondem à compilação de novembro incluída no repositório.

| Caminhos sem restrições (Setup/Hold) | Quantidade |
|---|---:|
| Clocks sem restrição | 3 |
| Portas de entrada sem restrição | 34 |
| Caminhos de entrada sem restrição | 181 |
| Portas de saída sem restrição | 65 |
| Caminhos de saída sem restrição | 200 |

O relatório aponta clocks HPS_USB_CLKOUT, HPS_I2C1_SCLK e HPS_I2C2_SCLK sem atribuição; existem avisos de filtros SDC ignorados. Também há seções de DDR com slacks negativos antes da remoção de pessimismo de clock (essas seções não devem ser interpretadas isoladamente como falha final). O fechamento temporal integral permanece sem comprovação consolidada devido aos caminhos sem restrição e à necessidade de relacionar os resultados DDR aos modelos finais. Os clocks principais da GPU têm margem positiva nas medições citadas.

[STA summary](output_files/PBL_1-SD_grupo_4.sta.summary) · [STA completo](output_files/PBL_1-SD_grupo_4.sta.rpt).

## 8. Reprodução e testes

1. Abra `PBL_1-SD_grupo_4.qpf` no Quartus Prime Lite com suporte a Cyclone V. Preserve o caminho relativo de MIF/QIP/SDC e `soc_system/synthesis/`; regenere o IP no Platform Designer se necessário.
2. Confirme dispositivo e entidade de topo; compile via Processing → Start Compilation se for necessário gerar outro SOF. Bancos intermediários `db` e `incremental_db` não estão versionados.
3. Com a DE1-SoC e Linux configurados, utilize Quartus Programmer/USB-Blaster, selecione o SOF do projeto, habilite Program/Configure e execute a programação. Conecte teclado/mouse USB e VGA. O registro completo da preparação de boot e da habilitação da ponte utilizadas na bancada não integra esta entrega.
4. Compile e execute a aplicação ARM conforme a documentação de [Software](../software/README.md). Se necessário, reset da GPU pelo KEY0 com o jogo encerrado; não inicie instâncias concorrentes.
5. Execute a suíte HDL em ambiente com Icarus Verilog: na raiz, `sh testes/rodar.sh`. Os testbenches `tb_execucao.sv` e `tb_quadro.sv` exercitam blocos de execução e quadro. Não há log de uma nova execução dos testbenches nesta revisão.

| Validação | Estado |
|---|---|
| Compilação Quartus, geração SOF | Relatórios e SOF do projetos |
| Inicialização e funcionamento VGA | Demonstrados pelo uso da placa; estabilidade elétrica não medida |
| Handshake e latência de comandos | Evidência pontual física |
| Endereçamento de sprites/padrões | Evidência física parcial |
| Rejeição e recuperação de comandos inválidos | Pendente de ensaio dirigido |
| Timing | Clocks principais analisados; caminhos sem restrições e DDR a revisar |
| Frequência VGA física | Não medida |
| Consumo de CPU HPS | Não avaliado |

As alterações de balanceamento da STAR ocorreram na aplicação C, sem alterações no hardware ou no driver Assembly. As evidências físicas estão identificadas pelas respectivas versões de coleta. A comparação de hardware entre PBLs é qualitativa, pois faltam relatórios equivalentes da etapa anterior.

## 9. Referências

- PATTERSON, David A.; HENNESSY, John L. **Computer Organization and Design ARM Edition: The Hardware/Software Interface**. 1. ed. Morgan Kaufmann, 2016. ISBN 978-0-12-801733-3. [Editora Elsevier](https://shop.elsevier.com/books/computer-organization-and-design-arm-edition/patterson/978-0-12-801733-3).
- TERASIC. **DE1-SoC User Manual**. Documentação da plataforma DE1-SoC. [Página oficial de manuais e recursos](https://www.terasic.com.tw/cgi-bin/page/archive.pl?CategoryNo=165&Language=English&No=836&PartNo=4).
- ALTERA. **Quartus Prime Standard Edition User Guide: Timing Analyzer**. [Basic Timing Analysis Flow](https://docs.altera.com/r/docs/683068/18.1/quartus-prime-standard-edition-user-guide-timing-analyzer/basic-timing-analysis-flow).
- PINEDA, Juan. **A parallel algorithm for polygon rasterization**. In: SIGGRAPH 1988. ACM, 1988. p. 17-20. [DOI: 10.1145/54852.378457](https://doi.org/10.1145/54852.378457).
