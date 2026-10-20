#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "game.h"
#include "gb.h"
static void mk(const char *p, size_t n, int type, int ramcode) {
  uint8_t *b = calloc(1, n); b[0x147] = type; b[0x149] = ramcode;
  FILE *f = fopen(p, "wb"); fwrite(b, 1, n, f); fclose(f); free(b);
}
int main(int argc, char **argv) {
  static GB a, b; const char *rom = "/tmp/val_r2.gb"; mk(rom, 0x8000, 0x13, 3);
  const char *sav = argv[1];
  int oka = gb_load(&a, rom, sav), okb = gb_load(&b, rom, sav);
  printf("primeira=%d segunda=%d (lock_fd a=%d b=%d busy_b=%d)\n", oka, okb, a.lock_fd, b.lock_fd, b.lock_busy);
  return 0;
}
