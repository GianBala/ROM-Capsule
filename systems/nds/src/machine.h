#pragma once
/* O aparelho visto pelo código comum (settings, menu, frontend): tipos, recursos e a tabela de botões. */
#include <SDL.h>
#include <stdint.h>
#include "nds.h"

typedef uint16_t Buttons; /* máscara de botões do aparelho */
#define HAS_LINK 1      /* conexão entre janelas (dslink.h): item "Sem fio local" no menu e opção "link" no arquivo de configurações */
#define HAS_SLOT2 1     /* cartucho de GBA no slot 2 (Pal Park) e recepção do Poké Transfer: itens "Cartucho de GBA" e "Enviar pelo Poké Transfer" no menu, opções slot2 e slot2_dir no arquivo */
#define HAS_EXTRA 1     /* o quadro extra (g3_extra, protótipo): item "Quadro extra" no menu e opção extra_frame no arquivo */
#define HAS_HIRES 1     /* o 3D em alta resolução (hires.h): itens "Resolução 3D" e "Suavizar bordas" no menu, opções resolution e smooth_edges no arquivo */
#define HIRES_OFF_EN "Not enough memory" /* a ajuda dos dois itens quando ela não pode ligar (é feita no processador: só a falta de memória impede) */
#define HIRES_OFF_PT "Falta mem\xc3\xb3ria no computador"
#define HAS_SCREENS 1   /* duas telas: disposição, filtro e troca (menu e configurações) */
#define MENU_REF_H 360   /* altura de referência do menu na tela principal, em pixels (define a escala) */
#define SCR_TOP_W 256   /* tamanho de cada tela do aparelho, em pixels (layout.c) */
#define SCR_TOP_H 192
#define SCR_BOT_W 256   /* a tela de baixo é a de toque */
#define SCR_BOT_H 192
#define SCR_MIN_W 320   /* menor janela: o menu de remapeamento (13 ações) precisa de 342 pixels de altura */
#define SCR_MIN_H 360

/* Botões do aparelho, na ordem da tela de remapeamento e do arquivo de configurações (o turbo, que não é um botão do aparelho, vem depois).
 * DO(sufixo da ação, chave no arquivo e em --press, nome no menu, tecla padrão, botão padrão do controle, máscara no aparelho) */
#define BUTTONS(DO) \
  DO(UP, "up", "Cima", SDL_SCANCODE_UP, SDL_CONTROLLER_BUTTON_DPAD_UP, KEY_UP) \
  DO(DOWN, "down", "Baixo", SDL_SCANCODE_DOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN, KEY_DOWN) \
  DO(LEFT, "left", "Esquerda", SDL_SCANCODE_LEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT, KEY_LEFT) \
  DO(RIGHT, "right", "Direita", SDL_SCANCODE_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, KEY_RIGHT) \
  DO(A, "a", "A", SDL_SCANCODE_Z, SDL_CONTROLLER_BUTTON_B, KEY_A) \
  DO(B, "b", "B", SDL_SCANCODE_X, SDL_CONTROLLER_BUTTON_A, KEY_B) \
  DO(X, "x", "X", SDL_SCANCODE_S, SDL_CONTROLLER_BUTTON_Y, KEY_X) \
  DO(Y, "y", "Y", SDL_SCANCODE_A, SDL_CONTROLLER_BUTTON_X, KEY_Y) \
  DO(L, "l", "L", SDL_SCANCODE_Q, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, KEY_L) \
  DO(R, "r", "R", SDL_SCANCODE_W, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, KEY_R) \
  DO(START, "start", "Start", SDL_SCANCODE_RETURN, SDL_CONTROLLER_BUTTON_START, KEY_START) \
  DO(SELECT, "select", "Select", SDL_SCANCODE_BACKSPACE, SDL_CONTROLLER_BUTTON_BACK, KEY_SELECT)
