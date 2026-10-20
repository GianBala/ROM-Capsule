#include <stdio.h>
#include "settings.h"
#include "layout.h"
int main(void) {
  for (int l = 0; l < 2; l++) { ScreenRects r = layout_compute(l, false, 320, 360);
    int top = r.top.y < r.bot.y ? r.top.y : r.bot.y, left = r.top.x < r.bot.x ? r.top.x : r.bot.x;
    int right = (r.top.x + r.top.w > r.bot.x + r.bot.w) ? r.top.x + r.top.w : r.bot.x + r.bot.w, bottom = (r.top.y + r.top.h > r.bot.y + r.bot.h) ? r.top.y + r.top.h : r.bot.y + r.bot.h;
    printf("%s, janela 320x360 (mínimo do DS): conteúdo de x=%d a %d, y=%d a %d (a janela vai de 0 a 320 e de 0 a 360)\n", l ? "lado a lado" : "empilhadas", left, right, top, bottom); }
  return 0;
}
