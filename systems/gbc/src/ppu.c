#include <string.h>

#include "gb.h"
#include "halfstep.h"

enum { LCDC = 0x40, STAT = 0x41, SCY = 0x42, SCX = 0x43, LY = 0x44, LYC = 0x45, BGP = 0x47, OBP0 = 0x48, OBP1 = 0x49, WY = 0x4A, WX = 0x4B };

static const uint32_t SHADE[4] = {0xFFFFFFFF, 0xFFAAAAAA, 0xFF555555, 0xFF000000};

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
  /* uma escrita no STAT chega ao vídeo 1 ponto (Color) ou 2 pontos (original) depois do ponto em que o motor está: o desenho que acaba nesse intervalo já acabou, com a
   * interrupção do modo 0 pedida pelo STAT de antes (testes m0enable e miscmstatirq do Gambatte). No Color em velocidade simples, desligar o bit do modo 0
   * demora um passo de máquina inteiro (4 pontos) para valer: ligar, a velocidade dupla e o original ficam como acima (disable_scx*_2 do Gambatte) */
  int late = g->cgb ? ((!g->dbl && (g->io[STAT] & 8) && !(v & 8)) ? 4 : 1) : 2;
  if ((g->io[LCDC] & 0x80) && g->ppu_phase == 1 && g->ppu_dot + late >= g->ppu_mode0_dot) end_draw(g);
  bool before = stat_line(g);
  g->io[STAT] = v & 0x78;
  if (!(g->io[LCDC] & 0x80) || g->cgb) return;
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
    g->ppu_dot = g->cgb && !g->dbl ? 3 : 5; /* no Color em velocidade simples o desenho começa 77 pontos depois da escrita, não 75 (frame0 e frame1 do Gambatte) */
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
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) g->fb[i] = g->cgb ? 0xFFFFFFFFu : SHADE[0];
  }
}

static inline int tile_pixel(const uint8_t *vram, int tile_addr, int row, int bit) {
  uint8_t lo = vram[tile_addr + row * 2], hi = vram[tile_addr + row * 2 + 1];
  return (((hi >> bit) & 1) << 1) | ((lo >> bit) & 1);
}

/* Cor RGB555 da paleta pal, índice c, com cada canal de 5 bits expandido para 8: (x << 3) | (x >> 2). */
static inline uint32_t rgb555(const uint8_t *pal, int p, int c) {
  unsigned v = pal[p * 8 + c * 2] | pal[p * 8 + c * 2 + 1] << 8, r = v & 31, gr = (v >> 5) & 31, b = (v >> 10) & 31;
  return 0xFF000000u | ((r << 3 | r >> 2) << 16) | ((gr << 3 | gr >> 2) << 8) | (b << 3 | b >> 2);
}

/* Pixel do fundo ou da janela em (px, py) do mapa. No Color o atributo vem do mesmo endereço no banco 1 da VRAM:
 * bits 0-2 paleta, 3 banco do tile, 5 espelha em X, 6 espelha em Y, 7 fundo na frente dos sprites. */
static inline void bg_pixel(const GB *g, int map, int px, int py, uint8_t lcdc, uint8_t *idx, uint8_t *attr) {
  int off = map + (py >> 3) * 32 + (px >> 3), row = py & 7, bit = 7 - (px & 7);
  uint8_t t = g->vram[off], at = g->cgb ? g->vram[0x2000 + off] : 0;
  int addr = ((lcdc & 0x10) ? t * 16 : 0x1000 + (int8_t)t * 16) + ((at & 8) ? 0x2000 : 0);
  if (at & 0x40) row = 7 - row;
  if (at & 0x20) bit = 7 - bit;
  *idx = tile_pixel(g->vram, addr, row, bit);
  *attr = at;
}

/* Pinta a linha ly com os registradores de vídeo `v` (FF40 em diante) e os sprites `oam`; `win` é a linha da janela. Devolve se a janela apareceu nela. */
static bool draw_line(const GB *g, const uint8_t *v, const uint8_t *oam, int ly, int win, uint32_t *out) {
  const uint8_t lcdc = v[0];
  bool shown = false;
  uint8_t bg[SCREEN_W], bg_attr[SCREEN_W];
  memset(bg, 0, sizeof bg);
  memset(bg_attr, 0, sizeof bg_attr);

  if ((lcdc & 1) || g->cgb) { /* no Color o bit 0 não apaga o fundo: só tira a prioridade dele sobre os sprites */
    int sy = (v[SCY - LCDC] + ly) & 255;
    int map = (lcdc & 8) ? 0x1C00 : 0x1800;
    for (int x = 0; x < SCREEN_W; x++) bg_pixel(g, map, (v[SCX - LCDC] + x) & 255, sy, lcdc, &bg[x], &bg_attr[x]);
    if ((lcdc & 0x20) && ly >= v[WY - LCDC] && v[WX - LCDC] <= 166) {
      int map_w = (lcdc & 0x40) ? 0x1C00 : 0x1800, wx = v[WX - LCDC] - 7;
      for (int x = wx < 0 ? 0 : wx; x < SCREEN_W; x++) bg_pixel(g, map_w, x - wx, win, lcdc, &bg[x], &bg_attr[x]);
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
    if (!g->cgb) /* Game Boy original: o menor X vence, e a ordem na OAM desempata. Color: só a ordem na OAM. */
      for (int i = 1; i < n; i++) { /* stable insertion sort */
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
        int idx = tile_pixel(g->vram, (g->cgb && (attr & 8) ? 0x2000 : 0) + tile * 16, row, (attr & 0x20) ? col : 7 - col);
        if (!idx) continue;
        obj_idx[x] = idx;
        obj_attr[x] = attr;
        break;
      }
    }
  }

  for (int x = 0; x < SCREEN_W; x++) {
    uint8_t oa = obj_attr[x];
    bool bg_wins = bg[x] && ((oa & 0x80) || (g->cgb && (bg_attr[x] & 0x80)));
    bool obj = obj_idx[x] && !(bg_wins && (!g->cgb || (lcdc & 1))); /* Color com o bit 0 desligado: sprites sempre na frente */
    if (g->cgb) out[x] = obj ? rgb555(g->objpal, oa & 7, obj_idx[x]) : rgb555(g->bgpal, bg_attr[x] & 7, bg[x]);
    else if (obj) out[x] = SHADE[(v[((oa & 0x10) ? OBP1 : OBP0) - LCDC] >> (obj_idx[x] * 2)) & 3];
    else out[x] = SHADE[(bgp >> (bg[x] * 2)) & 3];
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

/* O desenho acaba: a linha é pintada e começa o HBlank (STAT em 0, interrupção do modo 0, um bloco de HDMA). */
static void end_draw(GB *g) {
  bool before = stat_line(g);
  render_line(g);
  g->ppu_phase = 2;
  g->ppu_mode = 0;
  if (g->hdma_on) gb_hdma_block(g); /* uma transferência de HBlank leva um bloco de 16 bytes por linha */
  stat_edge(g, before);
}

/* SCX & 7 soma pontos ao desenho, mas o fim medido no aparelho (bateria do Gambatte) não segue a soma: com 4 e com 7 o desenho acaba um ponto antes, com 6 dois pontos antes, e com 0 a 3 e 5 vale a soma.
 * Tabela empírica, sem modelo do buscador por trás: ganha m0irq_m0stat_scx4_2 e os *_scx6/7_m3stat_ds_1 (Color 1.449 para 1.455) sem perder nenhum teste. */
static const int8_t scx_fim[8] = {0, 0, 0, 0, -1, 0, -2, -1};

/* Um passo de `dots` pontos (4 em velocidade normal, 2 em dupla). A linha tem 456 pontos: varredura de OAM até o 80, desenho por
 * 172 + 6 por sprite + (SCX & 7) e o resto em HBlank. Nas linhas 144 a 153 o modo é 1; a linha 153 mostra LY = 153 só pelos 8 primeiros
 * pontos e LY = 0 pelo resto, e a linha 0 começa depois dela. */
void ppu_tick(GB *g, int dots) {
  if (!(g->io[LCDC] & 0x80)) return;
  g->ppu_dot += dots;
  for (;;) {
    bool before;
    switch (g->ppu_phase) {
    case 0: /* varredura de OAM */
      if (g->ppu_dot < 80) return;
      before = stat_line(g);
      g->ppu_phase = 1;
      g->ppu_mode = 3;
      g->ppu_mode0_dot = 80 + 172 + line_sprites(g, g->ppu_ly) * 6 + (g->io[SCX] & 7) + scx_fim[g->io[SCX] & 7];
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
