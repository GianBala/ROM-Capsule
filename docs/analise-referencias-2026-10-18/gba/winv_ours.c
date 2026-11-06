/* winv_ours ROM [cenário]: roda os cenários de winv.h no nosso motor, andando por instrução para escrever WIN0V no meio do quadro. */
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "winv.h"
static GBA g;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) bus_write32(&g, a, v); else if (sz == 2) bus_write16(&g, a, (uint16_t)v); else bus_write8(&g, a, (uint8_t)v); }
static void step(void) { int c = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, c); }
int main(int argc, char **argv) {
  for (int s = 0; s < WV_N; s++) {
    if (argc > 2 && atoi(argv[2]) != s) continue;
    const WvCase *w = &WV[s];
    memset(&g, 0, sizeof g);
    if (!gba_load(&g, argv[1], PN_TMP "winv_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    wv_setup(emit, NULL, w->v0);
    for (int i = 0; i < w->frames_antes; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    /* anda até o começo do próximo quadro (linha 0) e roda o quadro de teste, escrevendo no meio dele */
    while (g.vcount != 0 || g.flags_hblank) step();
    int wrote = w->linha < 0;
    g.frame_ready = false;
    while (!g.frame_ready) { if (!wrote && g.vcount == w->linha) { bus_write16(&g, 0x04000044, w->v1); wrote = 1; } step(); }
    char row[161]; for (int y = 0; y < 160; y++) row[y] = (g.fb[y * 240 + 100] & 0xFF) > 0x80 ? 'I' : 'O'; row[160] = 0;
    printf("%d %s\n", s, row); gba_free(&g);
  }
  return 0;
}
