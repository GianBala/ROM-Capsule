#include <string.h>

#include "gba.h"

/* Vídeo do GBA, desenhado uma linha por vez no início do HBlank.
 * Cada camada é desenhada numa linha própria (0 = transparente; bit 31 = opaco, bits 0-14 = cor BGR555)
 * e depois as camadas são combinadas pela prioridade, pelas janelas e pela mistura. */

#define OPQ 0x80000000u

static inline uint32_t r16(const uint8_t *m, uint32_t o) { return m[o] | m[o + 1] << 8; }
static inline uint32_t pal(const GBA *g, uint32_t idx) { return r16(g->pal, idx * 2) & 0x7FFF; }
static inline int s16(uint32_t v) { return (int16_t)v; }
/* os mapas dos fundos em blocos leem a VRAM inteira (um mapa que passa de 0x10000 lê a VRAM de sprites), mas o dado dos tiles só vem dos 64 KB de baixo: o resto lê zero */
static inline uint8_t vb(const GBA *g, uint32_t a) { return a < 0x18000 ? g->vram[a] : 0; }
static inline uint8_t vtile(const GBA *g, uint32_t a) { return a < 0x10000 ? g->vram[a] : 0; }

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
    if (c256) idx = vtile(g, chr + tile * 64 + py * 8 + px);
    else {
      uint8_t b = vtile(g, chr + tile * 32 + py * 4 + (px >> 1));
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
    uint32_t c = vtile(g, chr + tile * 64 + (ty & 7) * 8 + (tx & 7));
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

/* Um fundo ligado no meio do quadro só aparece depois de algumas linhas, como no mGBA (medido em docs/analise-referencias-2026-10-18/gba/bgen.h):
 *  - ligado com a próxima linha a desenhar na 0 (no VBlank ou antes da linha 0): vale já;
 *  - ligado no meio do quadro: aparece 3 linhas depois (g->bg_wait = 3), ou 2 nos modos de bitmap (3 a 5);
 *  - desligado: some na hora; se estava aparecendo, ligar de novo nas 2 linhas seguintes (g->bg_reen) também vale já, e depois disso é uma habilitação nova, com atraso;
 *  - desligado enquanto ainda esperava: perde a espera. No fim do quadro (ppu_frame_end) toda espera acaba.
 * Os dois contadores ficam em zero para quem grava g->io direto (os testes): bit ligado e sem espera = aparece. */
static bool bg_vis(const GBA *g, int b, uint32_t dc) { return (dc & (0x100u << b)) && !g->bg_wait[b]; }

/* a próxima linha a desenhar: a atual, ou a seguinte se o HBlank dela já passou; 0 no VBlank */
static int next_y(const GBA *g) {
  if (g->vcount >= 160) return 0;
  int y = g->vcount + (g->flags_hblank ? 1 : 0);
  return y >= 160 ? 0 : y;
}

/* escrita no byte alto do DISPCNT (bits 8 a 11 = fundos 0 a 3); o byte baixo, com o modo, já vem escrito */
void ppu_dispcnt_hi(GBA *g, uint8_t old_hi, uint8_t new_hi) {
  int ny = next_y(g);
  bool bitmap = (g->io[0] & 7) > 2;
  for (int b = 0; b < 4; b++) {
    bool was = old_hi >> b & 1, now = new_hi >> b & 1;
    if (!now) {
      if (ny == 0 || g->bg_wait[b]) { g->bg_wait[b] = 0; g->bg_reen[b] = 0; }
      else if (was) g->bg_reen[b] = 2;
    } else if (!was) {
      if (g->bg_reen[b]) { g->bg_wait[b] = 0; g->bg_reen[b] = 0; }
      else g->bg_wait[b] = ny == 0 ? 0 : bitmap ? 2 : 3;
    }
  }
}

/* o ponto de referência avança uma linha (PB, PD) em toda linha desenhada dos modos afins e de bitmap, com o fundo aparecendo */
static void affine_step(GBA *g, uint32_t dc) {
  if ((dc & 7) == 0) return;
  for (int b = 2; b < 4; b++) {
    if (!bg_vis(g, b, dc)) continue;
    uint32_t m = b == 2 ? 0x20 : 0x30;
    g->ref_x[b - 2] += s16(r16(g->io, m + 2));
    g->ref_y[b - 2] += s16(r16(g->io, m + 6));
  }
}

/* ---- sprites ---- */
static bool in_win(uint32_t h, bool on, int x);

typedef struct { uint16_t color; uint8_t prio, flags; } ObjPx; /* flags: 1 = opaco, 2 = semitransparente */

static const uint8_t OBJ_W[4][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}, {0, 0, 0, 0}};
static const uint8_t OBJ_H[4][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}, {0, 0, 0, 0}};

/* índice de cor do pixel (lx, ly) do sprite. No mapeamento 1D os tiles são sequenciais; no 2D a página tem 32 tiles por linha e a coluna dá a volta
 * dentro da linha. Em 256 cores e mapeamento 2D o bit 0 do tile é ignorado. A VRAM de sprites começa em 0x10000 também nos modos bitmap. */
static uint32_t obj_texel(const GBA *g, uint32_t tile, bool c256, bool one_d, int w, int lx, int ly) {
  int step = c256 ? 2 : 1;
  uint32_t t = tile & 1023, n;
  if (c256 && !one_d) t &= ~1u;
  if (one_d) n = t + (ly >> 3) * (w >> 3) * step + (lx >> 3) * step;
  else n = (((t >> 5) + (ly >> 3)) & 31) * 32 + (((t & 31) + (lx >> 3) * step) & 31);
  uint32_t a = 0x10000 + ((n * 32) & 0x7FFF);
  if (c256) return g->vram[a + (ly & 7) * 8 + (lx & 7)];
  uint8_t b = g->vram[a + (ly & 7) * 4 + ((lx & 7) >> 1)];
  return (lx & 1) ? b >> 4 : b & 15;
}

/* um pixel do sprite na camada de sprites. Um pixel transparente de um sprite de prioridade mais alta também rebaixa o número de prioridade do que já
 * estava ali (como o aparelho e o mGBA). */
static void obj_plot(const GBA *g, ObjPx *line, uint8_t *objwin, const uint8_t *owok, int x, uint32_t idx, int objmode, int prio, int palbank, bool c256) {
  if (x < 0 || x >= SCREEN_W) return;
  if (objmode == 2) {
    if (!owok || !owok[x]) return; /* a janela de OBJ só existe com o bit 15 ligado e fora das janelas 0 e 1, que têm precedência */
    if (idx) objwin[x] = 1;
    else if ((line[x].flags & 1) && prio < line[x].prio) { line[x].prio = prio; line[x].flags = 1; }
    return;
  }
  if (idx) {
    if (!(line[x].flags & 1) || prio < line[x].prio) {
      line[x].color = pal(g, 256 + (c256 ? idx : palbank * 16 + idx));
      line[x].prio = prio;
      line[x].flags = 1 | (objmode == 1 ? 2 : 0);
    }
  } else if ((line[x].flags & 1) && prio < line[x].prio) {
    line[x].prio = prio;
    line[x].flags = 1 | (objmode == 1 ? 2 : 0);
  }
}

static void objects(GBA *g, int y, ObjPx *line, uint8_t *objwin, const uint8_t *owok) {
  uint32_t dc = r16(g->io, 0), mo = r16(g->io, 0x4C);
  bool one_d = dc & 0x40, bitmap = (dc & 7) >= 3;
  int mosh = ((mo >> 8) & 15) + 1, mosv = ((mo >> 12) & 15) + 1;
  int budget = (dc & 0x20) ? 954 : 1210, last = 0; /* orçamento de ciclos da linha: cada entrada da OAM custa 2 e cada sprite que entra custa a sua largura */
  for (int i = 0; i < 128; i++) {
    uint32_t a0 = r16(g->oam, i * 8), a1 = r16(g->oam, i * 8 + 2), a2 = r16(g->oam, i * 8 + 4);
    bool affine = a0 & 0x100, dbl = affine && (a0 & 0x200);
    if (!affine && (a0 & 0x200)) continue;
    int shape = a0 >> 14, size = a1 >> 14, objmode = (a0 >> 10) & 3;
    int w = OBJ_W[shape][size], h = OBJ_H[shape][size], bw = w << dbl, bh = h << dbl;
    int sx = (int)((uint32_t)a1 << 23) >> 23, ry = a0 & 0xFF, cycles;
    if (affine) { cycles = 8 + bw * 2; if (sx < 0) cycles += sx; }
    else { cycles = w - 2; if (sx < 0) { if (sx + w < 0) continue; cycles += sx >> 1; } }
    if (ry >= 160 && ry + bh < 256) continue;
    if ((a1 & 0x1FF) >= 240 && (a1 & 0x1FF) + bw < 512) continue;
    int sy = ry; if (sy + bh > 256) sy -= 256;
    int endy = sy + bh;
    budget -= 2 * (i - last); last = i;
    if (budget <= 0) break;
    if (y < sy || y >= endy) continue;
    int ly = y;
    bool mos = a0 & 0x1000;
    if (mos && mosv > 1) { /* mosaico vertical do sprite: a linha de cima do bloco */
      ly = y - y % mosv;
      if (ly < sy && sy < 160) ly = sy;
      if (ly >= (endy & 0xFF)) ly = endy - 1;
    }
    bool c256 = a0 & 0x2000;
    int prio = (a2 >> 10) & 3, palbank = a2 >> 12;
    uint32_t tile = a2 & 0x3FF;
    if (bitmap && tile < 512) continue; /* nos modos bitmap os tiles de 0 a 511 pertencem ao bitmap: o sprite não aparece */
    int in_y = ly - ry;
    if (!affine) {
      if (ry + h - 256 >= 0) in_y += 256;
      if (a1 & 0x2000) in_y = h - in_y - 1;
      int ox = sx >= 0 ? sx : 0, cond = sx + w;
      if (mos && cond % mosh) cond += mosh - cond % mosh;
      if (cond > SCREEN_W) cond = SCREEN_W;
      bool hf = a1 & 0x1000;
      int in_x = ox - sx, xo = 1;
      if (hf) { in_x = w - in_x - 1; xo = -1; }
      for (; ox < cond; ox++, in_x += xo) {
        int lx = in_x;
        if (mos && mosh > 1) { lx = in_x - xo * (ox % mosh); if (lx < 0) lx = 0; else if (lx > w - 1) lx = w - 1; }
        obj_plot(g, line, objwin, owok, ox, obj_texel(g, tile, c256, one_d, w, lx, in_y), objmode, prio, palbank, c256);
      }
      budget -= cycles;
      continue;
    }
    /* sprite afim: a matriz tem 4 parâmetros de 16 bits espalhados pela OAM; as coordenadas da textura andam por PA e PC a cada pixel */
    uint32_t mo_ = ((a1 >> 9) & 31) * 32;
    int pa = s16(r16(g->oam, mo_ + 6)), pb = s16(r16(g->oam, mo_ + 14)), pc = s16(r16(g->oam, mo_ + 22)), pd = s16(r16(g->oam, mo_ + 30));
    if (in_y < 0) in_y += 256;
    int ox = sx >= 0 ? sx : 0, in_x = ox - sx, cond = sx + bw;
    if (cond > SCREEN_W) cond = SCREEN_W;
    int mh = 1;
    if (mos) { mh = mosh; if (cond != SCREEN_W && cond % mh) cond += mh - cond % mh; }
    int32_t xa = pa * (in_x - 1 - (bw >> 1)) + pb * (in_y - (bh >> 1)) + (w << 7);
    int32_t ya = pc * (in_x - 1 - (bw >> 1)) + pd * (in_y - (bh >> 1)) + (h << 7);
    /* pula os primeiros pixels que caem fora da textura (a mesma aproximação do mGBA: um salto pela divisão) */
    if (pa) {
      if ((xa >> 8) < 0) { int32_t d = (-xa - 1) / pa; xa += pa * d; ya += pc * d; ox += d; in_x += d; }
      else if ((xa >> 8) >= w) { int32_t d = ((w << 8) - xa) / pa; xa += pa * d; ya += pc * d; ox += d; in_x += d; }
    }
    if (pc) {
      if ((ya >> 8) < 0) { int32_t d = (-ya - 1) / pc; xa += pa * d; ya += pc * d; ox += d; in_x += d; }
      else if ((ya >> 8) >= h) { int32_t d = ((h << 8) - ya) / pc; xa += pa * d; ya += pc * d; ox += d; in_x += d; }
    }
    int lx = xa >> 8, lyy = ya >> 8;
    for (; ox >= 0 && ox < cond; ox++, in_x++) {
      xa += pa; ya += pc;
      if (mh <= 1 || ox % mh == 0) { lx = xa >> 8; lyy = ya >> 8; }
      if (lx < 0 || lx >= w || lyy < 0 || lyy >= h) { if (mh > 1) continue; break; }
      obj_plot(g, line, objwin, owok, ox, obj_texel(g, tile, c256, one_d, w, lx, lyy), objmode, prio, palbank, c256);
    }
    budget -= cycles;
  }
}

/* ---- janelas ---- */
/* Janela vertical: um trinco por janela (g->win_on), que liga na linha Y1 e desliga na linha Y2 (ppu_render_line e ppu_frame_end), como no mGBA; só o eixo horizontal é
 * uma comparação direta. Com WINxV estável o trinco dá "Y1 <= y < Y2" (e a volta pelo fim do quadro quando Y1 > Y2), mas uma troca no meio do quadro vale só quando a linha
 * Y1 ou Y2 novas chegam: a janela que já estava ligada segue ligada. */
static bool in_win(uint32_t h, bool on, int x) {
  int x1 = h >> 8, x2 = h & 0xFF;
  if (x2 > 240 || x1 > x2) x2 = x2 > 240 ? 240 : x2;
  bool ix = x1 <= x2 ? (x >= x1 && x < x2) : (x >= x1 || x < x2);
  return ix && on;
}

void ppu_render_line(GBA *g, int y) {
  for (int i = 0; i < 2; i++) {
    uint32_t v = r16(g->io, 0x44 + 2 * i);
    if (y == (int)(v >> 8)) g->win_on[i] = true;
    if (y == (int)(v & 0xFF)) g->win_on[i] = false;
  }
  uint32_t *dst = &g->fb[y * SCREEN_W];
  uint32_t dc = r16(g->io, 0);
  int mode = dc & 7;
  if (dc & 0x80) { for (int x = 0; x < SCREEN_W; x++) dst[x] = 0xFFFFFFFF; return; } /* branco forçado */
  if (g->skip_draw) { /* ninguém verá a linha: fica só o que o desenho deixa de estado para as seguintes (a ordem é a de baixo) */
    affine_step(g, dc);
    for (int b = 0; b < 4; b++) { if (g->bg_wait[b]) g->bg_wait[b]--; else if (g->bg_reen[b]) g->bg_reen[b]--; }
    return;
  }

  static uint32_t bgl[4][SCREEN_W];
  static ObjPx obj[SCREEN_W];
  static uint8_t objwin[SCREEN_W];
  bool bg_on[4] = {0};
  memset(obj, 0, sizeof obj);
  memset(objwin, 0, sizeof objwin);

  switch (mode) {
  case 0: for (int b = 0; b < 4; b++) if (bg_vis(g, b, dc)) { bg_on[b] = true; text_bg(g, b, y, bgl[b]); } break;
  case 1:
    for (int b = 0; b < 2; b++) if (bg_vis(g, b, dc)) { bg_on[b] = true; text_bg(g, b, y, bgl[b]); }
    if (bg_vis(g, 2, dc)) { bg_on[2] = true; affine_layer(g, 2, y, bgl[2], AFF_TILES); }
    break;
  case 2:
    for (int b = 2; b < 4; b++) if (bg_vis(g, b, dc)) { bg_on[b] = true; affine_layer(g, b, y, bgl[b], AFF_TILES); }
    break;
  default:
    if (bg_vis(g, 2, dc)) { bg_on[2] = true; affine_layer(g, 2, y, bgl[2], mode); }
    break;
  }
  uint32_t winin = r16(g->io, 0x48), winout = r16(g->io, 0x4A);
  uint32_t w0h = r16(g->io, 0x40), w1h = r16(g->io, 0x42);
  static uint8_t owok[SCREEN_W];
  if (dc & 0x8000)
    for (int x = 0; x < SCREEN_W; x++) owok[x] = !(((dc & 0x2000) && in_win(w0h, g->win_on[0], x)) || ((dc & 0x4000) && in_win(w1h, g->win_on[1], x)));
  if (dc & 0x1000) objects(g, y, obj, objwin, (dc & 0x8000) ? owok : NULL);
  affine_step(g, dc);
  for (int b = 0; b < 4; b++) { if (g->bg_wait[b]) g->bg_wait[b]--; else if (g->bg_reen[b]) g->bg_reen[b]--; }

  uint32_t bldcnt = r16(g->io, 0x50), eva = r16(g->io, 0x52) & 31, evb = (r16(g->io, 0x52) >> 8) & 31, evy = r16(g->io, 0x54) & 31;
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
      if ((dc & 0x2000) && in_win(w0h, g->win_on[0], x)) mask = winin & 0x3F;
      else if ((dc & 0x4000) && in_win(w1h, g->win_on[1], x)) mask = (winin >> 8) & 0x3F;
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
    if (eff == 1 && first && secnd && tl != 5) { /* o fundo de tela no topo não tem camada abaixo para misturar */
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

/* começo do VBlank: toda espera de fundo ligado acaba; e o que o trinco da janela vertical faz nas linhas 160 a 227, que não são desenhadas (Y2 ali desliga; Y1 ali liga para o quadro seguinte se vier depois de Y2) */
void ppu_frame_end(GBA *g) {
  for (int b = 0; b < 4; b++) g->bg_wait[b] = 0;
  for (int i = 0; i < 2; i++) {
    uint32_t v = r16(g->io, 0x44 + 2 * i), s = v >> 8, e = v & 0xFF;
    if (e >= 160 && e < 228) g->win_on[i] = false;
    if (s >= 160 && s < 228 && s > e) g->win_on[i] = true;
  }
}
