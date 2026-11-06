#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
static GBA g;
int main(int argc, char **argv) {
  for (int off = 0; off < 0x400; off += 2) {
    memset(&g, 0, sizeof g);
    if (!gba_load(&g, argv[1], PN_TMP "iomask_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    uint32_t a = 0x04000000 + off;
    if (getenv("PRE_SOUND")) bus_write16(&g, 0x04000084, 0x80);
    uint16_t r0 = bus_read16(&g, a);
    bus_write16(&g, a, 0xFFFF); uint16_t rf = bus_read16(&g, a);
    bus_write16(&g, a, 0x0000); uint16_t rz = bus_read16(&g, a);
    bus_write16(&g, a, 0x5555); uint16_t r5 = bus_read16(&g, a);
    uint16_t b8 = bus_read8(&g, a) | bus_read8(&g, a + 1) << 8;
    printf("%03X %04X %04X %04X %04X %04X\n", off, r0, rf, rz, r5, b8);
    gba_free(&g);
  }
  return 0;
}
