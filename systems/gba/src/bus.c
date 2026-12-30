#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compat.h"
#include <unistd.h>

#include "gba.h"
#include "romsrc.h"
#include "savefile.h"

static inline uint32_t le16(const uint8_t *p) { return p[0] | p[1] << 8; }
static inline uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static inline void put16(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }
static inline void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static inline uint32_t io16(const GBA *g, uint32_t off) { return le16(&g->io[off]); }
static inline uint32_t io32(const GBA *g, uint32_t off) { return le32(&g->io[off]); }
static inline uint32_t vram_off(uint32_t a) { uint32_t o = a & 0x1FFFF; return o >= 0x18000 ? o - 0x8000 : o; }
/* nos modos de bitmap (3 a 5) o primeiro quarto do espelho da VRAM (0x18000 a 0x1BFFF) não responde: lê zero e ignora escritas */
static inline bool vram_hole(const GBA *g, uint32_t a) { return (g->io[0] & 7) >= 3 && (a & 0x1C000) == 0x18000; }

void gba_raise_irq(GBA *g, uint16_t bits) {
  uint32_t f = io16(g, 0x202) | bits;
  g->io[0x202] = f;
  g->io[0x203] = f >> 8;
}

/* ---------------- ROM ---------------- */
static bool gpio_on(const GBA *g, uint32_t o) { return g->has_rtc && o >= 0xC4 && o < 0xCA && (g->rtc_gpio[2] & 1); }
static uint32_t rom8(GBA *g, uint32_t o) {
  if (gpio_on(g, o)) return (rtc_gpio_read16(g, o & ~1u) >> ((o & 1) * 8)) & 0xFF;
  return o < g->rom_size ? g->rom[o] : ((o >> 1) >> ((o & 1) * 8)) & 0xFF;
}
static uint32_t rom16(GBA *g, uint32_t o) {
  if (gpio_on(g, o)) return rtc_gpio_read16(g, o);
  return o + 1 < g->rom_size ? le16(&g->rom[o]) : (o >> 1) & 0xFFFF;
}

/* ---------------- ciclos ---------------- */
/* Esperas por região (o byte alto do endereço): valores do aparelho, com a ROM e a SRAM vindo do WAITCNT. */
void waits_reset(GBA *g) {
  static const uint8_t n16[16] = {0, 0, 2, 0, 0, 0, 0, 0, 4, 4, 4, 4, 4, 4, 4, 0}, n32[16] = {0, 0, 5, 0, 0, 1, 1, 0, 7, 7, 9, 9, 13, 13, 9, 0};
  static const uint8_t s16[16] = {0, 0, 2, 0, 0, 0, 0, 0, 2, 2, 4, 4, 8, 8, 4, 0}, s32[16] = {0, 0, 5, 0, 0, 1, 1, 0, 5, 5, 9, 9, 17, 17, 9, 0};
  memcpy(g->ws_n16, n16, 16); memcpy(g->ws_n32, n32, 16); memcpy(g->ws_s16, s16, 16); memcpy(g->ws_s32, s32, 16);
}
static void update_waits(GBA *g) {
  static const int ntab[4] = {4, 3, 2, 8}, stab[3][2] = {{2, 1}, {4, 1}, {8, 1}};
  uint32_t w = io16(g, 0x204);
  for (int r = 14; r <= 15; r++) { /* SRAM e o espelho: barramento de 8 bits, e a CPU faz um acesso só qualquer que seja o tamanho (como o mGBA mede) */
    g->ws_n16[r] = g->ws_s16[r] = ntab[w & 3];
    g->ws_n32[r] = g->ws_s32[r] = ntab[w & 3];
  }
  for (int k = 0; k < 3; k++) { /* regiões 8-9, A-B e C-D (espera 0, 1 e 2 da ROM) */
    int n = ntab[(w >> (k == 0 ? 2 : k == 1 ? 5 : 8)) & 3], s = stab[k][(w >> (k == 0 ? 4 : k == 1 ? 7 : 10)) & 1];
    for (int r = 8 + 2 * k; r <= 9 + 2 * k; r++) {
      g->ws_n16[r] = n; g->ws_s16[r] = s;
      g->ws_n32[r] = n + 1 + s; g->ws_s32[r] = 2 * s + 1;
    }
  }
  g->prefetch = w & 0x4000;
}

/* Custo de um acesso avulso (o DMA): 1 ciclo mais a espera N ou S da região. */
int bus_cost(GBA *g, uint32_t a, int bytes, bool seq) {
  uint32_t r = a >> 24;
  if (r >= 16) return 1;
  return 1 + (bytes == 4 ? (seq ? g->ws_s32[r] : g->ws_n32[r]) : (seq ? g->ws_s16[r] : g->ws_n16[r]));
}

/* ---------------- registradores de I/O ---------------- */
static uint32_t open_bus(GBA *g);

/* Leitura dos registradores de E/S: cada meia palavra é lida do que foi gravado (IO_REG, só os bits que o aparelho devolve), vale zero (IO_ZERO) ou devolve o que estava no barramento (IO_OPEN: registradores só de escrita e endereços sem registrador).
 * As máscaras vieram do teste diferencial de registradores (docs/analise-referencias-2026-10-18/gba/iomask_*.c): grava 0xFFFF, lê de volta. Os de leitura dinâmica têm máscara 0xFFFF e o seu próprio tratamento. */
enum { IO_OPEN, IO_ZERO, IO_REG };
#define K(o, k) [(o) >> 1] = (k)
static const uint8_t IO_KIND[0x200] = {
  K(0x000, IO_REG), K(0x004, IO_REG), K(0x006, IO_REG), K(0x008, IO_REG), K(0x00A, IO_REG), K(0x00C, IO_REG), K(0x00E, IO_REG), K(0x048, IO_REG),
  K(0x04A, IO_REG), K(0x050, IO_REG), K(0x052, IO_REG), K(0x060, IO_REG), K(0x062, IO_REG), K(0x064, IO_REG), K(0x066, IO_ZERO), K(0x068, IO_REG),
  K(0x06A, IO_ZERO), K(0x06C, IO_REG), K(0x06E, IO_ZERO), K(0x070, IO_REG), K(0x072, IO_REG), K(0x074, IO_REG), K(0x076, IO_ZERO), K(0x078, IO_REG),
  K(0x07A, IO_ZERO), K(0x07C, IO_REG), K(0x07E, IO_ZERO), K(0x080, IO_REG), K(0x082, IO_REG), K(0x084, IO_REG), K(0x086, IO_ZERO), K(0x088, IO_REG),
  K(0x08A, IO_ZERO), K(0x08C, IO_REG), K(0x090, IO_REG), K(0x092, IO_REG), K(0x094, IO_REG), K(0x096, IO_REG), K(0x098, IO_REG), K(0x09A, IO_REG),
  K(0x09C, IO_REG), K(0x09E, IO_REG), K(0x0B8, IO_ZERO), K(0x0BA, IO_REG), K(0x0C4, IO_ZERO), K(0x0C6, IO_REG), K(0x0D0, IO_ZERO), K(0x0D2, IO_REG),
  K(0x0DC, IO_ZERO), K(0x0DE, IO_REG), K(0x100, IO_REG), K(0x102, IO_REG), K(0x104, IO_REG), K(0x106, IO_REG), K(0x108, IO_REG), K(0x10A, IO_REG),
  K(0x10C, IO_REG), K(0x10E, IO_REG), K(0x120, IO_REG), K(0x122, IO_REG), K(0x124, IO_REG), K(0x126, IO_REG), K(0x128, IO_REG), K(0x12A, IO_REG),
  K(0x130, IO_REG), K(0x132, IO_REG), K(0x134, IO_REG), K(0x136, IO_ZERO), K(0x140, IO_REG), K(0x142, IO_ZERO), K(0x150, IO_REG), K(0x152, IO_REG),
  K(0x154, IO_REG), K(0x156, IO_REG), K(0x158, IO_REG), K(0x15A, IO_ZERO), K(0x200, IO_REG), K(0x202, IO_REG), K(0x204, IO_REG), K(0x206, IO_ZERO),
  K(0x208, IO_REG), K(0x300, IO_REG), K(0x302, IO_ZERO)
};
#undef K
static const uint16_t IO_RMASK[0x200] = {
  [0x000 >> 1] = 0xFFF7, [0x004 >> 1] = 0xFFFF, [0x006 >> 1] = 0xFFFF, [0x008 >> 1] = 0xDFFF, [0x00A >> 1] = 0xDFFF, [0x00C >> 1] = 0xFFFF, [0x00E >>
  1] = 0xFFFF, [0x048 >> 1] = 0x3F3F, [0x04A >> 1] = 0x3F3F, [0x050 >> 1] = 0x3FFF, [0x052 >> 1] = 0x1F1F, [0x060 >> 1] = 0x007F, [0x062 >> 1] =
  0xFFC0, [0x064 >> 1] = 0x4000, [0x068 >> 1] = 0xFFC0, [0x06C >> 1] = 0x4000, [0x070 >> 1] = 0x00E0, [0x072 >> 1] = 0xE000, [0x074 >> 1] = 0x4000,
  [0x078 >> 1] = 0xFF00, [0x07C >> 1] = 0x40FF, [0x080 >> 1] = 0xFF77, [0x082 >> 1] = 0x770F, [0x084 >> 1] = 0x00FF, [0x088 >> 1] = 0xC3FE, [0x08C >>
  1] = 0x0000, [0x090 >> 1] = 0xFFFF, [0x092 >> 1] = 0xFFFF, [0x094 >> 1] = 0xFFFF, [0x096 >> 1] = 0xFFFF, [0x098 >> 1] = 0xFFFF, [0x09A >> 1] =
  0xFFFF, [0x09C >> 1] = 0xFFFF, [0x09E >> 1] = 0xFFFF, [0x0BA >> 1] = 0xF7E0, [0x0C6 >> 1] = 0xF7E0, [0x0D2 >> 1] = 0xF7E0, [0x0DE >> 1] = 0xFFE0,
  [0x100 >> 1] = 0xFFFF, [0x102 >> 1] = 0x00C7, [0x104 >> 1] = 0xFFFF, [0x106 >> 1] = 0x00C7, [0x108 >> 1] = 0xFFFF, [0x10A >> 1] = 0x00C7, [0x10C >>
  1] = 0xFFFF, [0x10E >> 1] = 0x00C7, [0x120 >> 1] = 0xFFFF, [0x122 >> 1] = 0xFFFF, [0x124 >> 1] = 0xFFFF, [0x126 >> 1] = 0xFFFF, [0x128 >> 1] =
  0xFFFF, [0x12A >> 1] = 0xFFFF, [0x130 >> 1] = 0xFFFF, [0x132 >> 1] = 0xC3FF, [0x134 >> 1] = 0xFFFF, [0x140 >> 1] = 0x0000, [0x150 >> 1] = 0x0000,
  [0x152 >> 1] = 0x0000, [0x154 >> 1] = 0x0000, [0x156 >> 1] = 0x0000, [0x158 >> 1] = 0x0000, [0x200 >> 1] = 0xFFFF, [0x202 >> 1] = 0xFFFF, [0x204 >>
  1] = 0x5FFF, [0x208 >> 1] = 0x0001, [0x300 >> 1] = 0x0001
};

/* Ler o contador devolve o valor de 2 ciclos antes (um temporizador de prescaler 1 recém-ligado lê reload - 2); os encadeados não têm esse atraso. */
static uint32_t timer_read(GBA *g, int t) {
  static const int shift[4] = {0, 6, 8, 10};
  uint32_t c = io16(g, 0x102 + 4 * t), v = g->timer[t].counter;
  if (!(c & 0x80) || ((c & 4) && t > 0)) return v;
  int s = shift[c & 3], back = s == 0 ? 2 : g->timer[t].acc <= 1 ? 1 : 0; /* passos do prescaler nos últimos 2 ciclos */
  return (v - (uint32_t)back) & 0xFFFF;
}

static uint8_t io_r8_reg(GBA *g, uint32_t off) {
  if (off >= 0x60 && off < 0xA8) return apu_read8(g, off);
  switch (off) {
  case 0x04: {
    uint8_t v = g->io[4] & 0x38;
    if (g->vcount >= 160 && g->vcount <= 226) v |= 1;
    if (g->ppu_cycle >= HDRAW_CYCLES) v |= 2;
    if (g->vcount == g->io[5]) v |= 4;
    return v;
  }
  case 0x06: return g->vcount;
  case 0x07: return 0;
  case 0x128: return sio_read_cnt(g);
  case 0x130: return ~g->keys & 0xFF;
  case 0x131: return (~g->keys >> 8) & 0x03;
  case 0x100: case 0x104: case 0x108: case 0x10C: return timer_read(g, (off - 0x100) >> 2) & 0xFF;
  case 0x101: case 0x105: case 0x109: case 0x10D: return timer_read(g, (off - 0x100) >> 2) >> 8;
  default: break;
  }
  if (off >= 0xB0 && off < 0xE0) { /* DMA: endereços e contagem só de escrita */
    uint32_t r = (off - 0xB0) % 12;
    if (r < 10) return 0;
  }
  return g->io[off];
}

static uint8_t io_r8(GBA *g, uint32_t off) {
  switch (IO_KIND[off >> 1]) {
  case IO_OPEN: return (open_bus(g) >> ((off & 3) * 8)) & 0xFF;
  case IO_ZERO: return 0;
  default: return io_r8_reg(g, off) & (IO_RMASK[off >> 1] >> ((off & 1) * 8));
  }
}

static void dma_run(GBA *g, int ch);

static void dma_enable(GBA *g, int ch) {
  Dma *d = &g->dma[ch];
  uint32_t base = 0xB0 + 12 * ch, ctrl = io16(g, base + 10);
  uint32_t align = (ctrl & (1 << 10)) ? ~3u : ~1u;
  d->src = io32(g, base) & (ch == 0 ? 0x07FFFFFE : 0x0FFFFFFE) & align;
  d->dst = io32(g, base + 4) & (ch == 3 ? 0x0FFFFFFE : 0x07FFFFFE) & align;
  uint32_t n = io16(g, base + 8) & (ch == 3 ? 0xFFFF : 0x3FFF);
  d->count = n ? n : (ch == 3 ? 0x10000 : 0x4000);
  d->active = true;
  if (((ctrl >> 12) & 3) == 0) dma_run(g, ch);
}

/* os contadores internos X e Y do ponto de referência são independentes: escrever em BGnX recarrega só o X e em BGnY só o Y (o outro guarda o que as linhas já desenhadas somaram) */
static void ref_load(GBA *g, int bg, bool y) {
  int32_t *r = y ? &g->ref_y[bg] : &g->ref_x[bg];
  *r = (int32_t)(io32(g, (bg ? 0x38 : 0x28) + (y ? 4 : 0)) << 4) >> 4;
}

static void io_w8(GBA *g, uint32_t off, uint8_t v) {
  if (off >= 0x60 && off < 0xA8) { apu_write8(g, off, v); return; }
  switch (off) {
  case 0x04: g->io[4] = v & 0x38; return;
  case 0x05: g->io[5] = v; return;
  case 0x06: case 0x07: case 0x130: case 0x131: return;
  case 0x202: g->io[0x202] &= ~v; return;
  case 0x203: g->io[0x203] &= ~v; return;
  case 0x204: g->io[off] = v; update_waits(g); return;
  case 0x205: g->io[off] = v & 0x7F; update_waits(g); return;
  case 0x301: g->io[off] = v; g->halted = true; return; /* HALTCNT: parar a CPU até uma interrupção */
  default: break;
  }
  if (off >= 0xB0 && off < 0xE0) {
    uint32_t r = (off - 0xB0) % 12, ch = (off - 0xB0) / 12;
    if (r == 11) { /* byte alto do controle: bit 15 liga o canal */
      bool was = g->io[off] & 0x80;
      g->io[off] = v;
      if (v & 0x80) { if (!was) dma_enable(g, ch); }
      else g->dma[ch].active = false;
      return;
    }
    g->io[off] = v;
    return;
  }
  if (off >= 0x100 && off < 0x110) {
    int t = (off - 0x100) >> 2, r = (off - 0x100) & 3;
    if (r < 2) { g->io[off] = v; g->timer[t].reload = io16(g, 0x100 + 4 * t); return; }
    if (r == 2) {
      static const int shift[4] = {0, 6, 8, 10};
      uint8_t old = g->io[off];
      g->io[off] = v;
      /* o prescaler acompanha o relógio da máquina: os passos caem em múltiplos do divisor, sejam quais forem o instante em que o temporizador foi ligado */
      if ((v & 0x80) && !(old & 0x80)) { g->timer[t].counter = g->timer[t].reload; g->timer[t].acc = (int)(g->cycles & ((1u << shift[v & 3]) - 1)); }
      else if ((v & 0x80) && ((v ^ old) & 3)) g->timer[t].acc = (int)(g->cycles & ((1u << shift[v & 3]) - 1));
      return;
    }
    g->io[off] = v;
    return;
  }
  uint8_t old = g->io[off];
  g->io[off] = v;
  if (off == 1) ppu_dispcnt_hi(g, old, v);
  if ((off >= 0x28 && off < 0x30) || (off >= 0x38 && off < 0x40)) ref_load(g, off >= 0x38, off & 4);
  if (off == 0x133) gba_set_keys(g, g->keys); /* KEYCNT: só depois do byte alto, senão a metade gravada dispara uma interrupção que o hardware não dispara */
}

/* ---------------- barramento ---------------- */

/* O que um endereço sem nada devolve: a última coisa que o processador buscou (a pré-busca), como no aparelho e no mGBA. Em ARM é a palavra em pc + 8;
 * em Thumb depende da região do código (as duas metades em pc + 4 e pc + 2). */
static uint32_t code_word(GBA *g, uint32_t a) {
  int r = a >> 24;
  return r == 2 || r == 3 || r == 5 || r == 6 || r == 7 || (r >= 8 && r <= 13) ? bus_read32(g, a & ~3u) : 0xDEADBEEFu;
}
static uint32_t open_bus(GBA *g) {
  uint32_t pc = g->pc;
  if (g->in_dma || pc == g->dma_bus_pc) return g->dma_bus; /* durante o DMA, e na instrução logo depois da que o disparou, vale o último dado transferido */
  if (!(g->cpsr & F_T)) return code_word(g, pc + 8);
  uint32_t n1 = (code_word(g, (pc + 4) & ~3u) >> (((pc + 4) & 2) * 8)) & 0xFFFF, n0 = (code_word(g, (pc + 2) & ~3u) >> (((pc + 2) & 2) * 8)) & 0xFFFF;
  switch (pc >> 24) {
  case 0: case 7: return n1 << 16 | n0;
  case 3: return (pc & 2) ? n1 << 16 | n0 : n1 | n0 << 16;
  default: return n1 | n1 << 16;
  }
}

/* Além dos 0x400 bytes de registradores a E/S lê zero, menos o controle de memória interno em 0x04xx0800, que vale 0x0D000020 e se repete a cada 64 KB. */
static uint32_t io_beyond8(uint32_t a) { return (a & 0xFFFC) == 0x0800 ? (0x0D000020u >> ((a & 3) * 8)) & 0xFF : 0; }

uint32_t bus_read8(GBA *g, uint32_t a) {
  switch (a >> 24) {
  case 0: return a < 0x4000 ? (g->pc < 0x4000 ? g->bios[a] : (g->bios_open >> ((a & 3) * 8)) & 0xFF) : (open_bus(g) >> ((a & 3) * 8)) & 0xFF;
  case 2: return g->ewram[a & 0x3FFFF];
  case 3: return g->iwram[a & 0x7FFF];
  case 4: return (a & 0xFFFFFF) < 0x400 ? io_r8(g, a & 0x3FF) : io_beyond8(a);
  case 5: return g->pal[a & 0x3FF];
  case 6: return vram_hole(g, a) ? 0 : g->vram[vram_off(a)];
  case 7: return g->oam[a & 0x3FF];
  case 8: case 9: case 10: case 11: case 12: case 13: return rom8(g, a & 0x1FFFFFF);
  case 14: case 15: return save_read8(g, a);
  default: return (open_bus(g) >> ((a & 3) * 8)) & 0xFF;
  }
}

uint32_t bus_read16(GBA *g, uint32_t a) {
  a &= ~1u;
  switch (a >> 24) {
  case 0: return a < 0x4000 ? (g->pc < 0x4000 ? le16(&g->bios[a]) : (g->bios_open >> ((a & 2) * 8)) & 0xFFFF) : (open_bus(g) >> ((a & 2) * 8)) & 0xFFFF;
  case 2: return le16(&g->ewram[a & 0x3FFFF]);
  case 3: return le16(&g->iwram[a & 0x7FFF]);
  case 4: return (a & 0xFFFFFF) < 0x400 ? (uint32_t)(io_r8(g, a & 0x3FF) | io_r8(g, (a & 0x3FF) + 1) << 8) : io_beyond8(a) | io_beyond8(a + 1) << 8;
  case 5: return le16(&g->pal[a & 0x3FF]);
  case 6: return vram_hole(g, a) ? 0 : le16(&g->vram[vram_off(a)]);
  case 7: return le16(&g->oam[a & 0x3FF]);
  case 8: case 9: case 10: case 11: case 12: case 13: return rom16(g, a & 0x1FFFFFF);
  case 14: case 15: return save_read8(g, a) * 0x0101u;
  default: return (open_bus(g) >> ((a & 2) * 8)) & 0xFFFF;
  }
}

uint32_t bus_read32(GBA *g, uint32_t a) {
  a &= ~3u;
  switch (a >> 24) {
  case 0: return a < 0x4000 ? (g->pc < 0x4000 ? le32(&g->bios[a]) : g->bios_open) : open_bus(g);
  case 2: return le32(&g->ewram[a & 0x3FFFF]);
  case 3: return le32(&g->iwram[a & 0x7FFF]);
  case 4: { uint32_t o = a & 0x3FF; return (a & 0xFFFFFF) < 0x400 ? io_r8(g, o) | io_r8(g, o + 1) << 8 | io_r8(g, o + 2) << 16 | (uint32_t)io_r8(g, o + 3) << 24 : io_beyond8(a) | io_beyond8(a + 1) << 8 | io_beyond8(a + 2) << 16 | (uint32_t)io_beyond8(a + 3) << 24; }
  case 5: return le32(&g->pal[a & 0x3FF]);
  case 6: return vram_hole(g, a) ? 0 : le32(&g->vram[vram_off(a)]);
  case 7: return le32(&g->oam[a & 0x3FF]);
  case 8: case 9: case 10: case 11: case 12: case 13: { uint32_t o = a & 0x1FFFFFF; return rom16(g, o) | rom16(g, o + 2) << 16; }
  case 14: case 15: return save_read8(g, a) * 0x01010101u;
  default: return open_bus(g);
  }
}

static inline void sio_hook(GBA *g, uint32_t off, int n) { if (off < 0x136 && off + (uint32_t)n > 0x120) sio_written(g); }

static inline bool obj_vram(const GBA *g, uint32_t o) { return o >= ((g->io[0] & 7) >= 3 ? 0x14000u : 0x10000u); }

void bus_write8(GBA *g, uint32_t a, uint8_t v) {
  switch (a >> 24) {
  case 2: g->ewram[a & 0x3FFFF] = v; break;
  case 3: g->iwram[a & 0x7FFF] = v; break;
  case 4: if ((a & 0xFFFFFF) < 0x400) { io_w8(g, a & 0x3FF, v); sio_hook(g, a & 0x3FF, 1); } break;
  case 5: put16(&g->pal[a & 0x3FE], v * 0x0101u); break;                                  /* o byte vale para os dois lados */
  case 6: { uint32_t o = vram_off(a); if (!vram_hole(g, a) && !obj_vram(g, o)) put16(&g->vram[o & ~1u], v * 0x0101u); break; } /* na área de sprites é ignorado */
  case 7: break;                                                                          /* OAM não aceita bytes */
  case 8: case 9: case 10: case 11: case 12: case 13: if (g->has_rtc && (a & 0x1FFFFFF) >= 0xC4 && (a & 0x1FFFFFF) < 0xCA && !(a & 1)) rtc_gpio_write16(g, a & 0x1FFFFFE, v); break;
  case 14: case 15: save_write8(g, a, v); break;
  default: break;
  }
}

void bus_write16(GBA *g, uint32_t a, uint16_t v) {
  uint32_t orig = a;
  a &= ~1u;
  switch (a >> 24) {
  case 2: put16(&g->ewram[a & 0x3FFFF], v); break;
  case 3: put16(&g->iwram[a & 0x7FFF], v); break;
  case 4: if ((a & 0xFFFFFF) < 0x400) { io_w8(g, a & 0x3FF, v); io_w8(g, (a & 0x3FF) + 1, v >> 8); sio_hook(g, a & 0x3FF, 2); } break;
  case 5: put16(&g->pal[a & 0x3FF], v); break;
  case 6: if (!vram_hole(g, a)) put16(&g->vram[vram_off(a)], v); break;
  case 7: put16(&g->oam[a & 0x3FF], v); break;
  case 8: case 9: case 10: case 11: case 12: case 13: if (g->has_rtc && (a & 0x1FFFFFF) >= 0xC4 && (a & 0x1FFFFFF) < 0xCA) rtc_gpio_write16(g, a & 0x1FFFFFF, v); break;
  case 14: case 15: save_write8(g, orig, v >> ((orig & 1) * 8)); break;
  default: break;
  }
}

void bus_write32(GBA *g, uint32_t a, uint32_t v) {
  uint32_t orig = a;
  a &= ~3u;
  switch (a >> 24) {
  case 2: put32(&g->ewram[a & 0x3FFFF], v); break;
  case 3: put32(&g->iwram[a & 0x7FFF], v); break;
  case 4:
    if ((a & 0xFFFFFF) < 0x400) { uint32_t o = a & 0x3FF; for (int i = 0; i < 4; i++) io_w8(g, o + i, v >> (8 * i)); sio_hook(g, o, 4); }
    break;
  case 5: put32(&g->pal[a & 0x3FF], v); break;
  case 6: if (!vram_hole(g, a)) put32(&g->vram[vram_off(a)], v); break;
  case 7: put32(&g->oam[a & 0x3FF], v); break;
  case 8: case 9: case 10: case 11: case 12: case 13:
    if (g->has_rtc && (a & 0x1FFFFFF) >= 0xC4 && (a & 0x1FFFFFF) < 0xCA) { rtc_gpio_write16(g, a & 0x1FFFFFF, v); if ((a & 0x1FFFFFF) + 2 < 0xCA) rtc_gpio_write16(g, (a & 0x1FFFFFF) + 2, v >> 16); }
    break;
  case 14: case 15: save_write8(g, orig, v >> ((orig & 3) * 8)); break;
  default: break;
  }
}

/* ---------------- DMA ---------------- */
static void dma_run(GBA *g, int ch) {
  Dma *d = &g->dma[ch];
  uint32_t base = 0xB0 + 12 * ch, ctrl = io16(g, base + 10);
  int dstc = (ctrl >> 5) & 3, srcc = (ctrl >> 7) & 3, timing = (ctrl >> 12) & 3;
  bool word = ctrl & (1 << 10), repeat = ctrl & (1 << 9);
  uint32_t n = d->count;
  bool sound = timing == 3 && (ch == 1 || ch == 2);
  if (sound) { n = 4; word = true; dstc = 2; }
  int unit = word ? 4 : 2;
  int cost = 0;
  g->in_dma = true;
  for (uint32_t i = 0; i < n; i++) {
    if (d->src >= 0x02000000) { /* abaixo disso (BIOS, endereços sem nada) não há leitura: vale o último dado */
      d->latch = word ? bus_read32(g, d->src) : bus_read16(g, d->src) * 0x10001u;
    }
    if (word) bus_write32(g, d->dst, d->latch);
    else bus_write16(g, d->dst, d->latch >> (8 * (d->dst & 2)));
    g->dma_bus = d->latch;
    cost += bus_cost(g, d->src, unit, i > 0) + bus_cost(g, d->dst, unit, i > 0);
    uint32_t sr = d->src >> 24;
    int soff = sr >= 8 && sr <= 13 ? unit : srcc == 0 || srcc == 3 ? unit : srcc == 1 ? -unit : 0; /* uma fonte na ROM sempre avança */
    d->src += (uint32_t)soff;
    d->dst += (uint32_t)(dstc == 0 || dstc == 3 ? unit : dstc == 1 ? -unit : 0);
  }
  g->in_dma = false;
  g->dma_bus_pc = g->pc + (g->cpsr & F_T ? 2 : 4);
  if (n && ((d->src - unit) >> 24 < 8 || (d->dst - unit) >> 24 < 8)) cost += 2; /* o canal leva mais 2 ciclos para soltar o barramento, salvo entre ROM e SRAM */
  g->extra_cycles += cost;
  if (ctrl & (1 << 14)) gba_raise_irq(g, IRQ_DMA0 << ch);
  if (repeat && timing != 0) {
    if (!sound) {
      uint32_t c = io16(g, base + 8) & (ch == 3 ? 0xFFFF : 0x3FFF);
      d->count = c ? c : (ch == 3 ? 0x10000 : 0x4000);
    }
    if (dstc == 3) d->dst = io32(g, base + 4) & (ch == 3 ? 0x0FFFFFFE : 0x07FFFFFE) & (word ? ~3u : ~1u);
  } else {
    g->io[base + 11] &= 0x7F; /* sem repetição: o canal se desliga */
    d->active = false;
  }
}

void dma_trigger(GBA *g, int timing) {
  for (int ch = 0; ch < 4; ch++)
    if (g->dma[ch].active && (int)((io16(g, 0xB0 + 12 * ch + 10) >> 12) & 3) == timing) dma_run(g, ch);
}

void dma_sound(GBA *g, int fifo) { /* o FIFO pediu mais amostras: canal 1 ou 2 com destino no registrador do FIFO */
  for (int ch = 1; ch <= 2; ch++) {
    uint32_t base = 0xB0 + 12 * ch;
    if (g->dma[ch].active && ((io16(g, base + 10) >> 12) & 3) == 3 && (io32(g, base + 4) & 0x0FFFFFFF) == 0x040000A0u + 4u * fifo) dma_run(g, ch);
  }
}

/* ---------------- temporizadores ---------------- */
static void timer_overflow(GBA *g, int t) {
  g->timer[t].counter = g->timer[t].reload;
  if (io16(g, 0x102 + 4 * t) & 0x40) gba_raise_irq(g, IRQ_TIMER0 << t);
  if (t < 2) apu_timer_overflow(g, t);
  if (t < 3) {
    uint32_t c = io16(g, 0x102 + 4 * (t + 1));
    if ((c & 0x84) == 0x84 && ++g->timer[t + 1].counter == 0) timer_overflow(g, t + 1);
  }
}

/* Devolve quantos dos ciclos o som já andou. Os temporizadores 0 e 1 dão o ritmo das amostras da música, e um passo pode ser longo (512 ciclos com a CPU parada, contra
 * 1.254 de uma amostra): o som anda até o instante do estouro antes de trocar de amostra. Trocá-la no começo do passo a adianta um tanto diferente a cada vez,
 * e o tremor se ouve como chiado. */
static int timers_step(GBA *g, int cycles) {
  int heard = 0;
  static const int shift[4] = {0, 6, 8, 10};
  for (int t = 0; t < 4; t++) {
    uint32_t c = io16(g, 0x102 + 4 * t);
    if (!(c & 0x80) || ((c & 4) && t > 0)) continue;
    Timer *tm = &g->timer[t];
    int s = shift[c & 3];
    tm->acc += cycles;
    uint32_t ticks = tm->acc >> s;
    tm->acc &= (1 << s) - 1;
    while (ticks) {
      uint32_t room = 0x10000 - tm->counter;
      if (ticks < room) { tm->counter += ticks; break; }
      ticks -= room;
      int at = cycles - (int)((ticks << s) + (uint32_t)tm->acc);
      if (t < 2 && at > heard) { apu_step(g, at - heard); heard = at; }
      timer_overflow(g, t);
    }
  }
  return heard;
}

/* ---------------- relógio da máquina ---------------- */
/* Na linha em desenho o vídeo lê a VRAM em encaixes fixos de 32 ciclos e a CPU espera um encaixe livre. Aqui, quais encaixes cada fundo usa: tiles de 4 e 8 bits (modos de texto), afins A2 e A3, bitmap B. */
enum { VS_A2 = 0x100, VS_A3 = 0x200, VS_B = 0x400 };
static unsigned stall_mask(const GBA *g) {
  uint32_t d = io16(g, 0);
  if (d & 0x80) return 0;
  unsigned m = 0;
  int mode = d & 7;
  for (int bg = 0; bg < 4; bg++) {
    if (!(d & (0x100u << bg))) continue;
    bool c256 = io16(g, 8 + 2 * bg) & 0x80;
    if (mode == 0 || (mode == 1 && bg < 2)) m |= (c256 ? 0x010u : 0x011u) << bg;
    else if (mode == 1 && bg == 2) m |= VS_A2;
    else if (mode == 2 && bg == 2) m |= VS_A2;
    else if (mode == 2 && bg == 3) m |= VS_A3;
    else if (mode >= 3 && mode <= 5 && bg == 2) m |= VS_B;
  }
  return m;
}

void gba_advance(GBA *g, int cycles) {
  g->cycles += (uint64_t)cycles;
  if (g->sio_nolink_end && g->cycles >= g->sio_nolink_end) sio_nolink_done(g);
  apu_step(g, cycles - timers_step(g, cycles));
  g->ppu_cycle += cycles;
  for (;;) {
    if (g->ppu_cycle >= HDRAW_CYCLES && !(g->flags_hblank)) {
      g->flags_hblank = true;
      g->vstall_mask = 0;
      if (g->vcount < 160) { ppu_render_line(g, g->vcount); dma_trigger(g, 2); }
      if (g->io[4] & 0x10) gba_raise_irq(g, IRQ_HBLANK);
    } else if (g->ppu_cycle >= LINE_CYCLES) {
      g->ppu_cycle -= LINE_CYCLES;
      g->flags_hblank = false;
      if (++g->vcount == 228) g->vcount = 0;
      if (g->vcount < 160) g->vstall_mask = stall_mask(g);
      if (g->vcount == 0) for (int b = 0; b < 2; b++) { ref_load(g, b, false); ref_load(g, b, true); }
      if (g->vcount == 160) {
        ppu_frame_end(g);
        if (g->io[4] & 0x08) gba_raise_irq(g, IRQ_VBLANK);
        dma_trigger(g, 1);
        g->frame_ready = true;
      }
      if ((g->io[4] & 0x20) && g->vcount == g->io[5]) gba_raise_irq(g, IRQ_VCOUNT);
    } else break;
  }
}

/* A BIOS de verdade roda cada chamada em modo System com o bit I de quem chamou, então uma interrupção (o cabo, um temporizador, o VBlank) entra no meio de uma
 * descompressão. Aqui a chamada roda inteira de uma vez, mas o custo das longas (BIOS_BUSY_MIN ciclos ou mais) corre depois, em fatias de BIOS_SLICE ciclos,
 * com a CPU parada no retorno dela: se uma interrupção chegar, ela entra, e o resto do custo volta quando o tratador devolve a CPU ao mesmo ponto. O tratador
 * pode fazer outra chamada longa: a interrompida fica guardada embaixo dela e continua depois (gastar o resto dela na hora deixava até 54 mil ciclos sem atender
 * a ninguém; o cabo entrega uma palavra a cada 18.600, uma se perdia e a batalha caía com "Link error"). O total de
 * ciclos não muda; só deixa de haver um quadro inteiro sem atender a ninguém (o Ruby/Sapphire/Emerald acusam "Link error" por LAG_MASTER quando o cabo
 * fica um quadro sem transferir, e a troca entrando na sala era uma dessas). */
#define BIOS_SLICE 32
#define BIOS_BUSY_MIN 1024

static bool bios_waiting(const GBA *g) { /* a CPU está parada no retorno da chamada longa de dentro */
  if (!g->bios_n) return false;
  const BiosCall *b = &g->bios_call[g->bios_n - 1];
  return g->pc == b->pc && g->cpsr == b->cpsr && g->r[13] == b->sp;
}

static void bios_begin(GBA *g, int cost) {
  if (g->bios_n == BIOS_NEST) { /* tantas assim só se tratadores não voltaram ao ponto interrompido: a mais velha sai e gasta o resto já, sem perder tempo */
    g->extra_cycles += g->bios_call[0].left;
    memmove(g->bios_call, g->bios_call + 1, (BIOS_NEST - 1) * sizeof g->bios_call[0]);
    g->bios_n--;
  }
  g->bios_call[g->bios_n++] = (BiosCall){cost, g->pc, g->cpsr, g->r[13]};
}

void gba_run_frame(GBA *g) {
  g->frame_ready = false;
  while (!g->frame_ready) {
    if (g->link.enabled && sio_link_step(g)) return; /* esperando o outro jogo (cabo link) */
    int c;
    if (g->halted) {
      uint32_t ie = io16(g, 0x200), flags = io16(g, 0x202);
      if (ie & flags) { g->halted = false; continue; }
      int dist = (g->flags_hblank ? LINE_CYCLES : HDRAW_CYCLES) - g->ppu_cycle;
      c = dist < 1 ? 1 : dist > 512 ? 512 : dist;
    } else if (bios_waiting(g) && !cpu_irq_pending(g)) {
      /* ainda dentro de uma chamada da BIOS: o tempo corre em fatias, e uma interrupção que chegar entra entre elas */
      BiosCall *b = &g->bios_call[g->bios_n - 1];
      c = b->left < BIOS_SLICE ? b->left : BIOS_SLICE;
      b->left -= c;
      if (!b->left) g->bios_n--;
    } else {
      c = cpu_step(g);
      int bios = g->bios_extra;
      g->bios_extra = 0;
      if (bios >= BIOS_BUSY_MIN) { /* uma chamada longa acabou de rodar: o custo dela corre depois desta instrução, com as interrupções liberadas */
        g->extra_cycles -= bios;
        bios_begin(g, bios);
      }
    }
    c += g->extra_cycles;
    g->extra_cycles = 0;
    gba_advance(g, c);
  }
  if (g->link.lan) sio_frame_end(g);
}

void gba_set_keys(GBA *g, uint16_t pressed) {
  g->keys = pressed & 0x3FF;
  uint32_t cnt = io16(g, 0x132);
  if (!(cnt & 0x4000)) return;
  uint32_t sel = cnt & 0x3FF;
  bool hit = (cnt & 0x8000) ? (sel && (g->keys & sel) == sel) : (g->keys & sel) != 0;
  if (hit) gba_raise_irq(g, IRQ_KEYPAD);
}

/* ---------------- ROM e saves ---------------- */
/* Trava o save com flock() num arquivo ao lado (<save>.lock): duas janelas com o mesmo save gravariam uma por cima da outra e o progresso
 * de uma se perderia. false só quando outra janela já tem a trava; qualquer outro erro (pasta sem permissão...) abre sem trava. */
static bool save_lock(GBA *g) {
  g->lock_fd = -1;
  char lp[sizeof g->sav_path + 8];
  snprintf(lp, sizeof lp, "%s.lock", g->sav_path);
  int fd = open(lp, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
  if (fd < 0) { savefile_lock_failed(g->warn, sizeof g->warn, g->sav_path, errno); return true; }
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
    int e = errno; bool busy = e == EWOULDBLOCK;
    close(fd);
    if (busy) {
      g->lock_busy = true;
      fprintf(stderr, "%s: outra janela deste jogo já está usando este save; feche-a ou abra esta com --perfil 2\n", g->sav_path);
    }
    if (!busy) savefile_lock_failed(g->warn, sizeof g->warn, g->sav_path, e);
    return !busy;
  }
  g->lock_fd = fd;
  return true;
}

/* Um save de tamanho que este jogo não usa vai ser regravado com o tamanho certo: antes disso o original é copiado para <save>.orig; se nem a cópia é possível, o jogo roda sem gravar
 * (sem caminho, o save não vai para o disco e o arquivo original fica como está). */
static void save_odd_size(GBA *g, long got, size_t want) {
  char copy[1100];
  if (savefile_keep_copy(g->sav_path, copy, sizeof copy)) {
    savefile_warn_addf(g->warn, sizeof g->warn, "O arquivo de save %s tem %ld bytes, mas este jogo usa %zu.\n\nUma cópia do original foi guardada em %s. O jogo usa o que couber e o arquivo será regravado com o tamanho certo quando o jogo salvar.", g->sav_path, got, want, copy);
  } else {
    savefile_warn_addf(g->warn, sizeof g->warn, "O arquivo de save %s tem %ld bytes, mas este jogo usa %zu, e não foi possível guardar uma cópia dele.\n\nPara não perder o original, o jogo roda sem gravar: o progresso desta sessão não será salvo.", g->sav_path, got, want);
    g->sav_path[0] = 0;
  }
  fprintf(stderr, "%s\n", g->warn);
}

/* Erro de carga: vai para o terminal e, em português e com o motivo, para o aviso que a casca mostra ao usuário (a carga volta false). */
static void fail(GBA *g, const char *msg, const char *why, const char *path) {
  fprintf(stderr, "error: %s: %s\n", msg, path);
  snprintf(g->warn, sizeof g->warn, "Não foi possível abrir %s.\n\n%s", path, why);
}

bool gba_load(GBA *g, const char *rom_path, const char *sav_path) { return gba_load_at(g, rom_path, 0, 0, sav_path); }

bool gba_load_at(GBA *g, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path) {
  memset(g, 0, sizeof *g);
  g->lock_fd = -1;
  long n;
  FILE *f = rom_open_at(rom_path, rom_offset, rom_size, &n); /* o arquivo inteiro, ou a faixa dele onde o executável embutiu a ROM */
  if (!f) { fail(g, "cannot open ROM", "O arquivo não existe ou não pode ser lido.", rom_path); return false; }
  if (n < 0xC0 || n > (32 << 20)) { fclose(f); fail(g, "not a Game Boy Advance ROM", "O arquivo não parece uma ROM de Game Boy Advance (uma ROM tem de 192 bytes a 32 MB).", rom_path); return false; }
  g->rom = malloc(n);
  if (!g->rom) { fclose(f); fail(g, "out of memory", "Memória insuficiente para carregar a ROM.", rom_path); return false; }
  if (fread(g->rom, 1, n, f) != (size_t)n) { fclose(f); fail(g, "short read", "Não foi possível ler o arquivo inteiro.", rom_path); gba_free(g); return false; }
  fclose(f);
  g->rom_size = n;
  g->save_type = save_detect(g->rom, g->rom_size);
  if (g->save_type == SAVE_EEPROM) { fail(g, "this ROM uses an EEPROM save, which is not supported yet", "Esta ROM usa save em EEPROM, que este motor ainda não suporta (os cinco jogos de Pokémon do Game Boy Advance usam Flash).", rom_path); gba_free(g); return false; }
  g->save_size = g->save_type == SAVE_SRAM ? 0x8000 : g->save_type == SAVE_FLASH64 ? 0x10000 : g->save_type == SAVE_FLASH128 ? 0x20000 : 0;
  if (g->save_size) {
    g->save = malloc(g->save_size);
    if (!g->save) { fail(g, "out of memory", "Memória insuficiente para o save.", rom_path); gba_free(g); return false; }
    memset(g->save, 0xFF, g->save_size);
    snprintf(g->sav_path, sizeof g->sav_path, "%s", sav_path);
    if (!save_lock(g)) { gba_free(g); return false; }
    FILE *s = fopen(g->sav_path, "rb");
    if (s) {
      long sz = savefile_size(s);
      if (sz > 0 && (size_t)sz != g->save_size) save_odd_size(g, sz, g->save_size);
      size_t got = fread(g->save, 1, g->save_size, s);
      (void)got;
      fclose(s);
    }
  }
  for (size_t o = 0; o + 11 <= g->rom_size && !g->has_rtc; o += 4) /* a biblioteca do relógio deixa a assinatura SIIRTC_V001 na ROM */
    if (g->rom[o] == 'S' && !memcmp(g->rom + o, "SIIRTC_V001", 11)) g->has_rtc = true;
  rtc_reset(g);
  rtc_scan_game(g);
  cpu_reset(g);
  bios_init(g);
  apu_reset(g);
  g->io[0x21] = g->io[0x27] = g->io[0x31] = g->io[0x37] = 0x01; /* BG2PA/PD e BG3PA/PD = 0x100: como o BIOS deixa; sem isso os fundos afins do FireRed e do LeafGreen ficam vazios */
  g->io[0x130] = 0xFF;
  g->io[0] = 0x80; /* DISPCNT: o BIOS entrega a tela em branco forçado */
  g->io[0x300] = 1; /* POSTFLG */
  g->io[0x135] = 0x80; /* RCNT = 0x8000 */
  waits_reset(g);
  update_waits(g);
  return true;
}

/* Erro ao gravar o save: vai para o terminal e, uma vez por falha seguida (até uma gravação dar certo), para o aviso que a casca mostra ao usuário. */
static void save_write_failed(GBA *g, const char *path, int err) {
  fprintf(stderr, "error: cannot write save: %s: %s\n", path, strerror(err));
  if (g->save_failed) return;
  g->save_failed = true;
  snprintf(g->warn, sizeof g->warn, "Não foi possível gravar o save em %s (%s).\n\nO jogo continua e o programa tenta de novo; se você fechar agora, o progresso desde o último save será perdido. Confira o espaço em disco e as permissões da pasta.", path, strerror(err));
}

/* Grava num arquivo temporário e troca pelo save com rename(): uma queda no meio da gravação não pode deixar um arquivo pela metade. */
void gba_save(GBA *g) {
  if (!g->save || !g->save_dirty) return;
  if (!g->sav_path[0]) { g->save_dirty = false; return; } /* o save original de tamanho inesperado não pôde ser copiado: esta sessão não grava */
  char tmp[sizeof g->sav_path + 8];
  snprintf(tmp, sizeof tmp, "%s.tmp", g->sav_path);
  FILE *f = fopen(tmp, "wb");
  if (!f) { save_write_failed(g, tmp, errno); return; }
  bool ok = fwrite(g->save, 1, g->save_size, f) == g->save_size;
  ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
  ok = fclose(f) == 0 && ok;
  if (!ok || rename(tmp, g->sav_path) != 0) { int e = errno; remove(tmp); save_write_failed(g, g->sav_path, e); return; }
  g->save_dirty = false;
  g->save_failed = false;
}

void gba_free(GBA *g) {
  gba_save(g);
  free(g->rom);
  free(g->save);
  g->rom = g->save = NULL;
  if (g->lock_fd > 0) close(g->lock_fd); /* 0 é o estado de uma máquina que nunca foi carregada */
  g->lock_fd = -1;
}
