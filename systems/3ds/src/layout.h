#pragma once
#include <stdbool.h>

/* Posição das duas telas do 3DS (400x240 em cima, 320x240 embaixo) na janela e conversão do mouse em ponto de toque. */
typedef struct { int x, y, w, h; } Rect;
typedef struct { Rect top, bot; } ScreenRects;

/* layout: LAYOUT_VERTICAL (400x480 lógicos, a tela de baixo centralizada) ou LAYOUT_HORIZONTAL (720x240, lado a lado). smooth = false: escala inteira
 * (pixels nítidos); true: a maior escala que cabe, fracionária. As duas telas ficam centralizadas e coladas. */
ScreenRects layout_compute(int layout, bool smooth, int win_w, int win_h);
/* Converte um ponto da janela em coordenadas da tela de toque (0-319, 0-239). clamp = prende ao contorno da tela (arraste que sai dela);
 * devolve se o ponto estava dentro da tela. */
bool layout_touch(const Rect *bot, int mx, int my, bool clamp, int *tx, int *ty);
/* Menor janela em que a disposição cabe em 1x e o menu de remapeamento também cabe. */
void layout_min_window(int layout, int *w, int *h);
/* Tamanho lógico (em pixels da tela do 3DS) da disposição. */
void layout_logical(int layout, int *w, int *h);
