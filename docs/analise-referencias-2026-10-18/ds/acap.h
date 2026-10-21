/* Captura de som do DS (SNDCAP0/1) pelos mixers esquerdo e direito: mesmos canais do gerador de som, captura com repetição, formato, taxa do timer,
 * endereço e tamanho sorteados; o registro guarda os dois blocos de destino e o SNDCAPCNT. */
#include "dsafuzz.h"
typedef uint32_t (*rd_fn)(void *ctx, uint32_t addr, int size);
typedef void (*fr_fn)(void *ctx);
#define ACAP_N 520
static void acap(uint32_t seed, int fam, demit_fn E, rd_fn R, fr_fn F, void *c, uint32_t *rec) {
  dsafuzz(seed, fam, E, c);
  da_rnd(); da_rnd();
  for (int i = 0; i < 0x100; i++) { E(c, 0x02010000 + 4 * i, 4, 0xA5A5A5A5u ^ (uint32_t)i); E(c, 0x02011000 + 4 * i, 4, 0x5A5A5A5Au ^ (uint32_t)i); }
  uint32_t per0 = 512 + da_rnd() % 1536, per1 = 512 + da_rnd() % 1536;
  if (getenv("ACAPPER")) per0 = per1 = (uint32_t)atoi(getenv("ACAPPER"));
  E(c, 0x04000418, 2, 65536 - per0); E(c, 0x04000438, 2, 65536 - per1);          /* o timer de cada captura é o do canal 1 e do canal 3 */
  E(c, 0x04000510, 4, 0x02010000); E(c, 0x04000514, 4, 1 + da_rnd() % 64);
  E(c, 0x04000518, 4, 0x02011000); E(c, 0x0400051C, 4, 1 + da_rnd() % 64);
  uint32_t c0 = ((da_rnd() & 1) << 2) | ((da_rnd() & 1) << 3) | 0x80, c1 = ((da_rnd() & 1) << 2) | ((da_rnd() & 1) << 3) | 0x80;
  if (getenv("ACAPREP")) { c0 = (c0 & ~4u) | (uint32_t)atoi(getenv("ACAPREP")) << 2; c1 = (c1 & ~4u) | (uint32_t)atoi(getenv("ACAPREP")) << 2; }
  if (getenv("ACAPFMT")) { c0 = (c0 & ~8u) | (uint32_t)atoi(getenv("ACAPFMT")) << 3; c1 = (c1 & ~8u) | (uint32_t)atoi(getenv("ACAPFMT")) << 3; }
  E(c, 0x04000508, 1, c0); E(c, 0x04000509, 1, c1);
  for (int i = 0; i < 3; i++) F(c);
  if (getenv("ACAPSRC")) { for (int i = 0; i < 8; i++) fprintf(stderr, "%08x ", R(c, 0x02003000 + 4 * i, 4)); fprintf(stderr, "| ch0 cnt=%08x tmr=%04x len=%u\n", R(c, 0x04000400, 4), R(c, 0x04000408, 2), R(c, 0x0400040C, 4)); }
  int n = 0;
  for (int i = 0; i < 0x100; i++) rec[n++] = R(c, 0x02010000 + 4 * i, 4);
  for (int i = 0; i < 0x100; i++) rec[n++] = R(c, 0x02011000 + 4 * i, 4);
  rec[n++] = R(c, 0x04000508, 2);
  while (n < ACAP_N) rec[n++] = 0;
}
