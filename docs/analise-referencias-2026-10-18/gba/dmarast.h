/* Efeito raster por DMA de HBlank (como os jogos fazem), compartilhado pelo executor do mGBA e pelo do nosso motor. O DMA 3 copia, a cada HBlank, uma unidade (U meias-palavras ou
 * palavras) de uma tabela na IWRAM (0x03000200) para um registrador; a linha i da tabela vale para a linha i + 1. Ligado no VBlank, vale a partir da linha 0. O valor da unidade u na
 * linha i é (((i + 1) * (K + 37 * u)) & M) | C. Variáveis: RASA (destino, hex), RASK, RASM, RASC, RASU (unidades por HBlank), RASDW=1 (palavras). */
#ifndef DMARAST_H
#define DMARAST_H
#include <stdint.h>
#include <stdlib.h>
typedef void (*dr_emit)(void *c, uint32_t a, int sz, uint32_t v);
static void dmarast(dr_emit E, void *c) {
  uint32_t addr = strtoul(getenv("RASA"), 0, 16), k = getenv("RASK") ? atoi(getenv("RASK")) : 4;
  uint32_t m = getenv("RASM") ? strtoul(getenv("RASM"), 0, 0) : 0xFFFFFFFFu, c0 = getenv("RASC") ? strtoul(getenv("RASC"), 0, 0) : 0;
  int u = getenv("RASU") ? atoi(getenv("RASU")) : 1, w = getenv("RASDW") != NULL, sz = w ? 4 : 2;
  for (int i = 0; i < 160; i++) for (int j = 0; j < u; j++) E(c, 0x03000200 + (i * u + j) * sz, sz, (((i + 1) * (k + 37 * j)) & m) | c0);
  E(c, 0x040000D4, 4, 0x03000200); E(c, 0x040000D8, 4, addr);
  uint32_t ctrl = 0x8000 | (2 << 12) | (1 << 9) | ((u > 1 ? 3 : 2) << 5) | (w ? 1 << 10 : 0); /* ligado, HBlank, repete, destino: reinicia (varias unidades) ou fixo */
  E(c, 0x040000DC, 4, (ctrl << 16) | (uint32_t)u);
}
#endif
