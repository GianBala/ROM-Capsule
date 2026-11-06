#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
static GB g;
int main(int argc, char **argv) {
  memset(&g, 0, sizeof g); if (!gb_load(&g, argv[2], PN_TMP "trace_ours.sav")) return 2;
  unsigned pc0 = strtoul(argv[3], 0, 16); int n = atoi(argv[4]);
  long guard = 0; while (g.pc != pc0 && guard++ < 20000000) cpu_step(&g);
  uint64_t t0 = g.dots;
  for (int i = 0; i < n; i++) {
    unsigned pc = g.pc; unsigned op = gb_read(&g, pc);
    printf("pc=%04X op=%02X t=%5d LY=%3d STAT=%02X IF=%02X IE=%02X ime=%d\n", pc, op, (int)(g.dots - t0), gb_read(&g, 0xFF44), gb_read(&g, 0xFF41), gb_read(&g, 0xFF0F), g.ie, g.ime);
    cpu_step(&g);
  }
  return 0;
}
