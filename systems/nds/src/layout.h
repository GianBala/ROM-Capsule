#pragma once
#include <stdbool.h>

/* Posição das duas telas na janela e conversão do mouse em ponto de toque. */
typedef struct { int x, y, w, h; } Rect;
typedef struct { Rect top, bot; } ScreenRects;

/* layout: LAYOUT_VERTICAL (256x384 lógicos) ou LAYOUT_HORIZONTAL (512x192). smooth = false: escala inteira (pixels nítidos);
 * true: a maior escala que cabe, fracionária. As duas telas ficam centralizadas e coladas. */
ScreenRects layout_compute(int layout, bool smooth, int win_w, int win_h);
/* Converte um ponto da janela em coordenadas da tela de toque (0-255, 0-191). clamp = prende ao contorno da tela (arraste que sai dela);
 * devolve se o ponto estava dentro da tela. */
bool layout_touch(const Rect *bot, int mx, int my, bool clamp, int *tx, int *ty);
/* Menor janela em que a disposição cabe em 1x (a escala inteira nunca fica abaixo de 1x) e o menu de remapeamento (13 ações) também cabe: 320 x 360 no mínimo. */
void layout_min_window(int layout, int *w, int *h);
