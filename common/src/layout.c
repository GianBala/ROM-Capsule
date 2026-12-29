#include "layout.h"

#include <math.h>

double scale_factor(int lw, int lh, ScaleMode mode, int win_w, int win_h) {
  if (lw < 1) lw = 1;
  if (lh < 1) lh = 1;
  double fill = fmin(win_w / (double)lw, win_h / (double)lh);
  double whole = floor(fill);
  if (whole < 1) whole = 1;
  switch (mode) {
  case SCALE_INTEGER: return whole;
  case SCALE_MIXED: return whole >= fill * SCALE_MIXED_KEEP && fill >= 1 ? whole : (fill < 0.25 ? 0.25 : fill);
  default: return fill < 0.25 ? 0.25 : fill;
  }
}

static int round_i(double v) { return (int)floor(v + 0.5); }

Rect fit_rect(int cw, int ch, ScaleMode mode, int win_w, int win_h) {
  double s = scale_factor(cw, ch, mode, win_w, win_h);
  int w = round_i(cw * s), h = round_i(ch * s);
  return (Rect){(win_w - w) / 2, (win_h - h) / 2, w, h};
}

Rect group_cell(Rect u, int n, int idx, int lw, int lh, int extra_w, int extra_h, int gap) {
  if (n < 2 || n > 4 || idx < 0 || idx >= n) return u;
  if (lw < 1) lw = 1;
  if (lh < 1) lh = 1;
  int best_c = n, best_r = 1;
  double best = -1;
  for (int r = 1; r <= n; r++) {
    if (n % r) continue;  // só grades sem célula vazia: a simetria não aceita uma janela sobrando
    int c = n / r;
    double cw = (u.w - (c + 1) * gap) / (double)c - extra_w, ch = (u.h - (r + 1) * gap) / (double)r - extra_h;
    double f = fmin(cw / lw, ch / lh);
    if (f > best + 1e-9) { best = f; best_c = c; best_r = r; }
  }
  int c = idx % best_c, r = idx / best_c;
  int x0 = u.x + (int)((long long)u.w * c / best_c), x1 = u.x + (int)((long long)u.w * (c + 1) / best_c);
  int y0 = u.y + (int)((long long)u.h * r / best_r), y1 = u.y + (int)((long long)u.h * (r + 1) / best_r);
  return (Rect){x0 + gap / 2, y0 + gap / 2, x1 - x0 - gap, y1 - y0 - gap};
}

static int gcd_i(int a, int b) {
  while (b) { int t = a % b; a = b; b = t; }
  return a;
}

Rect group_window(Rect cell, int lw, int lh, int bl, int bt, int br, int bb, int min_w, int min_h, int pct) {
  if (lw < 1) lw = 1;
  if (lh < 1) lh = 1;
  int g = gcd_i(lw, lh), uw = lw / g, uh = lh / g;  // o menor retângulo com a proporção exata do jogo: qualquer múltiplo dele cabe na janela sem faixa nenhuma
  int aw = cell.w - bl - br, ah = cell.h - bt - bb;
  int k = aw / uw < ah / uh ? aw / uw : ah / uh;  // o maior múltiplo que cabe
  if (pct < 1) pct = 1;
  if (pct < 100 && k > 0) k = k * pct / 100;       // e uma fração dele: folga em volta
  int kmin = (min_w + uw - 1) / uw > (min_h + uh - 1) / uh ? (min_w + uw - 1) / uw : (min_h + uh - 1) / uh;
  if (kmin < 1) kmin = 1;
  if (k < kmin) k = kmin;
  int w = k * uw, h = k * uh;
  int ow = w + bl + br, oh = h + bt + bb;
  int ox = cell.x + (cell.w - ow) / 2, oy = cell.y + (cell.h - oh) / 2;
  return (Rect){ox + bl, oy + bt, w, h};
}

Rect window_restore(Rect u, int w, int h, int bl, int bt, int br, int bb, int min_w, int min_h) {
  int aw = u.w - bl - br, ah = u.h - bt - bb;
  if (aw > 0 && ah > 0 && (w > aw || h > ah)) {
    if ((int64_t)w * ah > (int64_t)h * aw) { h = (int)((int64_t)h * aw / w); w = aw; }
    else { w = (int)((int64_t)w * ah / h); h = ah; }
  }
  if (w < min_w) w = min_w;
  if (h < min_h) h = min_h;
  return (Rect){u.x + (u.w - w - bl - br) / 2 + bl, u.y + (u.h - h - bt - bb) / 2 + bt, w, h};
}

Rect group_sized(Rect cell, int w, int h, bool fill, int lw, int lh, int bl, int bt, int br, int bb, int min_w, int min_h) {
  int bw = (cell.w - bl - br) * GROUP_FIT_PCT / 100, bh = (cell.h - bt - bb) * GROUP_FIT_PCT / 100;
  if (!fill && w <= bw && h <= bh) return window_restore(cell, w, h, bl, bt, br, bb, min_w, min_h);
  if (fill || (int64_t)w * lh == (int64_t)h * lw) return group_window(cell, lw, lh, bl, bt, br, bb, min_w, min_h, GROUP_FIT_PCT);
  Rect in = {cell.x + (cell.w - bw - bl - br) / 2, cell.y + (cell.h - bh - bt - bb) / 2, bw + bl + br, bh + bt + bb};
  return window_restore(in, w, h, bl, bt, br, bb, min_w, min_h);
}

#if HAS_SCREENS
typedef struct { int x, y, w, h; } IRect; /* em pixels lógicos do aparelho */

/* Posiciona a primeira (a1 x b1) e a segunda (a2 x b2) tela no espaço lógico. */
static void arrange(int layout, int w1, int h1, int w2, int h2, int *lw, int *lh, IRect *a, IRect *b) {
  if (layout == LAYOUT_LARGE) {
    int sw = w2 / 2, sh = h2 / 2;
    *lw = w1 + sw;
    *lh = h1 > sh ? h1 : sh;
    *a = (IRect){0, *lh - h1, w1, h1};
    *b = (IRect){w1, *lh - sh, sw, sh};
  } else if (layout == LAYOUT_HORIZONTAL) {
    *lw = w1 + w2;
    *lh = h1 > h2 ? h1 : h2;
    *a = (IRect){0, (*lh - h1) / 2, w1, h1};
    *b = (IRect){w1, (*lh - h2) / 2, w2, h2};
  } else {
    *lw = w1 > w2 ? w1 : w2;
    *lh = h1 + h2;
    *a = (IRect){(*lw - w1) / 2, 0, w1, h1};
    *b = (IRect){(*lw - w2) / 2, h1, w2, h2};
  }
}

static void sizes(bool swap, int *w1, int *h1, int *w2, int *h2) {
  *w1 = swap ? SCR_BOT_W : SCR_TOP_W; *h1 = swap ? SCR_BOT_H : SCR_TOP_H;
  *w2 = swap ? SCR_TOP_W : SCR_BOT_W; *h2 = swap ? SCR_TOP_H : SCR_BOT_H;
}

void layout_logical(int layout, bool swap, int *w, int *h) {
  int w1, h1, w2, h2;
  IRect a, b;
  sizes(swap, &w1, &h1, &w2, &h2);
  arrange(layout, w1, h1, w2, h2, w, h, &a, &b);
}

/* Cada borda é arredondada sozinha: duas telas coladas na escala fracionária não deixam fresta nem se sobrepõem. */
static Rect place(IRect r, double s, int ox, int oy) {
  int x0 = round_i(r.x * s), x1 = round_i((r.x + r.w) * s), y0 = round_i(r.y * s), y1 = round_i((r.y + r.h) * s);
  return (Rect){ox + x0, oy + y0, x1 - x0, y1 - y0};
}

ScreenRects layout_compute(int layout, ScaleMode mode, bool swap, int win_w, int win_h) {
  int w1, h1, w2, h2, lw, lh;
  IRect a, b;
  sizes(swap, &w1, &h1, &w2, &h2);
  arrange(layout, w1, h1, w2, h2, &lw, &lh, &a, &b);
  double s = scale_factor(lw, lh, mode, win_w, win_h);
  int ox = (win_w - round_i(lw * s)) / 2, oy = (win_h - round_i(lh * s)) / 2;
  Rect first = place(a, s, ox, oy), second = place(b, s, ox, oy);
  ScreenRects r;
  r.top = swap ? second : first;
  r.bot = swap ? first : second;
  return r;
}

void layout_min_window(int layout, bool swap, int *w, int *h) {
  int lw, lh;
  layout_logical(layout, swap, &lw, &lh);
  *w = lw > SCR_MIN_W ? lw : SCR_MIN_W;
  *h = lh > SCR_MIN_H ? lh : SCR_MIN_H;
}

bool layout_touch(const Rect *bot, int mx, int my, bool clamp, int *tx, int *ty) {
  if (bot->w <= 0 || bot->h <= 0) return false;
  bool inside = mx >= bot->x && mx < bot->x + bot->w && my >= bot->y && my < bot->y + bot->h;
  if (!inside && !clamp) return false;
  int x = (int)((long long)(mx - bot->x) * SCR_BOT_W / bot->w), y = (int)((long long)(my - bot->y) * SCR_BOT_H / bot->h);
  if (mx < bot->x) x = 0;
  if (my < bot->y) y = 0;
  *tx = x < 0 ? 0 : x > SCR_BOT_W - 1 ? SCR_BOT_W - 1 : x;
  *ty = y < 0 ? 0 : y > SCR_BOT_H - 1 ? SCR_BOT_H - 1 : y;
  return inside;
}
#endif
