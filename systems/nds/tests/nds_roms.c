/* Roda a ROM de testes de terceiros "rockwrestler" (RockPolish/rockwrestler) no motor, sem janela.
 * A ROM tem um menu (categoria, depois teste); cada teste que passa deixa a tela de cima só com "OK" no canto.
 * Aqui cada teste começa de uma máquina nova, navega o menu pelos botões e compara a tela inteira com a tela "OK".
 * Uso: nds_roms [ROM.nds] [--dump DIR]   (--dump grava a tela de cima de cada teste em DIR/NN.ppm para olhar as falhas) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nds.h"

enum { BOOT_FRAMES = 90, HOLD = 4, GAP = 8, RUN_FRAMES = 240 };
/* FNV-1a da tela de cima com só "OK" (cores de 6 bits expandidas para 8): fundo cinza e o texto no canto (a ROM é fixada por SHA-256 em scripts/fetch-nds-tests.sh) */
static const uint32_t OK_SCREEN = 0xEFDE9E12u;

static const struct { const char *category; int index; int tests; const char *names[11]; } SUITES[] = {
  {"ARMv4", 0, 1, {"condition codes"}},
  {"ARMv5", 1, 11, {"CLZ", "QADD, QSUB", "QDADD, QDSUB", "SMULxy", "SMLAxy", "SMULWy", "SMLAWy", "SMLALxy", "BLX", "LDR/POP/LDM r15", "LDM/STM"}},
  {"IPC", 2, 3, {"IPCSYNC", "IPCFIFO", "IPCFIFO IRQ"}},
  {"DS MATH", 3, 5, {"SQRT 32", "SQRT 64", "DIV 32/32", "DIV 64/32", "DIV 64/64"}},
  {"MEMORY", 4, 3, {"WRAMCNT", "VRAMCNT", "TCM"}},
};

static NDS n;

static void frames(int count) { for (int i = 0; i < count; i++) nds_run_frame(&n); }
static void press(uint16_t key) { nds_set_keys(&n, key); frames(HOLD); nds_set_keys(&n, 0); frames(GAP); }

static uint32_t top_screen_hash(uint32_t *out_nongray) {
  const uint32_t *fb = n.fb[(n.powcnt1 & 0x8000) ? 0 : 1];
  uint32_t h = 2166136261u, bg = fb[SCREEN_W * (SCREEN_H - 1)], other = 0;
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { h = (h ^ fb[i]) * 16777619u; other += fb[i] != bg; }
  *out_nongray = other;
  return h;
}

static void dump(const char *dir, int k) {
  char path[600];
  snprintf(path, sizeof path, "%s/%02d.ppm", dir, k);
  FILE *f = fopen(path, "wb");
  if (!f) return;
  const uint32_t *fb = n.fb[(n.powcnt1 & 0x8000) ? 0 : 1];
  fprintf(f, "P6\n256 192\n255\n");
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) fprintf(f, "%c%c%c", (fb[i] >> 16) & 255, (fb[i] >> 8) & 255, fb[i] & 255);
  fclose(f);
}

int main(int argc, char **argv) {
  const char *rom = "build/nds-tests/rockwrestler.nds", *dumpdir = NULL;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--dump") && i + 1 < argc) dumpdir = argv[++i];
    else rom = argv[i];
  }
  int fails = 0, ran = 0;
  for (size_t s = 0; s < sizeof SUITES / sizeof *SUITES; s++) {
    for (int t = 0; t < SUITES[s].tests; t++) {
      if (!nds_load(&n, rom, "")) { fprintf(stderr, "não consegui carregar %s (rode scripts/fetch-nds-tests.sh)\n", rom); return 2; }
      /* a ROM foi feita para o estado que um carregador de flashcart deixa: a pilha do ARM9 fica em 0x0380F000, na WRAM compartilhada.
       * O BIOS entrega essa memória ao ARM7 (os jogos de verdade dependem disso), então o teste a devolve ao ARM9 antes de começar. */
      n.wramcnt = 0;
      frames(BOOT_FRAMES);
      for (int i = 0; i < SUITES[s].index; i++) press(KEY_DOWN);
      press(KEY_A);
      for (int i = 0; i < t; i++) press(KEY_DOWN);
      press(KEY_A);
      frames(RUN_FRAMES);
      uint32_t other, h = top_screen_hash(&other);
      bool ok = h == OK_SCREEN;
      printf("%s %s / %s%s\n", ok ? "ok:     " : "FALHOU: ", SUITES[s].category, SUITES[s].names[t], ok ? "" : " (a tela não é só 'OK')");
      if (!ok && other == 0) printf("        tela vazia: o teste não terminou em %d quadros\n", RUN_FRAMES);
      if (dumpdir) dump(dumpdir, ran);
      fails += !ok;
      ran++;
      nds_free(&n);
    }
  }
  printf("\n%d de %d testes da ROM passaram\n", ran - fails, ran);
  return fails != 0;
}
