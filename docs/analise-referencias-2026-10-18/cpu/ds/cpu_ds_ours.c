
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "nds.h"
#include "dsgen.h"
static NDS g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int cpu9 = atoi(argv[2]), thumb = atoi(argv[3]); unsigned s0 = atoi(argv[4]), n = atoi(argv[5]); const char *out = argv[6]; int steps = atoi(argv[7]);
  memset(&g, 0, sizeof g);
  if (!nds_load(&g, rom, PN_TMP "cpu_ds_ours.sav")) return 2;
  for (int i = 0; i < 4; i++) { nds_run_frame(&g); g.spu.nbuf = 0; }
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  static CgProg p;
  Cpu *c = cpu9 ? &g.c9 : &g.c7;
  for (unsigned s = s0; s < s0 + n; s++) {
    cg_make(&p, s, thumb);
    for (int i = 0; i < 0x800; i += 4) { uint32_t v; memcpy(&v, &p.scratch[i], 4); if (cpu9) bus9_wr32(&g, CG_BASE - 0x400 + i, v); else bus7_wr32(&g, CG_BASE - 0x400 + i, v); }
    for (int i = 0; i < 64; i++) { if (cpu9) bus9_wr32(&g, CG_PROG + 4 * i, p.words[i]); else bus7_wr32(&g, CG_PROG + 4 * i, p.words[i]); }
    if (getenv("DS_WORD")) { p.words[0] = strtoul(getenv("DS_WORD"), 0, 16); if (cpu9) bus9_wr32(&g, CG_PROG, p.words[0]); else bus7_wr32(&g, CG_PROG, p.words[0]); p.r[5] = 0xFFFFFFFF; p.r[11] = 0x14; p.r[1] = 0; }
    cpu_set_cpsr(c, p.cpsr | (thumb ? 0x20 : 0));
    for (int i = 0; i < 15; i++) c->r[i] = p.r[i];
    c->pc = CG_PROG; c->branched = false; c->halted = false; c->retry = false; c->irq_line = false;
    for (int st = 0; st < steps; st++) {
      if (getenv("DS_STEP") && st == atoi(getenv("DS_STEP"))) { fprintf(stderr, "pre:"); for (int i = 0; i < 15; i++) fprintf(stderr, " r%d=%08X", i, c->r[i]); fprintf(stderr, " pc=%08X cpsr=%08X\n", c->pc, c->cpsr); for (uint32_t a = CG_BASE - 0x20; a < CG_BASE + 0x40; a += 4) fprintf(stderr, " [%08X]=%08X", a, cpu9 ? bus9_rd32(&g, a) : bus7_rd32(&g, a)); fprintf(stderr, "\n"); }
      cpu_run(c, c->time + 1);
      uint32_t rec[17]; for (int i = 0; i < 15; i++) rec[i] = c->r[i];
      rec[15] = c->pc; rec[16] = c->cpsr;
      fwrite(rec, 4, 17, f);
    }
    uint32_t h = 2166136261u; for (uint32_t a = CG_BASE - 0x400; a < CG_BASE + 0x400; a += 4) h = (h ^ (cpu9 ? bus9_rd32(&g, a) : bus7_rd32(&g, a))) * 16777619u;
    fwrite(&h, 4, 1, f);
  }
  fclose(f); return 0;
}
