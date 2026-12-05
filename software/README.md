# Bee Defense: Software e validação experimental

[← Projeto principal](../README.md) · [Hardware](../src/README.md)

**TEC499 | Sistemas Digitais | Grupo 04 | versão v08**

## 1. Organização da aplicação

A aplicação é implementada em C (GNU99) para execução no Linux do HPS ARM Cortex-A9. A lógica transforma o estado do jogo em comandos da ISA e utiliza a API Assembly. O acesso MMIO fica encapsulado no driver Assembly.

| Módulo | Responsabilidade |
|---|---|
| `bee_defense.c` | Inicialização, entradas, ciclo principal e encerramento |
| `bee_config.h` | IDs, padrões, geometria, armas, ondas, energia |
| `bee_input.c/.h` | Linux evdev, detecção e leitura não bloqueante, pulsos e estados |
| `bee_jogo.c/.h` | Regras, inimigos, colisões, ondas, itens, energia, câmera |
| `bee_partida.c/.h` | Laço de partida, integração de entrada, lógica e renderização |
| `bee_tela.c/.h` | HUD, animação, sprites, polígonos e apresentação |
| `bee_gpu.c/.h` | Abstração da GPU, cache de atributos, scroll e sincronização |
| `bee_menus.c/.h` | Menu, dificuldade, tutorial, pausa e telas finais |
| `bee_texto.c/.h` | Texto e números com sprites |
| `bee_monitor.c/.h` | Diagnóstico, histórico, métricas, exportação CSV |
| `bee_util.c/.h` | Tempo, sinais e utilidades |
| `bee_tiles_rom.h` | Dados auxiliares de tiles |
| `gpu_driver_arm.S`, `gpu_driver.h` | Interface Assembly/API com a FPGA |

```mermaid
flowchart TD
    A[Inicializar GPU e evdev] --> B[Menu principal]
    B -->|PLAY| C[Selecionar dificuldade]
    B -->|HOW TO PLAY| H[Tutorial]
    H --> B
    C --> D[Partida]
    D -->|Pausa| E[PAUSED]
    E -->|RESUME| D
    E -->|RESTART| D
    E -->|RETURN TO MENU| B
    D -->|Vitória ou derrota| F[Tela final e pontuação]
    F --> B
    B -->|EXIT| G[Encerrar]
```

## 2. Mecânicas e restrições

Área lógica 320 × 240, tiles de 8 × 8, mundo virtual de 960 × 720 pixels que inclui o cenário além da cerca, câmera centralizada na abelha. O cenário é deslocado por SCROLL; o software limita a câmera e restaura seus deslocamentos ao voltar ao menu. São cinco corações (10 unidades de HP no monitor), placar de três dígitos e energia máxima de 100, regenerada a 22 unidades/s após atraso de 0,7 s.

| Arma | Dano máximo (unidades de HP do monitor) | Energia |
|---|---:|---:|
| NORMAL | 2 | 8 |
| RAPID | 1 | 4 |
| STAR | 6 por alvo | **90** |
| STRONG | 4 | 16 |

A STAR tem extensão máxima de 72 × 72 px lógicos e efeito visual de 0,45 s. O impacto avalia a interseção da hitbox 16 × 16 de cada inimigo com a união de dois triângulos; cada alvo recebe dano uma única vez por impacto. A geometria é compartilhada com o desenho e ajustada nas bordas. A v08 define `CUSTO_ESTRELA 90.0f` em `bee_config.h`; o tutorial foi atualizado para exibir `DMG 6 COST 90`, acompanhando a regra atual.

| Inimigo | HP | Velocidade base (px lógicos/s) | Pontos por eliminação |
|---|---:|---:|---:|
| Verde | 2 | 30 | 1 |
| Vespa | 6 | 72 | 5 |
| Vermelha | 12 | 54 | 10 |

LIGHT limita os surgimentos a um inimigo vivo por vez e reduz os totais de cada onda. NORMAL reserva seis slots de inimigos. NIGHTMARE reserva 16, aumenta a velocidade em 35%, acelera disparos inimigos e usa surgimentos a cada 2 s após o banner. Na primeira onda NIGHTMARE há 34 inimigos ao longo da onda, não simultaneamente. O jogador perde pontos de acordo com a lógica de dano, com piso zero.

| IDs | LIGHT / NORMAL | NIGHTMARE |
|---|---|---|
| 0 | Mira/cursor | Mira/cursor |
| 1–5 | Corações | Corações |
| 6 | Raio HUD | Raio HUD |
| 7 | Abelha | Abelha |
| 8–10 | Placar | Placar |
| 11–16 | Inimigos/itens | Inimigos/itens (até 26) |
| 17–26 | Projéteis inimigos | Inimigos/itens |
| 27–28 | Projéteis do jogador | Projéteis inimigos |
| 29–31 | Projéteis do jogador | Projéteis do jogador |

Os coletáveis reutilizam slots liberados pelos inimigos; não aumentam o limite físico de IDs. Máximo de dois itens; duração 10 s, piscando nos últimos 3 s. Health recupera 2 HP, até o máximo. Infinity Energy dura 5 s, elimina o custo dos disparos e mostra a barra azul; pisca no último segundo. Os tempos de jogo ficam suspensos na pausa. A energia real continua a regenerar segundo as regras do jogo.

| Tipo | Health | Energy | Sem drop |
|---|---:|---:|---:|
| Verde | 8% | 4% | 88% |
| Vespa | 12% | 8% | 80% |
| Vermelha | 18% | 12% | 70% |

## 3. Compilação e uso

Na DE1-SoC com o hardware correspondente programado:

```bash
gcc -std=gnu99 -O2 -Wall *.c gpu_driver_arm.S -o bee_defense -lm -lrt
# ou make
sudo ./bee_defense
# dispositivos manuais, se necessário:
sudo ./bee_defense /dev/input/eventN /dev/input/eventM
```

Substitua eventN/eventM pelos caminhos reais do mouse e teclado; consulte `/proc/bus/input/devices`. A aplicação detecta os dispositivos automaticamente. Feche pelo EXIT, não Ctrl+Z (que suspende o processo). Antes de medir, confira `pidof bee_defense` e confirme uma única instância. Os CSVs são criados no diretório de execução, com sobrescrita quando reutilizado o nome.

| Variável | Valor / efeito |
|---|---|
| `BEE_MONITOR_VIEW` | `isa`, `sprites`, `combate`, `powerups`, `latencia`; sem valor = geral |
| `BEE_FPS_CSV` | Arquivo de FPS |
| `BEE_INPUT_CSV` | Arquivo de latência |
| `BEE_TRACE_CSV` | Arquivo de comunicação |
| `BEE_SPRITES_CSV` | Arquivo de sprites |
| `BEE_MONITOR` | `off` desativa monitor |

### 3.1 Telas de diagnóstico do terminal

O executável `bee_defense` reúne o jogo e o monitor de diagnóstico. A variável de ambiente `BEE_MONITOR_VIEW` seleciona a visualização do terminal sem recompilar o programa ou modificar o hardware. A imagem do jogo continua sendo exibida no monitor VGA. A seleção é feita antes de iniciar o executável, no diretório `software/`.

Os comandos a seguir pressupõem uma sessão com as permissões necessárias para acesso aos dispositivos de entrada e à interface MMIO. Em uma sessão sem privilégios, utiliza-se `sudo env` antes das variáveis de ambiente, ou `sudo ./bee_defense` no modo geral.

#### Painel geral

```bash
./bee_defense
```

Reúne handshake, taxa de atualização, sprites, combate e histórico da ISA, conforme o espaço do terminal.

![Monitor geral durante o menu](../docs/resultados/software/01_menu.png)

*Registro de inicialização e comunicação durante o menu.*

#### Combate

```bash
BEE_MONITOR_VIEW=combate ./bee_defense
```

Apresenta vida, pontuação, onda, impactos, quantidade de alvos, HP anterior e posterior, dano efetivo e pontos por eliminação. O histórico permite acompanhar o último impacto STAR.

![Monitor de combate com sete alvos atingidos](../docs/resultados/software/10_star_corrigida_vespas_vermelhas.png)

*Validação da STAR ampliada: sete alvos atingidos e quatro eliminações simultâneas.*

#### Sprites

```bash
BEE_MONITOR_VIEW=sprites ./bee_defense
```

Amplia o detalhamento de IDs, padrões, posições, flags e ocupação dos recursos gráficos.

![Atlas dos 64 padrões de sprites](../media/fotos/sprites/atlas_64_sprites.png)

*Atlas dos padrões gráficos da ROM. Os 64 padrões são distintos dos 32 IDs controláveis pela ISA.*

![Registro de sprites no tutorial](../docs/resultados/software/02_tutorial_fps.png)

*Evidência do painel geral no tutorial, com informações de sprites. Não corresponde a uma captura exclusiva do modo `sprites`.*

#### ISA

```bash
BEE_MONITOR_VIEW=isa ./bee_defense
```

Amplia o histórico das instruções, palavras hexadecimais, resultados e tempos de ACK e DONE. Instruções multipartes são apresentadas como lotes.

![Histórico da ISA no painel geral](../docs/resultados/software/01_menu.png)

*Registro do painel geral contendo a seção ISA. Não corresponde a uma captura exclusiva do modo `isa`.*

#### Power-ups

```bash
BEE_MONITOR_VIEW=powerups ./bee_defense
```

Exibe os sorteios por tipo de inimigo, itens gerados, bloqueados, coletados e expirados, IDs reutilizados, vida e temporizador de Infinity Energy.

![Monitor de power-ups](../docs/resultados/software/08_powerups_66_sorteios.png)

*Registro de 66 sorteios durante os experimentos.*

#### Latência

```bash
BEE_MONITOR_VIEW=latencia ./bee_defense
```

Apresenta a latência entre o evento evdev e a conclusão observada da ação, com histórico, médias, mínimos e máximos. A troca de arma termina na lógica quando não há resposta gráfica exclusiva. A medida não representa a resposta física completa até o monitor VGA.

![Monitor de latência](../docs/resultados/software/06_latencia.png)

*Registro das entradas do teclado e do mouse.*

### 3.2 Exportação de dados experimentais

```bash
BEE_FPS_CSV=fps_light.csv ./bee_defense
BEE_FPS_CSV=fps_normal.csv ./bee_defense
BEE_FPS_CSV=fps_nightmare.csv ./bee_defense
BEE_MONITOR_VIEW=latencia BEE_INPUT_CSV=latencia.csv ./bee_defense
BEE_MONITOR_VIEW=isa BEE_TRACE_CSV=comunicacao.csv ./bee_defense
BEE_MONITOR_VIEW=sprites BEE_SPRITES_CSV=sprites.csv ./bee_defense
BEE_MONITOR=off ./bee_defense
```

Cada arquivo é gravado no diretório de execução. Nos testes de FPS, a dificuldade é selecionada no menu do jogo, não pelo nome do CSV. O modo `off` desativa a apresentação do monitor.

### Condições de instrumentação

O monitor admite os modos normal, serial e stream, além de off. Em modo serial, a conclusão de comandos inclui espera por DONE e altera a cadência de envio. Os registros de comunicação incluem o campo isolado para identificar medições iniciadas com a GPU ociosa. Uma medição de chamada até ACK inclui o custo do software e das leituras MMIO. DONE é a conclusão observada pelo ARM. Essas medições não determinam o instante físico em que o pixel apareceu na VGA. O campo hz_vga dos CSVs permanece vazio no hardware atual, preservando o formato de arquivo.

## 4. Metodologia dos experimentos físicos

As evidências experimentais estão reunidas em [resultados/software](../docs/resultados/software/). Os dados de FPS e latência foram coletados antes da ampliação da STAR; a validação da STAR ampliada ocorreu depois, com custo de 60. A v08 aumenta o custo para 90; ainda não há uma nova coleta identificada especificamente com essa configuração. Resultados recentes em pausa não substituem um ensaio completo em partida.

### 4.1 FPS e carga gráfica

Filtragem dos CSVs por `janela == PARTIDA`, excluindo menu, pausa, transição e final. Cada amostra tem cerca de 1 s. Média aritmética e desvio-padrão amostral.

| Modo | N | Tempo (s) | FPS média | Mín. | Máx. | DP | IDs médios / máx. | <30 FPS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| LIGHT | 147 | 148,176 | 59,517 | 58,529 | 59,623 | 0,083 | 13,31 / 22 | 0 |
| NORMAL | 218 | 219,744 | 59,524 | 59,515 | 59,552 | 0,004 | 14,90 / 23 | 0 |
| NIGHTMARE | 131 | 132,048 | 59,524 | 59,512 | 59,534 | 0,004 | 21,37 / 29 | 0 |

![FPS por dificuldade](../docs/resultados/software/grafico_fps.png)

496 janelas, 499,968 s; 100% acima de 30 FPS. NIGHTMARE teve 43,4% mais IDs ativos em média que NORMAL, sem redução relevante na taxa observada. O FPS é a contagem de quadros da aplicação, indicador da atualização da lógica, não medida física do VGA. `hz_vga` não está disponível. Pico global de IDs = 32 (inclui menus); não equivale a número de objetos visíveis após composição.

[CSV LIGHT](../docs/resultados/software/fps_light.csv) · [NORMAL](../docs/resultados/software/fps_normal.csv) · [NIGHTMARE](../docs/resultados/software/fps_nightmare.csv).

O menu registrou 59,5 FPS de média recente; o tutorial 54,3 (queda de 8,7%), com 53,6 no mínimo recente. [Menu](../docs/resultados/software/01_menu.png) · [Tutorial](../docs/resultados/software/02_tutorial_fps.png).

### 4.2 Latência dos dispositivos de entrada

O relógio monotônico (`CLOCK_MONOTONIC`) fornece a referência para a medição dos intervalos. A interface evdev segue a documentação do kernel Linux. T0 evento evdev, T1 leitura C, T2 ação da lógica, T3 fim dos envios, T4 DONE observado. Total = T4 − T0. Troca de arma é medida apenas até a lógica. Não mede acionamento elétrico nem aparecimento do pixel. Filtro: `tela_origem == PARTIDA`, `resultado == DONE`, agrupamento WASD. Eventos sem ação não entram nas estatísticas de DONE.

| Teste | Ação | N | Média (ms) | Mín. | Máx. | >100 ms |
|---|---|---:|---:|---:|---:|---:|
| 1 | WASD | 45 | 70,293 | 1,192 | 330,622 | 3 |
| 1 | Mira | 815 | 11,523 | 0,117 | 16,855 | 0 |
| 1 | Disparo | 13 | 7,510 | 0,853 | 13,325 | 0 |
| 1 | Pausa mouse | 3 | 8,739 | 4,051 | 17,145 | 0 |
| 2 | WASD | 109 | 51,181 | 0,227 | 512,113 | 10 |
| 2 | Mira | 800 | 11,503 | 0,270 | 16,924 | 0 |
| 2 | Disparo | 43 | 9,811 | 0,195 | 16,572 | 0 |
| 2 | Pausa mouse | 3 | 11,705 | 5,846 | 16,059 | 0 |

Teste 1: 1.862 registros totais, 876 DONE em partida. Teste 2: 1.585 registros totais, 955 DONE em partida. WASD dentro da meta: 42/45 e 99/109. Mouse dentro da meta parcial nas amostras. **Requisito máximo de 100 ms não demonstrado para o teclado**.

| Etapa WASD (média ms) | Teste 1 | Teste 2 |
|---|---:|---:|
| evdev → leitura | 8,292 | 8,097 |
| leitura → lógica | 61,929 | 43,008 |
| lógica → envios | 0,072 | 0,075 |
| envios → DONE | 0,001 | 0,001 |

A espera na lógica responde por 88,1% e 84,0% da média. O scroll opera em passos de tile a cada três quadros (cerca de 50,4 ms a 59,5 FPS); a instrumentação mantém certos eventos WASD pendentes por até 500 ms, podendo associar uma entrada antiga a um deslocamento posterior. São hipóteses fundamentadas no código, não uma prova causal de todos os picos. A v08 preserva esses mecanismos. Não houve teste físico de botão até VGA.

![WASD teste 2](../docs/resultados/software/grafico_wasd_02.png)

[CSV 1](../docs/resultados/software/latencia_teste01.csv) · [CSV 2](../docs/resultados/software/latencia_teste02.csv) · [Gráfico 1](../docs/resultados/software/grafico_wasd_01.png) · [Monitor](../docs/resultados/software/06_latencia.png).

### 4.3 Combate: evolução da STAR

O tiro NORMAL causou 2 HP à vespa #013 (4→2), sem pontuar. Na versão inicial, STAR #3 atingiu uma vespa (6→0, +5). Uma coleta posterior atingiu três vermelhas (12→6, 12→6, 6→0), 18 HP e +10. A colisão antiga baseada no centro foi substituída pela interseção com a hitbox; extensão 22→72 e custo 30→60 na versão validada, depois 90 na v08.

| Experimento NIGHTMARE W1 | Atingidos / avaliados | Tipos | Eliminações | Dano efetivo | Pontos do impacto | Preservados |
|---|---|---|---:|---:|---:|---:|
| Antes | 3/16 | Vermelha | 1 | 18 | +10 | 13 |
| Corrigido A | 5/14 | Verde e vermelha | 4 | 14 | +4 | 9 |
| Corrigido B | 7/16 | Vespa e vermelha | 4 | 42 | +20 | 9 |

No A, quatro verdes 2→0, uma vermelha 12→6. No B, quatro vespas 6→0, três vermelhas 12→6. Os demais mantiveram HP. Pontos do impacto não equivalem ao placar acumulado. Testes com posições diferentes, não benchmark controlado de melhoria percentual.

![STAR corrigida: 7 alvos](../docs/resultados/software/10_star_corrigida_vespas_vermelhas.png)

[Normal](../docs/resultados/software/03_tiro_normal.png) · [STAR inicial](../docs/resultados/software/04_tiro_estrela.png) · [Antes, três alvos](../docs/resultados/software/07_star_antes_3_alvos.png) · [Corrigido A](../docs/resultados/software/09_star_corrigida_verdes_vermelhas.png).

### 4.4 Power-ups

| Coleta | Sorteios | Health sorteado / gerado | Energy sorteado / gerado | Coletados H/E | Expirados H/E | Bloqueados H/E | Restantes H/E |
|---|---:|---|---|---|---|---|---|
| 1 | 42 | 5/5 | 2/2 | 4/2 | 1/0 | 0/0 | 0/0 |
| 2 | 66 | 8/4 | 6/6 | 2/4 | 2/1 | 4/0 | 0/1 |

Na segunda coleta, os verdes tiveram 45 sorteios (H3/E3), as vespas 15 (H3/E2) e as vermelhas seis (H2/E1). Os 14 itens sorteados correspondem a dez gerados e quatro bloqueados. Dos dez gerados, seis foram coletados, três expiraram e um permaneceu ativo. Foram registrados HP 2→4 e HP 5→7. No último caso, o efeito restante de 0,7 s foi preservado pela coleta de vida. As amostras descrevem esses cenários, com tamanho insuficiente para validar estatisticamente as probabilidades. O código mantém o temporizador de Infinity Energy e o uso de disparos sem custo durante sua atividade. O efeito Infinity Energy ativo também aparece no registro em vídeo. As gravações de gameplay estão na [galeria de vídeos](../media/videos/README.md); os arquivos CSV e as capturas detalham o ciclo dos itens.

![Power-ups, 66 sorteios](../docs/resultados/software/08_powerups_66_sorteios.png)

[Primeira coleta](../docs/resultados/software/05_powerups.png).

## 5. Testes locais e limitações

O script `sh tests/rodar.sh` compila os testes com GNU99, `-Wall -Wextra -Werror`, executa as asserções da aplicação com driver simulado e depois testa o monitor. As expectativas de NIGHTMARE foram atualizadas para 16 inimigos simultâneos, três tiros do jogador e 34 inimigos na primeira onda, sendo 26 verdes, cinco vespas e três vermelhas. A suíte atualizada ainda não tem resultado de execução registrado. A suíte utiliza cabeçalhos e interfaces de entrada Linux. Ainda não há uma nova coleta de desempenho identificada com a configuração final de custo 90 da STAR.

| Requisito | Evidência / situação |
|---|---|
| Inicialização, menu, pausa | Capturas físicas; fluxo completo de reinício/vitória/derrota sem registro contínuo específico |
| Atualização ≥30/s | Atendido nas 496 janelas da versão medida |
| Dano individual e de agrupamento | Validado fisicamente na versão STAR ampliada |
| Latência ≤100 ms | Mouse parcial atendido; teclado parcial não atendido em 13 amostras; USB→VGA não medido |
| Entradas simultâneas | Sem ensaio documentado específico |
| Infinity Energy | Ativação registrada em vídeo, sem medição isolada de todas as etapas |
| Utilização CPU HPS | Não avaliada experimentalmente |
| Acelerômetro | Dispensado conforme orientação do professor. Controles por teclado e mouse. |
| Paleta programável | Conversão RGB332 fixa. Carga dinâmica de paleta e padrões não implementada. |
| Rejeição/recuperação de comando inválido | Não comprovada fisicamente; ver hardware |

Limitações adicionais são uma representação de STAR simultânea, scroll em tiles e 32 IDs controláveis. As tabelas mantêm a identificação das versões medidas. Os diagnósticos atuais informam taxa de atualização da aplicação e frequência VGA nominal de 59,52 Hz. A taxa física VGA é indisponível porque STATUS não expõe contador de vídeo. O contador de intervalos acima de 1,5 período e o de lotes acima do orçamento nominal de VBlank são estimativas temporais do software.

## 6. Referências

- PATTERSON, David A.; HENNESSY, John L. **Computer Organization and Design ARM Edition: The Hardware/Software Interface**. 1. ed. Morgan Kaufmann, 2016. ISBN 978-0-12-801733-3. [Editora Elsevier](https://shop.elsevier.com/books/computer-organization-and-design-arm-edition/patterson/978-0-12-801733-3).
- LINUX KERNEL DOCUMENTATION. **Input event codes**. [Documentação da interface de entrada](https://docs.kernel.org/input/event-codes.html).
- LINUX MAN-PAGES PROJECT. **clock_gettime(3)**. [Manual da função e dos relógios POSIX](https://www.man7.org/linux/man-pages/man3/clock_gettime.3.html).
