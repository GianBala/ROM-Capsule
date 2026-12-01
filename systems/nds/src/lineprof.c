/* Perfil de custo por linha de vídeo, só em build de ensaio (-DPOKE_LINKSTAT; POKE_LINE_PROF=prefixo): quanto tempo de parede o motor gasta emulando cada uma das 263 linhas de cada
 * quadro, no tempo COMUM do par (o quadro é contado desde o início da ligação, então as duas janelas alinham linha a linha). Serve para achar onde um dos dois jogos pesa e o outro
 * não: com o lockstep, o par custa a soma, trecho a trecho, do MAIOR dos dois custos, não o maior dos dois totais (medido no Black 2 x White 2, 28/11/2026). O tempo de espera pelo
 * par fica de fora (só conta o que acontece dentro de nds_run_frame). Gravado na saída em <prefixo>.p<perfil>.bin: u32 quadros, u32 linhas e depois quadros x linhas de float (µs). */
#ifdef POKE_LINKSTAT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif
#include "nds.h"

enum { LP_MAX_FRAMES = 6000 };
static float *lp_m;
static int lp_on = -1, lp_cur = -1, lp_profile;
static double lp_mark;
static unsigned lp_nframes;
static char lp_prefix[400];

static double lp_now(void) {
#ifdef _WIN32
  static double inv; LARGE_INTEGER q;
  if (inv == 0) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); inv = 1e6 / (double)f.QuadPart; }
  QueryPerformanceCounter(&q);
  return (double)q.QuadPart * inv;
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec * 1e6 + (double)t.tv_nsec / 1e3;
#endif
}

static void lp_dump(void) {
  if (!lp_m || !lp_nframes) return;
  char path[500];
  snprintf(path, sizeof path, "%s.p%d.bin", lp_prefix, lp_profile);
  FILE *f = fopen(path, "wb");
  if (!f) return;
  uint32_t hdr[2] = {lp_nframes, LINES};
  fwrite(hdr, 4, 2, f);
  fwrite(lp_m, sizeof(float), (size_t)lp_nframes * LINES, f);
  fclose(f);
}

static int lp_check(void) {
  if (lp_on < 0) {
    const char *e = getenv("POKE_LINE_PROF");
    lp_on = 0;
    if (e && *e) {
      lp_m = calloc((size_t)LP_MAX_FRAMES * LINES, sizeof(float));
      if (lp_m) { snprintf(lp_prefix, sizeof lp_prefix, "%s", e); lp_on = 1; atexit(lp_dump); }
    }
  }
  return lp_on;
}

static void lp_acc(NDS *n, double dt) {
  if (lp_cur < 0 || lp_cur >= LINES || !dslink_connected(&n->link)) return;
  uint64_t t = dslink_time(&n->link, (uint64_t)n->now);
  unsigned fr = (unsigned)(t / FRAME_CYCLES);
  if (fr >= LP_MAX_FRAMES) return;
  lp_m[(size_t)fr * LINES + (unsigned)lp_cur] += (float)dt;
  if (fr + 1 > lp_nframes) lp_nframes = fr + 1;
  lp_profile = n->profile;
}

void lp_enter(NDS *n) {
  if (!lp_check()) return;
  lp_cur = n->line;
  lp_mark = lp_now();
}

void lp_leave(NDS *n) {
  if (lp_on != 1) return;
  double t = lp_now();
  lp_acc(n, t - lp_mark);
  lp_mark = t;
}

void lp_line(NDS *n) { /* chamado no começo de cada linha (nds_ev_line), com n->line já atualizada */
  if (lp_on != 1) return;
  double t = lp_now();
  lp_acc(n, t - lp_mark);
  lp_mark = t;
  lp_cur = n->line;
}
#endif
