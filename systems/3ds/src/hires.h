/* A imagem do 3DS em alta resolução (hires_gl.c), para a janela. O motor rasteriza em software na resolução do aparelho (400x240 e 320x240), e é essa imagem que o jogo lê e que os testes
 * conferem; ampliada para a janela ela fica serrilhada, porque o serrilhado já está nos pixels. Aqui os mesmos triângulos são desenhados de novo na placa de vídeo, numa resolução maior. */
#pragma once
#include "n3ds.h"
#include "pica.h"
#include "pica_rast.h"
#include <SDL.h>

/* Liga o espelho (cria um contexto OpenGL 3.3 numa janela escondida). false = a placa de vídeo não serve, e hires_reason diz por quê: a imagem fica na resolução do aparelho. */
bool hires_start(N3DS *n);
void hires_stop(N3DS *n);
void hires_attach(N3DS *n);           /* depois de "Reiniciar o jogo": o motor novo volta a avisar o espelho */
const char *hires_reason(void);
/* A resolução: `res` vezes a do aparelho (0 = automática, pela ampliação `ratio` da janela), e o dobro disso em cada eixo com `aa`, para suavizar as bordas. */
void hires_config(int res, bool aa, double ratio);
int hires_scale(void);                /* quantos pixels por pixel do aparelho, fora de uma cena nova (0 = desligado) */
/* A tela (0 = de cima, 1 = de baixo) reduzida para w x h, em RGBA (R no byte baixo) a partir da linha de cima; false se o que está na tela não veio da GPU (vídeo, imagem copiada pela CPU):
 * aí vale a imagem do aparelho. 2 = a placa ainda não terminou, e `out` não mudou: repetir a imagem anterior; não acontece com `must`. */
int hires_screen(N3DS *n, int screen, int w, int h, uint32_t *out, bool must);
/* O quadro extra: uma vez por quadro, antes de hires_screen. Ligado, quando o jogo mostra uma cena nova as telas mostram primeiro o meio do caminho entre a anterior e ela, e a cena no quadro seguinte.
 * Só vale para as cenas que duram dois quadros ou mais; numa troca de lugar ou de câmera a cena aparece na hora. */
void hires_extra(N3DS *n, bool on);
/* Depois de cada quadro apresentado: `frame` = quanto ele levou, em ms (o jogo e o desenho da janela, sem a espera do ritmo), ou < 0 fora da velocidade normal. É por aqui que a resolução automática
 * se ajusta à máquina. */
void hires_paced(double frame);
/* Antes de desenhar a janela: quantos ms sobram do quadro. A imagem é esperada no máximo por esse tempo; num quadro que já passou da hora ela sai no próximo. */
void hires_left(double ms);
/* Quantos quadros seguidos a janela pode repetir a imagem de uma tela quando a placa se atrasa; depois disso o jogo a espera.
 * Numa cena nova são muitos: a placa fica presa uma vez só, e esperar por ela pararia o jogo e o som. */
enum { HR_LATE_MAX = 2, HR_LATE_NEW = 20 };
typedef struct { int n; bool fresh; } HrLate; /* os quadros repetidos até aqui, e se foi uma cena nova que os começou */
/* a imagem ainda pode atrasar mais um quadro? `fresh` = a cena é nova agora */
static inline bool hires_may_repeat(HrLate *l, bool fresh) {
  l->fresh = fresh || (l->n && l->fresh); /* os programas ficam prontos antes de a placa acabar o que tinha na fila: a tolerância vale até a imagem chegar */
  return l->n < (l->fresh ? HR_LATE_NEW : HR_LATE_MAX);
}
/* a placa não acompanha a cena nova (e o desenho cai para pouca resolução)? `waited` = o jogo já esperou demais pela imagem neste quadro. Só isso não basta: num quadro que passou da hora ninguém espera por ela */
static inline bool hires_behind(bool waited, const HrLate late[2]) {
  return waited || late[0].n >= HR_LATE_MAX || late[1].n >= HR_LATE_MAX;
}
/* Até onde a textura de um triângulo pode ser lida, em pixels do aparelho: xmin, ymin, xmax, ymax (`y`: a de cada vértice, no sentido em que o desenho é feito). false = sem limite.
 * Os desenhos 2D do jogo (balões, molduras, botões) são retângulos cobertos por uma textura inteira. No aparelho cada pixel lê no meio de um texel; as leituras a mais da alta resolução passam do meio do
 * último, e o filtro mistura o que vem depois da borda: a outra ponta da imagem, se ela se repete, ou a cor de fora. Era o traço escuro em cima dos balões do Alpha Sapphire. Nessas bordas, e só nelas,
 * a leitura para meio pixel antes. Dentro da textura não há limite: as letras contam com o texel vazio ao lado para o contorno suave. */
static inline bool hires_edges(const Tri *t, const RState *s, const float y[3], float r[4]) {
  const float *pos[2] = {t->fx, y};
  bool any = false;
  r[0] = r[1] = -1e6f; r[2] = r[3] = 1e6f;
  if (t->persp) return false;
  int p = 0; /* o vértice do ângulo reto; o seguinte e o outro têm de andar num eixo só, cada um no seu */
  while (p < 3 && !(SDL_fabsf(pos[0][(p + 1) % 3] - pos[0][p]) < 1e-3f && SDL_fabsf(pos[1][(p + 2) % 3] - pos[1][p]) < 1e-3f) &&
         !(SDL_fabsf(pos[1][(p + 1) % 3] - pos[1][p]) < 1e-3f && SDL_fabsf(pos[0][(p + 2) % 3] - pos[0][p]) < 1e-3f)) p++;
  if (p == 3) return false;
  for (int e = 1; e < 3; e++) {
    int q = (p + e) % 3, other = (p + 3 - e) % 3, k = SDL_fabsf(pos[0][q] - pos[0][p]) < 1e-3f; /* k: o eixo da tela em que p e q diferem */
    if (SDL_fabsf(pos[k][q] - pos[k][p]) < 1e-3f) return false; /* sem área */
    for (int u = 0; u < 3; u++) {
      const RTex *x = &s->tex[u];
      if (!((s->tex_used >> u) & 1) || !x->pix[0] || x->type != 0 || !(x->mag || x->min)) continue;
      int at = u == 0 ? A_T0 : u == 1 || s->coord2 == 1 ? A_T1 : A_T2;
      for (int c = 0; c < 2; c++) {
        int wrap = c ? x->wt : x->ws;
        float n = (float)(c ? x->h : x->w), v[3] = {t->a0[at + c] * n, (t->a0[at + c] + t->d1[at + c]) * n, (t->a0[at + c] + t->d2[at + c]) * n};
        if (wrap == 0 || wrap == 3 || wrap == 4) continue; /* depois da borda vem o próprio texel da borda */
        if (SDL_fabsf(v[other] - v[p]) > 1.0f / 32 || SDL_fabsf(v[q] - v[p]) < 0.5f) continue; /* a coordenada não acompanha este lado */
        for (int i = 0; i < 2; i++) {
          float z = v[i ? q : p], a = pos[k][i ? q : p];
          if (SDL_fabsf(z - n * SDL_floorf(z / n + 0.5f)) > 1.0f / 32) continue; /* a borda do desenho não é a da imagem */
          /* nunca antes do primeiro centro de pixel do aparelho: ali vale o que o aparelho lê */
          if (a < pos[k][i ? p : q]) r[k] = SDL_min(SDL_ceilf(a - 0.5f), a) + 0.5f; else r[k + 2] = SDL_max(SDL_ceilf(a - 0.5f), a) - 0.5f;
          any = true;
        }
      }
    }
  }
  return any && r[0] <= r[2] && r[1] <= r[3];
}
/* A coordenada `v` de um vértice 2D, na área que o desenho pode tocar (pixels `lo` a `hi`). Uma figura que acaba no meio do último pixel o pinta inteiro no aparelho; na alta resolução sobraria uma
 * fresta na beira da tela, da cor do que está atrás (a linha preta em cima da tela de apelido do X e do Y). O vértice que passa do centro desse pixel vai até a beira. */
static inline float hires_reach(float v, int lo, int hi) {
  if (v > (float)lo && v <= (float)lo + 0.5f) return (float)lo;
  if (v >= (float)hi + 0.5f && v < (float)hi + 1.0f) return (float)hi + 1.0f;
  return v;
}
/* Uma textura sem filtro lida exatamente na divisa entre dois texels: a conta do motor cai sempre no texel seguinte, e a da placa erra na última casa e escolhe um dos dois ao acaso, pixel a pixel (o
 * chuvisco das pedras de Poni, no Sun e no Moon: a máscara entre a pedra e a terra é lida num ponto só, u = -1). Quanto somar às coordenadas 0, 1 e 2 (`d`: u e v de cada uma) para as duas concordarem;
 * 1/64 de texel não muda mais nada na imagem. */
static inline void hires_nudge(const RState *s, float d[6]) {
  for (int k = 0; k < 6; k++) d[k] = 0;
  for (int u = 0; u < 3; u++) {
    const RTex *x = &s->tex[u];
    if (!(s->tex_used >> u & 1) || x->type || x->mag || x->w < 1 || x->h < 1) continue;
    int c = u == 2 && s->coord2 == 1 ? 1 : u;
    d[c * 2] = 1.0f / (64.0f * (float)x->w); d[c * 2 + 1] = 1.0f / (64.0f * (float)x->h);
  }
}

/* A cor da textura `u` só vale pela opacidade dela, e o desenho mistura as duas com o fundo? Os jogos guardam uma cor qualquer (quase sempre branco) nos texels transparentes, e no meio de um texel ela
 * não aparece; entre dois, o filtro a mistura e contorna de cinza as molduras escuras. Nesses desenhos o espelho pesa a cor de cada texel pela opacidade. */
static inline bool hires_weighted(const RState *s, int u) {
  const RTex *x = &s->tex[u];
  if (!s->blend || s->bf[0] != 6 || x->type != 0 || !x->mag || !x->min || x->lmax > 0) return false;
  for (int i = 0; i < 6; i++) for (int k = 0; k < 3; k++) if (!s->tev_skip[i] && s->tev[i].as[k] == 3 + u) return true;
  return false;
}
void hires_done(void);                /* devolve o contexto do OpenGL a quem o usava: chamar antes de voltar a usar o SDL_Renderer */
void hires_report(FILE *f);
