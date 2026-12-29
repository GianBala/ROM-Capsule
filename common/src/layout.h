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

/* As janelas de um GRUPO (2 a 4 do mesmo jogo, ligadas pelo sem fio local) lado a lado na tela, em simetria e inteiras (conta pura: cada janela calcula o seu lugar com os mesmos números).
 * group_cell: a célula (a área externa, com bordas e barra de título) da janela idx (0 a n-1, por linha, da esquerda para a direita). A grade tem linhas x colunas que dividem n sem sobra
 * (1x2, 1x3, 3x1, 1x4, 2x2, 4x1...) e é a em que o conteúdo lw x lh fica MAIOR (empate: a de menos linhas); todas as células têm o mesmo tamanho, com `gap` entre elas e metade disso nas bordas da área.
 * extra_w e extra_h são o que a janela gasta além do conteúdo (bordas e barra de título). n fora de 2 a 4, ou idx fora de 0 a n-1, devolve a área toda.
 * group_window: o retângulo do CONTEÚDO (o que o SDL posiciona) dentro da célula, centralizado, com a proporção EXATA do jogo (um múltiplo da menor razão inteira de lw x lh, ex. 2x3 para 256x384:
 * com a imagem preenchendo a janela não sobra faixa preta nem de 1 pixel). O tamanho é `pct` por cento do MAIOR que cabe na célula contando as bordas (bl, bt, br, bb): 100 encostaria nas bordas da
 * tela, e GROUP_WINDOW_PCT deixa uma folga em volta, num tamanho intermediário. Nunca abaixo de min_w x min_h (a janela mínima do jogo, também na proporção exata). */
#define GROUP_WINDOW_PCT 80
Rect group_cell(Rect usable, int n, int idx, int lw, int lh, int extra_w, int extra_h, int gap);
Rect group_window(Rect cell, int lw, int lh, int bl, int bt, int br, int bb, int min_w, int min_h, int pct);

/* O mesmo lugar, para os aparelhos de uma tela só (duas janelas ligadas pelo cabo), que ficam com o tamanho escolhido pelo jogador: o CONTEÚDO de w x h no centro da célula. Só encolhe quem não cabe em
 * GROUP_FIT_PCT da célula (a folga entre as duas): na proporção exata do jogo, se era essa a de w x h, ou na que o jogador deixou (o último tamanho usado). fill: não há tamanho (maximizada ou tela
 * cheia, que esconderiam a outra janela): o maior que cabe com a folga. */
#define GROUP_FIT_PCT 95
Rect group_sized(Rect cell, int w, int h, bool fill, int lw, int lh, int bl, int bt, int br, int bb, int min_w, int min_h);

/* A janela solta, com a mesma conta: group_window na área útil inteira, com uma destas frações do maior tamanho que cabe. */
#define WINDOW_PCT_SMALL 50
#define WINDOW_PCT_MEDIUM 70
#define WINDOW_PCT_LARGE 90
/* O CONTEÚDO de w x h (o tamanho da última vez) no centro da área útil; se não couber com as bordas (outro monitor), encolhe sem mudar de proporção. Nunca abaixo do mínimo. */
Rect window_restore(Rect usable, int w, int h, int bl, int bt, int br, int bb, int min_w, int min_h);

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
