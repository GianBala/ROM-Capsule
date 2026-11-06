/* hdl_ours ROM: progresso do HDMA por linha no nosso motor do Color (variáveis HD_L, HD_N, HD_HB; ver hdl.h). */
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
#include "hdl.h"
static GB g;
int main(int argc, char **argv) {
  int l = getenv("HD_L") ? atoi(getenv("HD_L")) : 100, n = getenv("HD_N") ? atoi(getenv("HD_N")) : 22, hb = getenv("HD_HB") ? atoi(getenv("HD_HB")) : 1, lines = getenv("HD_LINES") ? atoi(getenv("HD_LINES")) : 200;
  if (!gb_load(&g, argv[1], PN_TMP "hdl_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gb_run_frame(&g); g.apu.nbuf = 0; }
  for (int k = 0; k < 64; k++) for (int j = 0; j < 16; j++) gb_write(&g, 0xC000 + 16 * k + j, k + 1);
  for (int a = 0; a < 0x800; a++) g.vram[0x1800 + a] = 0;
  uint8_t prog[64]; int np = hd_prog(prog, l, n, hb); for (int i = 0; i < np; i++) gb_write(&g, 0xC800 + i, prog[i]);
  g.pc = 0xC800; g.sp = 0xCFE0; g.ime = false; g.halted = false;
  int last = gb_read(&g, 0xFF44), seen = 0, tr = getenv("HD_TRACE") != NULL, rec = 0, k = 0; uint16_t endpc = 0xC800 + np - 2;
  for (int st = 0; st < 400000 && seen < lines; st++) {
    if (tr) { if (g.pc == endpc) rec = 1; if (rec && k < 400) { printf("passo %3d t=%llu\n", k++, (unsigned long long)g.dots); } }
    cpu_step(&g);
    if (tr) continue;
    int ly = gb_read(&g, 0xFF44);
    if (ly != last) { last = ly; seen++; int blocks = 0; for (int k = 0; k < 64; k++) if (g.vram[0x1800 + 16 * k]) blocks++; printf("LY %3d HDMA5 %02x blocos %2d\n", ly, gb_read(&g, 0xFF55), blocks); }
  }
  return 0;
}
