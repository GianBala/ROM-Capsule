/* hdt_ours ROM --save ARQ --frames N [--press F:BOTÃO[:DUR]]...: roda o jogo no nosso motor do Color como o mref (teclas por quadro) e imprime as escritas da CPU em FF40, FF4F e
 * FF51..FF55 (quadro, LY, modo do PPU, endereço, valor). Compile com -Wl,--wrap=gb_cpu_write. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
static GB g; static int frame;
void __real_gb_cpu_write(GB *g, uint16_t a, uint8_t v);
void __wrap_gb_cpu_write(GB *g, uint16_t a, uint8_t v) {
  if (a == 0xFF40 || a == 0xFF4F || (a >= 0xFF51 && a <= 0xFF55)) printf("f%05d t=%9llu pc=%04X LY %3d modo %d  %04X <- %02X\n", frame, (unsigned long long)g->dots, g->pc, gb_read(g, 0xFF44), gb_read(g, 0xFF41) & 3, a, v);
  __real_gb_cpu_write(g, a, v);
}
typedef struct { int f, hold, mask; } Press;
static int keymask(const char *n) { static const struct { const char *n; int m; } K[] = {{"a", JOY_A}, {"b", JOY_B}, {"select", JOY_SELECT}, {"start", JOY_START}, {"right", JOY_RIGHT}, {"left", JOY_LEFT}, {"up", JOY_UP}, {"down", JOY_DOWN}};
  for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (!strcmp(K[i].n, n)) return K[i].m; return 0; }
int main(int argc, char **argv) {
  const char *rom = argv[1], *save = NULL; int frames = 0, np = 0; static Press press[1024];
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--save")) save = argv[++i]; else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--press")) { char name[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h); press[np++] = (Press){f, h, keymask(name)}; }
  }
  if (!gb_load(&g, rom, save)) return 2;
  for (frame = 0; frame < frames; frame++) {
    int keys = 0; for (int i = 0; i < np; i++) if (frame >= press[i].f && frame < press[i].f + press[i].hold) keys |= press[i].mask;
    for (int b = 0; b < 8; b++) { int m = 1 << b; if (((keys ^ g.joy) & m)) gb_set_joy(&g, m, keys & m); }
    gb_run_frame(&g); g.apu.nbuf = 0;
  }
  return 0;
}
