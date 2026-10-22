/* vb_ours ROM [--save ARQ] [--sysclk N] [--press F:BOTÃO[:DUR]]... --frames N: andando por instrução, imprime o instante (em ciclos de 4,19 MHz desde o começo) de cada entrada nos vetores de interrupção (0x40 VBlank, 0x48 STAT,
 * 0x50 timer) e as ligações e desligamentos do LCD (escritas em FF40 que mudam o bit 7). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
#include <time.h>
static GB g;
time_t __wrap_time(time_t *t) { if (t) *t = 1700000000; return 1700000000; } /* relógio fixo (compile com -Wl,--wrap=gb_cpu_write -Wl,--wrap=time) */
void __real_gb_cpu_write(GB *g, uint16_t a, uint8_t v);
void __wrap_gb_cpu_write(GB *g, uint16_t a, uint8_t v) {
  if (a == 0xFF40 && ((v ^ g->io[0x40]) & 0x80)) printf("LCD %s t=%llu\n", (v & 0x80) ? "liga" : "desliga", (unsigned long long)g->dots);
  if (getenv("VB_TMR") && ((a >= 0xFF04 && a <= 0xFF07) || a == 0xFF0F || a == 0xFFFF)) printf("W%04X=%02X t=%llu\n", a, v, (unsigned long long)g->dots);
  __real_gb_cpu_write(g, a, v);
}
typedef struct { int f, hold, mask; } Press;
static int keymask(const char *n) { static const struct { const char *n; int m; } K[] = {{"a", JOY_A}, {"b", JOY_B}, {"select", JOY_SELECT}, {"start", JOY_START}, {"right", JOY_RIGHT}, {"left", JOY_LEFT}, {"up", JOY_UP}, {"down", JOY_DOWN}};
  for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (!strcmp(K[i].n, n)) return K[i].m; return 0; }
static void keys_for(int frame, const Press *p, int np) {
  int keys = 0; for (int i = 0; i < np; i++) if (frame >= p[i].f && frame < p[i].f + p[i].hold) keys |= p[i].mask;
  for (int b = 0; b < 8; b++) { int m = 1 << b; if (((keys ^ g.joy) & m)) gb_set_joy(&g, m, keys & m); }
}
int main(int argc, char **argv) {
  const char *rom = argv[1], *save = NULL; int frames = 0, np = 0, sysclk = -1; static Press press[1024];
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--save")) save = argv[++i]; else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--sysclk")) sysclk = (int)strtol(argv[++i], NULL, 0);
    else if (!strcmp(argv[i], "--press")) { char name[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h); press[np++] = (Press){f, h, keymask(name)}; }
  }
  if (!gb_load(&g, rom, save)) return 2;
  if (sysclk >= 0) g.sysclk = (uint16_t)sysclk;
  uint64_t end = (uint64_t)frames * 70224; int frame = 0; keys_for(0, press, np);
  while (g.dots < end) {
    uint16_t pc = g.pc; if (pc == 0x40 || pc == 0x48 || pc == 0x50) printf("%04X t=%llu\n", pc, (unsigned long long)g.dots);
    gb_step(&g); g.apu.nbuf = 0;
    if (g.frame_ready || g.frame_cycles >= T_PER_FRAME) { g.frame_ready = false; g.frame_cycles = 0; frame++; keys_for(frame, press, np); printf("F%d t=%llu\n", frame, (unsigned long long)g.dots); } /* como o mGBA: um quadro dura 70224 ciclos mesmo com o LCD desligado */
  }
  return 0;
}
