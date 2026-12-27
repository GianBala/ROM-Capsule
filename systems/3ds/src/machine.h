#pragma once
/* O aparelho visto pelo código comum (settings, menu, frontend): tipos, recursos e a tabela de botões. */
#include <SDL.h>
#include <stdint.h>
#include "n3ds.h"

typedef uint16_t Buttons; /* máscara de botões do aparelho */
#define HAS_LINK 1      /* conexão entre janelas (air.h, uds.h): item "Sem fio local" no menu e opção "link" no arquivo de configurações */
#define STICK_AS_DPAD 0 /* o analógico esquerdo é o círculo analógico do 3DS (circle_pad em main.c), não o direcional */
#define HAS_SCREENS 1   /* duas telas: disposição, filtro e troca (menu e configurações) */
#define HAS_EXTRA 1     /* o quadro extra (pica_mid.h, hires_extra): item "Quadro extra" no menu e opção extra_frame no arquivo */
#define HAS_HIRES 1     /* a GPU redesenhada em alta resolução (hires_gl.c): itens "Resolução 3D" e "Suavizar bordas" no menu e nas configurações */
#define HIRES_OFF_EN "Needs a graphics card with OpenGL 3.3" /* a ajuda dos dois itens quando ela não pode ligar */
#define HIRES_OFF_PT "Exige placa de v\xc3\xad" "deo com OpenGL 3.3"
#define MENU_REF_H 480   /* altura de referência do menu na tela principal, em pixels (as duas telas do 3DS somam 480 de altura em vertical) */
#define SCR_TOP_W 400   /* tamanho de cada tela do aparelho, em pixels (layout.c) */
#define SCR_TOP_H 240
#define SCR_BOT_W 320   /* a tela de baixo é a de toque */
#define SCR_BOT_H 240
#define SCR_MIN_W 400   /* menor janela: o menu de remapeamento (17 ações) precisa de 414 pixels de altura */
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
  DO(SELECT, "select", "Select", SDL_SCANCODE_BACKSPACE, SDL_CONTROLLER_BUTTON_BACK, KEY_SELECT) \
  DO(CPAD_UP, "cpad_up", "Analógico cima", SDL_SCANCODE_I, -1, KEY_CPAD_UP) \
  DO(CPAD_DOWN, "cpad_down", "Analógico baixo", SDL_SCANCODE_K, -1, KEY_CPAD_DOWN) \
  DO(CPAD_LEFT, "cpad_left", "Analógico esquerda", SDL_SCANCODE_J, -1, KEY_CPAD_LEFT) \
  DO(CPAD_RIGHT, "cpad_right", "Analógico direita", SDL_SCANCODE_L, -1, KEY_CPAD_RIGHT)
