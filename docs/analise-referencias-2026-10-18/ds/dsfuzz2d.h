/* Gerador de estados de vídeo 2D do DS: mesmo estilo do GBA, com os 128 KB de VRAM de fundos e outros 128 KB de sprites. Por padrão é o motor A (tela de cima, bancos A e B);
 * com -DDS2D_B é o motor B (tela de baixo, bancos C e D mapeados como fundos e sprites do motor B). */
#ifndef DSFUZZ2D_H
#define DSFUZZ2D_H
#include <stdint.h>
#include <stdlib.h>
enum { T_TEXT = 1, T_AFF = 2, T_EXT = 4, T_OBJ = 8, T_WIN = 16, T_BLEND = 32, T_MOSAIC = 64, T_BRIGHT = 128, T_FEW = 256, T_NOBG = 512, T_O256 = 1024, T_OAFF = 2048, T_OMODE = 4096, T_NOWRAP = 8192, T_XPAL = 16384, T_FIFO = 32768 };
#ifdef DS2D_B
#define D2_IO(a) ((a) + 0x1000)
#define D2_PAL 0x05000400
#define D2_OPAL 0x05000600
#define D2_BGV 0x06200000
#define D2_OBJV 0x06600000
#define D2_OAM 0x07000400
#else
#define D2_IO(a) (a)
#define D2_PAL 0x05000000
#define D2_OPAL 0x05000200
#define D2_BGV 0x06000000
#define D2_OBJV 0x06400000
#define D2_OAM 0x07000000
#endif
typedef void (*demit_fn)(void *ctx, uint32_t addr, int size, uint32_t val);
static uint32_t d2_s;
static uint32_t d2_rnd(void) { d2_s ^= d2_s << 13; d2_s ^= d2_s >> 17; d2_s ^= d2_s << 5; return d2_s; }
#define W32(a, v) E(c, (a), 4, (uint32_t)(v))
#define W16(a, v) E(c, (a), 2, (uint32_t)(v))
#define W8(a, v) E(c, (a), 1, (uint32_t)(v))
static void dsfuzz2d(uint32_t seed, int fam, demit_fn E, void *c) {
  d2_s = seed * 2654435761u ^ 0x27D4EB2Fu; if (!d2_s) d2_s = 1; for (int i = 0; i < 6; i++) d2_rnd();
  W16(0x04000304, 0x8203);                 /* LCD + motor A + motor B, A na tela de cima */
#ifdef DS2D_B
  W8(0x04000242, 0x84); W8(0x04000243, 0x84);   /* banco C: fundos do motor B; banco D: sprites do motor B */
#else
  W8(0x04000240, 0x81); W8(0x04000241, 0x82);   /* banco A: fundos do motor A; banco B: sprites do motor A */
#endif
  int mode = 0; if (fam & T_AFF) mode = 1 + d2_rnd() % 2; if (fam & T_EXT) mode = 3 + d2_rnd() % 5; if (getenv("D2_MODE")) mode = atoi(getenv("D2_MODE")); /* 3 a 7: bitmaps estendidos, bitmap grande e o modo só de texto */
  uint32_t lay = d2_rnd() & 0xF; if (!lay) lay = 1u << (d2_rnd() % 4); if (fam & T_NOBG) lay = 0; if (getenv("D2_LAYERS")) lay = strtoul(getenv("D2_LAYERS"), 0, 0) & 15;
  uint32_t dc = mode | ((d2_rnd() & 1) << 4) | (lay << 8) | 0x10000u;
  if (fam & T_OBJ) dc |= 1u << 12;
  if (fam & T_WIN) dc |= (d2_rnd() & 7) << 13;                    /* janelas 0 e 1 e a de OBJ */
  W32(D2_IO(0x04000000), 0x10000);                /* provisório: tela ligada, nada desenhado */
  for (int i = 0; i < 256; i++) W32(D2_PAL + 4 * i, d2_rnd());
#ifndef DS2D_B
  if (fam & T_XPAL) { /* paletas estendidas: bancos E (64 KB) e F (16 KB) escritos como LCDC e depois mapeados como paleta estendida de fundos e de objetos */
    W8(0x04000244, 0x80); W8(0x04000245, 0x80);
    for (int i = 0; i < 0x4000; i++) W32(0x06880000 + 4 * i, d2_rnd());
    for (int i = 0; i < 0x1000; i++) W32(0x06890000 + 4 * i, d2_rnd());
    W8(0x04000244, 0x84); W8(0x04000245, 0x85);
  }
#endif
  for (int i = 0; i < 256; i++) W32(D2_OPAL + 4 * i, d2_rnd());
  for (int i = 0; i < 0x8000; i++) {
    uint32_t w = d2_rnd();
    if (i >= 0 && i < 0x2000 && !(fam & (T_EXT))) { uint32_t e0 = (d2_rnd() % 512) | ((d2_rnd() & 3) << 10) | ((d2_rnd() & 15) << 12), e1 = (d2_rnd() % 512) | ((d2_rnd() & 3) << 10) | ((d2_rnd() & 15) << 12); w = e0 | e1 << 16; }
    W32(D2_BGV + 4 * i, w);
  }
  for (int i = 0; i < 0x8000; i++) W32(D2_OBJV + 4 * i, d2_rnd());
  for (int i = 0; i < 128; i++) {
    uint32_t a0, a1, a2; int aff = 0;
    if (!(fam & T_OBJ) || ((fam & T_FEW) && i >= 10)) { a0 = 0x200; a1 = 0; a2 = 0; }
    else {
      a0 = d2_rnd() & 0xFF;
      if (fam & T_OAFF) { int t = d2_rnd() % 4; if (t == 1) { a0 |= 0x100; aff = 1; } else if (t == 2) { a0 |= 0x300; aff = 1; } }
      if (fam & T_OMODE) a0 |= (d2_rnd() % 3) << 10;
      if (fam & T_O256) a0 |= (d2_rnd() & 1) << 13;
      a0 |= (d2_rnd() % 3) << 14;
      if (fam & T_MOSAIC) a0 |= (d2_rnd() & 1) << 12;                  /* mosaico de OBJ */
      a1 = (d2_rnd() & 0x1FF) | ((d2_rnd() & 3) << 14);
      a1 |= aff ? ((d2_rnd() % 32) << 9) : ((d2_rnd() & 3) << 12);
      a2 = (d2_rnd() % 512) | ((d2_rnd() & 3) << 10) | ((d2_rnd() & 15) << 12);
      if (fam & T_NOWRAP) {
        static const int WT[3][4] = {{1,2,4,8},{2,4,4,8},{1,1,2,4}}; int wt = WT[(a0 >> 14) % 3][a1 >> 14 & 3]; if (a0 & 0x2000) wt *= 2;
        uint32_t t = a2 & 1023, col = t % 32; if (col + wt > 32) col = d2_rnd() % (32 - wt + 1); t = (t & ~31u) | col; a2 = (a2 & ~1023u) | t;
      }
    }
    W32(D2_OAM + 8 * i, a0 | a1 << 16);
    W32(D2_OAM + 8 * i + 4, a2 | ((d2_rnd() & 0xFFFF) << 16));
  }
  if (fam & T_OAFF) for (int i = 0; i < 128; i++) for (int k = 0; k < 4; k++) {
    uint32_t v = (d2_rnd() % 3 == 0) ? (d2_rnd() & 0xFFFF) : ((k == 0 || k == 3) ? 0x100 : 0) + (d2_rnd() % 0x60) - 0x30;
    W16(D2_OAM + 6 + 32 * i + 8 * k, v & 0xFFFF);
  }
  for (int b = 0; b < 4; b++) {
    uint32_t cnt = (d2_rnd() & 3) | ((2 + d2_rnd() % 4) << 2) | (((fam & T_MOSAIC) && (d2_rnd() & 1)) ? 0x40 : 0) | ((d2_rnd() & 1) << 7) | ((d2_rnd() % 12) << 8) | ((d2_rnd() & 1) << 13) | ((d2_rnd() & 3) << 14);
    W16(D2_IO(0x04000008) + 2 * b, cnt);
    W16(D2_IO(0x04000010) + 4 * b, d2_rnd() & 0x1FF); W16(D2_IO(0x04000012) + 4 * b, d2_rnd() & 0x1FF);
  }
  for (int a = 0; a < 2; a++) {
    uint32_t base = D2_IO(0x04000020) + 0x10 * a;
    for (int k = 0; k < 4; k++) { uint32_t v = (d2_rnd() % 3 == 0) ? (d2_rnd() & 0xFFFF) : ((k == 0 || k == 3) ? 0x100 : 0) + (d2_rnd() % 0x80) - 0x40; W16(base + 2 * k, v & 0xFFFF); }
    W32(base + 8, d2_rnd() & 0x0FFFFFFF); W32(base + 12, d2_rnd() & 0x0FFFFFFF);
  }
  W16(D2_IO(0x04000040), ((d2_rnd() % 256) << 8) | (d2_rnd() % 257)); W16(D2_IO(0x04000042), ((d2_rnd() % 256) << 8) | (d2_rnd() % 257));
  W16(D2_IO(0x04000044), ((d2_rnd() % 192) << 8) | (d2_rnd() % 193)); W16(D2_IO(0x04000046), ((d2_rnd() % 192) << 8) | (d2_rnd() % 193));
  W16(D2_IO(0x04000048), d2_rnd() & 0x3F3F); W16(D2_IO(0x0400004A), d2_rnd() & 0x3F3F);
  W16(D2_IO(0x0400004C), (fam & T_MOSAIC) ? (d2_rnd() & 0xFFFF) : 0);
  if (fam & T_BLEND) { W16(D2_IO(0x04000050), d2_rnd() & 0x3FFF); W16(D2_IO(0x04000052), d2_rnd() & 0x1F1F); W16(D2_IO(0x04000054), d2_rnd() & 0x1F); } else W16(D2_IO(0x04000050), 0);
  W16(D2_IO(0x0400006C), (fam & T_BRIGHT) ? (((d2_rnd() % 3) ? ((d2_rnd() & 1) ? 0x4000 : 0x8000) : 0) | (d2_rnd() % 17)) : 0);
#ifndef DS2D_B
  if (fam & T_XPAL) dc |= (d2_rnd() & 3) << 30;                 /* paleta estendida dos fundos e dos objetos */
#endif
#ifndef DS2D_B
  if (fam & T_FIFO) { dc = (dc & ~0x30000u) | 0x30000u; for (int i = 0; i < 8; i++) W32(0x04000068, d2_rnd()); } /* exibição da FIFO da memória principal, com 16 pixels sorteados (a FIFO se repete a cada 16 pixels) */
#endif
  W32(D2_IO(0x04000000), dc);
}
#endif
