#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "nds.h"
#ifndef GENHDR
#define GENHDR "dsfuzz3d.h"
#define GEN dsfuzz3d
#endif
#include GENHDR
static NDS g;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) bus9_wr32(&g, a, v); else if (sz == 2) bus9_wr16(&g, a, v); else bus9_wr8(&g, a, v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  for (unsigned s = s0; s < s0 + n; s++) {
    memset(&g, 0, sizeof g);
    if (!nds_load(&g, rom, PN_TMP "fuzz_ds_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { nds_run_frame(&g); g.spu.nbuf = 0; }
    GEN(s, fam, emit, NULL); dma_wr(&g, 0, 0x02100008, getenv("RASX") ? atoi(getenv("RASX")) : 0, 4); if (!getenv("NOGO")) dma_wr(&g, 0, 0x02100000, 1, 4);
    for (int i = 0; i < 3; i++) { nds_run_frame(&g); g.spu.nbuf = 0; }
    const uint32_t *fb = g.fb[(g.powcnt1 & 0x8000) ? 0 : 1];
    char p[1024]; snprintf(p, sizeof p, "%s/o_%u.ppm", out, s); FILE *f = fopen(p, "wb"); fprintf(f, "P6\n256 192\n255\n");
    for (int i = 0; i < 256 * 192; i++) { fputc(fb[i] >> 16, f); fputc(fb[i] >> 8, f); fputc(fb[i], f); }
    fclose(f); nds_free(&g);
  }
  return 0;
}
