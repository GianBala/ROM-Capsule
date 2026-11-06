
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "game.h"
#include "nds.h"
#include "dsdmagen.h"
static NDS g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int cpu9 = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  static DdCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    dd_make(&c, s, cpu9);
    if (getenv("FORCE")) sscanf(getenv("FORCE"), "%d,%x,%x,%u,%x", &c.ch, &c.sad, &c.dad, &c.cnt, &c.ctl);
    memset(&g, 0, sizeof g);
    char sv[128]; snprintf(sv, sizeof sv, PN_TMP "dma_ds_ours_%d.sav", (int)getpid());
    if (!nds_load(&g, rom, sv)) return 2;
    for (int i = 0; i < 3; i++) { nds_run_frame(&g); g.spu.nbuf = 0; }
#define W8(a, v) dma_wr(&g, !cpu9, a, v, 1)
#define W16(a, v) dma_wr(&g, !cpu9, a, v, 2)
#define W32(a, v) dma_wr(&g, !cpu9, a, v, 4)
#define R32(a) dma_rd(&g, !cpu9, a, 4)
    { char p2[1100]; snprintf(p2, sizeof p2, "%s/boot_o.bin", out); FILE *g2 = fopen(p2, "wb"); for (uint32_t a = 0x027FF000; a < 0x02800000; a += 4) { uint32_t v = dma_rd(&g, 0, a, 4); fwrite(&v, 4, 1, g2); } fclose(g2); return 0; }
  }
  return 0;
}
