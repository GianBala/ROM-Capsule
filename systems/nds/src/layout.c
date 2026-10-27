#include "layout.h"

#include "settings.h"

ScreenRects layout_compute(int layout, bool smooth, int win_w, int win_h) {
  int lw = layout == LAYOUT_HORIZONTAL ? 512 : 256, lh = layout == LAYOUT_HORIZONTAL ? 192 : 384;
  int sw, sh;
  if (smooth) {
    double s = win_w / (double)lw < win_h / (double)lh ? win_w / (double)lw : win_h / (double)lh;
    if (s < 0.25) s = 0.25;
    sw = (int)(256 * s);
    sh = (int)(192 * s);
  } else {
    int s = win_w / lw < win_h / lh ? win_w / lw : win_h / lh;
    if (s < 1) s = 1;
    sw = 256 * s;
    sh = 192 * s;
  }
  int tw = layout == LAYOUT_HORIZONTAL ? 2 * sw : sw, th = layout == LAYOUT_HORIZONTAL ? sh : 2 * sh;
  int ox = (win_w - tw) / 2, oy = (win_h - th) / 2;
  ScreenRects r;
  r.top = (Rect){ox, oy, sw, sh};
  r.bot = layout == LAYOUT_HORIZONTAL ? (Rect){ox + sw, oy, sw, sh} : (Rect){ox, oy + sh, sw, sh};
  return r;
}

void layout_min_window(int layout, int *w, int *h) {
  int lw = layout == LAYOUT_HORIZONTAL ? 512 : 256, lh = layout == LAYOUT_HORIZONTAL ? 192 : 384;
  *w = lw > 320 ? lw : 320;
  *h = lh > 360 ? lh : 360;
}

bool layout_touch(const Rect *bot, int mx, int my, bool clamp, int *tx, int *ty) {
  bool inside = mx >= bot->x && mx < bot->x + bot->w && my >= bot->y && my < bot->y + bot->h;
  if (!inside && !clamp) return false;
  int x = (int)((long long)(mx - bot->x) * 256 / bot->w), y = (int)((long long)(my - bot->y) * 192 / bot->h);
  if (mx < bot->x) x = 0;
  if (my < bot->y) y = 0;
  *tx = x < 0 ? 0 : x > 255 ? 255 : x;
  *ty = y < 0 ? 0 : y > 191 ? 191 : y;
  return inside;
}
