/* BEE DEFENSE - jogo para a GPU grafica da DE1-SoC (ARM + FPGA).
 *
 * Modulos:
 *   bee_config.h   constantes (IDs, padroes da ROM, cores, armas, ondas)
 *   bee_util.*     tempo, aleatorio, erros
 *   bee_gpu.*      driver -> sprites/poligonos/camera/quadro (com caches)
 *   bee_input.*    mouse e teclado
 *   bee_texto.*    letras e numeros feitos de sprites
 *   bee_jogo.*     regras do jogo (sem hardware)
 *   bee_tela.*     estado do jogo -> comandos de GPU
 *   bee_menus.*    menu, pausa e telas finais
 *   bee_partida.*  laco de uma partida
 *
 * Compilar:  gcc -std=gnu99 -O2 -Wall *.c gpu_driver_arm.S -o bee_defense -lm -lrt
 *            (ou simplesmente: make)
 * Executar:  sudo ./bee_defense
 *            Mouse e teclado sao detectados sozinhos (/proc/bus/input/devices).
 *            Manual (opcional): sudo ./bee_defense /dev/input/eventN /dev/input/eventM
 *            BEE_DIAG=1 sudo -E ./bee_defense   imprime diagnostico de quadros
 *
 * Controles: WASD anda (o fundo rola), mouse mira, esquerdo atira,
 *            1-4 troca de arma, botao direito / ESC / P pausa.
 */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

#include "bee_gpu.h"
#include "bee_input.h"
#include "bee_menus.h"
#include "bee_partida.h"
#include "bee_util.h"

int main(int argc, char **argv) {
    char auto_mouse[64], auto_teclado[64];
    const char *mouse, *teclado;
    Entrada in;
    int resultado = 0;

    /* Dispositivos de entrada: argumentos manuais tem prioridade; sem eles,
     * detecta sozinho; se a deteccao falhar usa event0/event1. */
    if (argc > 2) {
        mouse = argv[1]; teclado = argv[2];
    } else {
        if (in_detectar(auto_mouse, auto_teclado, sizeof auto_mouse) != 0)
            fprintf(stderr, "Mouse nao detectado; tentando /dev/input/event0.\n");
        mouse = auto_mouse[0] ? auto_mouse : "/dev/input/event0";
        teclado = auto_teclado[0] ? auto_teclado : "/dev/input/event1";
        if (argc > 1) mouse = argv[1]; /* so o mouse informado */
    }

    util_instalar_sinais();
    srand((unsigned)time(NULL));

    if (hw_iniciar() != 0) return 1;     /* mensagem ja impressa */
    if (in_abrir(mouse, teclado) != 0) { /* sem mouse nao ha como jogar */
        hw_encerrar();
        return 1;
    }
    in_iniciar(&in);

    while (g_executar) {
        Dificuldade modo = MODO_NORMAL;
        int pontos = 0;
        ResultadoMenu rm = menu_principal(&in, &modo);
        FimPartida fim;

        if (rm == MENU_ERRO) { resultado = g_executar ? 1 : 0; break; } /* Ctrl+C nao e erro */
        if (rm == MENU_SAIR) break;

        fim = partida_executar(&in, modo, &pontos); /* RESTART da pausa e tratado la dentro */
        if (hw_camera_voltar() != 0) fim = FIM_ERRO; /* menu volta com o fundo no lugar */
        if (fim == FIM_ERRO) { resultado = g_executar ? 1 : 0; break; }
        if (fim == FIM_VITORIA || fim == FIM_DERROTA) {
            if (tela_final(&in, fim == FIM_VITORIA, pontos) != 0) { resultado = g_executar ? 1 : 0; break; }
        }
    }

    hw_encerrar();
    in_fechar();
    return resultado;
}
