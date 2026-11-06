#include "game.h"
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include "gba.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static GBA g;
static uint32_t s_;
static uint32_t rnd(void) { s_ ^= s_ << 13; s_ ^= s_ >> 17; s_ ^= s_ << 5; return s_; }
static uint32_t pick(uint32_t n) { return rnd() % n; }
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[2]), n = atoi(argv[3]); const char *out = argv[4];
  memset(&g, 0, sizeof g);
  if (!gba_load(&g, rom, PN_TMP "tmr_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  for (unsigned s = s0; s < s0 + n; s++) {
    s_ = s * 2654435761u ^ 0x9E3779B9u; if (!s_) s_ = 1; for (int i = 0; i < 6; i++) rnd();
    for (int t = 0; t < 4; t++) bus_write16(&g, 0x04000102 + 4 * t, 0);
    bus_write16(&g, 0x04000000, 0x80); bus_write16(&g, 0x04000200, 0); bus_write16(&g, 0x04000202, 0xFFFF); bus_write16(&g, 0x04000208, 0);
    for (int i = 0; i < 256; i++) bus_write32(&g, 0x03000000 + 4 * i, 0xE1A00000);
    bus_write32(&g, 0x03000400, 0xEAFFFFFE);
    cpu_set_cpsr(&g, 0x1F | 0xC0); for (int i = 0; i < 15; i++) g.r[i] = 0;
    g.pc = 0x03000000; g.branched = false; g.halted = false; g.retry = false; g.extra_cycles = 0;
    while ((g.cycles & 1023) != 0) { g.pc = 0x03000000; { int cc = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, cc); } }
    g.pc = 0x03000000;
    uint16_t cnth[4], rel[4];
    for (int t = 0; t < 4; t++) {
      rel[t] = pick(3) == 0 ? 0xFFFF - pick(40) : (uint16_t)rnd();
      cnth[t] = (pick(4)) | (t > 0 && pick(2) ? 4 : 0) | (pick(3) == 0 ? 0x40 : 0) | (pick(5) ? 0x80 : 0);
      bus_write16(&g, 0x04000100 + 4 * t, rel[t]);
    }
    int order[4] = {0, 1, 2, 3}; for (int i = 3; i > 0; i--) { int j = pick(i + 1); int tmp = order[i]; order[i] = order[j]; order[j] = tmp; }
    for (int k = 0; k < 4; k++) { bus_write16(&g, 0x04000102 + 4 * order[k], cnth[order[k]]); if (pick(2)) { int cc = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, cc); }; }
    uint32_t total_steps = 60 + pick(200);
    for (uint32_t st = 0; st < total_steps; st++) {
      { int cc = cpu_step(&g) + g.extra_cycles; g.extra_cycles = 0; gba_advance(&g, cc); };
      if (st % 20 == 19) {
        uint16_t rec[8]; for (int t = 0; t < 4; t++) rec[t] = bus_read16(&g, 0x04000100 + 4 * t); rec[4] = bus_read16(&g, 0x04000202); rec[5] = rec[6] = rec[7] = 0;
        fwrite(rec, 2, 8, f);
      }
    }
    uint16_t pad[8] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; fwrite(pad, 2, 8, f);
  }
  fclose(f); return 0;
}
