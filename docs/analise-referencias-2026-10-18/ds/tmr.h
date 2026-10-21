/* Temporizadores do DS (ARM9 ou ARM7): prescaler, cascata, recarga, IRQ e reescrita durante a contagem sorteados; o registro guarda contador e controle
 * de cada um e o IF depois de alguns quadros, em duas fases. */
#include <stdint.h>
#include <stdlib.h>
typedef void (*demit_fn)(void *ctx, uint32_t addr, int size, uint32_t val);
typedef uint32_t (*rd_fn)(void *ctx, uint32_t addr, int size);
typedef void (*fr_fn)(void *ctx);
#define TMR_N 32
static uint32_t tm_s;
static uint32_t tm_rnd(void) { tm_s ^= tm_s << 13; tm_s ^= tm_s >> 17; tm_s ^= tm_s << 5; return tm_s; }
static void tmr(uint32_t seed, int cpu9, demit_fn E, rd_fn R, fr_fn F, void *c, uint32_t *rec) {
  tm_s = seed * 2654435761u ^ 0xC2B2AE35u; if (!tm_s) tm_s = 1; for (int i = 0; i < 6; i++) tm_rnd();
  int n = 0;
  for (int phase = 0; phase < 2; phase++) {
    for (int t = 0; t < 4; t++) {
      uint32_t reload = tm_rnd() & 0xFFFF;
      if (tm_rnd() % 3 == 0) reload = 0xFFFF - tm_rnd() % 64;          /* estoura logo */
      uint32_t ctl = (tm_rnd() % 4) | ((t > 0 && tm_rnd() % 3 == 0) ? 4 : 0) | ((tm_rnd() & 1) << 6) | ((tm_rnd() % 5 != 0) ? 0x80 : 0);
      if (phase == 1 && tm_rnd() % 3 == 0) continue;                    /* na segunda fase alguns ficam como estão */
      E(c, 0x04000100 + 4 * t, 2, reload);
      E(c, 0x04000102 + 4 * t, 2, ctl);
    }
    for (int i = 0; i < 1 + (int)(tm_rnd() % 3); i++) F(c);
    for (int t = 0; t < 4; t++) { rec[n++] = R(c, 0x04000100 + 4 * t, 2); rec[n++] = R(c, 0x04000102 + 4 * t, 2); }
    rec[n++] = R(c, 0x04000214, 4);
    E(c, 0x04000214, 4, 0xFFFFFFFFu);                                   /* limpa o IF para a fase seguinte */
  }
  while (n < TMR_N) rec[n++] = 0;
}
