/* hardware (mooneye ei_sequence, passa em todos os modelos): EI; EI;... -> a interrupção é atendida logo depois do SEGUNDO EI (endereço de retorno 0x01A2 no teste) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
int main(void) {
  uint8_t rom[0x8000] = {0}; rom[0x147] = 0x13; rom[0x148] = 0; rom[0x149] = 0;
  rom[0x1A0] = 0xFB; for (int i = 1; i < 18; i++) rom[0x1A0 + i] = 0xFB; for (int i = 18; i < 30; i++) rom[0x1A0 + i] = 0x00;
  rom[0x58] = 0xE9; /* JP (HL): só para parar */
  FILE *f = fopen("/tmp/val_ei.gb", "wb"); fwrite(rom, 1, sizeof rom, f); fclose(f);
  static GB g; if (!gb_load(&g, "/tmp/val_ei.gb", "/tmp/val_ei.sav")) return 1;
  g.pc = 0x1A0; g.ime = false; g.ei_delay = 0; g.io[0x0F] = 0x08; g.ie = 0x08;
  for (int i = 0; i < 40; i++) {
    uint16_t pc0 = g.pc; cpu_step(&g);
    if (g.pc == 0x58) { uint16_t ret = gb_read(&g, g.sp) | gb_read(&g, g.sp + 1) << 8; printf("interrupção atendida após %d passos; endereço de retorno = %04X (hardware: 01A2)\n", i + 1, ret); return ret == 0x01A2 ? 0 : 1; }
    (void)pc0;
  }
  puts("a interrupção NÃO foi atendida em 40 passos"); return 2;
}
