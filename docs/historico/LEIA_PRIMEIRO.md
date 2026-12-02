# PBL02 — revisão do núcleo gráfico da DE1-SoC

O projeto mantém busca passiva: HPS → MMIO → FIFO → IR → UC. A FIFO
guarda oito palavras pendentes; o IR permanece estável até DONE.
As instruções do jogo continuam com a mesma codificação e API.

## Como a revisão atende às observações

| Observação | O que mudou |
|---|---|
| Datapath e UC | A UC seleciona endereços, operandos, operação da ULA, fonte de escrita no banco e estado de execução. A ULA e o banco ficam no datapath. |
| Banco usado apenas em polígonos | LOADI escreve R0–R15. ADDR, SUBR, ANDR e ORR_G leem dois registradores e gravam o resultado. SPRITER usa um registrador como operando gráfico. Os pontos de polígonos usam posições internas separadas. |
| Duas ULAs fora da execução | Há uma ULA compartilhada. Em SPRITE/SPRITER ela compara X e Y com os limites em ciclos sucessivos. O motor só recebe o pulso de escrita depois que as coordenadas estão prontas. X, Y e atributos são gravados juntos. |
| VSYNC sem unidade de quadro | O módulo de quadro acompanha continuamente a fase vertical, conta quadros e atende pedidos de sincronização. A UC usa esse serviço para VSYNC e para liberar a escrita de SPRITER com quadro=1. |

O sincronismo é uma barreira ou uma escrita agendada, conforme a
instrução. Não há troca atômica de um quadro inteiro ou framebuffer
duplo. A arquitetura preserva o rasterizador de um polígono por vez,
usado pelo jogo. O contador de quadro e o nível de VBlank ficam no
STATUS, sem alterar a assinatura ou os bits existentes.

## Abrir, sintetizar e programar

1. Abra `src/PBL_1-SD_grupo_4.qpf` no Quartus.
2. A revisão inclui o Qsys e o HDL de síntese do sistema HPS da base.
   Se sua instalação solicitar, regenere `src/soc_system.qsys` em
   Verilog e aplique os scripts de pinos do HPS conforme o laboratório.
3. Faça Full Compilation, confira Fitter e Timing Analyzer e programe
   o **novo** `.sof` na DE1-SoC. Habilite a ponte HPS–FPGA pelo
   procedimento do laboratório.
4. Copie os arquivos de `software/` para o HPS e execute, via SSH:

```sh
gcc -O2 -Wall -o tower_defense tower_defense.c gpu_driver_arm.S -lm -lrt
sudo ./tower_defense /dev/input/event0
```

Troque event0 se o mouse estiver em outro dispositivo. O projeto usa
320×240 coordenadas lógicas ampliadas para VGA 640×480. A ROM preserva
o mapeamento do jogo: cursor 0, tiros 1–16, inimigos 17–30, torre 31.

## Demonstração da ISA

`software/demo_datapath.S` contém um programa da ISA gráfica escrito
com mnemônicos (macros do assembler). O pequeno trecho ARM envia as
palavras por MMIO. Execute separadamente do jogo:

```sh
gcc -o demo_datapath demo_datapath.S gpu_driver_arm.S
sudo ./demo_datapath
```

A demonstração deve posicionar a bola (sprite 1) no canto lógico
(100,100) no início de um VBlank. A coordenada X é calculada como
80+24−4, a máscara AND limpa os atributos anteriores e a OR aplica
visibilidade e transparência. O SPRITER recebe a palavra produzida por
essa cadeia. O STATUS e a semântica de cada instrução estão em `ISA.txt`.

## Verificação e pendências da entrega

Execute `sh testes/rodar.sh` com Icarus Verilog instalado. A integração
verifica FIFO/IR, as quatro operações da ULA por meio do banco, limite
de coordenadas, escrita no motor, VSYNC, SPRITER agendado, instrução
inválida e regressão do despacho de tiles, scroll e polígonos. O teste
de quadro liga o VGA à nova unidade e verifica a contagem sem pedidos
e a espera pelo próximo VBlank. A ROM do sprite é substituída por um
modelo no teste de execução; o teste não valida cores na saída física.

Resultados locais: os dois testes passaram; o C gerou um objeto com
GNU89 e avisos tratados como erro; o driver e o demo foram montados
para ARM e ligados entre si em um objeto relocável. A elaboração do
top-level foi conferida sem modelar os IPs proprietários. Esta versão
ainda requer compilação completa no Quartus, relatórios de recursos,
Fmax/timing e demonstração na placa. Para a entrega do PBL, publiquem
os resultados reais no repositório e complementem os testes separados
dos módulos gráficos legados, conforme o enunciado.
