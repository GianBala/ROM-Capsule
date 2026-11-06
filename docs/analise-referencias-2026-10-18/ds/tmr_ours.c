#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "game.h"
#include "nds.h"
#include "sys.c" /* run_slice é estática: o quadro termina no fim da linha 262, como o RunFrame do melonDS */
#include "tmr.h"
static NDS g; static int g_cpu9;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (g_cpu9) { if (sz == 4) bus9_wr32(&g, a, v); else bus9_wr16(&g, a, v); } else { if (sz == 4) bus7_wr32(&g, a, v); else bus7_wr16(&g, a, v); } }
static uint32_t rd(void *ctx, uint32_t a, int sz) { (void)ctx; if (g_cpu9) return sz == 4 ? bus9_rd32(&g, a) : bus9_rd16(&g, a); return sz == 4 ? bus7_rd32(&g, a) : bus7_rd16(&g, a); }
static void fr(void *ctx) { (void)ctx; nds_run_frame(&g); g.spu.nbuf = 0; while (g.line != 262) run_slice(&g); while (!(g.dispstat[0] & 2)) run_slice(&g); /* termina depois do HBlank da linha 262, onde o RunFrame do melonDS para */ }
int main(int argc, char **argv) {
  const char *rom = argv[1]; g_cpu9 = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  char path[1024]; snprintf(path, sizeof path, "%s/o.bin", out); FILE *f = fopen(path, "wb");
  for (unsigned s = s0; s < s0 + n; s++) {
    memset(&g, 0, sizeof g);
    char sv[128]; snprintf(sv, sizeof sv, PN_TMP "tmr_ours_%d.sav", (int)getpid());
    if (!nds_load(&g, rom, sv)) return 2;
    for (int i = 0; i < 4; i++) fr(NULL);
    uint32_t rec[TMR_N]; tmr(s, g_cpu9, emit, rd, fr, NULL, rec);
    fwrite(rec, 4, TMR_N, f); nds_free(&g);
  }
  fclose(f); return 0;
}
