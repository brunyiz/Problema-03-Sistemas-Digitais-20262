# Bee Defense - estrutura da modularizacao (para estudo)

`gpu_driver_arm.S` NAO foi alterado (md5 identico ao do zip original:
72eae1a4a483a8b6aa8e8afdbca24ccc). O C so chama as funcoes que ele ja exporta.

## 1. Camadas (cada uma so conhece as de baixo)

```
 bee_defense.c ............ main: menu -> partida -> tela final -> menu
      |
 bee_menus.c ............. telas de botoes: menu, pausa, final     (usa tela, texto, gpu)
 bee_partida.c ........... laco de UMA partida (ordem do quadro)  (usa jogo, tela, menus, gpu)
      |
 bee_tela.c .............. ESTADO DO JOGO -> COMANDOS DE GPU      (le Jogo, chama gpu/texto)
 bee_jogo.c .............. REGRAS: fisica, ondas, tiros, vida      (NAO chama hardware)
      |
 bee_texto.c ............. letras/digitos em sprites
 bee_input.c ............. mouse/teclado (evdev) -> struct Entrada
      |
 bee_gpu.c ............... sprites com cache, poligonos, camera, quadro (VSYNC)
      |
 gpu_driver.h ----------> gpu_driver_arm.S   (Assembly, intocado)
      |
 bee_util.c .............. tempo, aleatorio, erros, sinais
 bee_config.h ............ TODAS as constantes (IDs, padroes da ROM, cores, armas, ondas)
```

Regra de ouro: `bee_jogo.c` nao inclui `bee_gpu.h`. As regras podem ser
compiladas e testadas num PC sem FPGA. Quem fala com o hardware e so
`bee_gpu.c` (e, por cima dele, `bee_tela.c`/`bee_menus.c`/`bee_texto.c`).

## 2. O que cada arquivo faz

| arquivo | responsabilidade | funcoes principais |
|---|---|---|
| `bee_config.h` | numeros do jogo e da arte. Mudou sprite/ID/cor/arma/onda? So aqui | `PAT_*` (padrao na ROM), `ID_*` (ID de sprite), `PERFIL_TIRO`, `ONDAS`, `COR_*` |
| `bee_util.c` | utilidades | `util_erro` (imprime e preserva errno), `util_agora_ns`, `util_dormir_ate`, `g_executar` (Ctrl+C) |
| `gpu_driver.h` | prototipos do .S | `gpu_send_sprite`, `gpu_send_word` (opcode C), `gpu_send_scroll`, `gpu_rectangle_slot`... |
| `bee_gpu.c` | unica ponte para o driver | `hw_sprite_pos/padrao` (cache: so envia se mudou), `hw_ret/hw_tri/hw_quad_por_triangulos`, `hw_camera_mover/voltar`, `hw_quadro_iniciar` (VSYNC + dt), `hw_modo_menu` |
| `bee_input.c` | entrada | `in_drenar` preenche `Entrada` (cursor, cliques, WASD, 1-4, ESC/P) |
| `bee_texto.c` | texto em sprites | `texto_desenhar/centrado`, `numero_desenhar`, `texto_padrao` (A-Z, 0-9, `! , ?`) |
| `bee_jogo.c` | regras | `jogo_reiniciar`, `jogo_planejar_scroll`, `jogo_atualizar`, `jogo_estado` |
| `bee_tela.c` | desenho | `tela_jogo_desenhar`, `tela_barra_energia` (poligono), `tela_estrela`, `tela_banner`, `tela_cursor` |
| `bee_menus.c` | botoes | `menu_principal`, `menu_pausa`, `tela_final`; interno: `Botao` + `laco_botoes` |
| `bee_partida.c` | ordem do quadro | `partida_executar` |
| `bee_defense.c` | main | liga tudo e trata erro fatal |

## 3. Um quadro de jogo (bee_partida.c) - a ordem importa

```
hw_quadro_iniciar()          VSYNC: bloqueia ate o inicio do VBlank (dt medido aqui)
in_drenar()                  le mouse/teclado
pausa? -> menu_pausa()       RESUME / RESTART / RETURN TO MENU
--- 1) so CPU, nenhum comando de GPU ---
jogo_planejar_scroll()       quantos tiles a camera anda (cadencia fixa de 3 quadros)
jogo_atualizar()             move tudo, colisoes, energia, ondas
jogo_estado()                vitoria/derrota?
--- 2) rajada de comandos, o mais cedo possivel apos o VBlank ---
hw_camera_mover()            SCROLL primeiro
tela_jogo_desenhar()         sprites (cache corta o que nao mudou)
tela_estrela/banner/barra    poligonos
hw_quadro_fim_envios()       diagnostico (BEE_DIAG=1)
```
Fundo e sprites mudam juntos, dentro da janela do VBlank: isso e o conserto da tremedeira.

## 4. Como o hardware aparece no C
- **Sprites:** 32 IDs. O PADRAO do ID e trocado com opcode C (`hw_sprite_padrao`);
  posicao/visibilidade/espelho com `gpu_send_sprite`. Letras = mesmo mecanismo.
- **Poligonos:** 2 retangulos + 2 triangulos independentes. Uso atual:
  barra de energia = retangulo 0; banner = retangulo 1 + 2 triangulos;
  estrela da arma 3 = 2 triangulos; botoes = retangulos; 3o botao da pausa =
  os 2 triangulos juntos (`hw_quad_por_triangulos`).
- **Camera:** `hw_camera_mover` envia SCROLL (max 15 tiles) e guarda a posicao
  (o hardware nao devolve); `hw_camera_voltar` zera ao sair da partida.
- **Sprites emprestados:** o banner de onda usa os IDs 8..26 (inimigos e tiros
  inimigos), pois so aparece quando nao ha inimigos.

## 5. Onde mexer para...
- trocar a arte/indices do .mif -> `bee_config.h` (`PAT_*`) e padroes iniciais em `hardware/motor_sprites.v`
- nova arma -> `PERFIL_TIRO` + `N_ARMAS` (`bee_config.h`) e `impacto_*` em `bee_jogo.c`
- novo inimigo -> `T_*`, tabelas `TIPO_*`, `ENM_TIPO`, IDs em `bee_config.h`
- nova onda -> `ONDAS` e `NUM_ONDAS`
- nova tela de botoes -> um vetor de `Botao` em `bee_menus.c` + `laco_botoes`
- balancear velocidade/energia -> constantes em `bee_config.h`

## 6. Tratamento de erros
Toda funcao que fala com a GPU devolve 0 ou -1. `util_erro()` imprime
"contexto: strerror(errno)" na primeira falha; quem chama so propaga -1 (nao
imprime de novo). `main` decide: erro fatal -> limpa a GPU e sai com 1; Ctrl+C
(`g_executar == 0`) sai com 0. Erros de comando: EINVAL (argumento), ETIMEDOUT,
EPROTO (FPGA com ST_ERRO), ENODEV (ponte ausente), ENOSPC (faltou ID de sprite).

## Driver em Assembly (arquivo separado)
O driver e o unico modulo em Assembly: `gpu_driver_arm.S` (intocado, compilado pelo Makefile).
`driver/gpu_driver_arm_comentado.S` e a versao documentada: so comentarios foram
acrescentados; o objeto montado e identico byte a byte ao do original.
