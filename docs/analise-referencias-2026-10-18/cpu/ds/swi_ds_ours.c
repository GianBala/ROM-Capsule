
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "nds.h"
#include "dsswigen.h"
static NDS g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int cpu9 = atoi(argv[2]), which = atoi(argv[3]); unsigned s0 = atoi(argv[4]), n = atoi(argv[5]); const char *out = argv[6];
  memset(&g, 0, sizeof g);
  if (!nds_load(&g, rom, PN_TMP "swi_ds_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { nds_run_frame(&g); g.spu.nbuf = 0; }
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  static SwiCase c;
  Cpu *cp = cpu9 ? &g.c9 : &g.c7;
#define W8(a, v) (cpu9 ? bus9_wr8(&g, a, v) : bus7_wr8(&g, a, v))
#define W32(a, v) (cpu9 ? bus9_wr32(&g, a, v) : bus7_wr32(&g, a, v))
#define R32(a) (cpu9 ? bus9_rd32(&g, a) : bus7_rd32(&g, a))
#define R8(a) (cpu9 ? bus9_rd8(&g, a) : bus7_rd8(&g, a))
  for (unsigned s = s0; s < s0 + n; s++) {
    sg_make(&c, s, which);
    for (int i = 0; i < 0x400; i++) { W8(SRC + i, c.src[i]); W8(DST + i, c.dst0[i]); }
    for (int i = 0; i < 0x100; i++) W8(SRC2 + i, c.src2[i]);
    W32(0x02001000u, 0xEF000000u | ((uint32_t)c.swi << 16)); W32(0x02001004u, 0xEAFFFFFE);
    for (int i = 0; i < 4; i++) cp->r[i] = c.r[i];
    cpu_set_cpsr(cp, 0x1F | 0xC0);
    cp->pc = 0x02001000u; cp->branched = false; cp->halted = false; cp->retry = false; cp->irq_line = false;
    cpu_run(cp, cp->time + 1);
    uint32_t rec[6]; for (int i = 0; i < 4; i++) rec[i] = cp->r[i];
    uint32_t h1 = 2166136261u; for (int i = 0; i < 0x400; i += 4) h1 = (h1 ^ R32(DST + i)) * 16777619u; rec[4] = h1;
    uint32_t h2 = 2166136261u; for (int i = 0; i < 0x400; i += 4) h2 = (h2 ^ R32(SRC + i)) * 16777619u; rec[5] = h2;
    fwrite(rec, 4, 6, f); { uint8_t d[0x400]; for (int i = 0; i < 0x400; i++) d[i] = R8(DST + i); fwrite(d, 1, 0x400, f); }
  }
  fclose(f); return 0;
}
