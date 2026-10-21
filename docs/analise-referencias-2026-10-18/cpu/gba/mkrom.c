/* mkrom IDLE.gba SAIDA.gba THUMB SEMENTE0 N: copia a ROM ociosa e põe a partir de 0x1000 os programas do gerador (um a cada 0x200 bytes) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cpugen_gba.h"
int main(int argc, char **argv) {
  FILE *f = fopen(argv[1], "rb"); static uint8_t img[0x1000 + 0x200 * 4096]; size_t n0 = fread(img, 1, sizeof img, f); fclose(f);
  int thumb = atoi(argv[3]); unsigned s0 = atoi(argv[4]), n = atoi(argv[5]); static CgProg p;
  for (unsigned i = 0; i < n; i++) { cg_make(&p, s0 + i, thumb); memcpy(img + 0x1000 + 0x200 * i, p.words, 80 * 4); }
  size_t len = 0x1000 + 0x200 * (size_t)n; if (len < n0) len = n0;
  f = fopen(argv[2], "wb"); fwrite(img, 1, len, f); fclose(f); return 0;
}
