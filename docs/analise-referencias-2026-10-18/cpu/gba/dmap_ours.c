/* dmap_ours ROM S0 N DIR: o cenário de dmap.h no nosso motor; grava em DIR/o.bin, por semente, quantas palavras o canal 0 transferiu e o resumo do destino do canal 3. */
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "dmap.h"
static GBA g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[2]), n = atoi(argv[3]); const char *out = argv[4];
  memset(&g, 0, sizeof g);
  if (!gba_load(&g, rom, PN_TMP "dmap_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  for (unsigned s = s0; s < s0 + n; s++) {
    DmapCase c; dmap_make(&c, s);
    for (int ch = 0; ch < 4; ch++) bus_write16(&g, 0x040000BA + 12 * ch, 0);
    bus_write16(&g, 0x04000000, 0x0000); bus_write16(&g, 0x04000200, 0); bus_write16(&g, 0x04000202, 0xFFFF); bus_write16(&g, 0x04000208, 0);
    for (int i = 0; i < 0x4000; i++) { bus_write32(&g, 0x02000000 + 4 * i, 0x10000 + i); bus_write32(&g, 0x03001000 + 4 * i % 0x2000, 0xA0000 + i); }
    for (int i = 0; i < 0x4000; i++) bus_write32(&g, 0x02020000 + 4 * i, 0);
    for (int i = 0; i < 0x400; i++) bus_write32(&g, 0x03004000 + 4 * i, 0);
    for (int i = 0; i < 64; i++) bus_write32(&g, 0x03000000 + 4 * i, 0xE1A00000);
    bus_write32(&g, 0x03000100, 0xEAFFFFFE);
    cpu_set_cpsr(&g, 0x1F | 0xC0); for (int i = 0; i < 15; i++) g.r[i] = 0;
    g.pc = 0x03000000; g.branched = false; g.halted = false; g.retry = false; g.extra_cycles = 0;
    for (int guard = 0; guard < 400000 && bus_read16(&g, 0x04000006) != 10; guard++) { int cc = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, cc); if (g.pc >= 0x03000100) g.pc = 0x03000000; } /* alinha a fase: começa quando VCOUNT chega a 10 */
    bus_write16(&g, 0x04000102, 0); bus_write16(&g, 0x04000100, 0); bus_write16(&g, 0x04000102, 0x80); /* temporizador 0 conta ciclos desde o começo */
    bus_write32(&g, 0x040000B0, 0x03001000); bus_write32(&g, 0x040000B4, 0x03004000); bus_write16(&g, 0x040000B8, 1); bus_write16(&g, 0x040000BA, (c.trig0 ? (0x8000 | 0x0200 | 0x0400 | (c.trig0 << 12)) : 0));
    bus_write32(&g, 0x040000D4, 0x02000000); bus_write32(&g, 0x040000D8, 0x02020000); bus_write16(&g, 0x040000DC, c.n3 & 0xFFFF); bus_write16(&g, 0x040000DE, 0x8000 | 0x0400);
    for (uint32_t st = 0; st < c.steps; st++) { int cc = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, cc); }
    uint32_t rec[8]; memset(rec, 0, sizeof rec); rec[3] = bus_read16(&g, 0x04000100);
    for (int i = 0; i < 0x400; i++) if (bus_read32(&g, 0x03004000 + 4 * i)) rec[0]++;
    uint32_t hh = 2166136261u; for (int i = 0; i < 0x4000; i++) hh = (hh ^ bus_read32(&g, 0x02020000 + 4 * i)) * 16777619u; rec[1] = hh;
    uint32_t last = 0; for (int i = 0; i < 0x400; i++) if (bus_read32(&g, 0x03004000 + 4 * i)) last = i + 1; rec[2] = last;
    fwrite(rec, 4, 8, f);
  }
  fclose(f); return 0;
}
