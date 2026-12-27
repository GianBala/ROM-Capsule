#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "gb.h"
#include "halfstep.h"

enum { LCDC = 0x40, STAT = 0x41, SCY = 0x42, SCX = 0x43, LY = 0x44, LYC = 0x45, BGP = 0x47, OBP0 = 0x48, OBP1 = 0x49, WY = 0x4A, WX = 0x4B };

static const uint32_t SHADE[4] = {0xFFFFFFFF, 0xFFAAAAAA, 0xFF555555, 0xFF000000};

/* Cores do jogo (GAME_DMG_PAL): o Color pintava um jogo de Game Boy original com três paletas de 4 cores, uma para o fundo e uma para cada paleta de sprites; o tom 0 a 3 que o jogo
 * escolhe pelo BGP/OBP0/OBP1 vira a cor da paleta. Sem GAME_DMG_PAL, os tons de cinza do aparelho. */
void ppu_palette_init(GB *g) {
  for (int p = 0; p < 3; p++) for (int i = 0; i < 4; i++) g->shade[p][i] = SHADE[i];
#ifdef GAME_DMG_PAL
  unsigned c[12];
  if (!getenv("POKE_DMG_GRAY") && sscanf(GAME_DMG_PAL, "%x,%x,%x,%x %x,%x,%x,%x %x,%x,%x,%x", &c[0], &c[1], &c[2], &c[3], &c[4], &c[5], &c[6], &c[7], &c[8], &c[9], &c[10], &c[11]) == 12)
    for (int i = 0; i < 12; i++) {
      unsigned r = c[i] & 31, gr = (c[i] >> 5) & 31, b = (c[i] >> 10) & 31; /* RGB555: cada canal de 5 bits vira 8, (x << 3) | (x >> 2) */
      g->shade[i / 4][i % 4] = 0xFF000000u | ((r << 3 | r >> 2) << 16) | ((gr << 3 | gr >> 2) << 8) | (b << 3 | b >> 2);
    }
#endif
}

/* Linha de interrupção do STAT: sobe quando uma das fontes habilitadas passa a valer, e só uma subida pede a interrupção (uma fonte que já
 * mantinha a linha alta bloqueia as outras). O bit de coincidência do LYC é guardado, não calculado na hora: ele muda um passo depois do modo. */
static bool stat_line(const GB *g) {
  uint8_t stat = g->io[STAT];
  return (g->lyc_flag && (stat & 0x40)) || (g->ppu_mode == 0 && (stat & 0x08)) || (g->ppu_mode == 1 && (stat & 0x10)) ||
         (g->ppu_mode == 2 && (stat & 0x20));
}

static inline void stat_edge(GB *g, bool before) {
  if (!before && stat_line(g)) g->io[0x0F] |= 2;
}

/* Escrever no STAT. No Game Boy original a escrita liga por um ciclo todas as fontes: se a linha estava baixa e o vídeo está em HBlank, VBlank
 * ou coincidindo, sai uma interrupção. */
static void end_draw(GB *g);
void ppu_stat_write(GB *g, uint8_t v) {
  /* uma escrita no STAT chega ao vídeo 2 pontos depois do ponto em que o motor está: o desenho que acaba nesse intervalo já acabou, com a interrupção do modo 0 pedida
   * pelo STAT de antes (testes m0enable e miscmstatirq do Gambatte) */
  if ((g->io[LCDC] & 0x80) && g->ppu_phase == 1 && g->ppu_dot + 2 >= g->ppu_mode0_dot) end_draw(g);
  bool before = stat_line(g);
  g->io[STAT] = v & 0x78;
  if (!(g->io[LCDC] & 0x80)) return;
  if (!before && (g->ppu_phase >= 2 || g->lyc_flag)) g->io[0x0F] |= 2;
}

void ppu_lyc_write(GB *g, uint8_t v) {
  bool before = stat_line(g);
  g->io[LYC] = v;
  if (g->io[LCDC] & 0x80) {
    g->lyc_flag = v == g->io[LY];
    stat_edge(g, before);
  }
}

/* Ligar a tela começa a linha 0 sem a varredura de OAM: o STAT mostra o modo 0 até o desenho começar, 75 pontos depois da escrita. */
void ppu_lcdc_write(GB *g, uint8_t old, uint8_t v) {
  if (!(old & 0x80) && (v & 0x80)) {
    bool before = stat_line(g);
    g->ppu_ly = 0;
    g->io[LY] = 0;
    g->ppu_phase = 0;
    g->ppu_dot = 3; /* o desenho começa 77 pontos depois da escrita, não 75 (frame0 e frame1 do Gambatte) */
    g->win_line = 0;
    g->ppu_mode = 0;
    g->lyc_flag = g->io[LYC] == 0;
    stat_edge(g, before);
  } else if ((old & 0x80) && !(v & 0x80)) {
    g->ppu_phase = 2;
    g->ppu_mode = 0;
    g->ppu_ly = 0;
    g->io[LY] = 0;
    g->win_line = 0;
    if (g->half) half_reset(g->half); /* a janela mostra a tela apagada, e não a última do meio do caminho */
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) g->fb[i] = g->shade[0][0];
  }
}

static inline int tile_pixel(const uint8_t *vram, int tile_addr, int row, int bit) {
  uint8_t lo = vram[tile_addr + row * 2], hi = vram[tile_addr + row * 2 + 1];
  return (((hi >> bit) & 1) << 1) | ((lo >> bit) & 1);
}

/* Pinta a linha ly com os registradores de vídeo `v` (FF40 em diante) e os sprites `oam`; `win` é a linha da janela. Devolve se a janela apareceu nela. */
static bool draw_line(const GB *g, const uint8_t *v, const uint8_t *oam, int ly, int win, uint32_t *out) {
  const uint8_t lcdc = v[0];
  bool shown = false;
  uint8_t bg[SCREEN_W];
  memset(bg, 0, sizeof bg);

  if (lcdc & 1) {
    int sy = (v[SCY - LCDC] + ly) & 255;
    int map = (lcdc & 8) ? 0x1C00 : 0x1800;
    for (int x = 0; x < SCREEN_W; x++) {
      int sx = (v[SCX - LCDC] + x) & 255;
      uint8_t t = g->vram[map + (sy >> 3) * 32 + (sx >> 3)];
      int addr = (lcdc & 0x10) ? t * 16 : 0x1000 + (int8_t)t * 16;
      bg[x] = tile_pixel(g->vram, addr, sy & 7, 7 - (sx & 7));
    }
    if ((lcdc & 0x20) && ly >= v[WY - LCDC] && v[WX - LCDC] <= 166) {
      int map_w = (lcdc & 0x40) ? 0x1C00 : 0x1800, wx = v[WX - LCDC] - 7;
      for (int x = wx < 0 ? 0 : wx; x < SCREEN_W; x++) {
        int px = x - wx;
        uint8_t t = g->vram[map_w + (win >> 3) * 32 + (px >> 3)];
        int addr = (lcdc & 0x10) ? t * 16 : 0x1000 + (int8_t)t * 16;
        bg[x] = tile_pixel(g->vram, addr, win & 7, 7 - (px & 7));
      }
      shown = true;
    }
  }

  uint8_t bgp = v[BGP - LCDC];
  uint8_t obj_idx[SCREEN_W], obj_attr[SCREEN_W];
  memset(obj_idx, 0, sizeof obj_idx);
  if (lcdc & 2) {
    int h = (lcdc & 4) ? 16 : 8, n = 0, sel[10];
    for (int i = 0; i < 40 && n < 10; i++) {
      int y = oam[i * 4] - 16;
      if (ly >= y && ly < y + h) sel[n++] = i;
    }
    for (int i = 1; i < n; i++) { /* stable insertion sort: lower X wins, then lower OAM index */
      int s = sel[i], j = i - 1;
      while (j >= 0 && oam[sel[j] * 4 + 1] > oam[s * 4 + 1]) { sel[j + 1] = sel[j]; j--; }
      sel[j + 1] = s;
    }
    for (int x = 0; x < SCREEN_W; x++) {
      for (int k = 0; k < n; k++) {
        const uint8_t *o = &oam[sel[k] * 4];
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
      uint8_t pal = v[((obj_attr[x] & 0x10) ? OBP1 : OBP0) - LCDC];
      c = g->shade[(obj_attr[x] & 0x10) ? 2 : 1][(pal >> (obj_idx[x] * 2)) & 3];
    } else {
      c = g->shade[0][(bgp >> (bg[x] * 2)) & 3];
    }
    out[x] = c;
  }
  return shown;
}

static void draw_again(void *g, const uint8_t *v, const uint8_t *oam, int ly, int win, uint32_t *out) { draw_line(g, v, oam, ly, win, out); }

static void render_line(GB *g) {
  int ly = g->io[LY];
  if (g->half) half_line(g->half, ly, g->io, g->win_line);
  if (draw_line(g, &g->io[LCDC], g->oam, ly, g->win_line, &g->fb[ly * SCREEN_W])) g->win_line++;
}

/* Sprites da linha (no máximo 10): cada um acrescenta 6 pontos ao desenho. */
static int line_sprites(const GB *g, int ly) {
  int h = (g->io[LCDC] & 4) ? 16 : 8, n = 0;
  for (int i = 0; i < 40 && n < 10; i++) {
    int y = g->oam[i * 4] - 16;
    if (ly >= y && ly < y + h) n++;
  }
  return n;
}

/* O desenho acaba: a linha é pintada e começa o HBlank (STAT em 0 e a interrupção do modo 0). */
static void end_draw(GB *g) {
  bool before = stat_line(g);
  render_line(g);
  g->ppu_phase = 2;
  g->ppu_mode = 0;
  stat_edge(g, before);
}

/* Um passo de 4 pontos (um ciclo de máquina). A linha tem 456 pontos: varredura de OAM até o 80, desenho por
 * 172 + 6 por sprite + (SCX & 7) e o resto em HBlank. Nas linhas 144 a 153 o modo é 1; a linha 153 mostra LY = 153 só pelos 8 primeiros
 * pontos e LY = 0 pelo resto, e a linha 0 começa depois dela. */
void ppu_tick(GB *g) {
  if (!(g->io[LCDC] & 0x80)) return;
  g->ppu_dot += 4;
  for (;;) {
    bool before;
    switch (g->ppu_phase) {
    case 0: /* varredura de OAM */
      if (g->ppu_dot < 80) return;
      before = stat_line(g);
      g->ppu_phase = 1;
      g->ppu_mode = 3;
      g->ppu_mode0_dot = 80 + 172 + line_sprites(g, g->ppu_ly) * 6 + (g->io[SCX] & 7);
      stat_edge(g, before);
      break;
    case 1: /* desenho */
      if (g->ppu_dot < g->ppu_mode0_dot) return;
      end_draw(g);
      break;
    case 2: /* HBlank */
      if (g->ppu_dot < 456) return;
      g->ppu_dot -= 456;
      before = stat_line(g);
      g->ppu_ly++;
      g->io[LY] = g->ppu_ly;
      if (g->ppu_ly < 144) {
        g->ppu_phase = 0;
        g->ppu_mode = 2;
      } else {
        g->ppu_phase = 3;
        g->ppu_mode = 1;
        g->frame_ready = true;
        if (g->half) half_frame(g->half, g->oam, g->fb, draw_again, g);
        if (!before && (g->io[STAT] & 0x20)) g->io[0x0F] |= 2; /* o VBlank também dispara a fonte de OAM do STAT, se habilitada */
        g->io[0x0F] |= 1;
      }
      stat_edge(g, before);
      before = stat_line(g);
      g->lyc_flag = g->io[LYC] == g->io[LY];
      stat_edge(g, before);
      break;
    default: { /* VBlank */
      int len = g->ppu_ly == 153 ? 8 : g->ppu_ly == 154 ? 448 : 456;
      if (g->ppu_dot < len) return;
      g->ppu_dot -= len;
      before = stat_line(g);
      g->ppu_ly++;
      if (g->ppu_ly == 155) {
        g->ppu_ly = 0;
        g->win_line = 0;
        g->ppu_phase = 0;
        g->ppu_mode = 2;
      }
      g->io[LY] = g->ppu_ly == 154 ? 0 : g->ppu_ly;
      g->lyc_flag = g->io[LYC] == g->io[LY];
      stat_edge(g, before);
      break;
    }
    }
  }
}
