/* DMA imediato com configuração aleatória: mesma semente, mesmo estado. */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static uint32_t dg_s;
static uint32_t dg_rnd(void) { dg_s ^= dg_s << 13; dg_s ^= dg_s >> 17; dg_s ^= dg_s << 5; return dg_s; }
static uint32_t dg_pick(uint32_t n) { return dg_rnd() % n; }
typedef struct { int ch; uint32_t sad, dad, cnt, ctl; uint8_t mem[0x3000]; uint32_t waitcnt, nop_steps; } DmaCase;
static void dg_make(DmaCase *c, uint32_t seed) {
  dg_s = seed * 2654435761u ^ 0x9E3779B9u; if (!dg_s) dg_s = 1; for (int i = 0; i < 6; i++) dg_rnd();
  memset(c, 0, sizeof *c);
  for (int i = 0; i < 0x3000; i++) c->mem[i] = (uint8_t)dg_rnd();
  c->ch = dg_pick(4);
  static const uint32_t srcr[] = {0x02000000, 0x03001000, 0x05000000, 0x06000000, 0x07000000, 0x08000000, 0x08000000, 0x00000000, 0x01000000, 0x0E000000, 0x04000000};
  static const uint32_t dstr[] = {0x02000000, 0x03001000, 0x05000000, 0x06000000, 0x07000000, 0x03001000, 0x02000000, 0x08000000, 0x0E000000, 0x04000000};
  uint32_t sr = srcr[dg_pick(sizeof srcr / sizeof srcr[0])], dr = dstr[dg_pick(sizeof dstr / sizeof dstr[0])];
  if (getenv("DG_SANE")) { sr = srcr[dg_pick(7)]; dr = dstr[dg_pick(7)]; if (sr == 0x00000000) sr = 0x02000000; if (dr == 0x08000000) dr = 0x02000000; }
  uint32_t so = 4 * dg_pick(0x100), doff = 4 * dg_pick(0x100);
  if (sr == 0x04000000) so = 0x0B0 - 0x10 + 4 * dg_pick(4); /* lê registradores de E/S perto dos do próprio DMA */
  if (dr == 0x04000000) doff = 0x0C8 + 4 * dg_pick(4) * 0 + 0x0; /* escreve no SAD de outro canal: evitado pela máscara abaixo */
  if (dg_pick(8) == 0) so += 2 * dg_pick(2); if (dg_pick(8) == 0) doff += 2 * dg_pick(2);
  c->sad = sr + so; c->dad = dr + doff;
  if (dr == 0x04000000) c->dad = 0x04000000 + 0x40 + 4 * dg_pick(8); /* escreve em registradores de vídeo (BG scroll etc.) */
  if (dr == 0x0E000000) c->dad = 0x0E000000 + dg_pick(0x100);
  c->cnt = dg_pick(6) == 0 ? 0 : 1 + dg_pick(dg_pick(2) ? 24 : 128);
  uint32_t dctl = dg_pick(4), sctl = dg_pick(4), w = dg_pick(2);
  c->ctl = 0x8000 | (dctl << 5) | (sctl << 7) | (w << 10) | (dg_pick(4) == 0 ? 0x4000 : 0); /* imediato (timing 0) */
  static const uint32_t wc[] = {0x0000, 0x4317, 0x4014, 0x45B7, 0x5FFF};
  c->waitcnt = wc[dg_pick(5)];
  c->nop_steps = 40;
}
