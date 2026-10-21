/* vb_ours ROM [--save ARQ] --frames N: andando por instrução, imprime o instante (em ciclos de 4,19 MHz desde o começo) de cada entrada nos vetores de interrupção (0x40 VBlank, 0x48 STAT,
 * 0x50 timer) e as ligações e desligamentos do LCD (escritas em FF40 que mudam o bit 7). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
static GB g;
void __real_gb_cpu_write(GB *g, uint16_t a, uint8_t v);
void __wrap_gb_cpu_write(GB *g, uint16_t a, uint8_t v) {
  if (a == 0xFF40 && ((v ^ g->io[0x40]) & 0x80)) printf("LCD %s t=%llu\n", (v & 0x80) ? "liga" : "desliga", (unsigned long long)g->dots);
  if (getenv("VB_TMR") && ((a >= 0xFF04 && a <= 0xFF07) || a == 0xFF0F || a == 0xFFFF)) printf("W%04X=%02X t=%llu\n", a, v, (unsigned long long)g->dots);
  __real_gb_cpu_write(g, a, v);
}
int main(int argc, char **argv) {
  const char *rom = argv[1], *save = NULL; int frames = 0;
  for (int i = 2; i < argc; i++) { if (!strcmp(argv[i], "--save")) save = argv[++i]; else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]); }
  if (!gb_load(&g, rom, save)) return 2;
  uint64_t end = (uint64_t)frames * 70224;
  while (g.dots < end) { uint16_t pc = g.pc; if (pc == 0x40 || pc == 0x48 || pc == 0x50) printf("%04X t=%llu\n", pc, (unsigned long long)g.dots); gb_step(&g); g.apu.nbuf = 0; }
  return 0;
}
