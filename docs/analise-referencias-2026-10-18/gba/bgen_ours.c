/* bgen_ours ROM [cenário]: roda os cenários de bgen.h no nosso motor, andando por instrução para escrever DISPCNT no meio do quadro. */
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "bgen.h"
static GBA g;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) bus_write32(&g, a, v); else if (sz == 2) bus_write16(&g, a, (uint16_t)v); else bus_write8(&g, a, (uint8_t)v); }
static void step(void) { int c = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, c); }
int main(int argc, char **argv) {
  for (int s = 0; s < BG_N; s++) {
    if (argc > 2 && atoi(argv[2]) != s) continue;
    const BgCase *w = &BG[s];
    memset(&g, 0, sizeof g);
    if (!gba_load(&g, argv[1], PN_TMP "bgen_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    bg_setup(emit, NULL, w->d0);
    for (int i = 0; i < 3; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    int done[4] = {0};
    bus_write16(&g, 0x0400001C, 0x1AB); /* BG3HOFS (fundo 3 desligado): muda o estado de E/S do quadro de teste; sem isto o mGBA pula o redesenho das linhas iguais às do quadro anterior e mostra pixels velhos */
    /* VBlank que antecede o quadro de teste: as escritas com linha >= 160 */
    while (g.vcount != 0 || g.flags_hblank) { for (int k = 0; k < w->n; k++) if (!done[k] && w->w[k].linha >= 160 && w->w[k].linha < 1000 && g.vcount == w->w[k].linha) { bus_write16(&g, 0x04000000, w->w[k].v); done[k] = 1; } step(); }
    g.frame_ready = false;
    while (!g.frame_ready) { for (int k = 0; k < w->n; k++) if (!done[k] && ((w->w[k].linha >= 1000) ? (g.vcount == w->w[k].linha - 1000 && g.flags_hblank) : (w->w[k].linha < 160 && g.vcount == w->w[k].linha && !g.flags_hblank))) { bus_write16(&g, 0x04000000, w->w[k].v); done[k] = 1; } step(); }
    char row[161]; for (int y = 0; y < 160; y++) row[y] = (g.fb[y * 240 + 100] & 0xFF) == 0xFF ? 'B' : 'R'; row[160] = 0;
    printf("%d %s\n", s, row); gba_free(&g);
  }
  return 0;
}
