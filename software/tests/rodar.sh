#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
bin=$(mktemp /tmp/bee-test.XXXXXX)
trap 'rm -f "$bin"' EXIT HUP INT TERM
${CC:-cc} -std=gnu99 -O2 -Wall -Wextra -Werror -o "$bin" tests/teste_aplicacao.c bee_util.c bee_monitor.c bee_gpu.c bee_texto.c bee_jogo.c bee_tela.c -lm -lrt
BEE_MONITOR=off "$bin"
${CC:-cc} -std=gnu99 -O2 -Wall -Wextra -Werror -o "$bin" tests/teste_monitor.c bee_monitor.c bee_util.c -lrt
"$bin"
