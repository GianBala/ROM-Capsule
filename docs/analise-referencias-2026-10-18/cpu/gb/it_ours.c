/* it_ours ROM [--save ARQ] T0 T1: imprime (pc, opcode, tempo em ciclos de 4,19 MHz, ciclos de máquina da instrução) de cada instrução executada com T0 <= tempo < T1, no nosso motor. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
static GB g;
int main(int argc, char **argv) {
  const char *rom = argv[1], *save = NULL; int ai = 2; if (argc > 3 && !strcmp(argv[2], "--save")) { save = argv[3]; ai = 4; }
  uint64_t t0 = strtoull(argv[ai], 0, 10), t1 = strtoull(argv[ai + 1], 0, 10);
  if (!gb_load(&g, rom, save)) return 2;
  if (getenv("IT_SYSCLK")) g.sysclk = (uint16_t)strtol(getenv("IT_SYSCLK"), NULL, 0); /* só para medir: o DIV inicial do mGBA no Color é 0x2F04 */
  while (g.dots < t1) { uint16_t pc = g.pc; uint64_t t = g.dots; uint8_t op = gb_read(&g, pc); int mc = gb_step(&g); g.apu.nbuf = 0; if (t >= t0) printf("t=%llu pc=%04X op=%02X mc=%d\n", (unsigned long long)t, pc, op, mc); }
  return 0;
}
