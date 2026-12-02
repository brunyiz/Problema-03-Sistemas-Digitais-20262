# Bee Defense — atualização da aplicação (PBL03)

## Instalação e arquitetura

Na versão que já funciona na placa DE1-SoC, extraia o ZIP de atualização na raiz de Bee_Defense, substituindo os arquivos da pasta `software/`. O ZIP não contém o driver nem `src/`. Não reprograme a FPGA para esta revisão. Use o bitstream já compilado e validado com a correção do opcode C (padrões 0 a 63). O ZIP completo, se utilizado, mantém os arquivos anteriores de síntese, que não foram regenerados aqui.

```sh
cd software
make clean
make
sudo ./bee_defense
```

A aplicação é C/Linux embarcado; `bee_input` lê mouse/teclado via evdev, `bee_jogo` mantém a simulação e regras, `bee_menus` e `bee_partida` coordenam estados, `bee_tela` compõe cenas, `bee_gpu` traduz para chamadas da API Assembly existente. Não há acesso MMIO direto na aplicação nem bibliotecas gráficas de terceiros. `gpu_send_word` usa a API pública existente para TILE e seleção de padrão; não se alterou `gpu_driver_arm.S`, `gpu_driver.h` nem `src/`.

## Funcionalidades e decisões

- Menu inicial: PLAY, HOW TO PLAY e EXIT; PLAY abre seleção LIGHT, NORMAL, NIGHTMARE, com BACK. Tutorial de 22 páginas em inglês, incluindo duas sobre NORMAL; A/D ou clique nas setas muda a página, BACK retorna. Cada página usa no máximo 31 sprites de conteúdo e um cursor.
- Controles: WASD move a câmera/jogadora, mouse mira, clique esquerdo dispara, 1–4 selecionam os tiros; rajada permite segurar; clique direito, P ou ESC pausam. O clique mantido não alterna a pausa; o intervalo de proteção anterior de 400 ms é mantido nas transições de menu.
- LIGHT: 5 ondas menores (um terço arredondado para cima), 1 inimigo ativo por vez, velocidade 55% da normal, metade dos HP dos inimigos, disparos inimigos a cada 2,5 s, dano recebido de meio coração no máximo a cada 2 s, regeneração de energia dobrada e atraso de 0,25 s.
- NORMAL: quantidades, velocidades, HP, cadência e armas originais. Compartilha o novo limite de mapa e UI.
- NIGHTMARE: 5 ondas com 3 vezes a quantidade original mais 7 verdes, 4 vespas e 3 vermelhas por onda; até 14 inimigos (7 verdes, 4 vespas, 3 vermelhas), primeira leva de 14 logo após o anúncio, reposição a cada 0,08 s quando houver espaço, velocidade 135%, tentativas de tiro a cada 0,65 s. Os IDs 8–21 são inimigos e 22–26 tiros inimigos (3 verdes, 2 vermelhos); 27–31 continuam tiros da jogadora. Os demais modos mantêm 8–13 inimigos e 14–26 tiros inimigos. 32 IDs no total, incluindo HUD, jogadora e cursor. Não é possível aumentar sprites simultâneos além disso com a ISA atual.
- Arena virtual de 120 × 90 tiles, 960 × 720 pixels, com a janela de 320 × 240 sempre dentro da arena. A câmera parte do centro e limita o deslocamento a ±40 tiles horizontal e ±30 vertical. Como a jogadora está centralizada, seu centro percorre 640 × 480 pixels. O cenário de 40 × 30 do hardware se repete visualmente, não são nove imagens diferentes. RESTART reinicia a câmera e preserva o modo escolhido; RESUME preserva estado e posição.
- Menus: botões independentes coloridos, hover altera apenas o botão selecionado. Menu inicial e pausa usam dois retângulos e um terceiro retângulo composto por dois triângulos. Seleção de modos usa dois retângulos e dois triângulos separados (quatro botões). Tutorial usa painel de texto, botão BACK e duas setas triangulares. Títulos das subtelas recebem placas em mosaico dourado/marrom feitas com TILE (opcode 1); o logo principal mantém a ROM de menu, que ignora TILE. Pausa também mantém a moldura de mosaico. Somente blocos uniformes da ROM são editados. `bee_tiles_rom.h` guarda suas cores originais exatas, calculadas a partir de `src/background_pixels.mif`; os tiles não uniformes ficam intocados. A FPGA não possui comando para desmarcar tile editado, portanto sobrescrever todos os tiles impediria restaurar o fundo detalhado. Na saída de cada subtela ou da pausa, as cores originais são reescritas. Em caso de encerramento abrupto (SIGKILL ou falta de energia) durante a edição, pode ser necessário resetar a FPGA para recuperar as cores.
- Pontuação: 1 ponto por inimigo eliminado por tiro, incluindo cada inimigo atingido pela estrela. Contato não pontua. Pontuação acumulada no terminal e no banner entre ondas (`PT`); tela final `SCORE` permanece até BACK. Não há HUD numérico permanente durante o combate, pois os 32 IDs estão alocados.

## Checklist do PBL03 — análise estática e testes locais

| Item | Situação |
|---|---|
| 4.1 ARM/Linux, fluxo de execução | Implementado; recompilar e confirmar na DE1-SoC. |
| 4.1 Acesso gráfico apenas via driver, sem pixels desenhados no ARM | Atendido pelo código. |
| 4.2 API ARM, sincronização, status | API existente preservada; contém envio de palavras, sprites, polígonos, scroll e VSYNC. Validar comandos inválidos na placa. |
| 4.2 Carregamento de paleta, tiles e padrões | Tiles e seleção de padrões implementados; padrões e paleta vêm da configuração/ROM do FPGA, não há API de carregamento dinâmico de paleta e bitmap de sprite. Atendimento parcial. |
| 4.3 Mecânica e pontuação | Implementadas; eliminação múltipla com estrela testada. Confirmar correspondência com a proposta original do jogo de referência, que não foi fornecida com este PBL. |
| 4.3 Máquina de estados | Implementada por laços e transições de menu, seleção, tutorial, partida, pausa, fim. |
| 4.3 Teclado e mouse USB | Implementados; WASD movimenta, mouse mira e dispara. Se exigirem movimento da própria jogadora pelo mouse, isso ainda não existe. |
| 4.3 Acelerômetro | Não implementado. |
| 4.3 Tiles, sprites, polígonos, paletas | Três primeiros usados; cores RGB332/paleta existente, sem carregamento dinâmico. |
| 4.3 >=30 atualizações/s, entrada <=100 ms, imagem estável | Meta; ainda não verificada em hardware. Menu possui proteção intencional de 400 ms; não é uma garantia de resposta em <=100 ms em todas as transições. |
| 4.4 Testes físicos e demonstração | Pendentes na placa. |
| 5 GitHub, arquivos de síntese, README, relatório de desempenho | Código e roteiro presentes; publicação GitHub, versão física da placa, resultados medidos e relatório final dependem do grupo. |

## Testes em computador (sem FPGA)

```sh
cd software
./tests/rodar.sh
```

Usa o código da aplicação e um driver simulado **somente no executável de teste**, não substitui o Assembly da aplicação. Valida limite da câmera em ambos os eixos, três modos, primeira leva de 14 inimigos, uso dos 32 IDs, padrões dos tiros/inimigos, banners com pontuação de 3 dígitos, orçamento do tutorial, A/D sem repetição, botão de pausa mantido, eliminação em grupo e restauração das cores de tiles. Nesta revisão, teste passou com GCC e com AddressSanitizer/UndefinedBehaviorSanitizer. Sintaxe C passou com `-Wall -Wextra -Werror`.

## Roteiro de demonstração e medição na placa

1. Ligar a placa, carregar o bitstream já validado, abrir o programa. Confirmar imagem VGA, mouse, teclado e menus.
2. Abrir HOW TO PLAY, avançar/voltar por todas as páginas e testar BACK.
3. Escolher LIGHT e demonstrar todos os tiros, energia, danos, agrupamento com estrela, pontuação e progressão.
4. Segurar botão direito/P/ESC: a pausa não deve oscilar. Conferir a moldura; RESUME deve restaurar cenário e estado. Testar RESTART e RETURN TO MENU. Andar até os quatro limites e tentar ultrapassá-los; inverter direção.
5. Testar derrota e vitória com pontuação final, inclusive retorno ao menu. Testar WASD + mouse + tiro simultâneos.
6. Testar NORMAL e NIGHTMARE, comparar desempenho e estabilidade, registrar eventuais sprites sobrepostos, tearing e perdas de quadro. Para comandos inválidos, usar teste controlado separado da partida por meio da API existente, confirmando o retorno/status conforme a ISA.
7. Medir cada modo com diagnóstico ativo:

```sh
sudo env BEE_DIAG=1 ./bee_defense 2>&1 | tee desempenho.log
```

O programa imprime latência de ACK+DONE do opcode C (100 amostras no início), taxa do vídeo pelo contador FPGA, taxa da lógica, uso de CPU do processo em relação a um núcleo, máximo entre o início da leitura das entradas e o último envio do quadro e envios fora do VBlank. Esse último tempo de entrada **não** é latência completa do dispositivo USB até o pixel VGA; medir essa latência externamente, por exemplo com vídeo de alta taxa de quadros e estímulo identificável, e registrar pior caso. Os números do diagnóstico só são válidos quando coletados na placa. O teste de comandos inválidos e a estabilidade visual não estão comprovados pelo mock.

Preencher no relatório final: revisão da DE1-SoC, imagem Linux, versão Quartus e commit, logs de cada modo, frequência de vídeo e lógica, latências média/máxima, uso de CPU, resultados de cada cenário, limitações e funcionalidades não atendidas. Publicar o repositório organizado e demonstrar ao tutor conforme o PBL03.

## Monitor de comunicacao ARM–FPGA (terminal)

O monitor da aplicacao substitui as mensagens de ondas, dano, pontuacao e controles
no terminal. Os mesmos dados do jogo continuam no VGA. Nenhum arquivo do driver
ou do coprocessador foi modificado. `bee_monitor.c` usa somente a API publica do
Assembly. O modo normal preserva as chamadas e a ordem de envio anteriores.

```sh
make clean && make
sudo ./bee_defense                                      # painel ao vivo (1 Hz)
sudo env BEE_TRACE_CSV=comunicacao.csv ./bee_defense     # painel + historico integral
sudo env BEE_MONITOR=stream ./bee_defense               # todas as operacoes no terminal
sudo env BEE_MONITOR=serial BEE_TRACE_CSV=serial.csv ./bee_defense
sudo env BEE_MONITOR=off BEE_DIAG=1 ./bee_defense        # medicao de desempenho anterior
```

- `A/R/B/D/E`: ACK, READY, BUSY, DONE, ERRO; amostras antes do envio, apos o
  retorno da API e no fim da espera quando aplicavel. `REQ*` e uma inferencia
  pelo ACK anterior e pela quantidade de palavras, supondo um unico emissor.
  O bit REQ e o pulso interno `instr_valid` nao sao fornecidos pela API.
- `ACK(us)`: tempo monotonicamente medido do inicio da chamada de envio ate
  o retorno com ACK confirmado. Inclui a espera anterior por ACK e READY,
  escrita, espera pelo novo ACK e overhead do Assembly/Linux. Nao equivale
  ao tempo exato entre a transicao de REQ e ACK ou ate `instr_valid`.
- `DONE(us)`: tempo desde inicio ate a observacao de BUSY=0/DONE=1. No modo
  normal e um limite observado para o termino do lote, nao uma duracao
  individual do circuito; `-` significa que a conclusao nao foi observada.
  VSYNC inclui a espera real pelo VBlank; WAIT_DONE mede a espera por fila
  vazia e nao o envio de uma nova palavra. As medias de DONE incluem ambos.
- `RECT` e `TRI` no modo normal agrupam 2 e 3 palavras, respectivamente. O
  hexadecimal e reconstruido dos argumentos com a mesma codificacao do
  Assembly, nao e um readback do barramento. Em falha de uma chamada com
  varias palavras, a API nao fornece quantas chegaram; nao entram no total
  confirmado. As palavras listadas nesse caso sao as pretendidas.
- No modo `serial`, cada palavra e seguida de `gpu_wait_done()`. As etapas de
  retangulo e triangulo usam `gpu_send_word()` com a codificacao e a validacao
  de faixa equivalentes as do Assembly. Assim, quando a fila estava vazia
  antes do envio, EPROTO identifica a palavra isolada rejeitada. Nenhuma
  instrucao invalida e injetada automaticamente. O erro interrompe a operacao
  e segue o fluxo de tratamento de erros da aplicacao. O modo serial altera
  a temporizacao e serve a diagnostico, nao a medir o rendimento normal.
- No modo normal, ERRO e um indicador de lote e pode ser limpo pela FPGA ao
  iniciar outro lote. O monitor nao garante detectar pulsos entre amostras
  nem atribuir um erro a uma palavra especifica; o contador e de observacoes,
  nao de instrucoes invalidas distintas. EINVAL e rejeicao antes do envio.
- O painel mostra as oito operacoes mais recentes, o ultimo VSYNC, a ultima
  falha retida, contadores e latencias acumuladas. CSV registra todas as
  operacoes monitoradas (nao apenas as exibidas) com status hexadecimal e
  timestamps relativos em microssegundos. `-1` no CSV significa nao medido.
  O arquivo indicado e sobrescrito ao iniciar; pode crescer bastante.
- O monitor acrescenta leituras de status e chamadas ao relogio, e a impressao
  e gravacao podem bloquear. O modo stream imprime cada operacao e pode ser
  muito lento. Para medidas de desempenho comparaveis use monitor desligado
  e BEE_DIAG, e compare com o modo normal. A latencia interna por ciclo e o
  tempo exato do sinal VALID exigiriam instrumentacao no hardware, fora do
  escopo desta atualizacao. Valores de teste em PC nao representam a DE1-SoC.

Testes: `sh tests/rodar.sh` (mock da API em PC, sem MMIO). O teste do monitor
confere a preservacao das chamadas no modo normal, a codificacao das etapas
no modo serial, ACK alternado, VSYNC e a classificacao de EINVAL/EPROTO.
