#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
#include "gafuzz.h"
static GB g;
static void emit(void *ctx, uint32_t a, uint8_t v) { (void)ctx; gb_write(&g, (uint16_t)a, v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); const char *out = argv[3]; int nf = atoi(argv[4]);
  memset(&g, 0, sizeof g);
  if (!gb_load(&g, rom, PN_TMP "gafuzz_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gb_run_frame(&g); g.apu.nbuf = 0; }
  gafuzz(fam, emit, NULL);
  gb_run_frame(&g); g.apu.nbuf = 0;
  FILE *f = fopen(out, "wb");
  for (int i = 0; i < nf; i++) { gb_run_frame(&g); fwrite(g.apu.buf, 4, g.apu.nbuf, f); g.apu.nbuf = 0; }
  fclose(f); gb_free(&g); return 0;
}
