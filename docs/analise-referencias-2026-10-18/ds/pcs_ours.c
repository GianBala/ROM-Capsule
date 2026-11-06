/* (22/10/2026) pcs_ours: o nosso lado de pcs_mel.cpp (POKE_DS_TIMING liga a temporização do barramento) */
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "game.h"
#include "nds.h"
static NDS g;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int frames = atoi(argv[2]);
  memset(&g, 0, sizeof g);
  char sv[128]; snprintf(sv, sizeof sv, PN_TMP "pcs_ours_%d.sav", (int)getpid());
  if (!nds_load(&g, rom, sv)) return 2;
  for (int i = 0; i < frames; i++) { nds_run_frame(&g); g.spu.nbuf = 0; printf("%d %08X %08X\n", i + 1, g.c9.pc, g.c7.pc); }
  nds_free(&g); return 0;
}
