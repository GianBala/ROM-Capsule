/* Comparador de equivalência do motor do DS: roda uma ROM por N quadros com entrada determinística (um "macaco" com semente fixa) e relógio fixo, e faz um hash
 * de TUDO o que o motor produz a cada quadro: as duas telas, o áudio e os registradores das duas CPUs. Dois builds do motor que dão o mesmo hash final
 * (e os mesmos pontos de controle) produziram exatamente os mesmos quadros, o mesmo som e o mesmo estado de CPU em todos os quadros.
 * uso: dsdigest ROM QUADROS SAVE_TEMP INTERVALO [macaco|nada] */
#include "nds.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static NDS g;
static uint64_t H = 0x9E3779B97F4A7C15ull;
static inline void mix64(uint64_t w) { H ^= w; H *= 0xFF51AFD7ED558CCDull; H ^= H >> 32; }
static void mix(const void *p, size_t n) {
  const uint8_t *b = (const uint8_t *)p; size_t i = 0;
  for (; i + 8 <= n; i += 8) { uint64_t w; memcpy(&w, b + i, 8); mix64(w); }
  if (i < n) { uint64_t w = 0; memcpy(&w, b + i, n - i); mix64(w ^ (uint64_t)n); }
}
static uint64_t rng = 88172645463325252ull;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint32_t)(rng >> 11); }
static void mix_cpu(const Cpu *c) { mix(c->r, sizeof c->r); mix64(c->pc); mix64(c->cpsr); mix64((uint64_t)c->time); }

int main(int argc, char **argv) {
  if (argc < 5) { fprintf(stderr, "uso: dsdigest ROM QUADROS SAVE_TEMP INTERVALO [macaco|nada]\n"); return 2; }
  const char *rom = argv[1], *sav = argv[3], *mode = argc > 5 ? argv[5] : "macaco";
  int frames = atoi(argv[2]), ckpt = atoi(argv[4]);
  remove(sav);
  if (!nds_load_profile(&g, rom, sav, 1)) { fprintf(stderr, "não carregou\n"); return 3; }
  g.clock_now = 1772487000; /* relógio fixo: o resultado não depende da hora do PC */
  static const uint16_t K[] = {KEY_A, KEY_A, KEY_A, KEY_A, KEY_B, KEY_START, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_X, KEY_Y};
  uint16_t keys = 0; int hold_until = -1, next = 90; bool touch = false;
  for (int f = 0; f < frames; f++) {
    if (!strcmp(mode, "macaco")) {
      if (f == hold_until) { keys = 0; if (touch) { nds_set_touch(&g, false, 0, 0); touch = false; } }
      if (f == next) {
        uint32_t r = rnd() % 16;
        if (r < 12) keys = K[r]; else if (r < 14) keys = K[r - 12] | K[(r - 12) + 2]; else { nds_set_touch(&g, true, (int)(rnd() % 256), (int)(rnd() % 192)); touch = true; }
        hold_until = f + 2 + (int)(rnd() % 9);
        next = f + 6 + (int)(rnd() % 60);
      }
    }
    nds_set_keys(&g, keys);
    nds_run_frame(&g);
    g.reset_requested = false;
    mix(g.fb[0], sizeof g.fb[0]); mix(g.fb[1], sizeof g.fb[1]);
    mix64((uint64_t)g.spu.nbuf); mix(g.spu.buf, (size_t)g.spu.nbuf * 4);
    g.spu.nbuf = 0;
    mix_cpu(&g.c9); mix_cpu(&g.c7);
    if (ckpt > 0 && (f + 1) % ckpt == 0) printf("  quadro %6d: %016llx\n", f + 1, (unsigned long long)H);
  }
  printf("FINAL %016llx (%d quadros)\n", (unsigned long long)H, frames);
  nds_free(&g);
  remove(sav);
  return 0;
}
