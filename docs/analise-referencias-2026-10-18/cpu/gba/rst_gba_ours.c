#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "rstgen.h"
static GBA g;
static uint32_t hash(uint32_t base, uint32_t n) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i += 4) h = (h ^ bus_read32(&g, base + i)) * 16777619u; return h; }
int main(int argc, char **argv) {
  const char *rom = argv[1]; int swi = atoi(argv[2]); uint32_t flags = strtoul(argv[3], 0, 0), seed = atoi(argv[4]); int sel = atoi(argv[5]); const char *out = argv[6];
  memset(&g, 0, sizeof g);
  if (!gba_load(&g, rom, PN_TMP "rst_gba_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
  rs_s = seed * 2654435761u ^ 0x9E3779B9u; if (!rs_s) rs_s = 1;
  for (uint32_t off = 0; off < RST_IO_END; off += 2) if (!rs_skip(off)) bus_write16(&g, 0x04000000 + off, rs_val(off));
  for (uint32_t a = 0; a < 0x400; a += 4) { bus_write32(&g, 0x05000000 + a, 0x00010001 * (rs_rnd() | 1)); bus_write32(&g, 0x07000000 + a, rs_rnd() | 0x01010101); }
  for (uint32_t a = 0; a < 0x18000; a += 4) bus_write32(&g, 0x06000000 + a, rs_rnd() | 0x01010101);
  for (uint32_t a = 0; a < 0x40000; a += 0x40) bus_write32(&g, 0x02000000 + a, rs_rnd() | 1);
  for (uint32_t a = 0x10; a < 0x7E00; a += 0x40) bus_write32(&g, 0x03000000 + a, rs_rnd() | 1);
  for (uint32_t a = 0x7E00; a < 0x8000; a += 4) bus_write32(&g, 0x03000000 + a, 0x11110000 | (a & 0xFFFF));
  bus_write8(&g, 0x03007FFA, (uint8_t)sel);
  bus_write32(&g, 0x03000000, 0xEF000000 | (uint32_t)swi << 16);
  cpu_set_cpsr(&g, 0x1F | 0xC0);
  g.r[0] = flags; g.pc = 0x03000000; g.branched = false; g.halted = false; g.retry = false;
  cpu_step(&g);
  char path[1024]; snprintf(path, sizeof path, "%s/o.txt", out); FILE *f = fopen(path, "w");
  fprintf(f, "pc %08X\ncpsr %08X\n", g.pc, g.cpsr);
  for (int i = 0; i < 16; i++) fprintf(f, "r%d %08X\n", i, i == 15 ? g.pc : g.r[i]);
  for (uint32_t off = 0; off < RST_IO_END; off += 2) fprintf(f, "io %03X %04X\n", off, bus_read16(&g, 0x04000000 + off));
  fprintf(f, "pal %08X\noam %08X\nvram %08X\newram %08X\niwram %08X\niwtop %08X\n", hash(0x05000000, 0x400), hash(0x07000000, 0x400), hash(0x06000000, 0x18000), hash(0x02000000, 0x40000), hash(0x03000010, 0x7DF0), hash(0x03007E00, 0x200));
  fclose(f); return 0;
}
