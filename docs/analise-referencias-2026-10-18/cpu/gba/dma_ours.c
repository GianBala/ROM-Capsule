#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "dmagen.h"
static GBA g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[2]), n = atoi(argv[3]); const char *out = argv[4];
  memset(&g, 0, sizeof g);
  if (!gba_load(&g, rom, PN_TMP "dma_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  static DmaCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    dg_make(&c, s);
    for (int ch = 0; ch < 4; ch++) bus_write16(&g, 0x040000BA + 12 * ch, 0);
    bus_write16(&g, 0x04000000, 0x80); bus_write16(&g, 0x04000200, 0); bus_write16(&g, 0x04000202, 0xFFFF); bus_write16(&g, 0x04000208, 0);
    bus_write16(&g, 0x04000204, c.waitcnt);
    for (int i = 0; i < 0x3000; i++) { bus_write8(&g, 0x02000000 + i, c.mem[i]); bus_write8(&g, 0x03001000 + i, c.mem[(i + 7) % 0x3000]); bus_write8(&g, 0x06000000 + i, c.mem[(i + 13) % 0x3000]); }
    for (int i = 0; i < 0x400; i++) { bus_write8(&g, 0x05000000 + i, c.mem[(i + 3) % 0x3000]); if (!(i & 1)) bus_write16(&g, 0x07000000 + i, c.mem[(i + 5) % 0x3000] | c.mem[(i + 6) % 0x3000] << 8); }
    for (int i = 0; i < 64; i++) bus_write32(&g, 0x03000000 + 4 * i, 0xE1A00000);
    bus_write32(&g, 0x03000100, 0xEAFFFFFE);
    cpu_set_cpsr(&g, 0x1F | 0xC0); for (int i = 0; i < 15; i++) g.r[i] = 0;
    g.pc = 0x03000000; g.branched = false; g.halted = false; g.retry = false; g.extra_cycles = 0;
    uint32_t base = 0x040000B0 + 12 * c.ch;
    bus_write32(&g, base, c.sad); bus_write32(&g, base + 4, c.dad); bus_write16(&g, base + 8, c.cnt);
    bus_write16(&g, base + 10, c.ctl);
    uint32_t total = 0;
    for (uint32_t st = 0; st < c.nop_steps; st++) { int cc = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, cc); total += (uint32_t)cc; }
    uint32_t rec[24]; memset(rec, 0, sizeof rec);
    rec[0] = total;
    rec[1] = bus_read16(&g, 0x04000202);
    for (int k = 0; k < 4; k++) { rec[2 + k * 3] = bus_read32(&g, 0x040000B0 + 12 * k); rec[3 + k * 3] = bus_read32(&g, 0x040000B4 + 12 * k); rec[4 + k * 3] = bus_read16(&g, 0x040000BA + 12 * k); }
    static const uint32_t rg[5][2] = {{0x02000000, 0x3000}, {0x03001000, 0x3000}, {0x05000000, 0x400}, {0x06000000, 0x3000}, {0x07000000, 0x400}};
    for (int k = 0; k < 5; k++) { uint32_t hh = 2166136261u; for (uint32_t a = 0; a < rg[k][1]; a += 4) hh = (hh ^ bus_read32(&g, rg[k][0] + a)) * 16777619u; rec[14 + k] = hh; }
    fwrite(rec, 4, 24, f);
    if (getenv("DMA_DUMP")) { FILE *fd = fopen(getenv("DMA_DUMP"), "wb"); static uint8_t d8[0x3000 * 3 + 0x800]; for (int i = 0; i < 0x3000; i++) { d8[i] = bus_read8(&g, 0x06000000 + i); d8[0x3000 + i] = bus_read8(&g, 0x02000000 + i); d8[0x6000 + i] = bus_read8(&g, 0x03001000 + i); } for (int i = 0; i < 0x400; i++) { d8[0x9000 + i] = bus_read8(&g, 0x05000000 + i); d8[0x9400 + i] = bus_read8(&g, 0x07000000 + i); } fwrite(d8, 1, sizeof d8, fd); fclose(fd); }
  }
  fclose(f); return 0;
}
