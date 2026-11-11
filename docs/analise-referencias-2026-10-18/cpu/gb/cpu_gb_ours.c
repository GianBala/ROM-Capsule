#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
#include "cpugen_gb.h"
static GB g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5]; int steps = atoi(argv[6]);
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb"); snprintf(path, sizeof path, "%s/oc.bin", out); FILE *fc = fopen(path, "wb");
  static GbCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    cg_make(&c, s);
    if (s > s0) gb_free(&g);
    memset(&g, 0, sizeof g);
    if (!gb_load(&g, rom, PN_TMP "cpu_gb_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { gb_run_frame(&g); g.apu.nbuf = 0; }
    gb_write(&g, 0xFF40, 0); gb_write(&g, 0xFFFF, 0); gb_write(&g, 0xFF0F, 0); gb_write(&g, 0xFF07, 0);
    for (int a = 0xC000; a < 0xE000; a++) gb_write(&g, a, 0);
    for (int a = 0x8000; a < 0xA000; a++) gb_write(&g, a, 0);
    for (int a = 0xFE00; a < 0xFEA0; a++) gb_write(&g, a, 0);
    for (int i = 0; i < 96; i++) gb_write(&g, PROG + i, c.prog[i]);
    for (int i = 0; i < 0x100; i++) gb_write(&g, SCR + i, c.scratch[i]);
    for (int i = 0; i < 0x20; i++) gb_write(&g, STACK + i, c.stackmem[i]);
    for (int i = 0; i < 0x7F; i++) gb_write(&g, 0xFF80 + i, c.hram[i]);
    for (int i = 0; i < 16; i++) gb_write(&g, 0xFF30 + i, 0x5A + i);
    g.r[7] = c.a; g.f = c.f; g.r[0] = c.b; g.r[1] = c.c; g.r[2] = c.d; g.r[3] = c.e; g.r[4] = c.h; g.r[5] = c.l; g.sp = c.sp; g.pc = PROG;
    g.ime = c.ime; g.ei_delay = 0; g.halted = false; g.halt_bug = false;
    uint32_t cyc = 0;
    for (int st = 0; st < steps; st++) {
      uint16_t opc = gb_read(&g, g.pc) | gb_read(&g, (uint16_t)(g.pc + 1)) << 8;
      cyc += (uint32_t)cpu_step(&g) * 8;
      uint16_t rec[12] = {g.r[7], g.f, g.r[0], g.r[1], g.r[2], g.r[3], g.r[4], g.r[5], g.sp, g.pc, (uint16_t)g.ime, opc};
      fwrite(rec, 2, 12, f); fwrite(&cyc, 4, 1, fc);
    }
    uint32_t hs[4]; static const uint32_t rg[4][2] = {{0xC000, 0x2000}, {0xFF80, 0x7F}, {0x8000, 0x2000}, {0xFE00, 0xA0}};
    for (int k = 0; k < 4; k++) { uint32_t h = 2166136261u; for (uint32_t a = 0; a < rg[k][1]; a++) h = (h ^ gb_cpu_read(&g, rg[k][0] + a)) * 16777619u /* a visão da CPU, como o busRead8 do mGBA: com um DMA em andamento a OAM lê 0xFF */; hs[k] = h; }
    fwrite(hs, 4, 4, f);
    if (getenv("GB_DUMP")) { FILE *fd = fopen(getenv("GB_DUMP"), "wb"); for (int a = 0x8000; a < 0xA000; a++) fputc(gb_read(&g, a), fd); for (int a = 0xC000; a < 0xE000; a++) fputc(gb_read(&g, a), fd); for (int a = 0xFE00; a < 0xFEA0; a++) fputc(gb_read(&g, a), fd); fclose(fd); }
  }
  fclose(f); fclose(fc); return 0;
}
