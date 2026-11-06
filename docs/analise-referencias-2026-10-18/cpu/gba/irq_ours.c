#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
static GBA g;
int main(int argc, char **argv) {
  memset(&g, 0, sizeof g);
  if (!gba_load(&g, argv[1], PN_TMP "irq_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
  bus_write32(&g, 0x03000000, 0xEAFFFFFE); bus_write32(&g, 0x03000100, 0xEAFFFFFE); bus_write32(&g, 0x03007FFC, 0x03000100);
  bus_write16(&g, 0x04000000, 0x80); bus_write16(&g, 0x04000204, strtoul(argv[2], 0, 16));
  bus_write16(&g, 0x04000200, 0x0008); bus_write16(&g, 0x04000208, 1);
  cpu_set_cpsr(&g, 0x1F); for (int i = 0; i < 15; i++) g.r[i] = 0;
  g.pc = 0x03000000; g.branched = false; g.halted = false; g.retry = false;
  bus_write16(&g, 0x04000100, 0xFFF0); bus_write16(&g, 0x04000102, 0xC0);
  int total = 0, started = 0;
  for (int st = 0; st < 3000; st++) {
    uint32_t pc = g.pc;
    int c = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0;
    gba_advance(&g, c);
    if ((g.cpsr & 0x1F) != 0x1F) started = 1;
    total += c;
    if (started) printf("pc=%08X -> %08X cpsr=%08X dt=%d total=%d\n", pc, g.pc, g.cpsr, c, total);
    if (g.pc == 0x03000100 && started) break;
  }
  return 0;
}
