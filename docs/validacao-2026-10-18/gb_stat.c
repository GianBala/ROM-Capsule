/* C09: com STAT = 0x28 (fontes de modo 0 e modo 2), o hardware gera DUAS interrupções STAT por linha visível (entrada no modo 2 e no modo 0) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
int main(void) {
  uint8_t rom[0x8000] = {0}; rom[0x147] = 0x13; rom[0x100] = 0x18; rom[0x101] = 0xFE; /* JR -2: laço */
  FILE *f = fopen("/tmp/val_stat.gb", "wb"); fwrite(rom, 1, sizeof rom, f); fclose(f);
  static GB g; if (!gb_load(&g, "/tmp/val_stat.gb", "/tmp/val_stat.sav")) return 1;
  gb_write(&g, 0xFF45, 200);                 /* LYC fora da faixa visível: nenhuma interrupção por LYC */
  gb_write(&g, 0xFF41, 0x28);                /* modo 0 e modo 2 */
  g.io[0x0F] = 0;
  g.io[0x0F] = 0;
  int por_modo[4] = {0}, total = 0; uint64_t t0 = g.dots;
  while (g.dots - t0 < 5ull * T_PER_FRAME) { gb_step(&g); if (g.io[0x0F] & 2) { por_modo[g.ppu_mode]++; total++; g.io[0x0F] &= ~2; } }
  printf("em 5 quadros: %d interrupções STAT (modo no momento: 0=%d 1=%d 2=%d 3=%d); hardware com STAT=0x28 daria cerca de 5 x 144 x 2 = 1440\n", total, por_modo[0], por_modo[1], por_modo[2], por_modo[3]);
  return 0;
}
