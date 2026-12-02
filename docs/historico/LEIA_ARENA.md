# Limites da arena

Base: Bee_Defense_ehissoai. O scroll continua em tiles de 8 pixels.
A colisao da abelha com os limites continua no jogo em C. O FPGA
desenha quatro retangulos amarelos fixos, com 2 pixels logicos de
espessura, imediatamente depois da caixa da abelha quando ela chega
a cada limite. O fundo continua se repetindo; a moldura pertence
a arena virtual e nao se repete junto com o fundo.

Os retangulos fixos usam a posicao da camera e sao independentes dos
dois retangulos e dos dois triangulos da ISA. O opcode de scroll e o
decodificador nao mudaram. ISA.txt e o driver ARM estao intactos.
LEDR[9:0] e HEX0 a HEX5 estao apagados. A saida VGA foi mantida.

Abra src/PBL_1-SD_grupo_4.qpf no Quartus, compile e carregue o novo .sof.
Na DE1-SoC, copie software/ inteiro e, dentro dele, execute:
    make -B && sudo ./bee_defense

Use o .sof e o executavel deste mesmo pacote. O software devolve a
camera ao centro com o deslocamento completo, mesmo apos uma volta
visual do fundo. Se uma execucao foi encerrada a forca, recarregue
o .sof para zerar a camera antes de reiniciar o aplicativo.

Testado em simulacao: quatro lados, espessura, canto, VBlank, menu,
coexistencia com os poligonos da ISA e retorno da camera ao centro.
Falta validar no Quartus e no monitor VGA da placa.
