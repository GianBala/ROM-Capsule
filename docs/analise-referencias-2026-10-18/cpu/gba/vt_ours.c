#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
static GBA g;
#define STEP do { int cc = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, cc); } while (0)
int main(int argc, char **argv) {
  memset(&g, 0, sizeof g);
  if (!gba_load(&g, argv[1], PN_TMP "vt_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
  unsigned dispstat = strtoul(argv[2], 0, 16); int steps = atoi(argv[3]);
  bus_write16(&g, 0x04000000, 0x80); bus_write16(&g, 0x04000200, 0); bus_write16(&g, 0x04000208, 0);
  for (int i = 0; i < 256; i++) bus_write32(&g, 0x03000000 + 4 * i, 0xE1A00000);
  bus_write32(&g, 0x03000400, 0xEAFFFFFE);
  cpu_set_cpsr(&g, 0x1F | 0xC0); g.pc = 0x03000000; g.branched = false; g.halted = false;
  bus_write16(&g, 0x04000004, dispstat); bus_write16(&g, 0x04000202, 0xFFFF);
  int guard = 0; while (bus_read16(&g, 0x04000006) != 0 && guard++ < 400000) { g.pc = 0x03000000; STEP; }
  bus_write16(&g, 0x04000202, 0xFFFF);
  uint32_t last = 0xFFFFFFFF; int64_t t0 = (int64_t)g.cycles;
  for (int st = 0; st < steps; st++) {
    g.pc = 0x03000000; STEP;
    uint32_t v = bus_read16(&g, 0x04000006) | (bus_read16(&g, 0x04000004) & 7) << 16 | (bus_read16(&g, 0x04000202) & 0x7) << 20;
    if (v != last) { printf("%d %d %02X %d %X\n", (int)((int64_t)g.cycles - t0), v & 0xFFFF, (v >> 16) & 7, 0, (v >> 20) & 7); last = v; }
  }
  return 0;
}
