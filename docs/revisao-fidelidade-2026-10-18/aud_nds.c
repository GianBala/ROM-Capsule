/* aud_nds ROM FRAMES SAIDA.raw [--press F:BTN[:H]]... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "nds.h"
int main(int argc, char **argv) {
  static NDS g; int frames = atoi(argv[2]); struct { int f, h, m; } p[512]; int np = 0;
  for (int i = 4; i < argc; i++) if (!strcmp(argv[i], "--press")) { char n[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, n, &h);
    int m = !strcmp(n,"a")?KEY_A:!strcmp(n,"b")?KEY_B:!strcmp(n,"start")?KEY_START:!strcmp(n,"select")?KEY_SELECT:!strcmp(n,"up")?KEY_UP:!strcmp(n,"down")?KEY_DOWN:!strcmp(n,"left")?KEY_LEFT:!strcmp(n,"right")?KEY_RIGHT:0; p[np].f = f; p[np].h = h; p[np].m = m; np++; }
  if (!nds_load(&g, argv[1], "/tmp/aud_nds.sav")) return 1;
  FILE *o = fopen(argv[3], "wb");
  for (int fr = 0; fr < frames; fr++) { int k = 0; for (int i = 0; i < np; i++) if (fr >= p[i].f && fr < p[i].f + p[i].h) k |= p[i].m; nds_set_keys(&g, k); nds_run_frame(&g); fwrite(g.spu.buf, 4, g.spu.nbuf, o); g.spu.nbuf = 0; }
  fclose(o); return 0;
}
