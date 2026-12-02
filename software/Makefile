# Bee Defense - compilar na DE1-SoC:  make
CC      = gcc
CFLAGS  = -std=gnu99 -O2 -Wall -Wextra
SRCS    = bee_defense.c bee_util.c bee_monitor.c bee_gpu.c bee_input.c bee_texto.c \
          bee_jogo.c bee_tela.c bee_menus.c bee_partida.c
all: bee_defense
bee_defense: $(SRCS) $(wildcard *.h) gpu_driver_arm.S
	$(CC) $(CFLAGS) -o $@ $(SRCS) gpu_driver_arm.S -lm -lrt
clean:
	rm -f bee_defense
