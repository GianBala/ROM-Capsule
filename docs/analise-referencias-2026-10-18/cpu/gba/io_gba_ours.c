#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "iofuzz_gba.h"
static GBA g;
static void emit(void *c, uint32_t a, int sz, uint32_t v) { (void)c; if (sz == 4) bus_write32(&g, a, v); else if (sz == 2) bus_write16(&g, a, (uint16_t)v); else bus_write8(&g, a, (uint8_t)v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[2]), n = atoi(argv[3]); const char *out = argv[4];
  FILE *f = fopen(out, "wb");
  for (unsigned s = s0; s < s0 + n; s++) {
    memset(&g, 0, sizeof g);
    if (!gba_load(&g, rom, PN_TMP "io_gba_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    iofuzz(s, emit, NULL);
    gba_run_frame(&g); g.apu.nbuf = 0;
    uint16_t rb[0x200]; for (int i = 0; i < 0x200; i++) rb[i] = (uint16_t)bus_read16(&g, 0x04000000 + 2 * i);
    fwrite(rb, 2, 0x200, f);
    gba_free(&g);
  }
  fclose(f); return 0;
}
