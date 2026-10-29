#include "layout.h"

#include "settings.h"

void layout_logical(int layout, int *w, int *h) {
  *w = layout == LAYOUT_HORIZONTAL ? 720 : 400;
  *h = layout == LAYOUT_HORIZONTAL ? 240 : 480;
}

ScreenRects layout_compute(int layout, bool smooth, int win_w, int win_h) {
  int lw, lh;
  layout_logical(layout, &lw, &lh);
  double s;
  if (smooth) {
    s = win_w / (double)lw < win_h / (double)lh ? win_w / (double)lw : win_h / (double)lh;
    if (s < 0.25) s = 0.25;
  } else {
    int k = win_w / lw < win_h / lh ? win_w / lw : win_h / lh;
    s = k < 1 ? 1 : k;
  }
  int tw = (int)(400 * s), th = (int)(240 * s), bw = (int)(320 * s);
  int total_w = layout == LAYOUT_HORIZONTAL ? tw + bw : tw, total_h = layout == LAYOUT_HORIZONTAL ? th : 2 * th;
  int ox = (win_w - total_w) / 2, oy = (win_h - total_h) / 2;
  ScreenRects r;
  r.top = (Rect){ox, oy, tw, th};
  r.bot = layout == LAYOUT_HORIZONTAL ? (Rect){ox + tw, oy, bw, th} : (Rect){ox + (tw - bw) / 2, oy + th, bw, th};
  return r;
}

void layout_min_window(int layout, int *w, int *h) {
  int lw, lh;
  layout_logical(layout, &lw, &lh);
  *w = lw > 400 ? lw : 400;
  *h = lh > 360 ? lh : 360;
}

bool layout_touch(const Rect *bot, int mx, int my, bool clamp, int *tx, int *ty) {
  bool inside = mx >= bot->x && mx < bot->x + bot->w && my >= bot->y && my < bot->y + bot->h;
  if (!inside && !clamp) return false;
  int x = (int)((long long)(mx - bot->x) * 320 / bot->w), y = (int)((long long)(my - bot->y) * 240 / bot->h);
  if (mx < bot->x) x = 0;
  if (my < bot->y) y = 0;
  *tx = x < 0 ? 0 : x > 319 ? 319 : x;
  *ty = y < 0 ? 0 : y > 239 ? 239 : y;
  return inside;
}
