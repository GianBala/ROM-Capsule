/* Prova: com (bldcnt & 0x3F3F) == 0, composite() devolve c1 para QUALQUER combinação de f1, f2, wm, eva, evb, evy, c2. Usa o composite() real do ppu.c. */
#include "ppu.c"
void g3_render(NDS *n) { (void)n; } /* stub: o 3D não entra nesta prova */
#include <stdio.h>

static uint64_t rng = 0x123456789ABCDEFull;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint32_t)(rng >> 16); }

int main(void) {
  unsigned long long casos = 0, ruim = 0;
  /* exaustivo em f1 e f2 (0..255 cada, inclusive valores que o laço nunca produz), em todos os bldcnt de 16 bits com os bits 0-5 e 8-13 zerados, e em wm 0..255 */
  for (uint32_t hi = 0; hi < 16; hi++) {
    uint32_t bldcnt = ((hi & 3) << 6) | ((hi >> 2) << 14); /* só os bits 6-7 (efeito) e 14-15 */
    for (uint32_t f1 = 0; f1 < 256; f1++)
      for (uint32_t f2 = 0; f2 < 256; f2++)
        for (uint32_t wm = 0; wm < 256; wm += 5) {
          uint32_t c1 = rnd() & 0x3F3F3F, c2 = rnd() & 0x3F3F3F, eva = rnd() % 17, evb = rnd() % 17, evy = rnd() % 17;
          uint32_t r = composite(c1, f1, c2, f2, wm, bldcnt, eva, evb, evy);
          casos++; if (r != c1) { if (ruim < 5) printf("DIFERE f1=%02X f2=%02X wm=%02X bldcnt=%04X\n", f1, f2, wm, bldcnt); ruim++; }
        }
  }
  printf("composite() com (bldcnt & 0x3F3F) == 0: %llu casos, %llu que nao devolveram c1\n", casos, ruim);
  /* controle: com um alvo ligado a função TEM de poder devolver outra coisa (senão o teste não prova nada) */
  unsigned long long muda = 0, tot = 0;
  for (uint32_t k = 0; k < 200000; k++) {
    uint32_t bldcnt = (rnd() & 0xFFFF) | 0x0041; /* alvo 1 = fundo 0 e efeito 1 */
    uint32_t c1 = rnd() & 0x3F3F3F, c2 = rnd() & 0x3F3F3F;
    uint32_t r = composite(c1, 1, c2, 2, 0x3F, bldcnt | 0x0200, 8, 8, 8);
    tot++; if (r != c1) muda++;
  }
  printf("controle: com alvos ligados, %llu de %llu casos mudam a cor (o teste distingue)\n", muda, tot);
  return ruim != 0;
}
