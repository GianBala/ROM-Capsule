#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "cpugen_gba.h"
static GBA g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int thumb = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5]; int steps = atoi(argv[6]);
  memset(&g, 0, sizeof g);
  if (!gba_load(&g, rom, PN_TMP "cpu_gba_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb"); snprintf(path, sizeof path, "%s/om.bin", out); FILE *fm = fopen(path, "wb"); snprintf(path, sizeof path, "%s/oc.bin", out); FILE *fc = fopen(path, "wb");
  static CgProg p;
  for (unsigned s = s0; s < s0 + n; s++) {
    cg_make(&p, s, thumb);
    bus_write16(&g, 0x04000000, (uint16_t)p.dispcnt);
    if (getenv("CG_DISPON")) {
      uint32_t r = (s * 2654435761u) ^ 0xA5A5; uint32_t dc = (p.dispcnt & 7) | ((r >> 3) & 0x0F00); bus_write16(&g, 0x04000000, dc);
      for (int bgn = 0; bgn < 4; bgn++) bus_write16(&g, 0x04000008 + 2 * bgn, ((r >> (8 + bgn)) & 1) ? 0x80 : 0);
      for (int i = 0; i < 64; i++) bus_write32(&g, 0x03003000 + 4 * i, 0xE1A00000);
      cpu_set_cpsr(&g, 0x1F | 0xC0); g.pc = 0x03003000; g.branched = false;
      uint16_t v0 = bus_read16(&g, 0x04000006); int gg = 0; while (bus_read16(&g, 0x04000006) == v0 && gg++ < 5000) { g.pc = 0x03003000; int cc = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, cc); }
      for (uint32_t k = 0; k < (r >> 16) % 1200; k++) { g.pc = 0x03003000; int cc = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, cc); }
    }
    for (int i = 0; i < 0x800; i++) bus_write8(&g, CG_BASE - 0x400 + i, p.scratch[i]);
    uint32_t pcs = CG_PROG; if (getenv("CG_ROM")) pcs = (getenv("CG_ROMBASE") ? (uint32_t)strtoul(getenv("CG_ROMBASE"), 0, 16) << 24 : 0x08000000u) + 0x1000 + 0x200 * (s - s0); else for (int i = 0; i < 80; i++) bus_write32(&g, CG_PROG + 4 * i, p.words[i]);
    if (getenv("CG_WAITCNT")) bus_write16(&g, 0x04000204, strtoul(getenv("CG_WAITCNT"), 0, 16));
    cpu_set_cpsr(&g, p.cpsr | (thumb == 1 ? 0x20 : 0));
    for (int i = 0; i < 15; i++) g.r[i] = p.r[i];
    g.pc = pcs; g.branched = false; g.halted = false; g.retry = false;
    uint32_t cyc = 0;
    for (int st = 0; st < steps; st++) {
      { int cc0 = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; cyc += (uint32_t)cc0; if (getenv("CG_DISPON")) gba_advance(&g, cc0); } fwrite(&cyc, 4, 1, fc);
      uint32_t rec[17]; for (int i = 0; i < 15; i++) rec[i] = g.r[i];
      rec[15] = g.pc; rec[16] = g.cpsr;
      fwrite(rec, 4, 17, f);
      g.branched = false;
    }
    if (thumb == 2) { static const uint32_t rg[5][2] = {{0x02000000, 0x40000}, {0x03000000, 0x8000}, {0x05000000, 0x400}, {0x06000000, 0x18000}, {0x07000000, 0x400}}; uint32_t hs[5]; for (int k = 0; k < 5; k++) { uint32_t h = 2166136261u; for (uint32_t a = 0; a < rg[k][1]; a += 4) h = (h ^ bus_read32(&g, rg[k][0] + a)) * 16777619u; hs[k] = h; } fwrite(hs, 4, 5, fm); }
  }
  fclose(f); fclose(fm); fclose(fc); return 0;
}
