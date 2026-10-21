/* DMA do DS (ARM9 e ARM7) com configuração aleatória: mesma semente, mesmo estado. */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static uint32_t dd_s;
static uint32_t dd_rnd(void) { dd_s ^= dd_s << 13; dd_s ^= dd_s >> 17; dd_s ^= dd_s << 5; return dd_s; }
static uint32_t dd_pick(uint32_t n) { return dd_rnd() % n; }
typedef struct { int cpu9, ch; uint32_t sad, dad, cnt, ctl; uint8_t fill[0x4000]; } DdCase;
static void dd_make(DdCase *c, uint32_t seed, int cpu9) {
  dd_s = seed * 2654435761u ^ 0x9E3779B9u; if (!dd_s) dd_s = 1; for (int i = 0; i < 6; i++) dd_rnd();
  memset(c, 0, sizeof *c); c->cpu9 = cpu9;
  for (int i = 0; i < 0x4000; i++) c->fill[i] = (uint8_t)dd_rnd();
  c->ch = dd_pick(4);
  static const uint32_t srcs[] = {0x02200000, 0x02200000, 0x02210000, 0x03000000, 0x06800000, 0x05000000, 0x02200100};
  static const uint32_t dsts[] = {0x02220000, 0x02230000, 0x03000800, 0x06800800, 0x05000000, 0x02220200};
  c->sad = srcs[dd_pick(cpu9 ? 7 : 5)] + 4 * dd_pick(0x80); c->dad = dsts[dd_pick(cpu9 ? 6 : 4)] + 4 * dd_pick(0x80);
  if (dd_pick(10) == 0) c->sad += 2 * dd_pick(2); if (dd_pick(10) == 0) c->dad += 2 * dd_pick(2);
  c->cnt = 1 + dd_pick(dd_pick(2) ? 24 : 200);
  uint32_t w = dd_pick(2), dctl = dd_pick(4), sctl = dd_pick(3), timing = dd_pick(5) == 0 ? 1 + dd_pick(2) : 0;
  c->ctl = 0x8000 | (dctl << 5) | (sctl << 7) | (w << 10) | (timing << (cpu9 ? 11 : 12)) | (timing && dd_pick(2) ? 0x200 : 0) | (dd_pick(4) == 0 ? 0x4000 : 0);
}
