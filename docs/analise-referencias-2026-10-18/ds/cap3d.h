/* Captura de tela com a camada 3D: cena 3D do gerador (BG0 como 3D), bancos A e B como LCDC com conteúdo aleatório (C e D ficam com as texturas),
 * captura com fonte A 2D+3D ou só 3D, mistura com a fonte B (VRAM) e destino A ou B. */
#include "dsfuzz3d.h"
typedef uint32_t (*rd_fn)(void *ctx, uint32_t addr, int size);
typedef void (*fr_fn)(void *ctx);
#define CAP_N 40
static uint32_t cap_s;
static void cap3d(uint32_t seed, int fam, demit_fn E, rd_fn R, fr_fn F, void *c, uint32_t *rec) {
  dsfuzz3d(seed, fam, E, c);
  F(c); F(c);
  cap_s = seed * 2654435761u ^ 0x1B873593u; if (!cap_s) cap_s = 1;
#define RND() (cap_s ^= cap_s << 13, cap_s ^= cap_s >> 17, cap_s ^= cap_s << 5, cap_s)
  for (int i = 0; i < 6; i++) RND();
  W8(0x04000240, 0x80); W8(0x04000241, 0x80);
  for (int i = 0; i < 0x8000; i++) W32(0x06800000 + 4 * i, RND());
  for (int i = 0; i < 0x8000; i++) W32(0x06820000 + 4 * i, RND());
  uint32_t vbank = RND() & 1;
  int mode2 = RND() % 3 == 0;
  W32(0x04000000, 0x00000108 | (1u << 8) | (mode2 ? 0x20000u : 0x10000u) | vbank << 18);
  uint32_t eva = RND() % 17, evb = RND() % 17;
  uint32_t cap = eva | evb << 8 | (RND() & 1) << 16 | (RND() & 3) << 18 | (RND() & 3) << 20 | (RND() & 1) << 24 | 0u << 25 | (RND() & 3) << 26 | (RND() & 3) << 29 | 1u << 31;
  if (getenv("CAPSRC")) cap = (cap & ~(3u << 29)) | (uint32_t)atoi(getenv("CAPSRC")) << 29;
  if (getenv("CAP3D")) cap = (cap & ~(1u << 24)) | (uint32_t)atoi(getenv("CAP3D")) << 24;
  if (getenv("NOCAP")) cap &= 0x7FFFFFFFu;
  W32(0x04000064, cap);
  for (int i = 0; i < 3; i++) F(c);
  int n = 0;
  rec[n++] = R(c, 0x04000064, 4);
  W8(0x04000240, 0x80); W8(0x04000241, 0x80);
  for (int b = 0; b < 2; b++) for (int k = 0; k < 8; k++) {
    uint32_t x = 2166136261u;
    for (uint32_t a = 0; a < 0x4000; a += 4) x = (x ^ R(c, 0x06800000 + 0x20000 * b + 0x4000 * k + a, 4)) * 16777619u;
    rec[n++] = x;
  }
  while (n < CAP_N) rec[n++] = 0;
}
