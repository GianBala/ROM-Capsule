/* Captura do estado de vídeo de um quadro do GBA para a validação contra a referência: ver statecap.h. Só compila com -DPOKE_STATECAP. */
#include "statecap.h"

#ifdef POKE_STATECAP

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Formato do .state (little-endian):
 *   char magic[8] = "PKGBA1\0\0"; u32 quadro; u32 mudou_io, mudou_pal, mudou_vram, mudou_oam;
 *   u8 io[0x58]; u8 pal[0x400]; u8 vram[0x18000]; u8 oam[0x400]; u8 tela[240*160*3] (RGB, como o --shot grava) */
enum { IO_N = 0x58 };
static int inited, active, frame = -1, ncap, want[256], armed;
static char dir[2048];
static uint8_t s_io[IO_N], s_pal[0x400], s_oam[0x400], *s_vram;

static void init(void) {
  inited = 1;
  const char *e = getenv("POKE_STATECAP");
  if (!e || !*e) return;
  char buf[2048];
  snprintf(buf, sizeof buf, "%s", e);
  char *p = strchr(buf, '|');
  if (!p) return;
  *p++ = 0;
  snprintf(dir, sizeof dir, "%s", buf);
  for (char *t = strtok(p, ","); t && ncap < 256; t = strtok(NULL, ",")) want[ncap++] = atoi(t);
  s_vram = malloc(0x18000);
  active = s_vram != NULL;
}

void statecap_frame_start(GBA *g) {
  if (!inited) init();
  if (!active) return;
  frame++;
  armed = 0;
  for (int i = 0; i < ncap; i++) if (want[i] == frame) armed = 1;
  if (!armed) return;
  memcpy(s_io, g->io, IO_N); memcpy(s_pal, g->pal, sizeof s_pal); memcpy(s_oam, g->oam, sizeof s_oam); memcpy(s_vram, g->vram, 0x18000);
}

static uint32_t ndiff(const void *a, const void *b, size_t n) {
  const uint8_t *x = a, *y = b;
  uint32_t d = 0;
  for (size_t i = 0; i < n; i++) d += x[i] != y[i];
  return d;
}

void statecap_frame_end(GBA *g) {
  if (!active || !armed) return;
  armed = 0;
  char path[2200];
  snprintf(path, sizeof path, "%s/cap_%d.state", dir, frame);
  FILE *f = fopen(path, "wb");
  if (!f) return;
  uint32_t q = (uint32_t)frame, m[4] = {ndiff(s_io, g->io, IO_N), ndiff(s_pal, g->pal, sizeof s_pal), ndiff(s_vram, g->vram, 0x18000), ndiff(s_oam, g->oam, sizeof s_oam)};
  fwrite("PKGBA1\0\0", 1, 8, f); fwrite(&q, 4, 1, f); fwrite(m, 4, 4, f);
  fwrite(s_io, 1, IO_N, f); fwrite(s_pal, 1, sizeof s_pal, f); fwrite(s_vram, 1, 0x18000, f); fwrite(s_oam, 1, sizeof s_oam, f);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { uint32_t c = g->fb[i]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); }
  fclose(f);
}

#endif
