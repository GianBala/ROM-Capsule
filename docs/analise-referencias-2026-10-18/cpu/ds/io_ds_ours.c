
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "game.h"
#include "nds.h"
static NDS g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int cpu9 = atoi(argv[2]); const char *out = argv[3]; unsigned lo = strtoul(argv[4], 0, 16), hi = strtoul(argv[5], 0, 16);
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  static const uint16_t pat[4] = {0x0000, 0xFFFF, 0xAAAA, 0x5555};
  for (unsigned a = lo; a < hi; a += 2) for (int pi = -1; pi < 4; pi++) {
    memset(&g, 0, sizeof g);
    char sv[128]; snprintf(sv, sizeof sv, PN_TMP "io_ds_ours_%d.sav", (int)getpid()); if (!nds_load(&g, rom, sv)) return 2;
    for (int i = 0; i < 4; i++) { nds_run_frame(&g); g.spu.nbuf = 0; }
    if (pi >= 0) { if (cpu9) bus9_wr16(&g, a, pat[pi]); else bus7_wr16(&g, a, pat[pi]); }
    uint16_t v = cpu9 ? bus9_rd16(&g, a) : bus7_rd16(&g, a);
    fwrite(&v, 2, 1, f);
    nds_free(&g);
  }
  fclose(f); return 0;
}
