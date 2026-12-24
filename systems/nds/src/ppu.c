#include <string.h>

#include "hires_rast.h"
#include "nds.h"

/* Os dois motores 2D (A em cima/embaixo conforme POWCNT1, B o outro): renderizados linha a linha. */

/* Pixel de uma camada: 0 = transparente; senão OP | cor de 6 bits por canal (R | G << 8 | B << 16), como a camada guarda a cor no aparelho.
 * Uma cor de 15 bits entra com o canal x 2; o bit 15 de uma entrada de paleta vira o bit 0 do verde (o 3D já fabrica as suas cores de 6 bits). */
enum { T = 0, OP = 0x80000000u };
static inline Px px15(uint16_t c) { return OP | (uint32_t)(c & 31) << 1 | (uint32_t)(((c >> 4) & 0x3E) | ((c >> 15) & 1)) << 8 | (uint32_t)((c >> 9) & 0x3E) << 16; }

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

static inline Px pal16(const uint8_t *pal, uint32_t idx) { return px15((uint16_t)(pal[idx * 2] | pal[idx * 2 + 1] << 8)); }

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

static void draw_text(Eng *g, int bg, int y, Px *out) {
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
  const uint8_t *xpg = ext ? xp[slot] : NULL; /* a paleta estendida do fundo (nula se a página não está mapeada) não muda ao longo da linha */
  for (int x = 0; x < 256;) {
    int px = (x + hofs) & (w - 1);
    uint32_t me = sbase + ((py >> 3) & 31) * 64 + ((px >> 3) & 31) * 2;
    if (px >= 256) me += 0x800;
    if (py >= 256) me += (size & 1) ? 0x1000 : 0x800;
    uint16_t m = vm16(&g->bg, me);
    int tile = m & 0x3FF, pal = m >> 12;
    int ty = (py & 7), tx0 = px & 7;
    if (m & 0x800) ty = 7 - ty;
    const bool hf = m & 0x400;
    int cnt_px = 8 - tx0; /* pixels desta linha de tile que cabem na linha de 256 */
    if (cnt_px > 256 - x) cnt_px = 256 - x;
    /* A linha do tile (4 bytes em 16 cores, 8 em 256) começa alinhada ao próprio tamanho, então fica inteira numa página de 16 KB e a tradução do endereço da VRAM
     * (vm8) é feita uma vez por linha de tile, não por pixel. Página não mapeada lê 0 em todos os bytes: todos os pixels transparentes. */
    const uint8_t *r = NULL;
    uint32_t o = (cbase + tile * (c256 ? 64u : 32u) + ty * (c256 ? 8u : 4u)) & g->bg.mask;
    const uint8_t *pg = g->bg.tbl[o >> 14];
    if (pg) r = pg + (o & 0x3FFF);
    if (!r) {
      for (int k = 0; k < cnt_px; k++) out[x + k] = T;
    } else if (!c256) {
      uint32_t row = (uint32_t)r[0] | (uint32_t)r[1] << 8 | (uint32_t)r[2] << 16 | (uint32_t)r[3] << 24; /* 8 pixels de 4 bits, o da esquerda no nibble baixo do 1º byte */
      if (!row) {
        for (int k = 0; k < cnt_px; k++) out[x + k] = T;
      } else {
        for (int k = 0; k < cnt_px; k++) {
          int i = tx0 + k, tx = hf ? 7 - i : i;
          uint32_t idx = (row >> (4 * tx)) & 15;
          out[x + k] = idx ? pal16(g->pal, (uint32_t)pal * 16 + idx) : T;
        }
      }
    } else {
      for (int k = 0; k < cnt_px; k++) {
        int i = tx0 + k, tx = hf ? 7 - i : i;
        uint8_t idx = r[tx];
        Px col = T;
        if (idx) {
          if (ext) col = xpg ? px15((uint16_t)(xpg[(pal * 256 + idx) * 2] | xpg[(pal * 256 + idx) * 2 + 1] << 8)) : OP;
          else col = pal16(g->pal, idx);
        }
        out[x + k] = col;
      }
    }
    x += cnt_px;
  }
}

/* ---------------- fundos afins, estendidos e bitmaps ---------------- */

static void draw_affine(Eng *g, int bg, int y, Px *out, int kind) {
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
  else if (kind == 4) { static const int lw[4] = {512, 1024, 512, 512}, lh[4] = {1024, 512, 256, 512}; w = lw[size]; h = lh[size]; } /* bitmap grande: 512x1024, 1024x512, 512x256, 512x512 */
  else { static const int bw[4] = {128, 256, 512, 512}, bh[4] = {128, 256, 256, 512}; w = bw[size]; h = bh[size]; }
  uint32_t sbase = ((cnt >> 8) & 31) * 0x800u, cbase = ((cnt >> 2) & 15) * 0x4000u;
  if (g->e == 0) { cbase += ((g->dispcnt >> 24) & 7) * 0x10000u; sbase += ((g->dispcnt >> 27) & 7) * 0x10000u; }
  if (kind >= 2 && kind != 4) sbase = ((cnt >> 8) & 31) * 0x4000u;
  if (kind == 4) sbase = 0;
  bool ext = g->dispcnt & (1u << 30);
  uint8_t *const *xp = g->e == 0 ? n->pg_bgxa : n->pg_bgxb;
  for (int x = 0; x < 256; x++) {
    int32_t tx = (rx + pa * x) >> 8, ty = (ry + pc * x) >> 8;
    Px col = T;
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
          col = xpg ? px15((uint16_t)(xpg[pi * 2] | xpg[pi * 2 + 1] << 8)) : OP;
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
      if (p & 0x8000) col = px15(p & 0x7FFF);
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

static const uint8_t OBJ_W[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
static const uint8_t OBJ_H[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};

static void draw_objs(Eng *g, int y, ObjPx *op, uint8_t *objwin, uint32_t mos_line) {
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
    if (mode == 3 && (g->dispcnt & 0x40) && (g->dispcnt & 0x20)) continue; /* mapeamento bitmap reservado: não desenha nada */
    bool mos = (a0 & 0x1000) && mode != 2; /* mosaico de OBJ: a linha do objeto é a do começo do bloco (o de janela de OBJ não recebe) */
    if (mos) { dy = (int)((mos_line - (uint32_t)sy) & 0xFF); if (dy >= bh) dy = 0; }
    int pri = (a2 >> 10) & 3;
    bool c256 = a0 & 0x2000;
    int tile = a2 & 0x3FF, palbank = a2 >> 12;
    int16_t pa = 0, pb = 0, pc = 0, pd = 0;
    if (rot) {
      const uint8_t *r = oam + ((a1 >> 9) & 31) * 32;
      pa = (int16_t)(r[6] | r[7] << 8); pb = (int16_t)(r[14] | r[15] << 8);
      pc = (int16_t)(r[22] | r[23] << 8); pd = (int16_t)(r[30] | r[31] << 8);
    }
    /* ponto transparente dentro do objeto: sem pixel opaco antes, guarda só o mosaico e a prioridade (o mosaico horizontal usa os dois) */
#define TRANSP() do { if (mode != 2 && !op[x].valid) { op[x].pri = (uint8_t)pri; op[x].mosaic = mos; } } while (0)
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
      Px col;
      uint8_t flags = 0, alpha = 0;
      if (mode == 3) { /* bitmap */
        uint32_t addr;
        if (g->dispcnt & 0x40) addr = (uint32_t)tile * ((g->dispcnt & (1u << 22)) ? 256 : 128) + (ty * w + tx) * 2; /* 1D */
        else {
          int dim = (g->dispcnt & 0x20) ? 256 : 128;
          addr = ((uint32_t)(tile / (dim / 8)) * 8 + ty) * dim * 2 + ((tile & (dim / 8 - 1)) * 8 + tx) * 2;
        }
        if (!palbank) continue; /* alfa 0: o objeto bitmap não aparece */
        uint16_t p = vm16(&g->obj, addr);
        if (!(p & 0x8000)) { TRANSP(); continue; }
        col = px15(p & 0x7FFF);
        alpha = palbank + 1;
        flags = 2;
      } else {
        uint32_t tbytes = c256 ? 64 : 32, addr;
        int trow = ty >> 3, tcol = tx >> 3;
        if (d1) addr = (uint32_t)tile * (32u << shift1) + (trow * (w >> 3) + tcol) * tbytes;
        else addr = ((uint32_t)tile + trow * 32 + tcol * (c256 ? 2 : 1)) * 32u;
        if (c256) {
          uint8_t idx = vm8(&g->obj, addr + (ty & 7) * 8 + (tx & 7));
          if (!idx) { TRANSP(); continue; }
          if (ext) col = xpal ? px15((uint16_t)(xpal[(palbank * 256 + idx) * 2] | xpal[(palbank * 256 + idx) * 2 + 1] << 8)) : OP;
          else col = pal16(objpal, idx);
        } else {
          uint8_t b = vm8(&g->obj, addr + (ty & 7) * 4 + ((tx & 7) >> 1));
          uint8_t idx = (tx & 1) ? b >> 4 : b & 15;
          if (!idx) { TRANSP(); continue; }
          col = pal16(objpal, palbank * 16 + idx);
        }
        if (mode == 1) flags = 1;
      }
      if (mode == 2) { objwin[x] = 1; continue; }
      if (!op[x].valid || pri < op[x].pri) op[x] = (ObjPx){col, (uint8_t)pri, flags, alpha, true, mos};
    }
#undef TRANSP
  }
}

/* Mosaico horizontal dos objetos, depois de todos desenhados: o pixel de cada bloco vale o do começo, mas um ponto que não recebe mosaico, ou o
 * anterior que não recebia, ou de prioridade mais alta, começa um bloco novo. */
static void obj_mosaic_x(ObjPx *op, int mosw) {
  if (!mosw) return;
  int mosx = 0;
  ObjPx latch = op[0];
  for (int i = 0; i < 256; i++) {
    ObjPx cur = op[i];
    if (mosx == 0 || !cur.mosaic || !latch.mosaic || cur.pri < latch.pri) latch = cur;
    op[i] = latch;
    mosx = mosx == mosw ? 0 : mosx + 1;
  }
}

/* ---------------- composição ---------------- */

/* Cores de 6 bits por canal (R | G << 8 | B << 16); a camada de cima e a de baixo de cada ponto trazem uma marca com a camada de onde vêm:
 * 1 << n = fundo n, 0x10 = objeto, 0x20 = pano de fundo, 0x40 | alfa = camada 3D, 0x80 = objeto semitransparente (modo 1 do objeto) e
 * 0xC0 | alfa = objeto bitmap com alfa. É por elas que se decide a mistura. */
enum { RB = 0x3F003F }; /* o vermelho e o azul numa conta só: 16 bits para cada um, e nenhuma conta daqui passa de 11 */

/* mistura com coeficientes de 0 a 16 (alvos do BLDCNT; a soma pode passar do máximo, que é 63) e de 5 bits (alfa do 3D: eva + evb = 32), arredondando */
static inline uint32_t blend4(uint32_t a, uint32_t b, uint32_t eva, uint32_t evb) {
  uint32_t rb = (((a & RB) * eva + (b & RB) * evb + 0x80008) >> 4) & 0x7F007F, g = (((a >> 8) & 63) * eva + ((b >> 8) & 63) * evb + 8) >> 4;
  rb = (rb | ((rb >> 6) & 0x10001) * 63) & RB;
  return rb | (g > 63 ? 63 : g) << 8;
}
static inline uint32_t blend5(uint32_t a, uint32_t b, uint32_t eva) {
  uint32_t evb = 32 - eva;
  return ((((a & RB) * eva + (b & RB) * evb + 0x100010) >> 5) & RB) | ((((a >> 8) & 63) * eva + ((b >> 8) & 63) * evb + 16) >> 5) << 8;
}
/* brilho: o que sobe soma (63 - c) * fator e o que desce subtrai c * fator (de 0 a 16), com viés de arredondamento (8 e 7 nos efeitos, 0 e 15 no brilho mestre) */
static inline uint32_t bright_up(uint32_t c, uint32_t f, uint32_t bias) {
  uint32_t rb = c & RB, g = (c >> 8) & 63;
  return (rb + ((((RB - rb) * f + bias * 0x10001) >> 4) & RB)) | (g + (((63 - g) * f + bias) >> 4)) << 8;
}
static inline uint32_t bright_down(uint32_t c, uint32_t f, uint32_t bias) {
  uint32_t rb = c & RB, g = (c >> 8) & 63;
  return (rb - (((rb * f + bias * 0x10001) >> 4) & RB)) | (g - ((g * f + bias) >> 4)) << 8;
}

/* de 6 para 8 bits por canal: os dois bits de cima se repetem embaixo */
static inline uint32_t to_argb(uint32_t c6) {
  uint32_t rb = c6 & RB, g = (c6 >> 8) & 63;
  rb = rb << 2 | ((rb >> 4) & 0x30003);
  return 0xFF000000u | rb << 16 | rb >> 16 | (g << 2 | g >> 4) << 8;
}

/* A cor final de um ponto: o efeito de cor decidido pelas marcas das duas camadas de cima (v. acima) e pela máscara de janela. */
static uint32_t composite(uint32_t c1, uint32_t f1, uint32_t c2, uint32_t f2, uint32_t wm, uint32_t bldcnt, uint32_t eva, uint32_t evb, uint32_t evy) {
  uint32_t target2 = (f2 & 0x80) ? 0x1000 : (f2 & 0x40) ? 0x0100 : f2 << 8;
  int effect = 0;
  if ((f1 & 0x80) && (bldcnt & target2)) { /* objeto semitransparente ou bitmap com alfa sobre um alvo 2 */
    effect = 1;
    if (f1 & 0x40) { eva = f1 & 0x1F; evb = 16 - eva; }
  } else if ((f1 & 0x40) && (bldcnt & target2)) { /* camada 3D sobre um alvo 2: mistura com o alfa do pixel 3D */
    effect = 4;
  } else {
    if (f1 & 0x80) f1 = 0x10;
    else if (f1 & 0x40) f1 = 0x01;
    if ((bldcnt & f1) && (wm & 0x20)) {
      effect = (bldcnt >> 6) & 3;
      if (effect == 1 && !(bldcnt & target2)) effect = 0;
    }
  }
  switch (effect) {
  case 1: return blend4(c1, c2, eva, evb);
  case 2: return bright_up(c1, evy, 8);
  case 3: return bright_down(c1, evy, 7);
  case 4: { uint32_t a = (f1 & 0x1F) + 1; return a == 32 ? c1 : blend5(c1, c2, a); }
  }
  return c1;
}

/* Captura de tela (só o motor A): grava no banco de destino, que precisa estar mapeado como LCDC. A fonte A é a saída do motor 2D ou do 3D,
 * qualquer que seja o modo de exibição; a fonte B é o banco de VRAM do DISPCNT (também só se for LCDC) ou, com o bit 25, a FIFO de exibição pela memória principal. */
static bool lcdc_bank(const NDS *n, int b) { return (n->vramcnt[b] & 0x87) == 0x80; }

static void capture_line(NDS *n, uint32_t dispcnt, int y, const uint32_t *line) {
  uint32_t cc = n->dispcapcnt;
  if (cc & 0x80000000) {
    int sz = (cc >> 20) & 3;
    int cw = sz == 0 ? 128 : 256, chh = sz == 0 ? 128 : sz == 1 ? 64 : sz == 2 ? 128 : 192;
    if (y < chh) {
      int bank = (cc >> 16) & 3;
      if (!lcdc_bank(n, bank)) return;
      uint32_t woff = ((cc >> 18) & 3) * 0x8000u;
      int ea = cc & 31, eb = (cc >> 8) & 31;
      if (ea > 16) ea = 16;
      if (eb > 16) eb = 16;
      int src = (cc >> 29) & 3;
      uint16_t a[256], aA[256], bsrc[256];
      /* fonte A: a saída 3D (com o alfa dela) ou a do motor 2D (sempre com alfa) em 5 bits por canal */
      for (int x = 0; x < cw; x++) {
        uint32_t v = (cc & (1u << 24)) ? (n->fb3d_valid ? n->fb3d[y * 256 + x] : 0) : (line[x] | 0xFF000000u);
        a[x] = (uint16_t)(((v >> 1) & 31) | ((v >> 9) & 31) << 5 | ((v >> 17) & 31) << 10);
        aA[x] = (v >> 24) != 0;
      }
      memset(bsrc, 0, sizeof bsrc);
      int rb = (dispcnt >> 18) & 3;
      if (src != 0 && (cc & (1u << 25))) {
        for (int x = 0; x < cw; x++) bsrc[x] = n->dfifo_line[x]; /* a fonte B é a FIFO de exibição */
      } else if (src != 0 && lcdc_bank(n, rb)) {
        /* no modo de exibição 2 o deslocamento de leitura não vale */
        uint32_t roff = (((dispcnt >> 16) & 3) == 2 ? 0 : ((cc >> 26) & 3) * 0x8000u) + (uint32_t)y * 512;
        for (int x = 0; x < cw; x++) {
          uint32_t o = (roff + x * 2) & 0x1FFFF;
          bsrc[x] = (uint16_t)(n->vram[rb * 0x20000 + o] | n->vram[rb * 0x20000 + o + 1] << 8);
        }
      }
      uint8_t *d = n->vram + bank * 0x20000;
      for (int x = 0; x < cw; x++) {
        uint16_t r;
        if (src == 0) r = a[x] | (aA[x] ? 0x8000 : 0);
        else if (src == 1) r = bsrc[x];
        else { /* A + B: cada fonte só conta onde o seu alfa é 1 */
          int ra = a[x] & 31, ga = (a[x] >> 5) & 31, ba = (a[x] >> 10) & 31, rb2 = bsrc[x] & 31, gb = (bsrc[x] >> 5) & 31, bb = (bsrc[x] >> 10) & 31;
          int wa = aA[x] ? ea : 0, wb = (bsrc[x] & 0x8000) ? eb : 0;
          int rr = (ra * wa + rb2 * wb + 8) >> 4, gg = (ga * wa + gb * wb + 8) >> 4, bl = (ba * wa + bb * wb + 8) >> 4;
          if (rr > 31) rr = 31;
          if (gg > 31) gg = 31;
          if (bl > 31) bl = 31;
          r = (uint16_t)(rr | gg << 5 | bl << 10 | (((ea > 0 && aA[x]) || (eb > 0 && (bsrc[x] & 0x8000))) ? 0x8000 : 0));
        }
        uint32_t o = (woff + (uint32_t)y * cw * 2 + x * 2) & 0x1FFFF;
        d[o] = (uint8_t)r; d[o + 1] = (uint8_t)(r >> 8);
      }
    }
  }
}

static void eng_init(NDS *n, int e, Eng *g) {
  g->n = n;
  g->e = e;
  g->io = n->eng_io[e];
  g->pal = n->pal + (e ? 0x400 : 0);
  g->dispcnt = n->dispcnt_eff[e];
  if (e == 0) {
    g->bg = (Vm){n->pg_bga, 0x7FFFF};
    g->obj = (Vm){n->pg_obja, 0x3FFFF};
  } else {
    g->bg = (Vm){n->pg_bgb, 0x1FFFF};
    g->obj = (Vm){n->pg_objb, 0x1FFFF};
  }
}

/* Os objetos de uma linha são desenhados no HBlank da anterior: o que o jogo escrever na OAM, na VRAM ou nos registradores depois disso só vale
 * para a linha seguinte. A linha 0 é pré-desenhada na última linha do quadro. */
void ppu_prerender_objs(NDS *n, int y) {
  for (int e = 0; e < 2; e++) {
    if (!((n->powcnt1 & 1) && (n->powcnt1 & (e ? 0x200 : 2)))) continue; /* motor desligado: o buffer não é tocado */
    memset(n->objline[e], 0, sizeof n->objline[e]);
    memset(n->objwin_line[e], 0, sizeof n->objwin_line[e]);
    if (!n->obj_pre_en[e]) continue;
    Eng g;
    eng_init(n, e, &g);
    draw_objs(&g, y, n->objline[e], n->objwin_line[e], n->obj_mos_line[e]);
  }
}

/* A cor de cada ponto da linha a partir das camadas já desenhadas (fundos em bgl, objetos em op), da máscara de janela e dos coeficientes de mistura.
 * Com a prioridade de cada camada e o objeto antes dos fundos de mesmo nível, a camada de cima é a primeira visível nessa ordem e a de baixo, a segunda. */
static void compose_line(uint32_t *line, Px (*bgl)[256], const ObjPx *op, const uint8_t *wmask, bool obj_on, const bool *on, const int *bgpri, bool is3d, const uint8_t *a3d,
                         Px backdrop, uint32_t bldcnt, int eva, int evb, int evy) {
  /* camadas na ordem de desenho: por prioridade, objeto antes dos fundos de mesmo nível */
  int ord_t[8], ord_p[8], no = 0;
  unsigned objs = 0; /* as prioridades que têm objeto nesta linha: as outras nem são percorridas */
  if (obj_on) for (int x = 0; x < 256; x++) objs |= (unsigned)op[x].valid << (op[x].pri & 3);
  for (int p = 0; p < 4; p++) {
    if ((objs >> p) & 1) { ord_t[no] = 4; ord_p[no] = p; no++; }
    for (int b = 0; b < 4; b++) if (on[b] && bgpri[b] == p) { ord_t[no] = b; ord_p[no] = p; no++; }
  }
  if ((bldcnt & 0x3F3F) == 0) {
    /* Sem nenhum alvo de mistura no BLDCNT (bits 0 a 5 e 8 a 13), composite() devolve sempre c1: os alvos 2 (target2) caem nos bits 8 a 13 e as marcas que o ramo sem mistura
     * compara (f1) nos bits 0 a 5, então nenhum efeito pode valer. Aí só a camada de cima importa (a de baixo nem é procurada): as camadas são pintadas da de baixo para a de cima, cada uma sobre as
     * anteriores onde é visível, e a última que pinta é a dona do ponto. */
    for (int x = 0; x < 256; x++) line[x] = backdrop & 0xFFFFFF;
    for (int i = no - 1; i >= 0; i--) {
      const int t = ord_t[i];
      if (t == 4) {
        const int pri = ord_p[i];
        for (int x = 0; x < 256; x++) if (op[x].valid && op[x].pri == pri && (wmask[x] & 0x10)) line[x] = op[x].c & 0xFFFFFF;
      } else {
        const Px *bl = bgl[t];
        for (int x = 0; x < 256; x++) {
          const uint32_t m = (uint32_t)((int32_t)bl[x] >> 31) & (0u - ((uint32_t)(wmask[x] >> t) & 1)); /* tudo 1 onde a camada é opaca e a janela a mostra */
          line[x] = (line[x] & ~m) | (bl[x] & 0xFFFFFF & m);
        }
      }
    }
    return;
  }
  for (int x = 0; x < 256; x++) {
    uint8_t wm = wmask[x];
    uint32_t c1 = backdrop & 0xFFFFFF, f1 = 0x20, c2 = 0, f2 = 0;
    int found = 0;
    for (int i = 0; i < no && found < 2; i++) {
      int t = ord_t[i];
      uint32_t c, f;
      if (t == 4) {
        if (!op[x].valid || op[x].pri != ord_p[i] || !(wm & 0x10)) continue;
        c = op[x].c & 0xFFFFFF;
        f = (op[x].flags & 2) ? 0xC0 | op[x].alpha : (op[x].flags & 1) ? 0x80 : 0x10;
      } else {
        if (!(wm & (1 << t))) continue;
        if (!(bgl[t][x] & OP)) continue;
        c = bgl[t][x] & 0xFFFFFF;
        f = (t == 0 && is3d) ? 0x40 | a3d[x] : 1u << t;
      }
      if (found == 0) { c1 = c; f1 = f; } else { c2 = c; f2 = f; }
      found++;
    }
    if (found == 1) { c2 = backdrop & 0xFFFFFF; f2 = 0x20; } /* só um objeto ou fundo: a camada de baixo é o pano de fundo */
    line[x] = composite(c1, f1, c2, f2, wm, bldcnt, eva, evb, evy);
  }
}

/* Para a alta resolução (hires.h): o que cada pixel da linha vira conforme a cor do 3D, sem depender dela. Acha as duas camadas de cima sem contar o 3D e em que posição ele entra entre elas, e pergunta a
 * composite o resto: as regras são as mesmas de compose_line. */
static void hires_line(HrLine *l, Px (*bgl)[256], const ObjPx *op, const uint8_t *wmask, bool obj_on, const bool *on, const int *bgpri, Px backdrop, uint32_t bldcnt, int eva, int evb, int evy) {
  int ord_t[8], ord_p[8], no = 0;
  for (int p = 0; p < 4; p++) {
    if (obj_on) { ord_t[no] = 4; ord_p[no] = p; no++; }
    for (int b = 0; b < 4; b++) if (on[b] && bgpri[b] == p) { ord_t[no] = b; ord_p[no] = p; no++; }
  }
  l->ops = 0;
  l->evy = (uint8_t)evy;
  for (int x = 0; x < 256; x++) {
    uint32_t wm = wmask[x], c[2] = {backdrop & 0xFFFFFF, 0}, f[2] = {0x20, 0};
    int found = 0, pos = 2; /* pos: quantas camadas há por cima do 3D (2 = duas ou mais, ou a janela o esconde) */
    for (int i = 0; i < no && found < 2; i++) {
      int t = ord_t[i];
      if (t == 4) {
        if (!op[x].valid || op[x].pri != ord_p[i] || !(wm & 0x10)) continue;
        c[found] = op[x].c & 0xFFFFFF;
        f[found++] = (op[x].flags & 2) ? 0xC0 | op[x].alpha : (op[x].flags & 1) ? 0x80 : 0x10;
      } else {
        if (!(wm & (1u << t))) continue;
        if (t == 0) { pos = found; continue; }
        if (!(bgl[t][x] & OP)) continue;
        c[found] = bgl[t][x] & 0xFFFFFF;
        f[found++] = 1u << t;
      }
    }
    if (found == 1) { c[1] = backdrop & 0xFFFFFF; f[1] = 0x20; }
    const uint32_t target2 = (f[0] & 0x80) ? 0x1000 : f[0] << 8;
    uint32_t u = composite(c[0], f[0], c[1], f[1], wm, bldcnt, eva, evb, evy), v = u;
    int o = HL_CONST;
    if (pos == 0) { /* o 3D em cima: o alfa dele mistura com um alvo 2; senão valem os efeitos do BG0 */
      o = HL_COPY;
      if (bldcnt & target2) { o = HL_ALPHA; v = c[0]; }
      else if ((bldcnt & 1) && (wm & 0x20)) { int m = (bldcnt >> 6) & 3; if (m >= 2) o = m == 2 ? HL_UP : HL_DOWN; }
    } else if (pos == 1) { /* o 3D logo abaixo da camada de cima: só conta se ela se misturar com ele */
      int ea = eva, eb = evb;
      bool semi = (f[0] & 0x80) && (bldcnt & 0x100);
      if (semi && (f[0] & 0x40)) { ea = f[0] & 0x1F; eb = 16 - ea; }
      uint32_t t1 = (f[0] & 0x80) ? 0x10 : f[0];
      if (semi || ((bldcnt & t1) && (wm & 0x20) && ((bldcnt >> 6) & 3) == 1 && (bldcnt & 0x100))) { o = HL_BLEND; v = c[0]; l->ea[x] = (uint8_t)ea; l->eb[x] = (uint8_t)eb; }
      else v = composite(c[0], f[0], 0, 0x40, wm, bldcnt, eva, evb, evy);
    }
    l->under[x] = u; l->x[x] = v; l->op[x] = (uint8_t)o;
    l->ops |= (uint8_t)(1u << o);
  }
}

static void render_engine_line(NDS *n, int e, int y) {
  HrLine *hl = e == 0 && n->hr ? hires_line_slot(n->hr, y) : NULL;
  if (hl) hl->used = false;
  Eng g;
  eng_init(n, e, &g);
  uint32_t *dst = &n->fb[e][y * SCREEN_W];
  bool powered = (n->powcnt1 & 1) && (n->powcnt1 & (e ? 0x200 : 2));
  int dmode = (g.dispcnt >> 16) & (e ? 1 : 3);
  uint32_t line[256]; /* saída do motor 2D, 6 bits por canal, sem marca */
  if (!powered) { /* o motor desligado dá preto (A) ou branco (B) */
    for (int x = 0; x < 256; x++) dst[x] = e ? 0xFFFFFFFFu : 0xFF000000u;
    if (e == 0) { memset(line, 0, sizeof line); capture_line(n, g.dispcnt, y, line); }
    return;
  }
  /* a captura usa a saída do motor 2D mesmo quando a tela mostra a VRAM */
  bool need2d = dmode == 1 || (e == 0 && (n->dispcapcnt & 0x80000000) && !(n->dispcapcnt & (1u << 24)));
  bool have_line = !need2d;
  if (need2d && (g.dispcnt & 0x80)) { for (int x = 0; x < 256; x++) line[x] = 0x3F3F3F; have_line = true; }

  if (!have_line) {
    int mode = g.dispcnt & 7;
    static Px bgl[4][256];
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
      Px *out = bgl[b];
      if (b == 0 && is3d) {
        int hofs = reg16(g.io, 0x10) & 0x1FF;
        for (int x = 0; x < 256; x++) {
          int sx = (x + hofs) & 0x1FF;
          uint32_t p = sx < 256 && n->fb3d_valid ? n->fb3d[y * 256 + sx] : 0;
          uint8_t al = p >> 24;
          a3d[x] = al;
          out[x] = al ? OP | (p & 0x3F3F3F) : T;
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
      case 6: /* só o bitmap grande no BG2 (e o 3D no BG0, já tratado acima) */
        if (b == 2) draw_affine(&g, 2, y, out, 4);
        else for (int x = 0; x < 256; x++) out[x] = T;
        break;
      default: /* modo 7: só os fundos de texto 0 e 1 */
        if (b < 2) draw_text(&g, b, y, out);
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
    bool obj_on = (g.dispcnt >> 12) & 1;
    memcpy(op, n->objline[e], sizeof op);
    memcpy(objwin, n->objwin_line[e], sizeof objwin);
    if (obj_on) obj_mosaic_x(op, (reg16(g.io, 0x4C) >> 8) & 15);
    /* janelas: cada uma vale onde a faixa de linhas e a de colunas estão ligadas; a de linhas liga na linha de cima e desliga na de baixo
     * (ppu_update_windows) e a de colunas liga e desliga ao longo da linha, mantendo o estado de uma linha para a seguinte */
    uint8_t wmask[256];
    bool w0 = g.dispcnt & 0x2000, w1 = g.dispcnt & 0x4000, wo = g.dispcnt & 0x8000;
    if (w0 || w1 || wo) {
      uint16_t winin = reg16(g.io, 0x48), winout = reg16(g.io, 0x4A);
      for (int x = 0; x < 256; x++) wmask[x] = winout & 0x3F;
      if (wo) for (int x = 0; x < 256; x++) if (objwin[x]) wmask[x] = (winout >> 8) & 0x3F;
      for (int k = 1; k >= 0; k--) {
        if (!(k ? w1 : w0)) continue;
        uint16_t hh = reg16(g.io, 0x40 + 2 * k);
        int x1 = hh >> 8, x2 = hh & 0xFF;
        uint8_t *act = &n->win_active[e][k];
        uint8_t m = (winin >> (8 * k)) & 0x3F;
        for (int x = 0; x < 256; x++) {
          if (x == x2) *act &= ~2;
          else if (x == x1) *act |= 2;
          if (*act == 3) wmask[x] = m;
        }
      }
    } else memset(wmask, 0x3F, sizeof wmask);
    uint16_t bldcnt = reg16(g.io, 0x50), bldalpha = reg16(g.io, 0x52), bldy = reg16(g.io, 0x54);
    int eva = bldalpha & 31, evb = (bldalpha >> 8) & 31, evy = bldy & 31;
    if (eva > 16) eva = 16;
    if (evb > 16) evb = 16;
    if (evy > 16) evy = 16;
    compose_line(line, bgl, op, wmask, obj_on, on, bgpri, is3d, a3d, pal16(g.pal, 0), bldcnt, eva, evb, evy);
    if (hl && is3d && on[0] && dmode == 1 && n->fb3d_valid) {
      uint16_t mb = reg16(g.io, 0x6C);
      hires_line(hl, bgl, op, wmask, obj_on, on, bgpri, pal16(g.pal, 0), bldcnt, eva, evb, evy);
      hl->used = true;
      hl->hofs = reg16(g.io, 0x10) & 0x1FF;
      hl->mbright = (mb >> 14) & 3;
      hl->mfactor = (mb & 31) > 16 ? 16 : mb & 31;
    }
  }

  /* o modo de exibição escolhe o que vai à tela: a saída 2D, a VRAM (só se for LCDC; lida antes de a captura da linha gravar) ou a FIFO (não há: preto) */
  uint32_t vline[256];
  const uint32_t *shown = line;
  if (dmode == 2 && e == 0) {
    int b = (g.dispcnt >> 18) & 3;
    const uint8_t *p = n->vram + b * 0x20000 + y * 512;
    for (int x = 0; x < 256; x++) {
      uint16_t c = lcdc_bank(n, b) ? (uint16_t)(p[2 * x] | p[2 * x + 1] << 8) : 0;
      vline[x] = (c & 31) << 1 | (uint32_t)((c >> 4) & 0x3E) << 8 | (uint32_t)((c >> 9) & 0x3E) << 16;
    }
    shown = vline;
  } else if (dmode == 3 && e == 0) { /* exibição da FIFO da memória principal */
    for (int x = 0; x < 256; x++) {
      uint16_t c = n->dfifo_line[x];
      vline[x] = (c & 31) << 1 | (uint32_t)((c >> 4) & 0x3E) << 8 | (uint32_t)((c >> 9) & 0x3E) << 16;
    }
    shown = vline;
  }
  if (e == 0) capture_line(n, g.dispcnt, y, line);
  if (dmode == 0) { for (int x = 0; x < 256; x++) dst[x] = 0xFFFFFFFFu; return; } /* tela desligada: branco, sem brilho mestre */

  /* brilho mestre */
  uint16_t mb = reg16(g.io, 0x6C);
  uint32_t f = mb & 31;
  if (f > 16) f = 16;
  int bm = (mb >> 14) & 3;
  if (bm == 1) for (int x = 0; x < 256; x++) dst[x] = to_argb(bright_up(shown[x], f, 0));
  else if (bm == 2) for (int x = 0; x < 256; x++) dst[x] = to_argb(bright_down(shown[x], f, 15));
  else for (int x = 0; x < 256; x++) dst[x] = to_argb(shown[x]);
}

/* No aparelho, ligar fundos e OBJ ou desligar o bloqueio de tela só vale duas linhas depois; desligar camadas ou ligar o bloqueio vale na hora.
 * O OBJ também depende da linha anterior, porque os sprites são desenhados com uma linha de antecedência. Roda uma vez por linha, antes de desenhá-la. */
void ppu_latch_dispcnt(NDS *n) {
  bool reset = n->line == LINES - 1;
  for (int e = 0; e < 2; e++) {
    if (!((n->powcnt1 & 1) && (n->powcnt1 & (e ? 0x200 : 2)))) continue;
    uint32_t d = reg32(n->eng_io[e], 0), l1 = n->dispcnt_prev[e][0], l2 = n->dispcnt_prev[e][1];
    n->dispcnt_eff[e] = (d & ~0x1F80u) | ((l2 & d) & 0x1F00) | ((l2 | d) & 0x80);
    n->obj_pre_en[e] = ((l1 & d) >> 12) & 1;
    n->dispcnt_prev[e][1] = l1;
    n->dispcnt_prev[e][0] = d;
    /* mosaico vertical de OBJ: a linha que os objetos usam é a do começo do bloco, que o contador conta contra o tamanho escrito no MOSAIC agora */
    if (d & 0x1000) {
      int mv = (reg16(n->eng_io[e], 0x4C) >> 12) & 15;
      if (reset || n->obj_mos_y[e] == mv) { n->obj_mos_y[e] = 0; n->obj_mos_latch[e] = true; }
      else { n->obj_mos_y[e] = (uint8_t)((n->obj_mos_y[e] + 1) & 15); n->obj_mos_latch[e] = false; }
    }
    if (n->obj_mos_latch[e]) n->obj_mos_line[e] = reset ? 0 : (uint32_t)(n->line + 1);
  }
}

void ppu_update_windows(NDS *n, int line) {
  line &= 0xFF;
  for (int e = 0; e < 2; e++) {
    if (!((n->powcnt1 & 1) && (n->powcnt1 & (e ? 0x200 : 2)))) continue;
    for (int k = 0; k < 2; k++) {
      uint16_t vv = reg16(n->eng_io[e], 0x44 + 2 * k);
      uint8_t *act = &n->win_active[e][k];
      if (line == (vv & 0xFF)) *act &= ~1;
      else if (line == (vv >> 8)) *act |= 1;
    }
  }
}

/* O que render_engine_line deixa de estado para as linhas seguintes além da imagem: o trinco horizontal das janelas (a faixa de colunas liga em x1 e desliga em x2, e a linha
 * seguinte começa com o que sobrou). Sem imagem a linha só faz isso; as mesmas condições de render_engine_line (a composição só roda com o motor ligado e o 2D na tela ou na captura). */
static void skip_engine_line(NDS *n, int e) {
  Eng g;
  eng_init(n, e, &g);
  if (!((n->powcnt1 & 1) && (n->powcnt1 & (e ? 0x200 : 2)))) return;
  int dmode = (g.dispcnt >> 16) & (e ? 1 : 3);
  bool need2d = dmode == 1 || (e == 0 && (n->dispcapcnt & 0x80000000) && !(n->dispcapcnt & (1u << 24)));
  if (!need2d || (g.dispcnt & 0x80)) return;
  bool w0 = g.dispcnt & 0x2000, w1 = g.dispcnt & 0x4000, wo = g.dispcnt & 0x8000;
  if (!(w0 || w1 || wo)) return;
  for (int k = 1; k >= 0; k--) {
    if (!(k ? w1 : w0)) continue;
    uint16_t hh = reg16(g.io, 0x40 + 2 * k);
    int x1 = hh >> 8, x2 = hh & 0xFF;
    uint8_t *act = &n->win_active[e][k];
    for (int x = 0; x < 256; x++) {
      if (x == x2) *act &= ~2;
      else if (x == x1) *act |= 2;
    }
  }
}

void ppu_render_line(NDS *n, int y) {
  if (ppu_skipping(n)) { /* ninguém verá a linha (e a captura não está ligada: ela grava a imagem na VRAM) */
    skip_engine_line(n, 0);
    skip_engine_line(n, 1);
  } else {
    if (n->dispcapcnt & 0x80000000) n->cap_recent = 300;
    if (n->skip_draw && n->fb3d_stale) g3_render(n); /* captura ligada no meio de um quadro sem imagem: ela precisa do 3D */
    render_engine_line(n, 0, y);
    render_engine_line(n, 1, y);
  }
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

