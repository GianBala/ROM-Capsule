/* Captura do estado de vídeo de um quadro do DS para a validação contra a referência: ver statecap.h. Só compila com -DPOKE_STATECAP. */
#include "statecap.h"

#ifdef POKE_STATECAP

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Formato do .state (little-endian):
 *   char magic[8] = "PKCAP2\0\0"; u32 quadro; u32 dispcapcnt; u16 powcnt1; u16 pad; u8 vramcnt[9]; u8 pad[3];
 *   u32 mudou_io, mudou_pal, mudou_oam, mudou_vram, mudou_vramcnt;   (bytes que mudaram do começo ao fim do quadro)
 *   u8 eng_io[2][0x70]; u8 pal[0x800]; u8 oam[0x800]; u8 vram[0xA4000];
 *   u8 tela[2][256*192*3]   (a de cima e a de baixo, RGB, como o --shot grava)
 *   a seção 3D de g3_statecap_dump (gpu3d.c): cabeçalho de 12 u32, tabelas de névoa, toon e borda, e os polígonos da lista exibida */
enum { VRAM_N = 0xA4000 };
static int active, frame = -1, ncap, want[256];
static char dir[2048];
static int armed;

typedef struct {
  uint32_t dispcapcnt; uint16_t powcnt1; uint8_t vramcnt[9];
  uint8_t eng_io[2][0x70], pal[0x800], oam[0x800];
  uint8_t *vram;
} Snap;
static Snap snap;

void statecap_init(void) {
  const char *e = getenv("POKE_STATECAP");
  if (!e || !*e) return;
  char buf[2048];
  snprintf(buf, sizeof buf, "%s", e);
  char *p = strchr(buf, '|');
  if (!p) return;
  *p++ = 0;
  snprintf(dir, sizeof dir, "%s", buf);
  for (char *t = strtok(p, ","); t && ncap < 256; t = strtok(NULL, ",")) want[ncap++] = atoi(t);
  snap.vram = malloc(VRAM_N);
  if (!snap.vram) return;
  active = 1;
}

static int wanted(int f) { for (int i = 0; i < ncap; i++) if (want[i] == f) return 1; return 0; }

void statecap_frame_start(NDS *n) {
  if (!active) return;
  frame++;
  armed = wanted(frame);
  if (!armed) return;
  snap.dispcapcnt = n->dispcapcnt; snap.powcnt1 = n->powcnt1;
  memcpy(snap.vramcnt, n->vramcnt, 9);
  memcpy(snap.eng_io, n->eng_io, sizeof snap.eng_io);
  memcpy(snap.pal, n->pal, sizeof snap.pal);
  memcpy(snap.oam, n->oam, sizeof snap.oam);
  memcpy(snap.vram, n->vram, VRAM_N);
}

static uint32_t ndiff(const void *a, const void *b, size_t len) {
  const uint8_t *x = a, *y = b;
  uint32_t d = 0;
  for (size_t i = 0; i < len; i++) d += x[i] != y[i];
  return d;
}

void statecap_frame_end(NDS *n) {
  if (!active || !armed) return;
  armed = 0;
  char path[1200];
  snprintf(path, sizeof path, "%s/cap_%d.state", dir, frame);
  FILE *f = fopen(path, "wb");
  if (!f) return;
  uint32_t q = (uint32_t)frame, zero = 0, pad16 = 0;
  uint32_t mio = ndiff(snap.eng_io, n->eng_io, sizeof snap.eng_io), mpal = ndiff(snap.pal, n->pal, sizeof snap.pal), moam = ndiff(snap.oam, n->oam, sizeof snap.oam);
  uint32_t mvram = ndiff(snap.vram, n->vram, VRAM_N), mcnt = ndiff(snap.vramcnt, n->vramcnt, 9);
  fwrite("PKCAP3\0\0", 1, 8, f);
  fwrite(&q, 4, 1, f); fwrite(&snap.dispcapcnt, 4, 1, f); fwrite(&snap.powcnt1, 2, 1, f); fwrite(&pad16, 2, 1, f);
  fwrite(snap.vramcnt, 1, 9, f); fwrite(&zero, 1, 3, f);
  fwrite(&mio, 4, 1, f); fwrite(&mpal, 4, 1, f); fwrite(&moam, 4, 1, f); fwrite(&mvram, 4, 1, f); fwrite(&mcnt, 4, 1, f);
  fwrite(snap.eng_io, 1, sizeof snap.eng_io, f); fwrite(snap.pal, 1, sizeof snap.pal, f); fwrite(snap.oam, 1, sizeof snap.oam, f); fwrite(snap.vram, 1, VRAM_N, f);
  bool a_on_top = (n->powcnt1 & 0x8000) != 0; /* como o main.c: a tela de cima é o motor A com o bit 15 ligado */
  for (int s = 0; s < 2; s++) {
    const uint32_t *fb = n->fb[(s == 0) == a_on_top ? 0 : 1];
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { fputc((fb[i] >> 16) & 255, f); fputc((fb[i] >> 8) & 255, f); fputc(fb[i] & 255, f); }
  }
  g3_statecap_dump(n, f);
  fclose(f);
}

#endif
