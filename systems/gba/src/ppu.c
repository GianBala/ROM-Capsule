#include <string.h>

#include "gba.h"

/* Vídeo do GBA, desenhado uma linha por vez no início do HBlank.
 * Cada camada é desenhada numa linha própria (0 = transparente; bit 31 = opaco, bits 0-14 = cor BGR555)
 * e depois as camadas são combinadas pela prioridade, pelas janelas e pela mistura. */

#define OPQ 0x80000000u

static inline uint32_t r16(const uint8_t *m, uint32_t o) { return m[o] | m[o + 1] << 8; }
static inline uint32_t pal(const GBA *g, uint32_t idx) { return r16(g->pal, idx * 2) & 0x7FFF; }
static inline int s16(uint32_t v) { return (int16_t)v; }
static inline uint8_t vb(const GBA *g, uint32_t a) { return a < 0x18000 ? g->vram[a] : 0; }

static uint32_t rgb(uint32_t c) {
  uint32_t r = (c & 31) << 3, gr = ((c >> 5) & 31) << 3, b = ((c >> 10) & 31) << 3;
  return 0xFF000000 | (r | r >> 5) << 16 | (gr | gr >> 5) << 8 | (b | b >> 5);
}

/* ---- fundos em blocos (modos 0 e 1) ---- */
static void text_bg(GBA *g, int bg, int y, uint32_t *out) {
  uint32_t cnt = r16(g->io, 0x08 + 2 * bg);
  int hofs = r16(g->io, 0x10 + 4 * bg) & 0x1FF, vofs = r16(g->io, 0x12 + 4 * bg) & 0x1FF;
  int mh = 1;
  if (cnt & 0x40) { uint32_t m = r16(g->io, 0x4C); mh = (m & 15) + 1; y -= y % (((m >> 4) & 15) + 1); }
  uint32_t chr = ((cnt >> 2) & 3) * 0x4000, scr = ((cnt >> 8) & 31) * 0x800;
  bool c256 = cnt & 0x80;
  int size = cnt >> 14, w = (size & 1) ? 512 : 256, h = (size & 2) ? 512 : 256;
  int sy = (y + vofs) & (h - 1);
  for (int x = 0; x < SCREEN_W; x++) {
    int xx = (cnt & 0x40) ? x - x % mh : x;
    int sx = (xx + hofs) & (w - 1), tx = sx >> 3, ty = sy >> 3;
    uint32_t block = scr;
    if (tx >= 32) { block += 0x800; tx &= 31; }
    if (ty >= 32) { block += w == 512 ? 0x1000 : 0x800; ty &= 31; }
    uint32_t e = r16(g->vram, block + (ty * 32 + tx) * 2);
    int px = sx & 7, py = sy & 7;
    if (e & 0x400) px = 7 - px;
    if (e & 0x800) py = 7 - py;
    uint32_t tile = e & 0x3FF, idx;
    if (c256) idx = vb(g, chr + tile * 64 + py * 8 + px);
    else {
      uint8_t b = vb(g, chr + tile * 32 + py * 4 + (px >> 1));
      idx = (px & 1) ? b >> 4 : b & 15;
      if (idx) idx += (e >> 12) * 16;
    }
    out[x] = idx ? OPQ | pal(g, idx) : 0;
  }
}

/* ---- fundos afins: de blocos (modos 1 e 2) e de bitmap (modos 3 a 5) ---- */
/* O fundo 2 dos modos bitmap também passa pela matriz (PA, PB, PC, PD) e pelo ponto de referência; fora da imagem fica transparente.
 * Mosaico: na vertical a referência volta (y % altura) linhas, na horizontal o pixel do começo do bloco vale para o bloco inteiro. Como o mGBA,
 * se o começo do bloco cai fora da imagem o pixel fica transparente e o bloco recomeça no pixel seguinte, e nos fundos de blocos o mosaico
 * horizontal só age a partir de largura 3. */
enum { AFF_TILES = 0, AFF_MODE3 = 3, AFF_MODE4 = 4, AFF_MODE5 = 5 };

static bool affine_sample(GBA *g, int kind, uint32_t cnt, int32_t ax, int32_t ay, uint32_t *v) {
  int32_t tx = ax >> 8, ty = ay >> 8;
  if (kind == AFF_TILES) {
    uint32_t chr = ((cnt >> 2) & 3) * 0x4000, scr = ((cnt >> 8) & 31) * 0x800;
    int size = 128 << (cnt >> 14);
    if (cnt & 0x2000) { tx &= size - 1; ty &= size - 1; }
    else if (tx < 0 || ty < 0 || tx >= size || ty >= size) return false;
    uint32_t tile = vb(g, scr + (ty >> 3) * (size >> 3) + (tx >> 3));
    uint32_t c = vb(g, chr + tile * 64 + (ty & 7) * 8 + (tx & 7));
    *v = c ? OPQ | pal(g, c) : 0;
    return true;
  }
  uint32_t page = (kind != AFF_MODE3 && (r16(g->io, 0) & 0x10)) ? 0xA000 : 0;
  int w = kind == AFF_MODE5 ? 160 : 240, h = kind == AFF_MODE5 ? 128 : 160;
  if (tx < 0 || ty < 0 || tx >= w || ty >= h) return false;
  if (kind == AFF_MODE4) { uint32_t i = g->vram[page + ty * 240 + tx]; *v = i ? OPQ | pal(g, i) : 0; }
  else *v = OPQ | (r16(g->vram, page + (ty * w + tx) * 2) & 0x7FFF);
  return true;
}

static void affine_layer(GBA *g, int bg, int y, uint32_t *out, int kind) {
  uint32_t cnt = r16(g->io, 0x08 + 2 * bg);
  uint32_t m = bg == 2 ? 0x20 : 0x30;
  int pa = s16(r16(g->io, m)), pb = s16(r16(g->io, m + 2)), pc = s16(r16(g->io, m + 4)), pd = s16(r16(g->io, m + 6));
  int idx = bg - 2;
  int32_t rx = g->ref_x[idx], ry = g->ref_y[idx];
  bool mos = cnt & 0x40;
  int mh = 1;
  if (mos) {
    uint32_t mo = r16(g->io, 0x4C);
    int mv = ((mo >> 4) & 15) + 1;
    mh = (mo & 15) + 1;
    rx -= (y % mv) * pb; ry -= (y % mv) * pd;
  }
  bool hmos = mos && (kind != AFF_TILES || mh >= 3);
  int wait = 0;
  uint32_t held = 0;
  for (int x = 0; x < SCREEN_W; x++) {
    int32_t ax = rx + pa * x, ay = ry + pc * x;
    uint32_t v;
    out[x] = 0;
    if (hmos && wait > 0) { wait--; out[x] = held; continue; }
    if (!affine_sample(g, kind, cnt, ax, ay, &v)) continue;
    if (hmos) { held = v; wait = mh - 1; }
    out[x] = v;
  }
}

/* o ponto de referência avança uma linha (PB, PD) em toda linha desenhada dos modos afins e de bitmap, com o fundo ligado */
static void affine_step(GBA *g, uint32_t dc) {
  if ((dc & 7) == 0) return;
  for (int b = 2; b < 4; b++) {
    if (!(dc & (0x100 << b))) continue;
    uint32_t m = b == 2 ? 0x20 : 0x30;
    g->ref_x[b - 2] += s16(r16(g->io, m + 2));
    g->ref_y[b - 2] += s16(r16(g->io, m + 6));
  }
}

/* ---- sprites ---- */
typedef struct { uint16_t color; uint8_t prio, flags; } ObjPx; /* flags: 1 = opaco, 2 = semitransparente */

static const uint8_t OBJ_W[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
static const uint8_t OBJ_H[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};

static void objects(GBA *g, int y, ObjPx *line, uint8_t *objwin) {
  uint32_t dc = r16(g->io, 0);
  uint32_t base = (dc & 7) >= 3 ? 0x14000 : 0x10000;
  bool one_d = dc & 0x40;
  for (int i = 0; i < 128; i++) {
    uint32_t a0 = r16(g->oam, i * 8), a1 = r16(g->oam, i * 8 + 2), a2 = r16(g->oam, i * 8 + 4);
    bool affine = a0 & 0x100;
    if (!affine && (a0 & 0x200)) continue;
    uint32_t shape = a0 >> 14, size = a1 >> 14, mode = (a0 >> 10) & 3;
    if (shape == 3 || mode == 3) continue;
    int w = OBJ_W[shape][size], h = OBJ_H[shape][size], bw = w, bh = h;
    if (affine && (a0 & 0x200)) { bw *= 2; bh *= 2; }
    int sy = a0 & 0xFF, sx = a1 & 0x1FF;
    if (sy >= 160) sy -= 256;
    if (sx >= 240) sx -= 512;
    if (y < sy || y >= sy + bh) continue;
    bool c256 = a0 & 0x2000;
    int prio = (a2 >> 10) & 3, palbank = a2 >> 12;
    uint32_t tile = a2 & 0x3FF;
    int pa = 0, pb = 0, pc = 0, pd = 0;
    if (affine) {
      uint32_t o = ((a1 >> 9) & 31) * 32;
      pa = s16(r16(g->oam, o + 6)); pb = s16(r16(g->oam, o + 14)); pc = s16(r16(g->oam, o + 22)); pd = s16(r16(g->oam, o + 30));
    }
    for (int cx = 0; cx < bw; cx++) {
      int x = sx + cx;
      if (x < 0 || x >= SCREEN_W) continue;
      int tx, ty;
      if (affine) {
        int dx = cx - bw / 2, dy = (y - sy) - bh / 2;
        tx = ((pa * dx + pb * dy) >> 8) + w / 2;
        ty = ((pc * dx + pd * dy) >> 8) + h / 2;
        if (tx < 0 || ty < 0 || tx >= w || ty >= h) continue;
      } else {
        tx = (a1 & 0x1000) ? w - 1 - cx : cx;
        ty = (a1 & 0x2000) ? h - 1 - (y - sy) : y - sy;
      }
      int step = c256 ? 2 : 1;
      uint32_t tn = one_d ? tile + (ty >> 3) * (w >> 3) * step + (tx >> 3) * step : tile + (ty >> 3) * 32 + (tx >> 3) * step;
      uint32_t addr = base + ((tn * 32) & 0x7FFF);
      uint32_t idx;
      if (c256) idx = vb(g, addr + (ty & 7) * 8 + (tx & 7));
      else { uint8_t b = vb(g, addr + (ty & 7) * 4 + ((tx & 7) >> 1)); idx = (tx & 1) ? b >> 4 : b & 15; }
      if (!idx) continue;
      if (mode == 2) { objwin[x] = 1; continue; }
      if (!(line[x].flags & 1) || prio < line[x].prio) {
        line[x].color = pal(g, 256 + (c256 ? idx : palbank * 16 + idx));
        line[x].prio = prio;
        line[x].flags = 1 | (mode == 1 ? 2 : 0);
      }
    }
  }
}

/* ---- janelas ---- */
static bool in_win(uint32_t h, uint32_t v, int x, int y) {
  int x1 = h >> 8, x2 = h & 0xFF, y1 = v >> 8, y2 = v & 0xFF;
  if (x2 > 240 || x1 > x2) x2 = x2 > 240 ? 240 : x2;
  if (y2 > 160 || y1 > y2) y2 = y2 > 160 ? 160 : y2;
  bool ix = x1 <= x2 ? (x >= x1 && x < x2) : (x >= x1 || x < x2);
  bool iy = y1 <= y2 ? (y >= y1 && y < y2) : (y >= y1 || y < y2);
  return ix && iy;
}

void ppu_render_line(GBA *g, int y) {
  uint32_t *dst = &g->fb[y * SCREEN_W];
  uint32_t dc = r16(g->io, 0);
  int mode = dc & 7;
  if (dc & 0x80) { for (int x = 0; x < SCREEN_W; x++) dst[x] = 0xFFFFFFFF; return; } /* branco forçado */

  static uint32_t bgl[4][SCREEN_W];
  static ObjPx obj[SCREEN_W];
  static uint8_t objwin[SCREEN_W];
  bool bg_on[4] = {0};
  memset(obj, 0, sizeof obj);
  memset(objwin, 0, sizeof objwin);

  switch (mode) {
  case 0: for (int b = 0; b < 4; b++) if (dc & (0x100 << b)) { bg_on[b] = true; text_bg(g, b, y, bgl[b]); } break;
  case 1:
    for (int b = 0; b < 2; b++) if (dc & (0x100 << b)) { bg_on[b] = true; text_bg(g, b, y, bgl[b]); }
    if (dc & 0x400) { bg_on[2] = true; affine_layer(g, 2, y, bgl[2], AFF_TILES); }
    break;
  case 2:
    for (int b = 2; b < 4; b++) if (dc & (0x100 << b)) { bg_on[b] = true; affine_layer(g, b, y, bgl[b], AFF_TILES); }
    break;
  default:
    if (dc & 0x400) { bg_on[2] = true; affine_layer(g, 2, y, bgl[2], mode); }
    break;
  }
  if (dc & 0x1000) objects(g, y, obj, objwin);
  affine_step(g, dc);

  uint32_t bldcnt = r16(g->io, 0x50), eva = r16(g->io, 0x52) & 31, evb = (r16(g->io, 0x52) >> 8) & 31, evy = r16(g->io, 0x54) & 31;
  uint32_t winin = r16(g->io, 0x48), winout = r16(g->io, 0x4A);
  uint32_t w0h = r16(g->io, 0x40), w1h = r16(g->io, 0x42), w0v = r16(g->io, 0x44), w1v = r16(g->io, 0x46);
  bool use_win = dc & 0xE000;
  int prio[4];
  for (int b = 0; b < 4; b++) prio[b] = r16(g->io, 0x08 + 2 * b) & 3;
  if (eva > 16) eva = 16;
  if (evb > 16) evb = 16;
  if (evy > 16) evy = 16;
  uint32_t backdrop = pal(g, 0);

  for (int x = 0; x < SCREEN_W; x++) {
    uint32_t mask = 0x3F;
    if (use_win) {
      if ((dc & 0x2000) && in_win(w0h, w0v, x, y)) mask = winin & 0x3F;
      else if ((dc & 0x4000) && in_win(w1h, w1v, x, y)) mask = (winin >> 8) & 0x3F;
      else if ((dc & 0x8000) && objwin[x]) mask = (winout >> 8) & 0x3F;
      else mask = winout & 0x3F;
    }
    /* as duas camadas de cima: 0-3 = fundos, 4 = sprite, 5 = fundo de tela */
    uint32_t top = backdrop, second = backdrop;
    int tl = 5, sl = 5;
    bool obj_semi = false, have_top = false;
    for (int p = 0; p < 4; p++) {
      for (int layer = 4; layer >= 0; layer--) { /* sprite primeiro, depois BG0..BG3 */
        int l = layer == 4 ? 4 : 3 - layer;
        uint32_t c;
        bool semi = false;
        if (l == 4) {
          if (!(mask & 0x10) || !(obj[x].flags & 1) || obj[x].prio != p) continue;
          c = obj[x].color;
          semi = obj[x].flags & 2;
        } else {
          if (!bg_on[l] || !(mask & (1u << l)) || prio[l] != p || !(bgl[l][x] & OPQ)) continue;
          c = bgl[l][x] & 0x7FFF;
        }
        if (!have_top) { top = c; tl = l; obj_semi = semi; have_top = true; }
        else if (sl == 5) { second = c; sl = l; goto picked; }
      }
    }
  picked:;
    uint32_t out = top;
    uint32_t eff = (bldcnt >> 6) & 3;
    bool first = bldcnt & (1u << tl), secnd = bldcnt & (0x100u << sl);
    if (obj_semi && secnd) { /* sprite semitransparente: mistura com a camada de baixo, se for um alvo */
      eff = 1; first = true;
    } else if (!(mask & 0x20)) eff = 0;
    if (eff == 1 && first && secnd) {
      uint32_t r = ((top & 31) * eva + (second & 31) * evb) >> 4, gg = (((top >> 5) & 31) * eva + ((second >> 5) & 31) * evb) >> 4,
               b = (((top >> 10) & 31) * eva + ((second >> 10) & 31) * evb) >> 4;
      out = (r > 31 ? 31 : r) | (gg > 31 ? 31 : gg) << 5 | (b > 31 ? 31 : b) << 10;
    } else if (eff == 2 && first) {
      uint32_t r = top & 31, gg = (top >> 5) & 31, b = (top >> 10) & 31;
      out = (r + (((31 - r) * evy) >> 4)) | (gg + (((31 - gg) * evy) >> 4)) << 5 | (b + (((31 - b) * evy) >> 4)) << 10;
    } else if (eff == 3 && first) {
      uint32_t r = top & 31, gg = (top >> 5) & 31, b = (top >> 10) & 31;
      out = (r - ((r * evy) >> 4)) | (gg - ((gg * evy) >> 4)) << 5 | (b - ((b * evy) >> 4)) << 10;
    }
    dst[x] = rgb(out);
  }
}
