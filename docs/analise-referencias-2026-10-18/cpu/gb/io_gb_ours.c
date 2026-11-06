#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
static GB g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; const char *out = argv[3];
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  static const uint8_t pat[4] = {0x00, 0xFF, 0xAA, 0x55};
  for (int ai = 0; ai < 129; ai++) {
    uint16_t addr = ai < 128 ? 0xFF00 + ai : 0xFFFF;
    for (int pi = -1; pi < 4; pi++) {
      memset(&g, 0, sizeof g);
      if (!gb_load(&g, rom, PN_TMP "io_gb_ours.sav")) return 2;
      for (int i = 0; i < 4; i++) { gb_run_frame(&g); g.apu.nbuf = 0; }
      if (pi >= 0) gb_write(&g, addr, pat[pi]);
      fputc(gb_read(&g, addr), f);
      gb_free(&g);
    }
  }
  fclose(f); return 0;
}
