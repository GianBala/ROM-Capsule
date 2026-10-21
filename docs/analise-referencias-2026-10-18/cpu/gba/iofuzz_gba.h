#include <stdint.h>
#include <stdlib.h>
static uint32_t io_s;
static uint32_t io_rnd(void) { io_s ^= io_s << 13; io_s ^= io_s >> 17; io_s ^= io_s << 5; return io_s; }
typedef void (*io_emit_fn)(void *ctx, uint32_t addr, int size, uint32_t val);
static void iofuzz(uint32_t seed, io_emit_fn E, void *c) {
  io_s = seed * 2654435761u ^ 0x9E3779B9u; if (!io_s) io_s = 1; for (int i = 0; i < 6; i++) io_rnd();
  int n = 12 + io_rnd() % 40;
  for (int k = 0; k < n; k++) {
    int sz = 1 << (io_rnd() % 3); uint32_t off = (io_rnd() % 0x3FF) & ~(uint32_t)(sz - 1);
    if (off >= 0x100 && off < 0x110) off = 0x20 + (off & 0x1F); /* sem timers */
    if (off >= 0xB0 && off < 0xE0) { uint32_t r = (off - 0xB0) % 12; if (r >= 8) continue; } /* sem controle de DMA: só endereços e contagem */
    if (off >= 0x300) continue; /* HALTCNT e afins */
    if (off >= 0x200 && off < 0x20C) continue; /* interrupções: IE, IF, WAITCNT, IME */
    uint32_t v = io_rnd(); switch (io_rnd() % 6) { case 0: v = 0; break; case 1: v = 0xFFFFFFFFu; break; case 2: v &= 0xFF; break; default: break; }
    E(c, 0x04000000 + off, sz, v);
  }
}
