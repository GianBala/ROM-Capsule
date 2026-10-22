/* Captura de tela do DS (DISPCAPCNT): cena 2D do motor A, bancos C e D como LCDC com conteúdo aleatório, captura com fontes, mistura, tamanho e
 * deslocamentos sorteados; o registro guarda DISPCAPCNT e os hashes de cada 16 KB dos quatro bancos (depois de remapeá-los como LCDC). */
#include "dsfuzz2d.h"
typedef uint32_t (*rd_fn)(void *ctx, uint32_t addr, int size);
typedef void (*fr_fn)(void *ctx);
#define CAP_N 40
static void cap2d(uint32_t seed, int fam, demit_fn E, rd_fn R, fr_fn F, void *c, uint32_t *rec) {
  dsfuzz2d(seed, fam, E, c);
  d2_s = seed * 2654435761u ^ 0x5851F42Du; if (!d2_s) d2_s = 1; for (int i = 0; i < 6; i++) d2_rnd();
  W8(0x04000242, 0x80); W8(0x04000243, 0x80);                    /* C e D: LCDC */
  for (int i = 0; i < 0x8000; i++) W32(0x06840000 + 4 * i, d2_rnd());
  for (int i = 0; i < 0x8000; i++) W32(0x06860000 + 4 * i, d2_rnd());
  uint32_t dc = 0x10000u | (fam & T_OBJ ? 1u << 12 : 0) | (1u << (8 + d2_rnd() % 4)) | 0x10;     /* BG ligado, modo gráfico */
  W32(0x04000000, dc);
  int mode2 = d2_rnd() % 3 == 0;                                  /* às vezes o modo VRAM, com o banco sorteado nos bits 18-19 */
  uint32_t vbank = d2_rnd() & 3;
  if (mode2) W32(0x04000000, (dc & ~0x30000u) | 0x20000u | vbank << 18); else W32(0x04000000, dc | vbank << 18);
  uint32_t eva = d2_rnd() % 17, evb = d2_rnd() % 17;
  uint32_t cap = eva | evb << 8 | (d2_rnd() & 3) << 16 | (d2_rnd() & 3) << 18 | (d2_rnd() & 3) << 20 | (d2_rnd() & 1) << 24 | (d2_rnd() & 1) << 25
               | (d2_rnd() & 3) << 26 | (d2_rnd() & 3) << 29 | 1u << 31;
  if (getenv("CAPSRC")) cap = (cap & ~(3u << 29)) | (uint32_t)atoi(getenv("CAPSRC")) << 29;
  if (getenv("CAPDST")) cap = (cap & ~(3u << 16)) | (uint32_t)atoi(getenv("CAPDST")) << 16;
  if (getenv("CAPSIZE")) cap = (cap & ~(3u << 20)) | (uint32_t)atoi(getenv("CAPSIZE")) << 20;
  if (getenv("CAPSB")) cap = (cap & ~(1u << 25)) | (uint32_t)atoi(getenv("CAPSB")) << 25;
  if (getenv("CAPDMA")) { /* um DMA do ARM9 de modo 4 (exibição pela memória principal) alimenta a FIFO: 4 palavras a cada 8 pixels, a origem sorteada na memória principal */
    for (int i = 0; i < 0x4000; i++) W32(0x02200000 + 4 * i, d2_rnd());
    W32(0x040000B0, 0x02200000); W32(0x040000B4, 0x04000068); W32(0x040000B8, 4 | (2u << 21) | (1u << 25) | (1u << 26) | (4u << 27) | (1u << 31));
  }
  if (getenv("CAPFIFO")) for (int i = 0; i < 8; i++) W32(0x04000068, d2_rnd()); /* a FIFO de exibição com 16 pixels sorteados: a fonte B com o bit 25 lê dela */
  W32(0x04000064, cap);
  for (int i = 0; i < 3; i++) F(c);
  int n = 0;
  rec[n++] = R(c, 0x04000064, 4);
  W8(0x04000240, 0x80); W8(0x04000241, 0x80); W8(0x04000242, 0x80); W8(0x04000243, 0x80);
  for (int b = 0; b < 4; b++) for (int k = 0; k < 8; k++) {
    uint32_t x = 2166136261u;
    for (uint32_t a = 0; a < 0x4000; a += 4) x = (x ^ R(c, 0x06800000 + 0x20000 * b + 0x4000 * k + a, 4)) * 16777619u;
    rec[n++] = x;
  }
  if (getenv("CAPDUMP")) for (int b = 0; b < 4; b++) { char p[256]; snprintf(p, sizeof p, "%s/bank_%u_%d.bin", getenv("CAPOUT") ? getenv("CAPOUT") : ".", seed, b); FILE *f = fopen(p, "wb");
    for (uint32_t a = 0; a < 0x20000; a += 4) { uint32_t v = R(c, 0x06800000 + 0x20000 * b + a, 4); fwrite(&v, 4, 1, f); } fclose(f); }
  while (n < CAP_N) rec[n++] = 0;
}
