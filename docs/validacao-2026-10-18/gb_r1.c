/* R1: ROM truncada aceita pelo GB/GBC; R2: falha na trava; R3: erro de gravação; C05: save de tamanho inesperado; C16: vazamento */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "game.h"
#include "gb.h"
static void mk(const char *p, size_t n, int type, int ramcode) {
  uint8_t *b = calloc(1, n); b[0x147] = type; b[0x148] = 0; b[0x149] = ramcode;
  FILE *f = fopen(p, "wb"); fwrite(b, 1, n, f); fclose(f); free(b);
}
int main(int argc, char **argv) {
  const char *t = argv[1];
  static GB g;
  if (!strcmp(t, "rom336")) { mk("/tmp/val_a.gb", 0x150, 0x13, 0); int ok = gb_load(&g, "/tmp/val_a.gb", "/tmp/val_a.sav"); printf("load=%d bancos=%u tamanho=%zu\n", ok, g.rom_banks, g.rom_size); if (ok) { printf("lendo 0x0150...\n"); fflush(stdout); printf("v=%02X\n", gb_read(&g, 0x150)); } }
  if (!strcmp(t, "rom6000")) { mk("/tmp/val_b.gb", 0x6000, 0x13, 0); int ok = gb_load(&g, "/tmp/val_b.gb", "/tmp/val_b.sav"); printf("load=%d bancos=%u tamanho=%zu\n", ok, g.rom_banks, g.rom_size); if (ok) { g.rom_bank = 1; printf("v=%02X\n", gb_read(&g, 0x7FFF)); } }
  return 0;
}
