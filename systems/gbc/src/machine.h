#pragma once
/* O aparelho visto pelo código comum (settings, menu, frontend): tipos, recursos e a tabela de botões. */
#include <SDL.h>
#include <stdint.h>
#include "gb.h"

typedef uint16_t Buttons; /* máscara de botões do aparelho */
#define HAS_LINK 1      /* conexão entre janelas (link.h): item no menu e opção "link" no arquivo de configurações */
#define HAS_EXTRA 1     /* o quadro extra (halfstep.h): item "Quadro extra" no menu e opção extra_frame no arquivo */
#define HAS_SCREENS 0   /* duas telas: disposição, filtro e troca (menu e configurações) */
#define MENU_REF_H 288   /* altura de referência do menu na tela principal, em pixels (define a escala) */

/* Botões do aparelho, na ordem da tela de remapeamento e do arquivo de configurações (o turbo, que não é um botão do aparelho, vem depois).
 * DO(sufixo da ação, chave no arquivo e em --press, nome no menu, tecla padrão, botão padrão do controle, máscara no aparelho) */
#define BUTTONS(DO) \
  DO(UP, "up", "Cima", SDL_SCANCODE_UP, SDL_CONTROLLER_BUTTON_DPAD_UP, JOY_UP) \
  DO(DOWN, "down", "Baixo", SDL_SCANCODE_DOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN, JOY_DOWN) \
  DO(LEFT, "left", "Esquerda", SDL_SCANCODE_LEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT, JOY_LEFT) \
  DO(RIGHT, "right", "Direita", SDL_SCANCODE_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, JOY_RIGHT) \
  DO(A, "a", "A", SDL_SCANCODE_Z, SDL_CONTROLLER_BUTTON_B, JOY_A) \
  DO(B, "b", "B", SDL_SCANCODE_X, SDL_CONTROLLER_BUTTON_A, JOY_B) \
  DO(START, "start", "Start", SDL_SCANCODE_RETURN, SDL_CONTROLLER_BUTTON_START, JOY_START) \
  DO(SELECT, "select", "Select", SDL_SCANCODE_BACKSPACE, SDL_CONTROLLER_BUTTON_BACK, JOY_SELECT)
