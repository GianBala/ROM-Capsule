#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
#include "hdgen.h"
static GB g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[2]), n = atoi(argv[3]); const char *out = argv[4];
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  static HdCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    hg_make(&c, s);
    memset(&g, 0, sizeof g);
    if (!gb_load(&g, rom, PN_TMP "hd_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { gb_run_frame(&g); g.apu.nbuf = 0; }
    gb_write(&g, 0xFF40, 0); gb_write(&g, 0xFFFF, 0); gb_write(&g, 0xFF0F, 0);
    for (int a = 0xC000; a < 0xE000; a++) gb_write(&g, a, 0);
    for (int i = 0; i < 0x200; i++) gb_write(&g, 0xC000 + i, c.wram[i]);
    for (int i = 0; i < 0x200; i++) gb_write(&g, 0xD000 + i, c.wram[(i * 7 + 3) & 0x1FF]);
    gb_write(&g, 0xFF4F, 0); for (int a = 0x8000; a < 0xA000; a++) gb_write(&g, a, 0);
    gb_write(&g, 0xFF4F, 1); for (int a = 0x8000; a < 0xA000; a++) gb_write(&g, a, 0); gb_write(&g, 0xFF4F, 0);
    for (int i = 0; i < c.nprog; i++) gb_write(&g, 0xC800 + i, c.prog[i]);
    gb_write(&g, 0xFF40, c.lcdc);
    for (int i = 0; i < 64; i++) gb_write(&g, 0xCF00 + i, 0x00);
    g.pc = 0xCF00; g.sp = 0xCFE0; g.ime = false; g.halted = false;
    uint32_t cyc = 0;
    if (c.lcdc) { int gg = 0; while (gb_read(&g, 0xFF44) != c.ly_wait && gg++ < 100000) { g.pc = 0xCF00; cpu_step(&g); } }
    g.pc = 0xC800;
    uint32_t rec[8] = {0};
    int nst = c.nprog + 4;
    for (int st = 0; st < nst; st++) cyc += (uint32_t)cpu_step(&g) * 8;
    rec[0] = cyc;
    for (int st = 0; st < c.wait_steps; st++) cyc += (uint32_t)cpu_step(&g) * 8;
    rec[1] = cyc;
    rec[2] = gb_read(&g, 0xFF55);
    uint32_t h0 = 2166136261u, h1 = 2166136261u;
    gb_write(&g, 0xFF4F, 0); for (int a = 0x8000; a < 0xA000; a++) h0 = (h0 ^ gb_read(&g, a)) * 16777619u;
    gb_write(&g, 0xFF4F, 1); for (int a = 0x8000; a < 0xA000; a++) h1 = (h1 ^ gb_read(&g, a)) * 16777619u;
    rec[3] = h0; rec[4] = h1;
    if (getenv("HD_DUMP")) { FILE *fd = fopen(getenv("HD_DUMP"), "wb"); gb_write(&g, 0xFF4F, 0); for (int a = 0x8000; a < 0xA000; a++) fputc(gb_read(&g, a), fd); gb_write(&g, 0xFF4F, 1); for (int a = 0x8000; a < 0xA000; a++) fputc(gb_read(&g, a), fd); fclose(fd); }
    fwrite(rec, 4, 8, f); gb_free(&g);
  }
  fclose(f); return 0;
}
