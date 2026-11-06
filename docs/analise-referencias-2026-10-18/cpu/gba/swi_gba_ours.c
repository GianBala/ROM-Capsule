#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "swigen.h"
static GBA g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int which = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  memset(&g, 0, sizeof g);
  if (!gba_load(&g, rom, PN_TMP "swi_gba_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb"); snprintf(path, sizeof path, "%s/oc.bin", out); FILE *fc = fopen(path, "wb");
  static SwiCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    sg_make(&c, s, which);
    for (int i = 0; i < 0x400; i++) { bus_write8(&g, SRC + i, c.src[i]); bus_write8(&g, DST + i, c.dst0[i]); }
    for (int i = 0; i < 0x100; i++) bus_write8(&g, SRC2 + i, c.src2[i]);
    uint32_t entry = 0x03000000; int th = 0; if (getenv("SWI_ROM")) { th = getenv("SWI_THUMB") != 0; entry = 0x08001000 + 0x20 * c.swi + (th ? 0x10 : 0); if (getenv("SWI_WAITCNT")) bus_write16(&g, 0x04000204, strtoul(getenv("SWI_WAITCNT"), 0, 16)); } else { bus_write32(&g, 0x03000000, 0xEF000000u | ((uint32_t)c.swi << 16)); bus_write32(&g, 0x03000004, 0xEAFFFFFE); }
    cpu_set_cpsr(&g, 0x1F | 0xC0 | (th ? F_T : 0));
    for (int i = 0; i < 4; i++) g.r[i] = c.r[i];
    g.pc = entry; g.branched = false; g.halted = false; g.retry = false;
    g.extra_cycles = 0; { uint32_t cc = (uint32_t)cpu_step(&g) + (uint32_t)g.extra_cycles; g.extra_cycles = 0; fwrite(&cc, 4, 1, fc); }
    uint32_t rec[6]; for (int i = 0; i < 4; i++) rec[i] = g.r[i];
    uint32_t h1 = 2166136261u; for (int i = 0; i < 0x400; i += 4) h1 = (h1 ^ bus_read32(&g, DST + i)) * 16777619u; rec[4] = h1;
    uint32_t h2 = 2166136261u; for (int i = 0; i < 0x400; i += 4) h2 = (h2 ^ bus_read32(&g, SRC + i)) * 16777619u; rec[5] = h2;
    fwrite(rec, 4, 6, f); { uint8_t d[0x400]; for (int i = 0; i < 0x400; i++) d[i] = bus_read8(&g, DST + i); fwrite(d, 1, 0x400, f); }
  }
  fclose(f); fclose(fc); return 0;
}
