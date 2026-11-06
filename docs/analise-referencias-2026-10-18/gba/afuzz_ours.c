#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "afuzz.h"
static GBA g;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) bus_write32(&g, a, v); else if (sz == 2) bus_write16(&g, a, (uint16_t)v); else bus_write8(&g, a, (uint8_t)v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5]; int nf = atoi(argv[6]);
  for (unsigned s = s0; s < s0 + n; s++) {
    memset(&g, 0, sizeof g);
    if (!gba_load(&g, rom, PN_TMP "afuzz_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    afuzz(s, fam, emit, NULL);
    gba_run_frame(&g); g.apu.nbuf = 0;
    char p[1024]; snprintf(p, sizeof p, "%s/o_%u.raw", out, s); FILE *f = fopen(p, "wb");
    for (int i = 0; i < nf; i++) { gba_run_frame(&g); fwrite(g.apu.buf, 4, g.apu.nbuf, f); g.apu.nbuf = 0; }
    fclose(f); gba_free(&g);
  }
  return 0;
}
