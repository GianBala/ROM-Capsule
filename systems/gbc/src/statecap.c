/* Captura do estado de vídeo de um quadro do Game Boy para a validação contra a referência: ver statecap.h. Só compila com -DPOKE_STATECAP.
 * Este arquivo é o mesmo nos motores do Game Boy e do Color; a única diferença é a linha SC_CGB logo abaixo (no Game Boy original ela é 0: não há paletas do Color). */
#include "statecap.h"

#ifdef POKE_STATECAP

#define SC_CGB 1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Formato do .state (little-endian):
 *   char magic[8] = "PKGB1\0\0\0"; u32 quadro; u32 cgb; u32 tam_vram; u32 mudou_io, mudou_vram, mudou_oam, mudou_pal;
 *   u8 io[0x80]; u8 vram[tam_vram]; u8 oam[0xA0]; u8 bgpal[64], objpal[64]; u8 bcps, ocps; u8 tela[160*144*3] (RGB, como o --shot grava)
 * No motor do Game Boy original não há paletas do Color: os 130 bytes delas saem zerados. */
static int inited, active, frame = -1, ncap, want[256], armed;
static char dir[2048];
static uint8_t s_io[0x80], s_oam[0xA0], s_pal[130], *s_vram;
static size_t s_vram_n;

static void init(const GB *g) {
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
  s_vram_n = sizeof g->vram;
  s_vram = malloc(s_vram_n);
  active = s_vram != NULL;
}

static void pal_copy(const GB *g, uint8_t *d) {
  memset(d, 0, 130);
#if SC_CGB
  memcpy(d, g->bgpal, 64); memcpy(d + 64, g->objpal, 64); d[128] = g->bcps; d[129] = g->ocps;
#else
  (void)g;
#endif
}

void statecap_frame_start(GB *g) {
  if (!inited) init(g);
  if (!active) return;
  frame++;
  armed = 0;
  for (int i = 0; i < ncap; i++) if (want[i] == frame) armed = 1;
  if (!armed) return;
  memcpy(s_io, g->io, sizeof s_io); memcpy(s_oam, g->oam, sizeof s_oam); memcpy(s_vram, g->vram, s_vram_n); pal_copy(g, s_pal);
}

/* só os registradores que mudam o que se vê contam para o quadro "sujo": o LCDC, o STAT (os bits que o jogo escreve), a rolagem, a janela, as paletas do Game Boy original,
 * o LYC (nenhum desenho depende dele, mas efeitos por linha o usam), o banco de VRAM e a prioridade dos objetos; o resto (LY, DIV, TIMA, IF, o modo no STAT...) anda sozinho */
static uint32_t iodiff(const uint8_t *a, const uint8_t *b) {
  static const uint8_t K[] = {0x40, 0x42, 0x43, 0x45, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4F, 0x6C};
  uint32_t d = 0;
  for (unsigned i = 0; i < sizeof K; i++) d += a[K[i]] != b[K[i]];
  d += (a[0x41] & 0x78) != (b[0x41] & 0x78);
  return d;
}

static uint32_t ndiff(const void *a, const void *b, size_t n) {
  const uint8_t *x = a, *y = b;
  uint32_t d = 0;
  for (size_t i = 0; i < n; i++) d += x[i] != y[i];
  return d;
}

void statecap_frame_end(GB *g) {
  if (!active || !armed) return;
  armed = 0;
  char path[2200];
  snprintf(path, sizeof path, "%s/cap_%d.state", dir, frame);
  FILE *f = fopen(path, "wb");
  if (!f) return;
  uint8_t pal_now[130];
  pal_copy(g, pal_now);
  uint32_t q = (uint32_t)frame, cgb = 0, tv = (uint32_t)s_vram_n;
#if SC_CGB
  cgb = g->cgb ? 1 : 0;
#endif
  uint32_t m[4] = {iodiff(s_io, g->io), ndiff(s_vram, g->vram, s_vram_n), ndiff(s_oam, g->oam, sizeof s_oam), ndiff(s_pal, pal_now, sizeof pal_now)};
  fwrite("PKGB1\0\0\0", 1, 8, f); fwrite(&q, 4, 1, f); fwrite(&cgb, 4, 1, f); fwrite(&tv, 4, 1, f); fwrite(m, 4, 4, f);
  fwrite(s_io, 1, sizeof s_io, f); fwrite(s_vram, 1, s_vram_n, f); fwrite(s_oam, 1, sizeof s_oam, f); fwrite(s_pal, 1, sizeof s_pal, f);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { uint32_t c = g->fb[i]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); }
  fclose(f);
}

#endif
