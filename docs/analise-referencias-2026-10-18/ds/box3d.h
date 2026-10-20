
/* Testes de caixa, posição e vetor do 3D (BOX_TEST, POS_TEST, VEC_TEST) e matrizes de resultado, após matrizes aleatórias. */
#include "dsfuzz3d.h"
typedef uint32_t (*rd_fn)(void *ctx, uint32_t addr, int size);
typedef void (*fr_fn)(void *ctx);
#define REC_N 64
static void box3d(uint32_t seed, demit_fn E, rd_fn R, fr_fn F, void *c, uint32_t *rec) {
  ds_s = seed * 2654435761u ^ 0x7F4A7C15u; if (!ds_s) ds_s = 1; for (int i = 0; i < 6; i++) ds_rnd();
  int n = 0;
  W16(0x04000304, 0x820F);
  CMD(0x60, 0xBFFF0000u);
  CMD(0x10, 0); CMD(0x15, 0);
  if (ds_rnd() % 2) { int32_t P[16] = {0x1000, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0, -4306, -0x1000, 0, 0, -1680, 0}; for (int i = 0; i < 16; i++) CMD(0x18, (uint32_t)P[i]); }
  else { for (int i = 0; i < 16; i++) CMD(0x18, (i % 5 == 0) ? 0x1000 : (uint32_t)((int32_t)(ds_rnd() % 0x400) - 0x200)); }
  CMD(0x10, 1); CMD(0x15, 0);
  for (int k = 1 + ds_rnd() % 5; k > 0; k--) dmtx_op(E, c);
  F(c);
  for (int b = 0; b < 6; b++) {
    int32_t lim = ds_rnd() % 4 == 0 ? 0x6000 : 0x2000;
    int32_t x = (int32_t)(ds_rnd() % (2 * lim)) - lim, y = (int32_t)(ds_rnd() % (2 * lim)) - lim, z = (int32_t)(ds_rnd() % (2 * lim)) - lim;
    uint32_t w = ds_rnd() % (lim / 2), h = ds_rnd() % (lim / 2), d = ds_rnd() % (lim / 2);
    CMD(0x70, ((uint32_t)y << 16) | (uint32_t)(x & 0xFFFF)); CMD(0x70, (w << 16) | (uint32_t)(z & 0xFFFF)); CMD(0x70, (d << 16) | h);
    F(c); rec[n++] = R(c, 0x04000600, 4);
  }
  for (int p = 0; p < 4; p++) {
    int32_t x = (int32_t)(ds_rnd() % 0x6000) - 0x3000, y = (int32_t)(ds_rnd() % 0x6000) - 0x3000, z = (int32_t)(ds_rnd() % 0x6000) - 0x3000;
    CMD(0x71, ((uint32_t)y << 16) | (uint32_t)(x & 0xFFFF)); CMD(0x71, (uint32_t)(z & 0xFFFF));
    F(c); for (int i = 0; i < 4; i++) rec[n++] = R(c, 0x04000620 + 4 * i, 4);
  }
  for (int v = 0; v < 4; v++) { CMD(0x72, ds_rnd() & 0x3FFFFFFF); F(c); rec[n++] = R(c, 0x04000630, 2) | R(c, 0x04000632, 2) << 16; rec[n++] = R(c, 0x04000634, 2); }
  for (int i = 0; i < 16; i++) rec[n++] = R(c, 0x04000640 + 4 * i, 4);
  for (int i = 0; i < 9; i++) rec[n++] = R(c, 0x04000680 + 4 * i, 4);
  rec[n++] = R(c, 0x04000600, 4);
  while (n < REC_N) rec[n++] = 0;
}
