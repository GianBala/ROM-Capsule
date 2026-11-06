#include "game.h"
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include "gb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static GB g;
/* shot_mgba MODELO FRAMES SAIDA ROM... : por ROM grava o hash da tela inteira (8 bytes), o bitmap mono (lum < 128) do canto 80x8 (80 bytes) e as classes de 4 tons (80x8) */
static uint64_t fnv(const uint8_t *p, size_t n) { uint64_t h = 1469598103934665603ull; for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull; return h; }
int main(int argc, char **argv) {
  setenv("POKE_DMG_GRAY", "1", 1); /* as comparações com o mGBA são em tons de cinza: o jogo do Game Boy original sai colorido */
  int frames = atoi(argv[2]); FILE *f = fopen(argv[3], "wb");
  FILE *ff = getenv("FULL") ? fopen(getenv("FULL"), "wb") : NULL;
  for (int ri = 4; ri < argc; ri++) {
    memset(&g, 0, sizeof g);
    if (!gb_load(&g, argv[ri], PN_TMP "shot_ours.sav")) { uint8_t z[8 + 80 + 640] = {0}; z[0] = 0xFE; fwrite(z, 1, sizeof z, f); if (ff) { static uint8_t zz[160*144*3]; fwrite(zz, 1, sizeof zz, ff); } continue; }
    for (int i = 0; i < frames; i++) { gb_run_frame(&g); g.apu.nbuf = 0; }
    uint8_t rgb[160 * 144 * 3]; for (int y = 0; y < 144; y++) for (int x = 0; x < 160; x++) { uint32_t c = g.fb[y * 160 + x]; uint8_t *q = rgb + (y * 160 + x) * 3; q[0] = c >> 16; q[1] = c >> 8; q[2] = c; }
    uint64_t h = fnv(rgb, sizeof rgb); fwrite(&h, 8, 1, f);
    if (ff) { fwrite(rgb, 1, sizeof rgb, ff); }
    uint8_t mono[80], cls[640]; memset(mono, 0, sizeof mono);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 80; x++) {
      uint8_t *q = rgb + (y * 160 + x) * 3; int lum = (q[0] * 30 + q[1] * 59 + q[2] * 11) / 100;
      cls[y * 80 + x] = lum >= 212 ? 0 : lum >= 128 ? 1 : lum >= 43 ? 2 : 3;
      mono[(x / 8) * 8 + y] = (mono[(x / 8) * 8 + y] << 1) | (lum < 128);
    }
    fwrite(mono, 1, 80, f); fwrite(cls, 1, 640, f);
    gb_free(&g);
  }
  fclose(f); if (ff) fclose(ff); return 0;
}
