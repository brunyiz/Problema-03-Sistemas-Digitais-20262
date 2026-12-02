#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tb=$(mktemp)
trap 'rm -f "$tb"' EXIT
iverilog -g2012 -s tb_execucao -o "$tb" testes/tb_execucao.sv \
    src/fila_comandos.v src/unidade_controle.v src/unidade_controle_quadro.v \
    src/datapath_grafico.v src/ula_grafica.v src/banco_registradores_graficos.v \
    src/motor_sprites.v src/rasterizador_poligonos.v
vvp "$tb"
iverilog -g2012 -s tb_quadro -o "$tb" testes/tb_quadro.sv \
    src/controlador_vga.v src/unidade_controle_quadro.v
vvp "$tb"
