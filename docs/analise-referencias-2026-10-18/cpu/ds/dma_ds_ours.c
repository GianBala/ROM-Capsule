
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
    bus9_wr8(&g, 0x04000247, 0x00); bus9_wr8(&g, 0x04000240, 0x80);
    if (!cpu9) bus9_wr8(&g, 0x04000247, 0x03); else bus9_wr8(&g, 0x04000247, 0x00);
    for (int i = 0; i < 0x4000; i++) { W8(0x02200000 + i, c.fill[i]); W8(0x02210000 + i, c.fill[(i + 3) & 0x3FFF]); }
    if (cpu9) for (int i = 0; i < 0x1000; i += 2) W16(0x06800000 + i, c.fill[i] | c.fill[i + 1] << 8);
    if (cpu9) for (int i = 0; i < 0x200; i += 4) W32(0x05000000 + i, c.fill[i] | c.fill[i + 1] << 8 | c.fill[i + 2] << 16 | (uint32_t)c.fill[i + 3] << 24);
    for (int i = 0; i < 0x800; i += 4) W32(0x03000000 + i, c.fill[i + 1] * 0x01010101u);
    uint32_t b = 0x040000B0 + 12 * c.ch;
    W32(b, c.sad); W32(b + 4, c.dad); W16(b + 8, c.cnt & 0xFFFF); W16(b + 10, c.ctl);
    for (int i = 0; i < 3; i++) { nds_run_frame(&g); g.spu.nbuf = 0; }
    uint32_t h[6] = {0}; static const uint32_t rg[5][2] = {{0x02200000, 0x4000}, {0x02210000, 0x4000}, {0x02220000, 0x1000}, {0x03000000, 0x1000}, {0x06800000, 0x1000}};
    for (int k = 0; k < 5; k++) { uint32_t x = 2166136261u; for (uint32_t a = 0; a < rg[k][1]; a += 4) x = (x ^ (cpu9 || k < 4 ? R32(rg[k][0] + a) : 0)) * 16777619u; h[k] = x; }
    if (getenv("DMPREG")) { int k = atoi(getenv("DMPREG")); char p2[1100]; snprintf(p2, sizeof p2, "%s/o_%u.bin", out, s); FILE *g2 = fopen(p2, "wb"); for (uint32_t a = 0; a < rg[k][1]; a += 4) { uint32_t v = R32(rg[k][0] + a); fwrite(&v, 4, 1, g2); } fclose(g2); }
    h[5] = dma_rd(&g, !cpu9, b + 10, 2);
    fwrite(h, 4, 6, f); nds_free(&g);
  }
  fclose(f); return 0;
}
