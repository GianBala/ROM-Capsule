#pragma once
#include <SDL.h>

#include "clock.h"
#include "machine.h"
#include <stdbool.h>
#include <stddef.h>

/* Ações remapeáveis: os botões do aparelho (BUTTONS, em machine.h) + o turbo. Esc (menu) e F11 (tela cheia) são fixos. */
#define ACT_ENUM(a, ...) ACT_##a,
enum { BUTTONS(ACT_ENUM) ACT_TURBO, ACT_COUNT };
#if HAS_SCREENS
enum { LAYOUT_VERTICAL, LAYOUT_HORIZONTAL, LAYOUT_COUNT };
#endif
/* Entrada de controle: um SDL_GameControllerButton, ou um dos gatilhos (que no SDL são eixos). */
enum { PAD_NONE = -1, PAD_LTRIG = 100, PAD_RTRIG = 101 };

enum { STICK_DEAD = 16000 }; /* zona do analógico/gatilho, de 32767 */

typedef struct {
  SDL_Scancode key[ACT_COUNT];
  int pad[ACT_COUNT];
  double turbo_speed; /* multiplicador do turbo (pode ser < 1 para câmera lenta); 0 = o mais rápido possível, sem som */
  bool turbo_toggle;  /* false: o turbo vale enquanto o botão está apertado; true: cada clique alterna */
  int volume;         /* volume do jogo, de 0 a 100 */
  ClockCfg clock;     /* relógio do console: do PC ou um horário específico que segue andando (clock.h) */
#if HAS_LINK
  bool link;          /* conexão com outro jogo da mesma geração ligada (link.h) */
#endif
#if HAS_SCREENS
  int layout;         /* telas uma sobre a outra ou lado a lado */
  bool smooth;        /* false: pixels nítidos em escala inteira; true: preenche a janela com filtro linear */
  bool swap;          /* inverte qual tela vai em cima (além da inversão que o próprio jogo pede) */
#endif
  bool clock_temp;    /* --clock: o relógio vale só nesta sessão; settings_save grava clock_keep no lugar de clock */
  ClockCfg clock_keep;
} Settings;

void settings_defaults(Settings *s);
bool settings_load(Settings *s, const char *path); /* false se não der para ler; campos ausentes ficam como estão */
bool settings_save(const Settings *s, const char *path);

/* Remapeia uma ação. Se a entrada já era de outra ação, as duas trocam. false = entrada reservada. */
bool bind_key(Settings *s, int act, SDL_Scancode sc);
bool bind_pad(Settings *s, int act, int code);

void volume_step(Settings *s, int dir); /* dir = +1 / -1, de 10 em 10, entre 0 e 100 */
float volume_gain(int volume);          /* ganho de amplitude: curva de volume (nível²), 100 -> 1.0, 0 -> 0 */
void turbo_speed_step(Settings *s, int dir); /* dir = +1 / -1 pelos degraus fixos; o último é "máx" */
void turbo_speed_label(double speed, char *out, size_t n);
const char *act_name(int act);
void key_label(SDL_Scancode sc, char *out, size_t n);
void pad_label(int code, char *out, size_t n);
