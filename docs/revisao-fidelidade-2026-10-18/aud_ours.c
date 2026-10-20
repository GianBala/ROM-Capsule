/* aud_ours ROM FRAMES SAIDA.raw [--press F:BTN[:H]]... : roda o motor (GB/GBC/GBA conforme -DSYS_*) e grava o áudio (s16 estéreo, 44100 Hz) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#ifdef SYS_GBA
#include "gba.h"
typedef GBA M;
#define LOAD(g, r, s) gba_load(g, r, s)
#define RUN(g) gba_run_frame(g)
#define KEYS(g, k) gba_set_keys(g, k)
#define APU(g) (g)->apu
#else
#include "gb.h"
typedef GB M;
#define LOAD(g, r, s) gb_load(g, r, s)
#define RUN(g) gb_run_frame(g)
#define KEYS(g, k) do { for (int b = 0; b < 8; b++) gb_set_joy(g, 1 << b, (k) >> b & 1); } while (0)
#define APU(g) (g)->apu
#endif
typedef struct { int f, hold, mask; } Press;
int main(int argc, char **argv) {
  static M g; Press p[512]; int np = 0, frames = atoi(argv[2]);
  for (int i = 4; i < argc; i++) if (!strcmp(argv[i], "--press")) { char n[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, n, &h);
#ifdef SYS_GBA
    int m = !strcmp(n,"a")?1:!strcmp(n,"b")?2:!strcmp(n,"select")?4:!strcmp(n,"start")?8:!strcmp(n,"right")?16:!strcmp(n,"left")?32:!strcmp(n,"up")?64:!strcmp(n,"down")?128:0;
#else
    int m = !strcmp(n,"a")?16:!strcmp(n,"b")?32:!strcmp(n,"select")?64:!strcmp(n,"start")?128:!strcmp(n,"right")?1:!strcmp(n,"left")?2:!strcmp(n,"up")?4:!strcmp(n,"down")?8:0;
#endif
    p[np++] = (Press){f, h, m}; }
  if (!LOAD(&g, argv[1], "/tmp/aud_ours.sav")) return 1;
  FILE *o = fopen(argv[3], "wb");
  for (int fr = 0; fr < frames; fr++) {
    int k = 0; for (int i = 0; i < np; i++) if (fr >= p[i].f && fr < p[i].f + p[i].hold) k |= p[i].mask;
    KEYS(&g, k); RUN(&g); fwrite(APU(&g).buf, 4, APU(&g).nbuf, o); APU(&g).nbuf = 0;
  }
  fclose(o); return 0;
}
