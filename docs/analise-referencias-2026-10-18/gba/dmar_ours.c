/* dmar_ours ROM FAMÍLIA SEMENTE0 N SAÍDA: estado de vídeo da semente + DMA de HBlank (dmarast.h) no nosso motor; grava SAÍDA/o_<semente>.ppm do quadro em que o DMA já corre. */
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "ppufuzz.h"
#include "dmarast.h"
static GBA g;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) bus_write32(&g, a, v); else if (sz == 2) bus_write16(&g, a, (uint16_t)v); else bus_write8(&g, a, (uint8_t)v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  for (unsigned s = s0; s < s0 + n; s++) {
    memset(&g, 0, sizeof g);
    if (!gba_load(&g, rom, PN_TMP "dmar_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    ppufuzz(s, fam, emit, NULL);
    for (int i = 0; i < 2; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    dmarast(emit, NULL);
    gba_run_frame(&g); g.apu.nbuf = 0;
    char p[1024]; snprintf(p, sizeof p, "%s/o_%u.ppm", out, s); FILE *f = fopen(p, "wb"); fprintf(f, "P6\n240 160\n255\n");
    for (int i = 0; i < 240 * 160; i++) { uint32_t c = g.fb[i]; fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f); }
    fclose(f); gba_free(&g);
  }
  return 0;
}
