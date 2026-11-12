/* frames_ours ROM --save ARQ --frames N [--press F:BOTÃO[:DUR]]... [--shot F:ARQ.ppm]... : roda o nosso motor de Game Boy ou Color com o quadro de 1 quadro mesmo com o LCD desligado, como o mGBA
 * (o gb_run_frame do produto deixa um quadro com o LCD desligado durar 2 quadros: o roteiro de teclas por quadro cai então em outro instante do jogo, e a fase do ciclo de 3 quadros
 * em que a geração 2 copia o mapa de fundo muda). Só para comparar com o mref; não faz parte do produto. Compile com -DFR_DMG para o motor do Game Boy original e com -Wl,--wrap=time.
 * Sem opção, o quadro acaba no VBlank ou T_PER_FRAME ciclos depois do fim do anterior. Com --regra-mgba (a do mGBA, medida em 12/11/2026) ele acaba no VBlank ou, com o LCD desligado,
 * T_PER_FRAME ciclos depois de o LCD ser desligado (a escrita em LCDC que desliga não termina o quadro): sem isso, cada vez que a abertura liga e desliga o LCD a nossa contagem
 * de quadros ganhava 1 a mais em relação à do mGBA (no Yellow, 4 quadros de atraso aos 1.000 e a piscada do Pikachu 1 quadro depois) e com a opção o quadro exato fica em 0,00%. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
#include <time.h>
#ifdef FR_DMG /* o motor do Game Boy original não tem gb_step */
#define STEP(g) cpu_step(g)
#else
#define STEP(g) gb_step(g)
#endif
static GB g;
time_t __wrap_time(time_t *t) { if (t) *t = 1700000000; return 1700000000; } /* relógio fixo (compile com -Wl,--wrap=time): sem ele, as execuções variam com a hora */
typedef struct { int f, hold, mask; } Press;
typedef struct { int f; const char *path; } Shot;
static int keymask(const char *n) { static const struct { const char *n; int m; } K[] = {{"a", JOY_A}, {"b", JOY_B}, {"select", JOY_SELECT}, {"start", JOY_START}, {"right", JOY_RIGHT}, {"left", JOY_LEFT}, {"up", JOY_UP}, {"down", JOY_DOWN}};
  for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (!strcmp(K[i].n, n)) return K[i].m; return 0; }
int main(int argc, char **argv) {
  setenv("POKE_DMG_GRAY", "1", 1); /* as comparações com o mGBA são em tons de cinza: o jogo do Game Boy original sai colorido */
  const char *rom = argv[1], *save = NULL; int frames = 0, np = 0, ns = 0, sysclk = -1, mgba = 0, off = 0, was_on = 1; static Press press[1024]; static Shot shot[256];
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--save")) save = argv[++i]; else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--regra-mgba")) mgba = 1;
    else if (!strcmp(argv[i], "--sysclk")) sysclk = (int)strtol(argv[++i], NULL, 0); /* só para medir: troca o contador interno de DIV logo depois da BIOS (o do mGBA no Color é 0x2F04) */
    else if (!strcmp(argv[i], "--press")) { char name[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h); press[np++] = (Press){f, h, keymask(name)}; }
    else if (!strcmp(argv[i], "--shot")) { char *a = argv[++i], *c = strchr(a, ':'); *c = 0; shot[ns++] = (Shot){atoi(a), c + 1}; }
  }
  if (!gb_load(&g, rom, save)) return 2;
  if (sysclk >= 0) g.sysclk = (uint16_t)sysclk;
  for (int frame = 0; frame < frames; frame++) {
    int keys = 0; for (int i = 0; i < np; i++) if (frame >= press[i].f && frame < press[i].f + press[i].hold) keys |= press[i].mask;
    for (int b = 0; b < 8; b++) { int m = 1 << b; if (((keys ^ g.joy) & m)) gb_set_joy(&g, m, keys & m); }
    g.frame_ready = false; g.frame_cycles = 0;
    if (!mgba) while (!g.frame_ready && g.frame_cycles < T_PER_FRAME) STEP(&g);
    else for (;;) {
      int antes = g.frame_cycles, on;
      STEP(&g);
      on = (g.io[0x40] & 0x80) != 0; /* LCDC, bit 7 */
      if (was_on && !on) off = 0; else if (!on) off += g.frame_cycles - antes;
      was_on = on;
      if (g.frame_ready) { off = 0; break; }
      if (!on && off >= T_PER_FRAME) { off = 0; break; }
    }
    g.apu.nbuf = 0;
    for (int i = 0; i < ns; i++) if (shot[i].f == frame) { FILE *f = fopen(shot[i].path, "wb"); fprintf(f, "P6\n160 144\n255\n"); for (int p = 0; p < 160 * 144; p++) { uint32_t c = g.fb[p]; fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f); } fclose(f); }
  }
  return 0;
}
