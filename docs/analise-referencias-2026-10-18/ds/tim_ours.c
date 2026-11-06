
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
  const char *rom = argv[1]; const char *out = argv[2]; int frames = argc > 3 ? atoi(argv[3]) : 2;
  memset(&g, 0, sizeof g);
  char sv[128]; snprintf(sv, sizeof sv, PN_TMP "tim_ours_%d.sav", (int)getpid());
  if (!nds_load(&g, rom, sv)) return 2;
  for (int i = 0; i < frames; i++) { nds_run_frame(&g); g.spu.nbuf = 0; }
  FILE *f = fopen(out, "wb");
  for (uint32_t a = 0; a < 0x800; a += 2) { uint16_t v = (uint16_t)dma_rd(&g, 0, 0x02100000 + a, 2); fwrite(&v, 2, 1, f); }
  fclose(f); nds_free(&g); return 0;
}
