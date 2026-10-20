#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

#include "gba.h"

static inline uint32_t le16(const uint8_t *p) { return p[0] | p[1] << 8; }
static inline uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static inline void put16(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }
static inline void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static inline uint32_t io16(const GBA *g, uint32_t off) { return le16(&g->io[off]); }
static inline uint32_t io32(const GBA *g, uint32_t off) { return le32(&g->io[off]); }
static inline uint32_t vram_off(uint32_t a) { uint32_t o = a & 0x1FFFF; return o >= 0x18000 ? o - 0x8000 : o; }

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
static void update_waits(GBA *g) {
  static const int ntab[4] = {4, 3, 2, 8};
  uint32_t w = io16(g, 0x204);
  g->wait_n[3] = ntab[w & 3];
  g->wait_n[0] = ntab[(w >> 2) & 3]; g->wait_s[0] = (w & 0x10) ? 1 : 2;
  g->wait_n[1] = ntab[(w >> 5) & 3]; g->wait_s[1] = (w & 0x80) ? 1 : 4;
  g->wait_n[2] = ntab[(w >> 8) & 3]; g->wait_s[2] = (w & 0x400) ? 1 : 8;
  g->prefetch = w & 0x4000;
}

int bus_cost(GBA *g, uint32_t a, int bytes, bool seq) {
  switch (a >> 24) {
  case 2: return bytes == 4 ? 6 : 3;
  case 5: case 6: return bytes == 4 ? 2 : 1;
  case 8: case 9: case 10: case 11: case 12: case 13: {
    int r = ((a >> 24) - 8) >> 1;
    int n = g->wait_n[r], s = g->wait_s[r];
    if (g->prefetch && seq) return bytes == 4 ? 2 : 1; /* o buffer de pré-busca esconde a espera nos acessos em sequência */
    if (bytes == 4) return (seq ? 1 + s : 1 + n) + 1 + s;
    return seq ? 1 + s : 1 + n;
  }
  case 14: case 15: return 1 + g->wait_n[3];
  default: return 1;
  }
}

/* ---------------- registradores de I/O ---------------- */
static uint8_t io_r8(GBA *g, uint32_t off) {
  if (off >= 0x60 && off < 0xA8) return apu_read8(g, off);
  switch (off) {
  case 0x04: {
    uint8_t v = g->io[4] & 0x38;
    if (g->vcount >= 160 && g->vcount <= 226) v |= 1;
    if (g->ppu_cycle >= 960) v |= 2;
    if (g->vcount == g->io[5]) v |= 4;
    return v;
  }
  case 0x06: return g->vcount;
  case 0x07: return 0;
  case 0x128: return sio_read_cnt(g);
  case 0x130: return ~g->keys & 0xFF;
  case 0x131: return (~g->keys >> 8) & 0x03;
  case 0x100: case 0x104: case 0x108: case 0x10C: return g->timer[(off - 0x100) >> 2].counter & 0xFF;
  case 0x101: case 0x105: case 0x109: case 0x10D: return g->timer[(off - 0x100) >> 2].counter >> 8;
  default: break;
  }
  if (off >= 0xB0 && off < 0xE0) { /* DMA: endereços e contagem só de escrita */
    uint32_t r = (off - 0xB0) % 12;
    if (r < 10) return 0;
  }
  return g->io[off];
}

static void dma_run(GBA *g, int ch);

static void dma_enable(GBA *g, int ch) {
  Dma *d = &g->dma[ch];
  uint32_t base = 0xB0 + 12 * ch, ctrl = io16(g, base + 10);
  d->src = io32(g, base) & (ch == 0 ? 0x07FFFFFF : 0x0FFFFFFF);
  d->dst = io32(g, base + 4) & (ch == 3 ? 0x0FFFFFFF : 0x07FFFFFF);
  uint32_t n = io16(g, base + 8) & (ch == 3 ? 0xFFFF : 0x3FFF);
  d->count = n ? n : (ch == 3 ? 0x10000 : 0x4000);
  d->active = true;
  if (((ctrl >> 12) & 3) == 0) dma_run(g, ch);
}

static void ref_update(GBA *g, int bg) {
  uint32_t base = bg ? 0x38 : 0x28;
  g->ref_x[bg] = (int32_t)(io32(g, base) << 4) >> 4;
  g->ref_y[bg] = (int32_t)(io32(g, base + 4) << 4) >> 4;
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
      bool was = g->io[off] & 0x80;
      g->io[off] = v;
      if ((v & 0x80) && !was) { g->timer[t].counter = g->timer[t].reload; g->timer[t].acc = 0; }
      return;
    }
    g->io[off] = v;
    return;
  }
  g->io[off] = v;
  if ((off >= 0x28 && off < 0x30) || (off >= 0x38 && off < 0x40)) ref_update(g, off >= 0x38);
  if (off == 0x133) gba_set_keys(g, g->keys); /* KEYCNT: só depois do byte alto, senão a metade gravada dispara uma interrupção que o hardware não dispara */
}

/* ---------------- barramento ---------------- */
uint32_t bus_read8(GBA *g, uint32_t a) {
  switch (a >> 24) {
  case 0: return a < 0x4000 ? (g->pc < 0x4000 ? g->bios[a] : (g->bios_open >> ((a & 3) * 8)) & 0xFF) : 0;
  case 2: return g->ewram[a & 0x3FFFF];
  case 3: return g->iwram[a & 0x7FFF];
  case 4: return (a & 0xFFFFFF) < 0x400 ? io_r8(g, a & 0x3FF) : 0;
  case 5: return g->pal[a & 0x3FF];
  case 6: return g->vram[vram_off(a)];
  case 7: return g->oam[a & 0x3FF];
  case 8: case 9: case 10: case 11: case 12: case 13: return rom8(g, a & 0x1FFFFFF);
  case 14: case 15: return save_read8(g, a);
  default: return 0;
  }
}

uint32_t bus_read16(GBA *g, uint32_t a) {
  a &= ~1u;
  switch (a >> 24) {
  case 0: return a < 0x4000 ? (g->pc < 0x4000 ? le16(&g->bios[a]) : (g->bios_open >> ((a & 2) * 8)) & 0xFFFF) : 0;
  case 2: return le16(&g->ewram[a & 0x3FFFF]);
  case 3: return le16(&g->iwram[a & 0x7FFF]);
  case 4: return io_r8(g, a & 0x3FF) | io_r8(g, (a & 0x3FF) + 1) << 8;
  case 5: return le16(&g->pal[a & 0x3FF]);
  case 6: return le16(&g->vram[vram_off(a)]);
  case 7: return le16(&g->oam[a & 0x3FF]);
  case 8: case 9: case 10: case 11: case 12: case 13: return rom16(g, a & 0x1FFFFFF);
  case 14: case 15: return save_read8(g, a) * 0x0101u;
  default: return 0;
  }
}

uint32_t bus_read32(GBA *g, uint32_t a) {
  a &= ~3u;
  switch (a >> 24) {
  case 0: return a < 0x4000 ? (g->pc < 0x4000 ? le32(&g->bios[a]) : g->bios_open) : 0;
  case 2: return le32(&g->ewram[a & 0x3FFFF]);
  case 3: return le32(&g->iwram[a & 0x7FFF]);
  case 4: { uint32_t o = a & 0x3FF; return (a & 0xFFFFFF) < 0x400 ? io_r8(g, o) | io_r8(g, o + 1) << 8 | io_r8(g, o + 2) << 16 | (uint32_t)io_r8(g, o + 3) << 24 : 0; }
  case 5: return le32(&g->pal[a & 0x3FF]);
  case 6: return le32(&g->vram[vram_off(a)]);
  case 7: return le32(&g->oam[a & 0x3FF]);
  case 8: case 9: case 10: case 11: case 12: case 13: { uint32_t o = a & 0x1FFFFFF; return rom16(g, o) | rom16(g, o + 2) << 16; }
  case 14: case 15: return save_read8(g, a) * 0x01010101u;
  default: return 0;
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
  case 6: { uint32_t o = vram_off(a); if (!obj_vram(g, o)) put16(&g->vram[o & ~1u], v * 0x0101u); break; } /* na área de sprites é ignorado */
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
  case 6: put16(&g->vram[vram_off(a)], v); break;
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
  case 6: put32(&g->vram[vram_off(a)], v); break;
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
  int cost = 2;
  for (uint32_t i = 0; i < n; i++) {
    if (word) bus_write32(g, d->dst, bus_read32(g, d->src));
    else bus_write16(g, d->dst, bus_read16(g, d->src));
    cost += bus_cost(g, d->src, unit, i > 0) + bus_cost(g, d->dst, unit, i > 0);
    d->src += (uint32_t)(srcc == 0 || srcc == 3 ? unit : srcc == 1 ? -unit : 0);
    d->dst += (uint32_t)(dstc == 0 || dstc == 3 ? unit : dstc == 1 ? -unit : 0);
  }
  g->extra_cycles += cost;
  if (ctrl & (1 << 14)) gba_raise_irq(g, IRQ_DMA0 << ch);
  if (repeat && timing != 0) {
    if (!sound) {
      uint32_t c = io16(g, base + 8) & (ch == 3 ? 0xFFFF : 0x3FFF);
      d->count = c ? c : (ch == 3 ? 0x10000 : 0x4000);
    }
    if (dstc == 3) d->dst = io32(g, base + 4) & (ch == 3 ? 0x0FFFFFFF : 0x07FFFFFF);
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

static void timers_step(GBA *g, int cycles) {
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
      timer_overflow(g, t);
    }
  }
}

/* ---------------- relógio da máquina ---------------- */
void gba_advance(GBA *g, int cycles) {
  g->cycles += (uint64_t)cycles;
  if (g->sio_nolink_end && g->cycles >= g->sio_nolink_end) sio_nolink_done(g);
  timers_step(g, cycles);
  apu_step(g, cycles);
  g->ppu_cycle += cycles;
  for (;;) {
    if (g->ppu_cycle >= 960 && !(g->flags_hblank)) {
      g->flags_hblank = true;
      if (g->vcount < 160) { ppu_render_line(g, g->vcount); dma_trigger(g, 2); }
      if (g->io[4] & 0x10) gba_raise_irq(g, IRQ_HBLANK);
    } else if (g->ppu_cycle >= LINE_CYCLES) {
      g->ppu_cycle -= LINE_CYCLES;
      g->flags_hblank = false;
      if (++g->vcount == 228) g->vcount = 0;
      if (g->vcount == 0) { ref_update(g, 0); ref_update(g, 1); }
      if (g->vcount == 160) {
        if (g->io[4] & 0x08) gba_raise_irq(g, IRQ_VBLANK);
        dma_trigger(g, 1);
        g->frame_ready = true;
      }
      if ((g->io[4] & 0x20) && g->vcount == g->io[5]) gba_raise_irq(g, IRQ_VCOUNT);
    } else break;
  }
}

void gba_run_frame(GBA *g) {
  g->frame_ready = false;
  while (!g->frame_ready) {
    if (g->link.enabled && sio_link_step(g)) return; /* esperando o outro jogo (cabo link) */
    int c;
    if (g->halted) {
      uint32_t ie = io16(g, 0x200), flags = io16(g, 0x202);
      if (ie & flags) { g->halted = false; continue; }
      int dist = (g->flags_hblank ? LINE_CYCLES : 960) - g->ppu_cycle;
      c = dist < 1 ? 1 : dist > 512 ? 512 : dist;
    } else {
      c = cpu_step(g);
    }
    c += g->extra_cycles;
    g->extra_cycles = 0;
    gba_advance(g, c);
  }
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
  if (fd < 0) return true;
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
    bool busy = errno == EWOULDBLOCK;
    close(fd);
    if (busy) {
      g->lock_busy = true;
      fprintf(stderr, "%s: outra janela deste jogo já está usando este save; feche-a ou abra esta com --perfil 2\n", g->sav_path);
    }
    return !busy;
  }
  g->lock_fd = fd;
  return true;
}

bool gba_load(GBA *g, const char *rom_path, const char *sav_path) {
  memset(g, 0, sizeof *g);
  g->lock_fd = -1;
  FILE *f = fopen(rom_path, "rb");
  if (!f) { fprintf(stderr, "error: cannot open ROM: %s\n", rom_path); return false; }
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n < 0xC0 || n > (32 << 20)) { fclose(f); fprintf(stderr, "error: not a Game Boy Advance ROM: %s\n", rom_path); return false; }
  g->rom = malloc(n);
  if (fread(g->rom, 1, n, f) != (size_t)n) { fclose(f); fprintf(stderr, "error: short read: %s\n", rom_path); return false; }
  fclose(f);
  g->rom_size = n;
  g->save_type = save_detect(g->rom, g->rom_size);
  if (g->save_type == SAVE_EEPROM) { fprintf(stderr, "error: this ROM uses an EEPROM save, which is not supported yet\n"); return false; }
  g->save_size = g->save_type == SAVE_SRAM ? 0x8000 : g->save_type == SAVE_FLASH64 ? 0x10000 : g->save_type == SAVE_FLASH128 ? 0x20000 : 0;
  if (g->save_size) {
    g->save = malloc(g->save_size);
    memset(g->save, 0xFF, g->save_size);
    snprintf(g->sav_path, sizeof g->sav_path, "%s", sav_path);
    if (!save_lock(g)) { free(g->rom); free(g->save); g->rom = g->save = NULL; return false; }
    FILE *s = fopen(g->sav_path, "rb");
    if (s) { size_t got = fread(g->save, 1, g->save_size, s); (void)got; fclose(s); }
  }
  for (size_t o = 0; o + 11 <= g->rom_size && !g->has_rtc; o += 4) /* a biblioteca do relógio deixa a assinatura SIIRTC_V001 na ROM */
    if (g->rom[o] == 'S' && !memcmp(g->rom + o, "SIIRTC_V001", 11)) g->has_rtc = true;
  rtc_reset(g);
  rtc_scan_game(g);
  cpu_reset(g);
  bios_init(g);
  apu_reset(g);
  put16(&g->io[0x88], 0x0200); /* SOUNDBIAS */
  g->io[0x21] = g->io[0x27] = g->io[0x31] = g->io[0x37] = 0x01; /* BG2PA/PD e BG3PA/PD = 0x100: como o BIOS deixa; sem isso os fundos afins do FireRed e do LeafGreen ficam vazios */
  g->io[0x130] = 0xFF;
  update_waits(g);
  return true;
}

/* Grava num arquivo temporário e troca pelo save com rename(): uma queda no meio da gravação não pode deixar um arquivo pela metade. */
void gba_save(GBA *g) {
  if (!g->save || !g->save_dirty) return;
  char tmp[sizeof g->sav_path + 8];
  snprintf(tmp, sizeof tmp, "%s.tmp", g->sav_path);
  FILE *f = fopen(tmp, "wb");
  if (!f) { fprintf(stderr, "error: cannot write save: %s\n", tmp); return; }
  bool ok = fwrite(g->save, 1, g->save_size, f) == g->save_size;
  ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
  ok = fclose(f) == 0 && ok;
  if (!ok || rename(tmp, g->sav_path) != 0) { fprintf(stderr, "error: cannot write save: %s\n", g->sav_path); remove(tmp); return; }
  g->save_dirty = false;
}

void gba_free(GBA *g) {
  gba_save(g);
  free(g->rom);
  free(g->save);
  g->rom = g->save = NULL;
  if (g->lock_fd > 0) close(g->lock_fd); /* 0 é o estado de uma máquina que nunca foi carregada */
  g->lock_fd = -1;
}
