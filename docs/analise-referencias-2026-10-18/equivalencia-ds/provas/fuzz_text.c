/* Teste diferencial: draw_text NOVO (do ppu.c do repositório) contra o ANTIGO (extraído do código intocado do ponto de partida), em milhões de linhas aleatórias. */
#include "ppu.c"
void g3_render(NDS *n) { (void)n; } /* stub: o 3D não entra nesta prova */
#define draw_text draw_text_ref
#include "old_text.inc"
#undef draw_text
#include <stdio.h>
#include <stdlib.h>

static NDS nds;
static uint8_t pagesA[32][16384], pagesB[8][16384], xA[4][8192], xB[4][8192], palbuf[0x800], io[0x100];
static uint64_t rng = 0xC0FFEE123456789ull;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint32_t)(rng >> 16); }

static void enche(uint8_t *p, size_t n, int modo) {
  for (size_t i = 0; i < n; i++) {
    uint32_t r = rnd();
    switch (modo) {
    case 0: p[i] = (uint8_t)r; break;                       /* aleatório */
    case 1: p[i] = (r & 15) == 0 ? (uint8_t)(r >> 8) : 0; break; /* esparso: quase tudo zero (linhas de tile vazias) */
    case 2: p[i] = 0; break;                                /* tudo zero */
    case 3: p[i] = (r & 3) == 0 ? 0 : 0xFF; break;          /* cheio */
    default: p[i] = (r & 1) ? (uint8_t)r & 0x0F : (uint8_t)(r & 0xF0); break; /* um só nibble por byte */
    }
  }
}

int main(int argc, char **argv) {
  long long trials = argc > 1 ? atoll(argv[1]) : 20000000LL;
  unsigned long long ruim = 0, ext_n = 0, c256_n = 0, nulo_n = 0, vazio_n = 0;
  for (long long t = 0; t < trials; t++) {
    if (t % 64 == 0) {
      int modo = rnd() % 5;
      for (int i = 0; i < 32; i++) enche(pagesA[i], sizeof pagesA[i], (modo + i) % 5 == 0 ? 2 : modo);
      for (int i = 0; i < 8; i++) enche(pagesB[i], sizeof pagesB[i], modo);
      for (int i = 0; i < 4; i++) { enche(xA[i], sizeof xA[i], rnd() % 2); enche(xB[i], sizeof xB[i], rnd() % 2); }
      enche(palbuf, sizeof palbuf, 0);
    }
    if (t % 16 == 0) {
      for (int i = 0; i < 32; i++) nds.pg_bga[i] = (rnd() % 5 == 0) ? NULL : pagesA[i];
      for (int i = 0; i < 8; i++) nds.pg_bgb[i] = (rnd() % 5 == 0) ? NULL : pagesB[i];
      for (int i = 0; i < 4; i++) { nds.pg_bgxa[i] = (rnd() % 4 == 0) ? NULL : xA[i]; nds.pg_bgxb[i] = (rnd() % 4 == 0) ? NULL : xB[i]; }
    }
    Eng g;
    g.n = &nds; g.e = (int)(rnd() & 1); g.io = io; g.pal = palbuf; g.dispcnt = rnd();
    g.bg = g.e ? (Vm){nds.pg_bgb, 0x1FFFF} : (Vm){nds.pg_bga, 0x7FFFF};
    g.obj = g.bg;
    int bg = (int)(rnd() & 3), y = (int)(rnd() % 270);
    uint16_t cnt = (uint16_t)rnd();
    if (rnd() % 3 == 0) cnt |= 0x80;                       /* mais casos de 256 cores */
    if (rnd() % 3 == 0) g.dispcnt |= 1u << 30;             /* mais casos de paleta estendida */
    io[0x08 + 2 * bg] = (uint8_t)cnt; io[0x09 + 2 * bg] = (uint8_t)(cnt >> 8);
    uint32_t h = rnd(), v = rnd();
    io[0x10 + 4 * bg] = (uint8_t)h; io[0x11 + 4 * bg] = (uint8_t)(h >> 8);
    io[0x12 + 4 * bg] = (uint8_t)v; io[0x13 + 4 * bg] = (uint8_t)(v >> 8);
    Px a[256], b[256];
    for (int i = 0; i < 256; i++) a[i] = b[i] = 0xDEADBEEFu;
    draw_text(&g, bg, y, a);
    draw_text_ref(&g, bg, y, b);
    if (memcmp(a, b, sizeof a)) {
      if (ruim < 5) { int x = 0; while (a[x] == b[x]) x++; printf("DIFERE t=%lld bg=%d y=%d e=%d cnt=%04X dispcnt=%08X x=%d novo=%08X antigo=%08X\n", t, bg, y, g.e, cnt, g.dispcnt, x, a[x], b[x]); }
      ruim++;
    }
    bool c256 = cnt & 0x80; c256_n += c256; ext_n += c256 && (g.dispcnt & (1u << 30));
    for (int i = 0; i < 256; i++) { nulo_n += (b[i] == 0); }
    (void)vazio_n;
  }
  printf("draw_text novo x antigo: %lld linhas, %llu diferentes\n", trials, ruim);
  printf("cobertura: %llu em 256 cores (%llu com paleta estendida); media de pixels transparentes por linha: %.1f de 256\n", c256_n, ext_n, (double)nulo_n / (double)trials);
  return ruim != 0;
}
