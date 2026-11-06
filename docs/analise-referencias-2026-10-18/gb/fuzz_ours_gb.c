#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
#include "gbfuzz.h"
static GB g;
static void emit(void *ctx, uint32_t a, uint8_t v) { (void)ctx; gb_write(&g, (uint16_t)a, v); }
int main(int argc, char **argv) {
  setenv("POKE_DMG_GRAY", "1", 1); /* as comparações com o mGBA são em tons de cinza: o jogo do Game Boy original sai colorido */
  const char *rom = argv[1]; int fam = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  for (unsigned s = s0; s < s0 + n; s++) {
    memset(&g, 0, sizeof g);
    if (!gb_load(&g, rom, PN_TMP "fuzz_ours_gb.sav")) return 2;
    for (int i = 0; i < 4; i++) { gb_run_frame(&g); g.apu.nbuf = 0; }
    gbfuzz(s, fam, emit, NULL);
    for (int i = 0; i < 3; i++) { gb_run_frame(&g); g.apu.nbuf = 0; }
    char p[1024]; snprintf(p, sizeof p, "%s/o_%u.ppm", out, s); FILE *f = fopen(p, "wb"); fprintf(f, "P6\n160 144\n255\n");
    for (int i = 0; i < 160 * 144; i++) { uint32_t c = g.fb[i]; fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f); }
    fclose(f); gb_free(&g);
  }
  return 0;
}
