/* Roda as ROMs de teste de terceiros (CPU, memória, BIOS, saves) e confere o resultado.
 * Cada ROM termina num laço ocioso com o número do primeiro teste que falhou em r12 (0 = todos passaram). */
#include <stdio.h>
#include <string.h>

#include "testcompat.h"

#include "game.h"
#include "gba.h"

static GBA g;

int main(int argc, char **argv) {
  int fails = 0;
  char sav[96];
  snprintf(sav, sizeof sav, PN_TMP GAME_BIN "_romtest_%d.sav", (int)getpid());
  for (int i = 1; i < argc; i++) {
    const char *base = strrchr(argv[i], '/');
    base = base ? base + 1 : argv[i];
    remove(sav);
    if (!gba_load(&g, argv[i], sav)) { printf("FALHOU: %s (não abriu)\n", base); fails++; continue; }
    for (int f = 0; f < 700; f++) gba_run_frame(&g);
    uint32_t pc = g.pc;
    gba_run_frame(&g);
    int ink = 0;
    for (int p = 0; p < SCREEN_W * SCREEN_H; p++) ink += g.fb[p] != 0xFFFFFFFF;
    bool ok = g.r[12] == 0 && g.pc == pc && ink > 200; /* passou, está parado no laço final e escreveu o texto na tela */
    if (ok) printf("ok: %s\n", base);
    else { printf("FALHOU: %s (teste %u, pc=%08X, pixels escritos=%d)\n", base, g.r[12], g.pc, ink); fails++; }
    gba_free(&g);
    remove(sav);
  }
  printf(fails ? "\n%d FALHA(S)\n" : "\ntodas as ROMs de teste passaram\n", fails);
  return fails != 0;
}
