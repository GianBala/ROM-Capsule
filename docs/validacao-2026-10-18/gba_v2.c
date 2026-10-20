#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "game.h"
#include "gba.h"
bool bios_swi(GBA *g, int num);
static GBA g;
int main(int argc, char **argv) {
  const char *t = argv[1]; memset(&g, 0, sizeof g);
  if (!strcmp(t, "c08")) {
    bus_write16(&g, 0x04000084, 0x80);            /* liga o som */
    bus_write16(&g, 0x04000062, 0xF000);          /* canal 1: volume 15 */
    bus_write16(&g, 0x04000064, 0x8000 | 0x400);  /* trigger */
    printf("antes:  SOUNDCNT_X=%04X ch1=%d\n", bus_read16(&g, 0x04000084), g.apu.ch[0].on);
    g.r[0] = 0x40; bios_swi(&g, 0x01);
    printf("depois (RegisterRamReset bit 6): SOUNDCNT_X=%04X ch1=%d (esperado 0000 e 0)\n", bus_read16(&g, 0x04000084), g.apu.ch[0].on);
  }
  if (!strcmp(t, "c08b")) { /* bit 7 deve reiniciar DMA/timers/interrupções */
    bus_write16(&g, 0x04000200, 0x0001); bus_write16(&g, 0x04000208, 1);  /* IE e IME */
    bus_write16(&g, 0x04000100, 0x1234); bus_write16(&g, 0x04000102, 0x0080); /* timer 0 */
    g.r[0] = 0x80; bios_swi(&g, 0x01);
    printf("depois do bit 7: IE=%04X IME=%04X TM0CNT_L=%04X TM0CNT_H=%04X (GBATEK: 'all other registers' = 0)\n", bus_read16(&g, 0x04000200), bus_read16(&g, 0x04000208), bus_read16(&g, 0x04000100), bus_read16(&g, 0x04000102));
  }
  if (!strcmp(t, "c13")) { g.apu.wave_pos = INT_MAX; g.apu.ch[2].on = true; g.apu.master_on = true; apu_step(&g, 4096); printf("wave_pos=%d\n", g.apu.wave_pos); }
  return 0;
}
