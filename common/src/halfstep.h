/* O quadro extra do Game Boy e do Game Boy Color (comum ao vídeo dos dois, ppu.c).
 *
 * Andando, os jogos movem a câmera 2 pixels a cada dois quadros (30 vezes por segundo), e cada sprite do cenário também, às vezes no outro quadro. Aqui a imagem do quadro é refeita com tudo
 * o que acabou de andar no meio do caminho: 1 pixel por quadro. O jogo não vê nada disto, e a imagem do aparelho (fb) não muda; o preço é o fim de cada passo aparecer um quadro depois.
 *
 * Só conta o que estava parado no quadro anterior: o que já anda todo quadro não precisa, e um tremor da tela de um quadro para o outro sumiria na média. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { HALF_W = 160, HALF_H = 144, HALF_IO = 12, HALF_JUMP = 8 }; /* mais que HALF_JUMP pixels de uma vez não é um passo */
typedef struct {
  uint8_t io[HALF_H][HALF_IO]; /* FF40 a FF4B como cada linha foi pintada, e a linha da janela */
  int win[HALF_H];
  uint8_t oam[160];
  int lines;                   /* linhas pintadas em ordem (menos que HALF_H: a tela foi ligada ou desligada no meio) */
} HalfFrame;
typedef struct Half {
  HalfFrame f[3];
  int cur;                     /* o que está sendo anotado; os dois anteriores vêm antes dele, em círculo */
  bool moved;                  /* img vale; senão, a imagem é a do aparelho */
  uint32_t img[HALF_W * HALF_H];
} Half;

static inline void half_reset(Half *h) { for (int i = 0; i < 3; i++) h->f[i].lines = 0; h->moved = false; }

/* antes de pintar a linha ly */
static inline void half_line(Half *h, int ly, const uint8_t *io, int win) {
  HalfFrame *f = &h->f[h->cur];
  if (ly == 0) f->lines = 0;
  if (f->lines != ly) { f->lines = -1; return; }
  memcpy(f->io[ly], io + 0x40, HALF_IO);
  f->win[ly] = win;
  f->lines++;
}

/* o meio do passo de um valor que dá a volta em 256; o próprio valor se ele não acabou de dar um passo */
static inline uint8_t half_mid(uint8_t now, uint8_t was, uint8_t before) {
  int d = (int8_t)(uint8_t)(now - was);
  return d && was == before && abs(d) <= HALF_JUMP ? (uint8_t)(now - d / 2) : now;
}

static inline bool half_near(const uint8_t *a, const uint8_t *b) { return abs(a[0] - b[0]) <= HALF_JUMP && abs(a[1] - b[1]) <= HALF_JUMP; }

/* Os sprites no meio do passo. Cada um é procurado no quadro anterior pelo lugar na OAM; se a ordem mudou (um personagem entrou ou saiu da tela), pelo mesmo desenho mais perto. */
static inline void half_oam(const Half *h, uint8_t out[160]) {
  const uint8_t *now = h->f[h->cur].oam, *was = h->f[(h->cur + 2) % 3].oam, *before = h->f[(h->cur + 1) % 3].oam;
  memcpy(out, now, 160);
  for (int i = 0; i < 160; i += 4) {
    int j = i;
    if (!half_near(now + i, was + i)) {
      int best = 2 * HALF_JUMP + 1;
      j = -1;
      for (int k = 0; k < 160; k += 4) {
        int d = abs(now[i] - was[k]) + abs(now[i + 1] - was[k + 1]);
        if (now[i + 2] == was[k + 2] && now[i + 3] == was[k + 3] && half_near(now + i, was + k) && d < best) { best = d; j = k; }
      }
      if (j < 0) continue;
    }
    if (was[j] != before[j] || was[j + 1] != before[j + 1]) continue; /* os dois eixos são do mesmo passo */
    out[i] = half_mid(now[i], was[j], was[j]);
    out[i + 1] = half_mid(now[i + 1], was[j + 1], was[j + 1]);
  }
}

/* No fim da última linha: refaz a imagem com draw(ctx, io, oam, ly, win, out), que pinta a linha ly com os registradores a partir de FF40 dados. fb é a do aparelho. */
static inline void half_frame(Half *h, const uint8_t *oam, const uint32_t *fb, void (*draw)(void *, const uint8_t *, const uint8_t *, int, int, uint32_t *), void *ctx) {
  HalfFrame *f = &h->f[h->cur];
  const HalfFrame *was = &h->f[(h->cur + 2) % 3], *before = &h->f[(h->cur + 1) % 3];
  memcpy(f->oam, oam, 160);
  h->moved = false;
  if (f->lines == HALF_H && was->lines == HALF_H && before->lines == HALF_H) {
    uint8_t mid[160];
    half_oam(h, mid);
    bool any = memcmp(mid, oam, 160) != 0;
    static uint8_t io[HALF_H][HALF_IO];
    memcpy(io, f->io, sizeof io);
    for (int y = 0; y < HALF_H; y++)
      for (int k = 2; k <= 3; k++) { io[y][k] = half_mid(f->io[y][k], was->io[y][k], before->io[y][k]); any |= io[y][k] != f->io[y][k]; } /* SCY e SCX */
    if (any) {
      /* o jogo pode ter mudado a VRAM ou as cores no meio da tela: só vale se refazer a imagem de verdade der a mesma */
      for (int y = 0; y < HALF_H; y++) draw(ctx, f->io[y], oam, y, f->win[y], h->img + y * HALF_W);
      if (!memcmp(h->img, fb, sizeof h->img)) {
        for (int y = 0; y < HALF_H; y++) draw(ctx, io[y], mid, y, f->win[y], h->img + y * HALF_W);
        h->moved = true;
      }
    }
  }
  h->cur = (h->cur + 1) % 3;
  h->f[h->cur].lines = 0;
}
