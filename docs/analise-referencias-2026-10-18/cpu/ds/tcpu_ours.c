/* (22/10/2026) diferencial de TEMPO da CPU do DS: o nosso lado de tcpu_main_mel.inc (mesmas variáveis de ambiente; T_TIMING=1 liga o modelo de barramento, quando existir). */
#define CG_RELOC 1
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "game.h"
#include "nds.h"
#include "dsgen.h"
static NDS g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int cpu9 = atoi(argv[2]), thumb = atoi(argv[3]); unsigned s0 = atoi(argv[4]), n = atoi(argv[5]); const char *out = argv[6]; int steps = atoi(argv[7]);
  if (getenv("T_CODE")) cg_prog_v = strtoul(getenv("T_CODE"), 0, 16);
  if (getenv("T_BASE")) cg_base_v = strtoul(getenv("T_BASE"), 0, 16);
  memset(&g, 0, sizeof g);
  char sv[128]; snprintf(sv, sizeof sv, PN_TMP "tcpu_ours_%d.sav", (int)getpid());
  if (!nds_load(&g, rom, sv)) return 2;
  for (int i = 0; i < 4; i++) { nds_run_frame(&g); g.spu.nbuf = 0; }
  if (getenv("T_CTRL")) { g.c9.cp_ctrl = (g.c9.cp_ctrl & ~0x000FF085u) | (strtoul(getenv("T_CTRL"), 0, 16) & 0x000FF085u); cpu9_cp15_changed(&g.c9); }
  if (getenv("T_CP15")) { char buf[512]; snprintf(buf, sizeof buf, "%s", getenv("T_CP15"));
    for (char *tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) { unsigned a, v; if (sscanf(tok, "%x=%x", &a, &v) == 2) cp15_write(&g.c9, 0, a >> 8, (a >> 4) & 15, a & 15, v); } }
  if (getenv("T_WRAM")) g.wramcnt = strtoul(getenv("T_WRAM"), 0, 0) & 3; /* como o MapSharedWRAM do lado do melonDS */
  if (getenv("T_TIMING")) g.bus_timing = 1;
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  snprintf(path, sizeof path, "%s/a.bin", out); FILE *fa = fopen(path, "wb"); /* o primeiro acesso a dados de cada passo (0 se não houve) */
  snprintf(path, sizeof path, "%s/w.bin", out); FILE *fw = fopen(path, "wb"); /* as 64 palavras de cada programa, para classificar as instruções */
  static CgProg p;
  Cpu *c = cpu9 ? &g.c9 : &g.c7;
  for (unsigned s = s0; s < s0 + n; s++) {
    cg_make(&p, s, thumb);
    if (getenv("T_PROGFILE")) {
      FILE *pf = fopen(getenv("T_PROGFILE"), "rb"); if (!pf) return 3;
      uint32_t hdr[16]; if (fread(hdr, 4, 16, pf) != 16) return 3;
      memset(p.words, 0, sizeof p.words); if (fread(p.words, 4, 64, pf) == 0) {} fclose(pf);
      for (int i = 0; i < 15; i++) p.r[i] = hdr[i]; p.cpsr = hdr[15];
    }
    fwrite(p.words, 4, 64, fw);
    for (int i = 0; i < 0x800; i += 4) { uint32_t v; memcpy(&v, &p.scratch[i], 4); if (cpu9) bus9_wr32(&g, CG_BASE - 0x400 + i, v); else bus7_wr32(&g, CG_BASE - 0x400 + i, v); }
    if (getenv("T_WORD")) { uint32_t w = strtoul(getenv("T_WORD"), 0, 16); for (int i = 0; i < 24; i++) p.words[i] = w; } /* o mesmo opcode em todas as 24 posições */
    for (int i = 0; i < 64; i++) { if (cpu9) bus9_wr32(&g, CG_PROG + 4 * i, p.words[i]); else bus7_wr32(&g, CG_PROG + 4 * i, p.words[i]); }
    if (getenv("T_DATA")) {
      char buf[600]; snprintf(buf, sizeof buf, "%s", getenv("T_DATA")); char *at = strrchr(buf, '@'); *at = 0;
      FILE *df = fopen(buf, "rb"); uint32_t base = strtoul(at + 1, 0, 16), w;
      if (df) { for (uint32_t k = 0; fread(&w, 4, 1, df) == 1; k += 4) { if (cpu9) bus9_wr32(&g, base + k, w); else bus7_wr32(&g, base + k, w); } fclose(df); }
    }
    cpu_set_cpsr(c, p.cpsr | (thumb ? 0x20 : 0));
    for (int i = 0; i < 15; i++) c->r[i] = p.r[i];
    c->pc = CG_PROG; c->branched = false; c->halted = false; c->retry = false; c->irq_line = false;
    for (int st = 0; st < steps; st++) {
      if (getenv("T_DUMPSEED") && (unsigned)atoi(getenv("T_DUMPSEED")) == s) { fprintf(stderr, "passo %d pc=%08X:", st, c->pc); for (int i = 0; i < 13; i++) fprintf(stderr, " r%d=%08X", i, c->r[i]); fprintf(stderr, "\n"); }
      int64_t before = c->time; uint32_t pcb = c->pc;
      cpu_run(c, c->time + 1);
      uint32_t rec[2] = { pcb, (uint32_t)((c->time - before) >> (cpu9 ? 0 : 1)) }; /* o ARM7 em ciclos do próprio ARM7, como o melonDS */
      fwrite(rec, 4, 2, f);
      uint32_t ad[2] = { c->nacc ? c->acc[0].a : 0, c->nacc ? (uint32_t)c->acc[0].sz | ((uint32_t)c->nacc << 8) | ((uint32_t)c->acc[0].wr << 16) : 0 }; fwrite(ad, 4, 2, fa);
    }
  }
  fclose(f); fclose(fw); fclose(fa); return 0;
}
