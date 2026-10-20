/* Gerador de estados de som do GBA, compartilhado pelo executor do mGBA e pelo do nosso motor: mesma semente, mesmas escritas. */
#ifndef AFUZZ_H
#define AFUZZ_H
#include <stdint.h>
#include <stdlib.h>
enum { A_PSG1 = 1, A_PSG2 = 2, A_PSG3 = 4, A_PSG4 = 8, A_FIFOA = 16, A_FIFOB = 32, A_SWEEP = 64, A_MIXVOL = 128, A_PAN = 256, A_NOENV = 512, A_LEN = 1024, A_FIXED = 2048, A_FIXENV = 4096 };
typedef void (*aemit_fn)(void *ctx, uint32_t addr, int size, uint32_t val);
static uint32_t af_s;
static uint32_t af_rnd(void) { af_s ^= af_s << 13; af_s ^= af_s >> 17; af_s ^= af_s << 5; return af_s; }
static void afuzz(uint32_t seed, int fam, aemit_fn E, void *c) {
  af_s = seed * 2654435761u ^ 0x9E3779B9u; if (!af_s) af_s = 1; for (int i = 0; i < 6; i++) af_rnd();
  E(c, 0x04000084, 2, 0x80);                                   /* som ligado */
  if (fam & A_FIXED) { /* canal 1 fixo: quadrada de 50%, volume 15 sem envelope, 440 Hz, volume mestre 7/7, PSG a 100% */
    E(c, 0x04000080, 2, 0x1177); E(c, 0x04000082, 2, 0x0002); E(c, 0x04000088, 2, 0x0200);
    E(c, 0x04000060, 2, 0); E(c, 0x04000062, 2, (fam & A_FIXENV) ? 0xF180 : 0xF080); E(c, 0x04000064, 2, 0x8000 | 1750); return;
  }
  uint32_t vol = (fam & A_MIXVOL) ? (af_rnd() & 0x77) : 0x77;   /* volume mestre direito (bits 0-2) e esquerdo (4-6) */
  uint32_t en = 0;
  for (int ch = 0; ch < 4; ch++) if (fam & (1 << ch)) { uint32_t pan = (fam & A_PAN) ? (af_rnd() % 3) + 1 : 3; en |= (pan & 1 ? 1u << ch : 0) << 8 | (pan & 2 ? 1u << ch : 0) << 12; }
  E(c, 0x04000080, 2, vol | en);
  uint32_t psgvol = (fam & A_MIXVOL) ? af_rnd() % 3 : 2;       /* 25%, 50% ou 100% */
  uint32_t h = psgvol;
  if (fam & A_FIFOA) h |= 4 | 0x100 | 0x200 | 0x800;           /* A a 100%, nos dois lados, timer 0, zera a FIFO */
  if (fam & A_FIFOB) h |= 8 | 0x1000 | 0x2000 | 0x8000 | 0x4000; /* B a 100%, nos dois lados, timer 1, zera a FIFO */
  if ((fam & A_MIXVOL) && (fam & A_FIFOA) && (af_rnd() & 1)) h &= ~4u;
  if ((fam & A_MIXVOL) && (fam & A_FIFOB) && (af_rnd() & 1)) h &= ~8u;
  E(c, 0x04000082, 2, h);
  E(c, 0x04000088, 2, 0x0200);                                  /* SOUNDBIAS padrão */
  uint32_t env = (fam & A_NOENV) ? 0 : (af_rnd() & 0x7FF);      /* sem envelope: só o volume inicial */
  if (fam & A_PSG1) {
    E(c, 0x04000060, 2, (fam & A_SWEEP) ? (af_rnd() & 0x7F) : 0);
    E(c, 0x04000062, 2, ((af_rnd() % 15 + 1) << 12) | ((fam & A_NOENV) ? 0 : (env & 0x7FF)) | ((af_rnd() & 3) << 6) | ((fam & A_LEN) ? (af_rnd() & 63) : 0));
    E(c, 0x04000064, 2, 0x8000 | ((fam & A_LEN) ? (af_rnd() & 1) << 14 : 0) | (200 + af_rnd() % 1800));
  }
  if (fam & A_PSG2) {
    E(c, 0x04000068, 2, ((af_rnd() % 15 + 1) << 12) | ((fam & A_NOENV) ? 0 : (env & 0x7FF)) | ((af_rnd() & 3) << 6) | ((fam & A_LEN) ? (af_rnd() & 63) : 0));
    E(c, 0x0400006C, 2, 0x8000 | ((fam & A_LEN) ? (af_rnd() & 1) << 14 : 0) | (200 + af_rnd() % 1800));
  }
  if (fam & A_PSG3) {
    E(c, 0x04000070, 2, 0);
    for (int i = 0; i < 4; i++) E(c, 0x04000090 + 4 * i, 4, af_rnd());
    E(c, 0x04000070, 2, 0x80 | ((af_rnd() & 1) ? 0x20 : 0) | ((af_rnd() & 1) ? 0x40 : 0));
    E(c, 0x04000072, 2, ((af_rnd() % 5) << 13) | ((fam & A_LEN) ? (af_rnd() & 255) : 0) | ((af_rnd() & 1) ? 0x8000 : 0));
    E(c, 0x04000074, 2, 0x8000 | ((fam & A_LEN) ? (af_rnd() & 1) << 14 : 0) | (100 + af_rnd() % 1900));
  }
  if (fam & A_PSG4) {
    E(c, 0x04000078, 2, ((af_rnd() % 15 + 1) << 12) | ((fam & A_NOENV) ? 0 : (env & 0x7FF)) | ((fam & A_LEN) ? (af_rnd() & 63) : 0));
    E(c, 0x0400007C, 2, 0x8000 | ((fam & A_LEN) ? (af_rnd() & 1) << 14 : 0) | ((af_rnd() & 15) << 4) | ((af_rnd() & 1) << 3) | (af_rnd() & 7));
  }
  for (int f = 0; f < 2; f++) if (fam & (f ? A_FIFOB : A_FIFOA)) {
    uint32_t buf = 0x03000000 + f * 0x1000, rate = 8000 + af_rnd() % 24000, reload = 65536 - 16777216 / rate;
    for (int i = 0; i < 256; i++) E(c, buf + 4 * i, 4, af_rnd());
    E(c, f ? 0x040000C8 : 0x040000BC, 4, buf);
    E(c, f ? 0x040000CC : 0x040000C0, 4, f ? 0x040000A4 : 0x040000A0);
    E(c, f ? 0x040000D0 : 0x040000C4, 4, 4);
    E(c, f ? 0x040000D2 : 0x040000C6, 2, 0xB640);
    E(c, 0x04000100 + 4 * f, 2, reload);
    E(c, 0x04000102 + 4 * f, 2, 0x80);
  }
}
#endif
