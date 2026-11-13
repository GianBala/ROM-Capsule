/* Teste diferencial: compose_line NOVO (produção, do ppu.c do repositório) contra o bloco ANTIGO (extraído do código intocado), com camadas, objetos, janelas, 3D e
 * coeficientes de mistura aleatórios. Metade dos casos cai no caminho novo (sem alvo de mistura) e metade no antigo. */
#include "ppu.c"
void g3_render(NDS *n) { (void)n; }
#include <stdio.h>
#include <stdlib.h>

static void ref_compose(uint32_t *line, Px (*bgl)[256], const ObjPx *op, const uint8_t *wmask, bool obj_on, const bool *on, const int *bgpri, bool is3d, const uint8_t *a3d,
                        Px backdrop, uint32_t bldcnt, int eva, int evb, int evy) {
#include "old_block.inc"
}

static uint64_t rng = 0xABCDEF0123456789ull;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint32_t)(rng >> 16); }

int main(int argc, char **argv) {
  long long trials = argc > 1 ? atoll(argv[1]) : 10000000LL;
  unsigned long long ruim = 0, novo_n = 0, antigo_n = 0, win_n = 0, objon_n = 0;
  static Px bgl[4][256];
  static ObjPx op[256];
  static uint8_t wmask[256], a3d[256];
  static uint32_t a[256], b[256];
  for (long long t = 0; t < trials; t++) {
    int dens = (int)(rnd() % 4); /* densidade de pixels opacos: 0 = quase nada, 3 = tudo opaco */
    for (int l = 0; l < 4; l++) for (int x = 0; x < 256; x++) {
      uint32_t r = rnd();
      bool opaco = dens == 3 ? true : dens == 0 ? (r & 31) == 0 : dens == 1 ? (r & 3) == 0 : (r & 1);
      bgl[l][x] = opaco ? (OP | ((r >> 8) & 0x3F3F3F)) : T;
    }
    for (int x = 0; x < 256; x++) {
      uint32_t r = rnd();
      op[x].c = OP | ((r >> 4) & 0x3F3F3F); op[x].pri = (uint8_t)(rnd() & 3); op[x].flags = (uint8_t)(rnd() & 3); op[x].alpha = (uint8_t)(rnd() & 31);
      op[x].valid = dens == 3 ? true : (r & 3) < (unsigned)dens; op[x].mosaic = false;
      a3d[x] = (uint8_t)rnd();
    }
    uint32_t wk = rnd() % 3;
    for (int x = 0; x < 256; x++) wmask[x] = wk == 0 ? 0x3F : wk == 1 ? (uint8_t)(rnd() & 0x3F) : (uint8_t)((x / 64) % 2 ? 0x3F : rnd() & 0x3F);
    win_n += wk != 0;
    bool obj_on = rnd() & 1, is3d = rnd() & 1, on[4];
    int bgpri[4];
    for (int l = 0; l < 4; l++) { on[l] = rnd() & 1; bgpri[l] = (int)(rnd() & 3); }
    objon_n += obj_on;
    Px backdrop = OP | (rnd() & 0x3F3F3F);
    uint32_t bldcnt = rnd() & 0xFFFF;
    if (rnd() & 1) { bldcnt &= ~0x3F3Fu; novo_n++; } else { antigo_n += (bldcnt & 0x3F3F) != 0; }
    int eva = (int)(rnd() % 17), evb = (int)(rnd() % 17), evy = (int)(rnd() % 17);
    for (int x = 0; x < 256; x++) a[x] = b[x] = 0xDEADBEEFu;
    compose_line(a, bgl, op, wmask, obj_on, on, bgpri, is3d, a3d, backdrop, bldcnt, eva, evb, evy);
    ref_compose(b, bgl, op, wmask, obj_on, on, bgpri, is3d, a3d, backdrop, bldcnt, eva, evb, evy);
    if (memcmp(a, b, sizeof a)) {
      if (ruim < 5) { int x = 0; while (a[x] == b[x]) x++; printf("DIFERE t=%lld x=%d novo=%06X antigo=%06X bldcnt=%04X obj_on=%d is3d=%d\n", t, x, a[x], b[x], bldcnt, obj_on, is3d); }
      ruim++;
    }
  }
  printf("compose_line novo x antigo: %lld linhas, %llu diferentes\n", trials, ruim);
  printf("cobertura: %llu sem alvo de mistura (caminho novo), %llu com mistura (caminho antigo), %llu com mascara de janela variavel, %llu com objetos ligados\n", novo_n, antigo_n, win_n, objon_n);
  return ruim != 0;
}
