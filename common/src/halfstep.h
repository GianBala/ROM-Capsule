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
  /* o andar da câmera na imagem mostrada (half_walk) */
  uint8_t at[2];               /* SCY e SCX no meio da tela */
  int run, dist, still;        /* quadros seguidos andando e quantos pixels neles, e quadros parados desde então */
  int beat;                    /* o jogo para um quadro a cada tantos andando (0 = não para, ou ainda não se sabe) */
} Half;

static inline void half_reset(Half *h) { for (int i = 0; i < 3; i++) h->f[i].lines = 0; h->moved = false; h->run = h->dist = h->still = h->beat = 0; }

/* Na geração 1 a câmera anda um quadrado do mapa (16 pixels) em 16 quadros e para um, sempre: com 1 pixel por quadro, a parada é uma freada, três vezes e meia por segundo. As 16 imagens podem ocupar o tempo dos 17
 * quadros: cada uma sai um pouco depois da hora dela (half_late, em quadros), e a do quadro parado não sai (half_skip): a câmera dela é a da anterior, e o resto que mude nela (a perna de quem anda) aparece no quadro seguinte. Vale depois da primeira parada vista, e até a câmera passar dela sem parar. */
enum { HALF_TILE = 16 };
static inline void half_walk(Half *h, uint8_t y, uint8_t x) {
  int d = abs((int8_t)(uint8_t)(y - h->at[0])) + abs((int8_t)(uint8_t)(x - h->at[1]));
  h->at[0] = y; h->at[1] = x;
  if (!d) { if (h->still < 100) h->still++; return; }
  if (h->still) {
    if (h->still == 1 && h->dist == HALF_TILE) h->beat = h->run;
    h->run = h->dist = h->still = 0;
  }
  if (d > HALF_JUMP) { h->run = h->dist = 0; return; } /* outra tela */
  h->run++; h->dist += d;
  if (h->run > h->beat) h->beat = 0;
}
static inline double half_late(const Half *h) { return h->beat && !h->still && h->run ? (h->run - 1) / (double)h->beat : 0; }
static inline bool half_skip(const Half *h) { return h->beat && h->still == 1 && h->run == h->beat; }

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

/* o sprite do lugar i da OAM (de 4 em 4 bytes) não saiu de onde estava */
static inline bool half_still(const uint8_t *now, const uint8_t *was, int i) { return now[i] == was[i] && now[i + 1] == was[i + 1]; }

static inline int half_max(int a, int b) { return a > b ? a : b; }

/* O sprite do quadro anterior que é o sprite i deste (-1 = nenhum). O lugar na OAM sozinho não serve: para trocar a perna de quem anda, os jogos espelham o personagem, e a metade da esquerda passa
 * para a direita. Os 8 pixels entre as duas não são um passo: no meio dele uma ficaria em cima da outra. Vale o passo que explica mais partes do corpo (até quatro sprites encostados, em lugares seguidos da OAM: dois personagens podem
 * estar um em cima do outro); no empate, o que tem o mesmo desenho, depois o mais curto, depois o do mesmo lugar. Antes da votação, o que não precisa dela: quem não saiu do lugar está parado (e não opina no passo do vizinho), e quem está no mesmo lugar da OAM com o mesmo
 * desenho é o mesmo. Numa coluna de ícones encostados (o menu de Pokémon da geração 2) andar 8 pixels leva cada parte até onde havia outra, a coluna inteira parecia descer, e o ícone que o cursor escolhe saía espremido. */
static inline int half_find(const uint8_t *now, const uint8_t *was, int i) {
  const uint8_t *s = now + i;
  int best = -1, top = 0;
  if (half_still(now, was, i) || (half_near(s, was + i) && s[2] == was[i + 2] && s[3] == was[i + 3])) return i;
  for (int k = 0; k < 160; k += 4) {
    const uint8_t *o = was + k;
    if (!half_near(s, o)) continue;
    int dy = s[0] - o[0], dx = s[1] - o[1], parts = 0;
    for (int a = half_max(i - 12, 0); a < 160 && a <= i + 12; a += 4) {
      if (!half_near(now + a, s) || half_still(now, was, a)) continue;
      for (int b = half_max(k - 12, 0); b < 160 && b <= k + 12; b += 4) if (now[a] - was[b] == dy && now[a + 1] - was[b + 1] == dx) { parts++; break; }
    }
    bool same = s[2] == o[2] && s[3] == o[3];
    if (parts < 2 && !same && k != i) continue; /* um sprite solto, com outro desenho e noutro lugar da OAM: é outro */
    int score = parts * 256 + same * 128 - 2 * (abs(dy) + abs(dx)) + (k == i);
    if (score > top) { top = score; best = k; }
  }
  return best;
}

/* os sprites a e b, encostados, são pedaços do mesmo desenho */
static inline bool half_joined(const uint8_t *a, const uint8_t *b) { return abs(a[0] - b[0]) + abs(a[1] - b[1]) == 8 && (a[0] == b[0] || a[1] == b[1]); }

/* Os sprites no meio do passo. Se dois dizem ter vindo do mesmo, o corpo mudou de pose e não dá para saber o passo de cada parte: ele fica inteiro como o jogo o desenhou, em vez de sair partido. */
static inline void half_oam(const Half *h, uint8_t out[160]) {
  const uint8_t *now = h->f[h->cur].oam, *was = h->f[(h->cur + 2) % 3].oam, *before = h->f[(h->cur + 1) % 3].oam;
  int from[40], todo[40], n = 0;
  memcpy(out, now, 160);
  for (int i = 0; i < 40; i++) from[i] = half_find(now, was, i * 4);
  bool torn[40] = {false};
  for (int i = 0; i < 40; i++) for (int j = 0; j < 40 && !torn[i]; j++) if (j != i && from[i] >= 0 && from[j] == from[i] && !half_still(now, was, i * 4)) { torn[i] = true; todo[n++] = i; }
  while (n > 0) {
    int i = todo[--n];
    for (int j = 0; j < 40; j++) if (!torn[j] && half_joined(now + i * 4, now + j * 4)) { torn[j] = true; todo[n++] = j; }
  }
  for (int i = 0; i < 160; i += 4) {
    int j = from[i / 4];
    if (j < 0 || torn[i / 4]) continue;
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
  uint8_t at[2] = {f->io[HALF_H / 2][2], f->io[HALF_H / 2][3]};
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
        at[0] = io[HALF_H / 2][2]; at[1] = io[HALF_H / 2][3];
      }
    }
  }
  half_walk(h, at[0], at[1]);
  h->cur = (h->cur + 1) % 3;
  h->f[h->cur].lines = 0;
}
