#pragma once
#include <stdbool.h>

#include "settings.h"

/* Onde a imagem do jogo fica na janela, e (nos aparelhos de duas telas) onde fica cada tela e como um clique vira toque.
 * Tudo aqui é conta pura, sem SDL: serve a todos os motores (Game Boy, Color, GBA, DS e 3DS) e é testado sem janela. */
typedef struct { int x, y, w, h; } Rect;

/* Fração do tamanho em que o conteúdo lw x lh cabe na janela, segundo o modo. SCALE_FILL: a maior que cabe (fracionária, nunca abaixo de 1/4);
 * SCALE_INTEGER: a maior inteira que cabe (nunca abaixo de 1: janelas menores cortam a imagem, como sempre); SCALE_MIXED: a inteira quando ela
 * aproveita pelo menos SCALE_MIXED_KEEP do que o preenchimento aproveitaria, senão o preenchimento. */
#define SCALE_MIXED_KEEP 0.90
double scale_factor(int lw, int lh, ScaleMode mode, int win_w, int win_h);
/* O retângulo de uma imagem única cw x ch, centralizada e com a proporção exata. */
Rect fit_rect(int cw, int ch, ScaleMode mode, int win_w, int win_h);

#if HAS_SCREENS
/* top e bot são onde vão o CONTEÚDO da tela de cima e o da tela de baixo (a de toque), esteja cada um em cima, embaixo, à esquerda ou à direita:
 * o ajuste "trocar as telas" muda as posições, não o significado dos retângulos. O toque vale sempre em bot. */
typedef struct { Rect top, bot; } ScreenRects;
/* Tamanho lógico da disposição (em pixels do aparelho, a 1x) com as telas na ordem do ajuste de troca. */
void layout_logical(int layout, bool swap, int *w, int *h);
/* LAYOUT_VERTICAL: uma sobre a outra, centralizadas; LAYOUT_HORIZONTAL: lado a lado; LAYOUT_LARGE: a primeira inteira e a segunda pela metade ao lado,
 * encostada embaixo (com a troca, a grande é a tela de toque). A primeira é a de cima do aparelho, ou a de baixo com swap. */
ScreenRects layout_compute(int layout, ScaleMode mode, bool swap, int win_w, int win_h);
/* Converte um ponto da janela em coordenadas da tela de toque (0..SCR_BOT_W-1, 0..SCR_BOT_H-1). clamp = prende ao contorno da tela (arraste que
 * sai dela); devolve se o ponto estava dentro da tela. */
bool layout_touch(const Rect *bot, int mx, int my, bool clamp, int *tx, int *ty);
/* Menor janela em que a disposição cabe em 1x e o menu também cabe (SCR_MIN_W x SCR_MIN_H, em machine.h, no mínimo). */
void layout_min_window(int layout, bool swap, int *w, int *h);
#endif
