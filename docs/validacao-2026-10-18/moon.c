#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "game.h"
#include "gb.h"
int main(int argc, char **argv) {
  for (int a = 1; a < argc; a++) {
    static GB g; char sav[64]; snprintf(sav, sizeof sav, "/tmp/val_moon_%d.sav", getpid());
    if (!gb_load(&g, argv[a], sav)) { printf("%-60s não carregou\n", argv[a]); continue; }
    g.rtc.wall = false;
    bool fim = false, ok = false;
    for (uint64_t limit = g.dots + 10ull * 60 * T_PER_FRAME; g.dots < limit;) {
      if (gb_read(&g, g.pc) != 0x40) { gb_step(&g); continue; }
      ok = g.r[0] == 3 && g.r[1] == 5 && g.r[2] == 8 && g.r[3] == 13 && g.r[4] == 21 && g.r[5] == 34; fim = true;
      break;
    }
    printf("%-62s %s\n", strstr(argv[a], "acceptance/") ? strstr(argv[a], "acceptance/") + 11 : argv[a], !fim ? "TEMPO ESGOTADO" : ok ? "PASSOU" : "FALHOU (B,C,D,E,H,L = 42 = falha)");
    gb_free(&g); remove(sav);
  }
  return 0;
}
