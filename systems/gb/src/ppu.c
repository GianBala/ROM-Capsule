#include <string.h>

#include "gb.h"

enum { LCDC = 0x40, STAT = 0x41, SCY = 0x42, SCX = 0x43, LY = 0x44, LYC = 0x45, BGP = 0x47, OBP0 = 0x48, OBP1 = 0x49, WY = 0x4A, WX = 0x4B };

static const uint32_t SHADE[4] = {0xFFFFFFFF, 0xFFAAAAAA, 0xFF555555, 0xFF000000};

void ppu_stat_update(GB *g) {
  uint8_t stat = g->io[STAT];
  bool on = g->io[LCDC] & 0x80;
  bool line = on && (((g->io[LY] == g->io[LYC]) && (stat & 0x40)) || (g->ppu_mode == 0 && (stat & 0x08)) ||
                     (g->ppu_mode == 1 && (stat & 0x10)) || (g->ppu_mode == 2 && (stat & 0x20)));
  if (line && !g->stat_line) g->io[0x0F] |= 2;
  g->stat_line = line;
}

void ppu_lcdc_write(GB *g, uint8_t old, uint8_t v) {
  if ((old ^ v) & 0x80) {
    g->ppu_dot = 0;
    g->io[LY] = 0;
    g->win_line = 0;
    g->ppu_mode = (v & 0x80) ? 2 : 0;
    if (!(v & 0x80))
      for (int i = 0; i < SCREEN_W * SCREEN_H; i++) g->fb[i] = SHADE[0];
    ppu_stat_update(g);
  }
}

static inline int tile_pixel(const uint8_t *vram, int tile_addr, int row, int bit) {
  uint8_t lo = vram[tile_addr + row * 2], hi = vram[tile_addr + row * 2 + 1];
  return (((hi >> bit) & 1) << 1) | ((lo >> bit) & 1);
}

static void render_line(GB *g) {
  const uint8_t lcdc = g->io[LCDC], ly = g->io[LY];
  uint32_t *out = &g->fb[ly * SCREEN_W];
  uint8_t bg[SCREEN_W];
  memset(bg, 0, sizeof bg);

  if (lcdc & 1) {
    int sy = (g->io[SCY] + ly) & 255;
    int map = (lcdc & 8) ? 0x1C00 : 0x1800;
    for (int x = 0; x < SCREEN_W; x++) {
      int sx = (g->io[SCX] + x) & 255;
      uint8_t t = g->vram[map + (sy >> 3) * 32 + (sx >> 3)];
      int addr = (lcdc & 0x10) ? t * 16 : 0x1000 + (int8_t)t * 16;
      bg[x] = tile_pixel(g->vram, addr, sy & 7, 7 - (sx & 7));
    }
    if ((lcdc & 0x20) && ly >= g->io[WY] && g->io[WX] <= 166) {
      int map_w = (lcdc & 0x40) ? 0x1C00 : 0x1800, wx = g->io[WX] - 7;
      for (int x = wx < 0 ? 0 : wx; x < SCREEN_W; x++) {
        int px = x - wx;
        uint8_t t = g->vram[map_w + (g->win_line >> 3) * 32 + (px >> 3)];
        int addr = (lcdc & 0x10) ? t * 16 : 0x1000 + (int8_t)t * 16;
        bg[x] = tile_pixel(g->vram, addr, g->win_line & 7, 7 - (px & 7));
      }
      g->win_line++;
    }
  }

  uint8_t bgp = g->io[BGP];
  uint8_t obj_idx[SCREEN_W], obj_attr[SCREEN_W];
  memset(obj_idx, 0, sizeof obj_idx);
  if (lcdc & 2) {
    int h = (lcdc & 4) ? 16 : 8, n = 0, sel[10];
    for (int i = 0; i < 40 && n < 10; i++) {
      int y = g->oam[i * 4] - 16;
      if (ly >= y && ly < y + h) sel[n++] = i;
    }
    for (int i = 1; i < n; i++) { /* stable insertion sort: lower X wins, then lower OAM index */
      int s = sel[i], j = i - 1;
      while (j >= 0 && g->oam[sel[j] * 4 + 1] > g->oam[s * 4 + 1]) { sel[j + 1] = sel[j]; j--; }
      sel[j + 1] = s;
    }
    for (int x = 0; x < SCREEN_W; x++) {
      for (int k = 0; k < n; k++) {
        const uint8_t *o = &g->oam[sel[k] * 4];
        int ox = o[1] - 8, col = x - ox;
        if (col < 0 || col > 7) continue;
        uint8_t attr = o[3];
        int row = ly - (o[0] - 16), tile = o[2];
        if (attr & 0x40) row = h - 1 - row;
        if (h == 16) { tile = (tile & 0xFE) + (row >= 8); row &= 7; }
        int idx = tile_pixel(g->vram, tile * 16, row, (attr & 0x20) ? col : 7 - col);
        if (!idx) continue;
        obj_idx[x] = idx;
        obj_attr[x] = attr;
        break;
      }
    }
  }

  for (int x = 0; x < SCREEN_W; x++) {
    uint32_t c;
    if (obj_idx[x] && !((obj_attr[x] & 0x80) && bg[x])) {
      uint8_t pal = g->io[(obj_attr[x] & 0x10) ? OBP1 : OBP0];
      c = SHADE[(pal >> (obj_idx[x] * 2)) & 3];
    } else {
      c = SHADE[(bgp >> (bg[x] * 2)) & 3];
    }
    out[x] = c;
  }
}

void ppu_tick(GB *g) {
  if (!(g->io[LCDC] & 0x80)) return;
  g->ppu_dot += 4;
  uint8_t *ly = &g->io[LY];
  if (*ly < 144) {
    if (g->ppu_dot == 80) g->ppu_mode = 3;
    else if (g->ppu_dot == 252) {
      render_line(g);
      g->ppu_mode = 0;
      ppu_stat_update(g);
    }
  }
  if (g->ppu_dot >= 456) {
    g->ppu_dot = 0;
    if (++*ly == 144) {
      g->ppu_mode = 1;
      g->io[0x0F] |= 1;
      g->frame_ready = true;
    } else if (*ly == 154) {
      *ly = 0;
      g->win_line = 0;
      g->ppu_mode = 2;
    } else if (*ly < 144) {
      g->ppu_mode = 2;
    }
    ppu_stat_update(g);
  }
}
