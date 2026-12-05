# Capítulo 3: Bee Defense (Problema 03)

Com um coprocessador que obedece a comandos, faltava uma pergunta: **ele aguenta um jogo?** Um jogo precisa ler teclado e mouse, manter regras e pontuação e atualizar continuamente sua apresentação.

Nasceu o **Bee Defense**, um jogo de defesa em arena que roda no Linux do ARM da DE1-SoC, enquanto a FPGA compõe a imagem e gera o vídeo VGA. As [gravações do projeto](../media/videos/README.md) mostram o tutorial, as dificuldades e o ataque STAR.

## Como se joga

Você controla uma abelha que enfrenta **cinco ondas de inimigos**. Para avançar, administra vida e energia, troca de arma e aproveita itens coletáveis.

- **Teclado e mouse:** WASD controla o deslocamento pela arena, o mouse posiciona a mira e o botão esquerdo dispara.
- **Três dificuldades:** LIGHT, NORMAL e NIGHTMARE modificam a quantidade de inimigos e o ritmo da partida.
- **Fluxo completo:** menu inicial, tutorial, escolha de dificuldade, pausa, reinício e telas de vitória e derrota com pontuação.

### A arena e a câmera

A abelha fica no centro da tela. O mundo virtual tem **960 × 720 pixels lógicos**, incluindo o cenário além da cerca. A tela mostra uma janela de **320 × 240**, ampliada para 640 × 480 na VGA. Quando você anda, o cenário rola em torno da abelha, usando a instrução `SCROLL` do coprocessador. O fundo se repete, e uma cerca amarela marca os limites da arena.

### As quatro armas

| Tecla | Arma | Como funciona |
|---|---|---|
| 1 | NORMAL | Um disparo por clique. |
| 2 | RAPID | Dispara enquanto o botão está pressionado, com dano menor por tiro. |
| 3 | STAR | Produz um impacto em área que pode atingir vários inimigos. |
| 4 | STRONG | Um disparo mais forte e com custo maior que o NORMAL. |

Os disparos consomem energia, que se regenera com o tempo. A STAR custa 90 unidades. Durante o efeito Infinity Energy, os tiros não descontam energia.

**A STAR é desenhada pelo rasterizador.** O efeito forma uma estrela de dois triângulos. O software utiliza a mesma função de vértices para desenhá-los e calcular a interseção com as caixas de colisão dos inimigos. Cada alvo recebe dano uma vez por impacto, e o alvo diretamente atingido pelo projétil tem o dano garantido. Os sprites podem encobrir parte do desenho, conforme a prioridade das camadas.

### Os inimigos e as ondas

| Inimigo | Comportamento | Pontos por eliminação |
|---|---|---:|
| Abelha verde | Menos resistente e mais lenta, dispara projéteis. | 1 |
| Vespa | Rápida, aproxima-se para contato e não atira. | 5 |
| Abelha vermelha | Mais resistente, dispara projéteis que perseguem o jogador nos dois primeiros segundos. | 10 |

Em LIGHT e NORMAL, a primeira onda contém apenas verdes. As seguintes introduzem vespas e vermelhas. **NIGHTMARE já mistura os três tipos desde a primeira onda**, aumenta as quantidades e a velocidade e reduz os intervalos de disparo dos inimigos. Cada onda começa com um banner **WAVE**.

### Itens coletáveis

Ao eliminar inimigos por tiro, pode surgir um item:

- **Health Boost:** recupera vida até o limite máximo.
- **Infinity Energy:** durante cinco segundos, os disparos não gastam energia. Outra coleta renova a duração.

## Três partes trabalhando juntas

1. **Aplicação em C:** mantém vida, energia, ondas, colisões, temporizadores e pontuação.
2. **Driver Assembly ARM:** realiza o acesso MMIO e transmite os comandos com requisição, confirmação e consulta de estado.
3. **Coprocessador na FPGA:** executa os comandos e gera o vídeo continuamente.

A aplicação utiliza uma única thread. A cada quadro, aguarda a conclusão de VSYNC, lê teclado e mouse, aplica as regras e envia primeiro a câmera, depois sprites, estrela, banner e barra de energia. Como essas tarefas acessam o estado sequencialmente, não há mutex entre threads da aplicação. A VGA funciona por circuitos próprios, em paralelo com o ARM.

O programa usa leituras não bloqueantes. Isso permite continuar quando não há eventos disponíveis, mas a próxima coleta ainda depende do andamento do laço principal. VSYNC fornece uma referência de quadro, sem tornar atômicas todas as alterações seguintes.

## Recursos gráficos e decisões de projeto

O cenário utiliza background e scroll. Menus, personagens, textos e placar utilizam sprites. Botões e barra de energia usam retângulos, e a STAR ocupa os dois triângulos do rasterizador.

Como há **32 IDs de sprites**, as telas dividem esse orçamento. O banner entre ondas utiliza IDs disponíveis de inimigos e projéteis para escrever suas mensagens. A dificuldade NIGHTMARE reserva mais posições para inimigos e menos para tiros. Os **64 padrões de imagem** são desenhos disponíveis na ROM e não representam 64 instâncias simultâneas.

O software mantém um cache de atributos e padrões já enviados. Quando esses valores permanecem iguais, evita comandos repetidos. A FIFO de oito palavras preserva a ordem dos comandos recebidos. ACK confirma aceitação, enquanto DONE informa que fila e executor estão ociosos.

A revisão usada pelo jogo oferece seleção de padrões, dois retângulos, dois triângulos e atualização direta da posição de sprite, com limitação das coordenadas pelo datapath e pela ULA. Os formatos básicos herdados e as extensões utilizadas estão descritos na ISA do relatório.

## Os resultados

**Fluidez.** Nas 496 janelas de medição registradas, a aplicação apresentou aproximadamente **59,5 atualizações por segundo** nas três dificuldades, sem janela abaixo de 30. As séries pertencem a uma revisão anterior à ampliação da STAR. Elas medem a atualização da aplicação, sem medir fisicamente a frequência do monitor.

**Resposta aos comandos.** Nas amostras analisadas, mira e disparo ficaram abaixo de 100 ms. WASD apresentou picos acima desse limite, chegando a mais de 500 ms. Os registros medem do evento evdev até a conclusão dos comandos observada pelo ARM. A cadência de scroll e a associação das amostras são hipóteses para os picos, ainda sem diagnóstico causal conclusivo.

**Recursos da FPGA.** A compilação registrada de 26/11/2026 informa **6.646 ALMs necessários e 7.356 no posicionamento final**, além de **239 M10K e 6 DSPs**. Há margem de setup nos clocks principais analisados. O relatório também possui caminhos sem restrições, o que impede concluir que toda a temporização do sistema esteja verificada.

O [relatório técnico](../README.md) apresenta os módulos, os testes disponíveis, as medições e as limitações da entrega.
