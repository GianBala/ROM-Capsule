#include <string.h>

#include "nds.h"

/* Os dois motores 2D (A em cima/embaixo conforme POWCNT1, B o outro): renderizados linha a linha. */

enum { T = 0x8000 }; /* cor transparente na linha de um fundo */

typedef struct { uint8_t *const *tbl; uint32_t mask; } Vm; /* visão da VRAM: tabela de páginas + máscara de endereço */

static inline uint8_t vm8(const Vm *v, uint32_t off) {
  off &= v->mask;
  uint8_t *p = v->tbl[off >> 14];
  return p ? p[off & 0x3FFF] : 0;
}
static inline uint16_t vm16(const Vm *v, uint32_t off) {
  off &= v->mask;
  uint8_t *p = v->tbl[off >> 14];
  if (!p) return 0;
  return (uint16_t)(p[off & 0x3FFF] | p[(off & 0x3FFF) + 1] << 8);
}

/* o bit 15 de uma cor de paleta não conta (e 0x8000 sozinho seria confundido com a marca de transparente T) */
static inline uint16_t pal16(const uint8_t *pal, uint32_t idx) { return (uint16_t)((pal[idx * 2] | pal[idx * 2 + 1] << 8) & 0x7FFF); }

static inline uint32_t reg32(const uint8_t *io, int off) { uint32_t v; memcpy(&v, io + off, 4); return v; }
static inline uint16_t reg16(const uint8_t *io, int off) { return (uint16_t)(io[off] | io[off + 1] << 8); }

typedef struct {
  NDS *n;
  int e;
  const uint8_t *io, *pal;
  uint32_t dispcnt;
  Vm bg, obj;
} Eng;

/* ---------------- fundos de texto ---------------- */

static void draw_text(Eng *g, int bg, int y, uint16_t *out) {
  uint16_t cnt = reg16(g->io, 0x08 + 2 * bg);
  uint32_t cbase = ((cnt >> 2) & 15) * 0x4000u, sbase = ((cnt >> 8) & 31) * 0x800u;
  if (g->e == 0) { cbase += ((g->dispcnt >> 24) & 7) * 0x10000u; sbase += ((g->dispcnt >> 27) & 7) * 0x10000u; }
  bool c256 = cnt & 0x80;
  int hofs = reg16(g->io, 0x10 + 4 * bg) & 0x1FF, vofs = reg16(g->io, 0x12 + 4 * bg) & 0x1FF;
  int size = cnt >> 14;
  int w = (size & 1) ? 512 : 256, h = (size & 2) ? 512 : 256;
  bool ext = c256 && (g->dispcnt & (1u << 30));
  uint8_t *const *xp = g->e == 0 ? g->n->pg_bgxa : g->n->pg_bgxb;
  int slot = bg;
  if (bg < 2 && (cnt & 0x2000)) slot += 2;
  int py = (y + vofs) & (h - 1);
  for (int x = 0; x < 256;) {
    int px = (x + hofs) & (w - 1);
    uint32_t me = sbase + ((py >> 3) & 31) * 64 + ((px >> 3) & 31) * 2;
    if (px >= 256) me += 0x800;
    if (py >= 256) me += (size & 1) ? 0x1000 : 0x800;
    uint16_t m = vm16(&g->bg, me);
    int tile = m & 0x3FF, pal = m >> 12;
    int ty = (py & 7), tx0 = px & 7;
    if (m & 0x800) ty = 7 - ty;
    for (int i = tx0; i < 8 && x < 256; i++, x++) {
      int tx = (m & 0x400) ? 7 - i : i;
      uint16_t col = T;
      if (c256) {
        uint8_t idx = vm8(&g->bg, cbase + tile * 64u + ty * 8 + tx);
        if (idx) {
          if (ext) {
            uint8_t *xpg = xp[slot];
            col = xpg ? (uint16_t)((xpg[(pal * 256 + idx) * 2] | xpg[(pal * 256 + idx) * 2 + 1] << 8) & 0x7FFF) : 0;
          } else col = pal16(g->pal, idx);
        }
      } else {
        uint8_t b = vm8(&g->bg, cbase + tile * 32u + ty * 4 + (tx >> 1));
        uint8_t idx = (tx & 1) ? b >> 4 : b & 15;
        if (idx) col = pal16(g->pal, pal * 16 + idx);
      }
      out[x] = col;
    }
  }
}

/* ---------------- fundos afins, estendidos e bitmaps ---------------- */

static void draw_affine(Eng *g, int bg, int y, uint16_t *out, int kind) {
  /* kind: 0 afim comum (mapa de 8 bits), 1 estendido com mapa de 16 bits, 2 bitmap de 256 cores, 3 bitmap direto, 4 bitmap grande */
  NDS *n = g->n;
  uint16_t cnt = reg16(g->io, 0x08 + 2 * bg);
  int idx = bg - 2;
  int base = 0x20 + 0x10 * idx;
  int16_t pa = (int16_t)reg16(g->io, base), pc = (int16_t)reg16(g->io, base + 4);
  int32_t rx = n->ref_x[g->e][idx], ry = n->ref_y[g->e][idx];
  bool wrap = cnt & 0x2000;
  int size = cnt >> 14;
  int w, h;
  if (kind == 0 || kind == 1) w = h = 128 << size;
  else if (kind == 4) { w = size & 1 ? 1024 : 512; h = size & 1 ? 512 : 1024; }
  else { static const int bw[4] = {128, 256, 512, 512}, bh[4] = {128, 256, 256, 512}; w = bw[size]; h = bh[size]; }
  uint32_t sbase = ((cnt >> 8) & 31) * 0x800u, cbase = ((cnt >> 2) & 15) * 0x4000u;
  if (g->e == 0) { cbase += ((g->dispcnt >> 24) & 7) * 0x10000u; sbase += ((g->dispcnt >> 27) & 7) * 0x10000u; }
  if (kind >= 2 && kind != 4) sbase = ((cnt >> 8) & 31) * 0x4000u;
  if (kind == 4) sbase = 0;
  bool ext = g->dispcnt & (1u << 30);
  uint8_t *const *xp = g->e == 0 ? n->pg_bgxa : n->pg_bgxb;
  for (int x = 0; x < 256; x++) {
    int32_t tx = (rx + pa * x) >> 8, ty = (ry + pc * x) >> 8;
    uint16_t col = T;
    if (tx < 0 || ty < 0 || tx >= w || ty >= h) {
      if (!wrap) { out[x] = T; continue; }
      tx &= w - 1;
      ty &= h - 1;
    }
    switch (kind) {
    case 0: {
      uint8_t tile = vm8(&g->bg, sbase + (ty >> 3) * (w >> 3) + (tx >> 3));
      uint8_t i = vm8(&g->bg, cbase + tile * 64u + (ty & 7) * 8 + (tx & 7));
      if (i) col = pal16(g->pal, i);
      break;
    }
    case 1: {
      uint16_t m = vm16(&g->bg, sbase + ((ty >> 3) * (w >> 3) + (tx >> 3)) * 2);
      int ix = (m & 0x400) ? 7 - (tx & 7) : tx & 7, iy = (m & 0x800) ? 7 - (ty & 7) : ty & 7;
      uint8_t i = vm8(&g->bg, cbase + (m & 0x3FF) * 64u + iy * 8 + ix);
      if (i) {
        if (ext) {
          uint8_t *xpg = xp[bg];
          int pi = (m >> 12) * 256 + i;
          col = xpg ? (uint16_t)((xpg[pi * 2] | xpg[pi * 2 + 1] << 8) & 0x7FFF) : 0;
        } else col = pal16(g->pal, i);
      }
      break;
    }
    case 2: {
      uint8_t i = vm8(&g->bg, sbase + (uint32_t)ty * w + tx);
      if (i) col = pal16(g->pal, i);
      break;
    }
    case 3: {
      uint16_t p = vm16(&g->bg, sbase + ((uint32_t)ty * w + tx) * 2);
      if (p & 0x8000) col = p & 0x7FFF;
      break;
    }
    default: {
      uint8_t i = vm8(&g->bg, (uint32_t)ty * w + tx);
      if (i) col = pal16(g->pal, i);
      break;
    }
    }
    out[x] = col;
  }
}

/* ---------------- objetos ---------------- */

typedef struct { uint16_t c; uint8_t pri, flags; /* 1 semitransparente, 2 bitmap com alfa */ uint8_t alpha; bool valid; } ObjPx;

static const uint8_t OBJ_W[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
static const uint8_t OBJ_H[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};

static void draw_objs(Eng *g, int y, ObjPx *op, uint8_t *objwin) {
  NDS *n = g->n;
  const uint8_t *oam = n->oam + (g->e ? 0x400 : 0);
  bool d1 = g->dispcnt & 0x10;
  int shift1 = (g->dispcnt >> 20) & 3;
  bool ext = g->dispcnt & (1u << 31);
  uint8_t *xpal = g->e == 0 ? n->pg_objxa : n->pg_objxb;
  const uint8_t *objpal = g->pal + 0x200;
  for (int i = 0; i < 128; i++) {
    const uint8_t *o = oam + i * 8;
    uint16_t a0 = (uint16_t)(o[0] | o[1] << 8), a1 = (uint16_t)(o[2] | o[3] << 8), a2 = (uint16_t)(o[4] | o[5] << 8);
    bool rot = a0 & 0x100, dbl = rot && (a0 & 0x200);
    if (!rot && (a0 & 0x200)) continue;
    int mode = (a0 >> 10) & 3, shape = a0 >> 14, size = a1 >> 14;
    if (shape == 3) continue;
    int w = OBJ_W[shape][size], h = OBJ_H[shape][size];
    int bw = dbl ? w * 2 : w, bh = dbl ? h * 2 : h;
    int sy = a0 & 0xFF, sx = a1 & 0x1FF;
    if (sx >= 256) sx -= 512;
    int dy = (y - sy) & 0xFF;
    if (dy >= bh) continue;
    if (sx + bw <= 0 || sx >= 256) continue;
    int pri = (a2 >> 10) & 3;
    bool c256 = a0 & 0x2000;
    int tile = a2 & 0x3FF, palbank = a2 >> 12;
    int16_t pa = 0, pb = 0, pc = 0, pd = 0;
    if (rot) {
      const uint8_t *r = oam + ((a1 >> 9) & 31) * 32;
      pa = (int16_t)(r[6] | r[7] << 8); pb = (int16_t)(r[14] | r[15] << 8);
      pc = (int16_t)(r[22] | r[23] << 8); pd = (int16_t)(r[30] | r[31] << 8);
    }
    for (int px = 0; px < bw; px++) {
      int x = sx + px;
      if (x < 0 || x >= 256) continue;
      int tx, ty;
      if (rot) {
        int cx = bw / 2, cy = bh / 2;
        tx = ((pa * (px - cx) + pb * (dy - cy)) >> 8) + w / 2;
        ty = ((pc * (px - cx) + pd * (dy - cy)) >> 8) + h / 2;
        if (tx < 0 || ty < 0 || tx >= w || ty >= h) continue;
      } else {
        tx = (a1 & 0x1000) ? w - 1 - px : px;
        ty = (a1 & 0x2000) ? h - 1 - dy : dy;
      }
      uint16_t col;
      uint8_t flags = 0, alpha = 0;
      if (mode == 3) { /* bitmap */
        uint32_t addr;
        if (g->dispcnt & 0x40) addr = (uint32_t)tile * ((g->dispcnt & (1u << 22)) ? 256 : 128) + (ty * w + tx) * 2; /* 1D */
        else {
          int dim = (g->dispcnt & 0x20) ? 256 : 128;
          addr = ((uint32_t)(tile / (dim / 8)) * 8 + ty) * dim * 2 + ((tile & (dim / 8 - 1)) * 8 + tx) * 2;
        }
        uint16_t p = vm16(&g->obj, addr);
        if (!(p & 0x8000)) continue;
        col = p & 0x7FFF;
        alpha = palbank + 1;
        flags = 2;
      } else {
        uint32_t tbytes = c256 ? 64 : 32, addr;
        int trow = ty >> 3, tcol = tx >> 3;
        if (d1) addr = (uint32_t)tile * (32u << shift1) + (trow * (w >> 3) + tcol) * tbytes;
        else addr = ((uint32_t)tile + trow * 32 + tcol * (c256 ? 2 : 1)) * 32u;
        if (c256) {
          uint8_t idx = vm8(&g->obj, addr + (ty & 7) * 8 + (tx & 7));
          if (!idx) continue;
          if (ext) col = xpal ? (uint16_t)((xpal[(palbank * 256 + idx) * 2] | xpal[(palbank * 256 + idx) * 2 + 1] << 8) & 0x7FFF) : 0;
          else col = pal16(objpal, idx);
        } else {
          uint8_t b = vm8(&g->obj, addr + (ty & 7) * 4 + ((tx & 7) >> 1));
          uint8_t idx = (tx & 1) ? b >> 4 : b & 15;
          if (!idx) continue;
          col = pal16(objpal, palbank * 16 + idx);
        }
        if (mode == 1) flags = 1;
      }
      if (mode == 2) { objwin[x] = 1; continue; }
      if (!op[x].valid || pri < op[x].pri) op[x] = (ObjPx){col & 0x7FFF, (uint8_t)pri, flags, alpha, true};
    }
  }
}

/* ---------------- composição ---------------- */

static inline int c5(uint16_t c, int sh) { return (c >> sh) & 31; }
static inline uint16_t mix(uint16_t a, uint16_t b, int wa, int wb, int den) {
  int r = (c5(a, 0) * wa + c5(b, 0) * wb) / den, gr = (c5(a, 5) * wa + c5(b, 5) * wb) / den, bl = (c5(a, 10) * wa + c5(b, 10) * wb) / den;
  if (r > 31) r = 31;
  if (gr > 31) gr = 31;
  if (bl > 31) bl = 31;
  return (uint16_t)(r | gr << 5 | bl << 10);
}

static inline uint32_t to_argb(uint16_t c) {
  uint32_t r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
  r = (r << 3) | (r >> 2); g = (g << 3) | (g >> 2); b = (b << 3) | (b >> 2);
  return 0xFF000000u | r << 16 | g << 8 | b;
}

static void render_engine_line(NDS *n, int e, int y) {
  Eng g;
  g.n = n;
  g.e = e;
  g.io = n->eng_io[e];
  g.pal = n->pal + (e ? 0x400 : 0);
  g.dispcnt = reg32(g.io, 0);
  if (e == 0) {
    g.bg = (Vm){n->pg_bga, 0x7FFFF};
    g.obj = (Vm){n->pg_obja, 0x3FFFF};
  } else {
    g.bg = (Vm){n->pg_bgb, 0x1FFFF};
    g.obj = (Vm){n->pg_objb, 0x1FFFF};
  }
  uint32_t *dst = &n->fb[e][y * SCREEN_W];
  bool powered = (n->powcnt1 & 1) && (n->powcnt1 & (e ? 0x200 : 2));
  int dmode = (g.dispcnt >> 16) & (e ? 1 : 3);
  uint16_t line[256];
  bool have_line = false;
  if (!powered) { for (int x = 0; x < 256; x++) dst[x] = 0xFF000000; return; }
  if (g.dispcnt & 0x80) { for (int x = 0; x < 256; x++) line[x] = 0x7FFF; have_line = true; }
  else if (dmode == 0) { for (int x = 0; x < 256; x++) line[x] = 0x7FFF; have_line = true; }
  else if (dmode == 2 && e == 0) {
    int b = (g.dispcnt >> 18) & 3;
    const uint8_t *p = n->vram + b * 0x20000 + y * 512;
    for (int x = 0; x < 256; x++) line[x] = (uint16_t)(p[2 * x] | p[2 * x + 1] << 8) & 0x7FFF;
    have_line = true;
  } else if (dmode == 3 && e == 0) { for (int x = 0; x < 256; x++) line[x] = 0; have_line = true; }

  if (!have_line) {
    int mode = g.dispcnt & 7;
    static uint16_t bgl[4][256];
    ObjPx op[256];
    uint8_t objwin[256];
    uint8_t a3d[256];
    bool on[4] = {false, false, false, false};
    bool is3d = e == 0 && (g.dispcnt & 8);
    for (int b = 0; b < 4; b++) on[b] = (g.dispcnt >> (8 + b)) & 1;
    int bgpri[4];
    for (int b = 0; b < 4; b++) bgpri[b] = reg16(g.io, 0x08 + 2 * b) & 3;
    for (int b = 0; b < 4; b++) {
      if (!on[b]) continue;
      uint16_t *out = bgl[b];
      if (b == 0 && is3d) {
        int hofs = reg16(g.io, 0x10) & 0x1FF;
        for (int x = 0; x < 256; x++) {
          int sx = (x + hofs) & 0x1FF;
          uint32_t p = sx < 256 && n->fb3d_valid ? n->fb3d[y * 256 + sx] : 0;
          uint8_t al = p >> 24;
          a3d[x] = al;
          out[x] = al ? (uint16_t)(p & 0x7FFF) : T;
        }
        continue;
      }
      switch (mode) {
      case 0: draw_text(&g, b, y, out); break;
      case 1: if (b < 3) draw_text(&g, b, y, out); else draw_affine(&g, 3, y, out, 0); break;
      case 2: if (b < 2) draw_text(&g, b, y, out); else draw_affine(&g, b, y, out, 0); break;
      case 3: if (b < 3) draw_text(&g, b, y, out); else {
          uint16_t c = reg16(g.io, 0x08 + 6);
          draw_affine(&g, 3, y, out, (c & 0x80) ? ((c & 4) ? 3 : 2) : 1);
        } break;
      case 4: if (b < 2) draw_text(&g, b, y, out); else if (b == 2) draw_affine(&g, 2, y, out, 0); else {
          uint16_t c = reg16(g.io, 0x08 + 6);
          draw_affine(&g, 3, y, out, (c & 0x80) ? ((c & 4) ? 3 : 2) : 1);
        } break;
      case 5: if (b < 2) draw_text(&g, b, y, out); else {
          uint16_t c = reg16(g.io, 0x08 + 2 * b);
          draw_affine(&g, b, y, out, (c & 0x80) ? ((c & 4) ? 3 : 2) : 1);
        } break;
      default:
        if (b == 0) draw_text(&g, 0, y, out);
        else if (b == 2) draw_affine(&g, 2, y, out, 4);
        else for (int x = 0; x < 256; x++) out[x] = T;
        break;
      }
      /* mosaico horizontal */
      if (reg16(g.io, 0x08 + 2 * b) & 0x40) {
        int mh = (reg16(g.io, 0x4C) & 15) + 1;
        if (mh > 1) for (int x = 0; x < 256; x++) out[x] = out[x - x % mh];
        int mv = ((reg16(g.io, 0x4C) >> 4) & 15) + 1; /* mosaico vertical: a primeira linha de cada bloco (contado do alto da tela) é repetida nas outras */
        if (mv > 1) {
          if (y % mv == 0) memcpy(n->mosaic_bg[g.e][b], out, 256 * sizeof *out);
          else memcpy(out, n->mosaic_bg[g.e][b], 256 * sizeof *out);
        }
      }
    }
    memset(op, 0, sizeof op);
    memset(objwin, 0, sizeof objwin);
    bool obj_on = (g.dispcnt >> 12) & 1;
    if (obj_on || (g.dispcnt & 0x8000)) draw_objs(&g, y, op, objwin);
    /* janelas */
    uint8_t wmask[256];
    bool w0 = g.dispcnt & 0x2000, w1 = g.dispcnt & 0x4000, wo = g.dispcnt & 0x8000;
    if (w0 || w1 || wo) {
      uint16_t winin = reg16(g.io, 0x48), winout = reg16(g.io, 0x4A);
      for (int x = 0; x < 256; x++) wmask[x] = winout & 0x3F;
      if (wo) for (int x = 0; x < 256; x++) if (objwin[x]) wmask[x] = (winout >> 8) & 0x3F;
      for (int k = 1; k >= 0; k--) {
        if (!(k ? w1 : w0)) continue;
        uint16_t hh = reg16(g.io, 0x40 + 2 * k), vv = reg16(g.io, 0x44 + 2 * k);
        int x1 = hh >> 8, x2 = hh & 0xFF, y1 = vv >> 8, y2 = vv & 0xFF;
        bool iny = y1 <= y2 ? (y >= y1 && y < y2) : (y >= y1 || y < y2);
        if (!iny) continue;
        uint8_t m = (winin >> (8 * k)) & 0x3F;
        for (int x = 0; x < 256; x++) {
          bool inx = x1 <= x2 ? (x >= x1 && x < x2) : (x >= x1 || x < x2);
          if (x2 == 0 && x1 == 0) inx = false;
          if (inx) wmask[x] = m;
        }
      }
    } else memset(wmask, 0x3F, sizeof wmask);
    uint16_t bldcnt = reg16(g.io, 0x50), bldalpha = reg16(g.io, 0x52), bldy = reg16(g.io, 0x54);
    int eva = bldalpha & 31, evb = (bldalpha >> 8) & 31, evy = bldy & 31;
    if (eva > 16) eva = 16;
    if (evb > 16) evb = 16;
    if (evy > 16) evy = 16;
    int effect = (bldcnt >> 6) & 3;
    uint16_t backdrop = pal16(g.pal, 0) & 0x7FFF;
    /* camadas na ordem de desenho: por prioridade, objeto antes dos fundos de mesmo nível */
    int ord_t[8], ord_p[8], no = 0;
    for (int p = 0; p < 4; p++) {
      if (obj_on) { ord_t[no] = 4; ord_p[no] = p; no++; }
      for (int b = 0; b < 4; b++) if (on[b] && bgpri[b] == p) { ord_t[no] = b; ord_p[no] = p; no++; }
    }
    for (int x = 0; x < 256; x++) {
      uint8_t wm = wmask[x];
      int top = -1, second = -1; /* 0-3 fundos, 4 objeto, 5 pano de fundo */
      uint16_t tc = backdrop, sc = backdrop;
      uint8_t tflags = 0, talpha = 0;
      for (int i = 0; i < no; i++) {
        int t = ord_t[i];
        uint16_t c;
        if (t == 4) {
          if (!op[x].valid || op[x].pri != ord_p[i] || !(wm & 0x10)) continue;
          c = op[x].c;
        } else {
          if (!(wm & (1 << t))) continue;
          c = bgl[t][x];
          if (c == T) continue;
        }
        if (top < 0) {
          top = t; tc = c;
          if (t == 4) { tflags = op[x].flags; talpha = op[x].alpha; }
          /* a camada de baixo só importa quando há mistura */
          bool want2 = (t == 4 && tflags) || (t == 0 && is3d && a3d[x] < 31) || (effect == 1 && (wm & 0x20) && ((bldcnt >> t) & 1));
          if (!want2) break;
        } else { second = t; sc = c; break; }
      }
      if (top < 0) { top = 5; tc = backdrop; }
      if (second < 0) { second = 5; sc = backdrop; }
      uint16_t res = tc;
      bool t1 = (bldcnt >> top) & 1, t2 = (bldcnt >> (8 + second)) & 1;
      if (top == 0 && is3d && a3d[x] < 31 && a3d[x] > 0) { /* alfa do 3D */
        res = mix(tc, sc, a3d[x] + 1, 31 - a3d[x], 32);
      } else if (top == 4 && (tflags & 1) && t2) res = mix(tc, sc, eva, evb, 16);
      else if (top == 4 && (tflags & 2) && t2) { int a = talpha > 16 ? 16 : talpha; res = mix(tc, sc, a, 16 - a, 16); }
      else if ((wm & 0x20) && t1 && effect) {
        if (effect == 1) { if (t2) res = mix(tc, sc, eva, evb, 16); }
        else if (effect == 2) {
          int r = c5(tc, 0), gr = c5(tc, 5), bl = c5(tc, 10);
          r += ((31 - r) * evy) >> 4; gr += ((31 - gr) * evy) >> 4; bl += ((31 - bl) * evy) >> 4;
          res = (uint16_t)(r | gr << 5 | bl << 10);
        } else {
          int r = c5(tc, 0), gr = c5(tc, 5), bl = c5(tc, 10);
          r -= (r * evy) >> 4; gr -= (gr * evy) >> 4; bl -= (bl * evy) >> 4;
          res = (uint16_t)(r | gr << 5 | bl << 10);
        }
      }
      line[x] = res;
    }
  }

  /* captura de tela (só o motor A) */
  if (e == 0 && (n->dispcapcnt & 0x80000000)) {
    uint32_t cc = n->dispcapcnt;
    int sz = (cc >> 20) & 3;
    int cw = sz == 0 ? 128 : 256, chh = sz == 0 ? 128 : sz == 1 ? 64 : sz == 2 ? 128 : 192;
    if (y < chh) {
      int bank = (cc >> 16) & 3;
      uint32_t woff = ((cc >> 18) & 3) * 0x8000u;
      int ea = cc & 31, eb = (cc >> 8) & 31;
      if (ea > 16) ea = 16;
      if (eb > 16) eb = 16;
      int src = (cc >> 29) & 3;
      uint16_t a[256], bsrc[256];
      if (cc & (1u << 24)) { for (int x = 0; x < cw; x++) { uint32_t p = n->fb3d_valid ? n->fb3d[y * 256 + x] : 0; a[x] = (uint16_t)(p & 0x7FFF); } }
      else memcpy(a, line, sizeof a);
      if (src != 0) {
        int rb = (g.dispcnt >> 18) & 3;
        uint32_t roff = ((cc >> 26) & 3) * 0x8000u + (uint32_t)y * 512;
        for (int x = 0; x < cw; x++) {
          uint32_t o = (roff + x * 2) & 0x1FFFF;
          bsrc[x] = (uint16_t)(n->vram[rb * 0x20000 + o] | n->vram[rb * 0x20000 + o + 1] << 8);
        }
      }
      uint8_t *d = n->vram + bank * 0x20000;
      for (int x = 0; x < cw; x++) {
        uint16_t r;
        if (src == 0) r = a[x];
        else if (src == 1) r = bsrc[x];
        else r = mix(a[x], bsrc[x], ea, eb, 16);
        uint32_t o = (woff + (uint32_t)y * cw * 2 + x * 2) & 0x1FFFF;
        d[o] = (uint8_t)r; d[o + 1] = (uint8_t)((r >> 8) | 0x80);
      }
    }
  }

  /* brilho mestre */
  uint16_t mb = reg16(g.io, 0x6C);
  int f = mb & 31;
  if (f > 16) f = 16;
  int bm = (mb >> 14) & 3;
  for (int x = 0; x < 256; x++) {
    uint32_t c = to_argb(line[x]);
    if (bm == 1 || bm == 2) {
      int r = (c >> 16) & 255, gg = (c >> 8) & 255, b = c & 255;
      if (bm == 1) { r += ((255 - r) * f) >> 4; gg += ((255 - gg) * f) >> 4; b += ((255 - b) * f) >> 4; }
      else { r -= (r * f) >> 4; gg -= (gg * f) >> 4; b -= (b * f) >> 4; }
      c = 0xFF000000u | r << 16 | gg << 8 | b;
    }
    dst[x] = c;
  }
}

void ppu_render_line(NDS *n, int y) {
  render_engine_line(n, 0, y);
  render_engine_line(n, 1, y);
  /* os pontos de referência dos fundos afins avançam uma linha */
  for (int e = 0; e < 2; e++)
    for (int i = 0; i < 2; i++) {
      int base = 0x20 + 0x10 * i;
      n->ref_x[e][i] += (int16_t)reg16(n->eng_io[e], base + 2);
      n->ref_y[e][i] += (int16_t)reg16(n->eng_io[e], base + 6);
    }
}

void ppu_vblank(NDS *n) {
  for (int e = 0; e < 2; e++)
    for (int i = 0; i < 2; i++) {
      int o = i ? 0x38 : 0x28;
      uint32_t x = reg32(n->eng_io[e], o), yv = reg32(n->eng_io[e], o + 4);
      n->ref_x[e][i] = (int32_t)(x << 4) >> 4;
      n->ref_y[e][i] = (int32_t)(yv << 4) >> 4;
    }
  n->dispcapcnt &= ~0x80000000u;
}

