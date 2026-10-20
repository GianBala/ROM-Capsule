/* Gerador de estados de vídeo do Game Boy / Color: mesma semente, mesmas escritas, para o mGBA e para o nosso motor. */
#ifndef GBFUZZ_H
#define GBFUZZ_H
#include <stdint.h>
enum { G_BG = 1, G_WIN = 2, G_OBJ = 4, G_TALL = 8, G_CGB = 16, G_SCROLL = 32, G_FEW = 64, G_PAL = 128, G_NOPRIO = 256 };
typedef void (*gemit_fn)(void *ctx, uint32_t addr, uint8_t val);
static uint32_t gf_s;
static uint32_t gf_rnd(void) { gf_s ^= gf_s << 13; gf_s ^= gf_s >> 17; gf_s ^= gf_s << 5; return gf_s; }
static void gbfuzz(uint32_t seed, int fam, gemit_fn E, void *c) {
  gf_s = seed * 2654435761u ^ 0x85EBCA6Bu; if (!gf_s) gf_s = 1; for (int i = 0; i < 6; i++) gf_rnd();
  int cgb = fam & G_CGB;
  for (int bank = 0; bank < (cgb ? 2 : 1); bank++) {
    if (cgb) E(c, 0xFF4F, bank);
    for (int i = 0; i < 0x2000; i++) E(c, 0x8000 + i, (uint8_t)gf_rnd());
  }
  if (cgb) E(c, 0xFF4F, 0);
  /* mapas (bank 0): números de tile aleatórios (válidos nos dois modos de endereçamento); atributos (bank 1) */
  for (int i = 0; i < 0x800; i++) E(c, 0x9800 + i, (uint8_t)gf_rnd());
  if (cgb) { E(c, 0xFF4F, 1); for (int i = 0; i < 0x800; i++) E(c, 0x9800 + i, (uint8_t)(gf_rnd() & 0xEF)); E(c, 0xFF4F, 0); }
  for (int i = 0; i < 160; i++) {
    uint8_t v = (uint8_t)gf_rnd();
    int k = i & 3;
    if (!(fam & G_OBJ)) v = 0;
    if (k == 0) v = (fam & G_OBJ) ? (uint8_t)(16 + gf_rnd() % 144) : 0;
    if (k == 1) v = (uint8_t)(8 + gf_rnd() % 160);
    if (k == 3 && cgb) v &= 0xFF; else if (k == 3) v &= 0xF0;
    if (k == 3 && (fam & G_NOPRIO)) v &= 0x7F; /* sem o bit de fundo-na-frente: o mGBA deixa um sprite de menor prioridade aparecer onde o de maior prioridade está atrás do fundo */
    if ((fam & G_FEW) && i >= 40) v = 0;
    E(c, 0xFE00 + i, v);
  }
  if (cgb) {
    for (int pass = 0; pass < 2; pass++) {
      E(c, pass ? 0xFF6A : 0xFF68, 0x80);
      for (int i = 0; i < 64; i++) E(c, pass ? 0xFF6B : 0xFF69, (uint8_t)gf_rnd());
    }
  } else {
    E(c, 0xFF47, (uint8_t)gf_rnd()); E(c, 0xFF48, (uint8_t)gf_rnd()); E(c, 0xFF49, (uint8_t)gf_rnd());
  }
  E(c, 0xFF42, (fam & G_SCROLL) ? (uint8_t)gf_rnd() : 0);
  E(c, 0xFF43, (fam & G_SCROLL) ? (uint8_t)gf_rnd() : 0);
  E(c, 0xFF4A, (uint8_t)(gf_rnd() % 144));
  E(c, 0xFF4B, (uint8_t)(7 + gf_rnd() % 150));
  uint8_t lcdc = 0x80 | (gf_rnd() & 0x10 ? 0x10 : 0) | ((fam & G_BG) ? 1 : 0) | ((gf_rnd() & 1) << 3) | ((gf_rnd() & 1) << 6);
  if (fam & G_WIN) lcdc |= 0x20;
  if (fam & G_OBJ) lcdc |= 0x02;
  if (fam & G_TALL) lcdc |= 0x04;
  E(c, 0xFF40, lcdc);
}
#endif
