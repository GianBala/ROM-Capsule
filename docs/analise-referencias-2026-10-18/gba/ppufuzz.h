/* Gerador de estados de vídeo do GBA, compartilhado pelo executor do mGBA e pelo do nosso motor: mesma semente, mesmas escritas. */
#ifndef PPUFUZZ_H
#define PPUFUZZ_H
#include <stdint.h>
#include <stdlib.h>
enum { F_TEXT = 1, F_AFFINE = 2, F_BITMAP = 4, F_OBJ = 8, F_WIN = 16, F_BLEND = 32, F_MOSAIC = 64, F_OBJWIN = 128, F_OAFF = 256, F_OMODE = 512, F_OMOS = 1024, F_O256 = 2048, F_IDENT = 4096, F_M3 = 8192, F_M4 = 16384, F_M5 = 32768, F_NOBG = 65536, F_FEW = 131072, F_NOWRAP = 262144, F_OBJT1 = 524288, F_NOHFLIP = 1048576, F_CROSS = 2097152 };
typedef void (*emit_fn)(void *ctx, uint32_t addr, int size, uint32_t val);
static uint32_t pf_s;
static uint32_t pf_pick(uint32_t n);
static uint32_t pf_rnd(void) { pf_s ^= pf_s << 13; pf_s ^= pf_s >> 17; pf_s ^= pf_s << 5; return pf_s; }
static uint32_t pf_pick(uint32_t n) { return pf_rnd() % n; }
static void ppufuzz(uint32_t seed, int fam, emit_fn E, void *c) {
  pf_s = seed * 2654435761u ^ 0x9E3779B9u; if (!pf_s) pf_s = 1; for (int i = 0; i < 6; i++) pf_rnd();
  int mode = 0;
  if (fam & F_BITMAP) mode = 3 + pf_rnd() % 3; else if (fam & F_AFFINE) mode = 1 + pf_rnd() % 2;
  if (fam & F_M3) mode = 3; if (fam & F_M4) mode = 4; if (fam & F_M5) mode = 5;
  uint32_t dc = mode | ((pf_rnd() & 1) << 4) | ((pf_rnd() & 1) << 5) | ((pf_rnd() & 1) << 6);
  uint32_t lay = pf_rnd() & 0xF; if (!lay) lay = 1u << (pf_rnd() % 4);
  if (fam & F_NOBG) lay = 0;
  if (getenv("PF_LAYERS")) lay = strtoul(getenv("PF_LAYERS"), 0, 0) & 15;
  dc |= lay << 8;
  if (fam & F_OBJ) dc |= 1u << 12;
  if (fam & F_WIN) dc |= (pf_rnd() & 3) << 13;
  if (fam & F_OBJWIN) dc |= 1u << 15;
  /* paleta (BG e OBJ), VRAM e OAM aleatórios */
  for (int i = 0; i < 256; i++) E(c, 0x05000000 + 4 * i, 4, pf_rnd());
  for (int i = 0; i < 0x6000; i++) {
    uint32_t w = pf_rnd();
    if (!(fam & F_BITMAP) && i >= 0x2000 && i < 0x4000) { /* screenblocks 16..31: entradas de mapa de texto válidas (tile < 512) */
      uint32_t e0 = (pf_rnd() % 512) | ((pf_rnd() & 3) << 10) | ((pf_rnd() & 15) << 12), e1 = (pf_rnd() % 512) | ((pf_rnd() & 3) << 10) | ((pf_rnd() & 15) << 12);
      w = e0 | e1 << 16;
      if (fam & F_NOHFLIP) w &= ~0x04000400u; /* sem espelhamento horizontal: o mGBA desenha errado um tile espelhado cortado pela borda de uma janela */
    }
    E(c, 0x06000000 + 4 * i, 4, w);
  }
  for (int i = 0; i < 128; i++) { /* OAM: 128 sprites; só os recursos permitidos pela família */
    uint32_t a0, a1, a2; int aff = 0;
    if (!(fam & F_OBJ) || ((fam & F_FEW) && i >= 10)) { a0 = 0x200; a1 = 0; a2 = 0; }
    else {
      a0 = pf_rnd() & 0xFF;
      if (fam & F_OAFF) { int t = pf_rnd() % 4; if (t == 1) { a0 |= 0x100; aff = 1; } else if (t == 2) { a0 |= 0x300; aff = 1; } }
      if (fam & F_OMODE) a0 |= (pf_rnd() % 3) << 10;
      if (fam & F_OMOS) a0 |= (pf_rnd() & 1) << 12;
      if (fam & F_O256) a0 |= (pf_rnd() & 1) << 13;
      a0 |= (pf_rnd() % 3) << 14;
      a1 = (pf_rnd() & 0x1FF) | ((pf_rnd() & 3) << 14);
      a1 |= aff ? ((pf_rnd() % 32) << 9) : ((pf_rnd() & 3) << 12);
      a2 = (pf_rnd() % 512) | ((pf_rnd() & 3) << 10) | ((pf_rnd() & 15) << 12);
      if (fam & F_NOWRAP) { /* sem quebra de linha no mapeamento 2D: a coluna do tile mais a largura em tiles cabe nos 32 */
        static const int WT[3][4] = {{1,2,4,8},{2,4,4,8},{1,1,2,4}}; int wt = WT[(a0 >> 14) % 3][a1 >> 14 & 3]; if (a0 & 0x2000) wt *= 2;
        uint32_t t = a2 & 1023, col = t % 32; if (col + wt > 32) col = (pf_rnd() % (32 - wt + 1)); t = (t & ~31u) | col; a2 = (a2 & ~1023u) | t;
      }
    }
    E(c, 0x07000000 + 8 * i, 4, a0 | a1 << 16);
    E(c, 0x07000000 + 8 * i + 4, 4, a2 | ((pf_rnd() & 0xFFFF) << 16)); /* a metade alta é o parâmetro afim */
  }
  for (int i = 0; i < 128; i++) { /* matrizes afins dos sprites (PA, PB, PC, PD nos quartos halfwords do OAM) */
    for (int k = 0; k < 4; k++) {
      uint32_t v = (pf_pick(3) == 0) ? (pf_rnd() & 0xFFFF) : ((k == 0 || k == 3) ? 0x100 : 0) + (pf_rnd() % 0x60) - 0x30;
      /* o halfword de cada matriz fica em OAM[i*32 + 6 + 8k]: escreve só quando F_OAFF */
      if (fam & F_OAFF) E(c, 0x07000006 + 32 * i + 8 * k, 2, v & 0xFFFF);
    }
  }
  uint32_t mosaicbit = (fam & F_MOSAIC) ? 0x40 : 0;
  for (int b = 0; b < 4; b++) {
    uint32_t cnt = (pf_rnd() & 3) | ((pf_rnd() % 2) << 2) | (mosaicbit && (pf_rnd() & 1) ? 0x40 : 0) | ((pf_rnd() & 1) << 7) | ((16 + pf_rnd() % ((fam & F_CROSS) ? 16 : 12)) << 8) | ((pf_rnd() & 1) << 13) | ((pf_rnd() & 3) << 14);
    E(c, 0x04000008 + 2 * b, 2, cnt);
    E(c, 0x04000010 + 4 * b, 2, pf_rnd() & 0x1FF);
    E(c, 0x04000012 + 4 * b, 2, pf_rnd() & 0x1FF);
  }
  for (int a = 0; a < 2; a++) { /* BG2 e BG3 afins */
    uint32_t base = 0x04000020 + 0x10 * a;
    for (int k = 0; k < 4; k++) {
      uint32_t v = (pf_rnd() % 3 == 0) ? (pf_rnd() & 0xFFFF) : ((k == 0 || k == 3) ? 0x100 : 0) + (pf_rnd() % 0x80) - 0x40;
      if (fam & F_IDENT) v = (k == 0 || k == 3) ? 0x100 : 0;
      E(c, base + 2 * k, 2, v & 0xFFFF);
    }
    { uint32_t rx = pf_rnd() & 0x0FFFFFFF, ry = pf_rnd() & 0x0FFFFFFF; if (fam & F_IDENT) { rx = 0; ry = 0; } E(c, base + 8, 4, rx); E(c, base + 12, 4, ry); }
  }
  E(c, 0x04000040, 2, ((pf_rnd() % 240) << 8) | (pf_rnd() % 241));
  E(c, 0x04000042, 2, ((pf_rnd() % 240) << 8) | (pf_rnd() % 241));
  E(c, 0x04000044, 2, ((pf_rnd() % 160) << 8) | (pf_rnd() % 161));
  E(c, 0x04000046, 2, ((pf_rnd() % 160) << 8) | (pf_rnd() % 161));
  E(c, 0x04000048, 2, pf_rnd() & 0x3F3F);
  E(c, 0x0400004A, 2, pf_rnd() & 0x3F3F);
  E(c, 0x0400004C, 2, (fam & F_MOSAIC) ? (pf_rnd() & 0xFFFF) : 0);
  if (fam & F_BLEND) { E(c, 0x04000050, 2, (pf_rnd() & 0x3FFF) | ((fam & F_OBJT1) ? 0x10 : 0)); /* F_OBJT1: sprites sempre primeiro alvo (o mGBA escurece sprites que não são alvo quando a janela de OBJ está ligada) */ E(c, 0x04000052, 2, pf_rnd() & 0x1F1F); E(c, 0x04000054, 2, pf_rnd() & 0x1F); }
  else { E(c, 0x04000050, 2, 0); }
  E(c, 0x04000000, 2, dc);
}
#endif
