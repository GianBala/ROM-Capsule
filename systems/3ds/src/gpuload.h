/* Quanto a placa de vídeo leva para desenhar o jogo em alta resolução, medido por ela mesma (GL_TIME_ELAPSED), e o que cabe num quadro.
 *
 * O custo de um desenho é quase todo por pixel, e quase constante numa placa: de 0,7 a 1 ns com o programa próprio da configuração numa Intel integrada, e 20 ns com o programa geral, que
 * desenha enquanto o próprio não fica pronto (numa RTX 4060, 0,05 e 0,4). Uma cena nova pede dezenas de programas de uma vez, e na Intel passava de 400 ms por imagem: a fila da placa enchia, o driver
 * segurava o jogo no envio, e ele parava por segundos ao entrar num lugar pela primeira vez. Com o tempo por pixel dá para saber o custo de uma cena antes de mandá-la. */
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

enum { GPULOAD_FRAMES = 8, GPULOAD_MIN_PX = 20000 };
#define GPULOAD_SPIKE 50.0 /* ms: o que um quadro conta no máximo na média, para um engasgo só (outro programa na placa) não derrubar a resolução */
#define GPULOAD_FIT 25.0   /* ms: o que uma cena nova pode custar por imagem na escala escolhida para ela */
#define GPULOAD_HEAVY 30.0 /* ms: na escala já reduzida, a partir daqui a imagem do aparelho entra no lugar */
#define GPULOAD_FIRST 90.0 /* ms: o mesmo no primeiro quadro, ainda na escala cheia. Uma imagem cara só não é notada */

typedef struct { double own, gen; } GpuPx; /* a área dos desenhos em pixels do aparelho: com o programa próprio e com o geral */
typedef struct { double ns, px; } GpuRate; /* as somas das medidas, com as antigas valendo cada vez menos */
typedef struct {
  GpuRate r_own, r_gen; double own, gen; /* o custo por pixel, em ns; 0 = ainda não medido */
  double ms[GPULOAD_FRAMES];  /* o tempo da placa nos últimos quadros, na escala `s` */
  uint64_t first, last; int s;
} GpuLoad;

/* O custo por pixel sai da soma dos tempos sobre a das áreas: as filas grandes, que são as que importam, pesam mais. Sozinha, uma pequena engana: ela tem um custo fixo, e a placa pode estar em
 * marcha lenta (numa RTX 4060, até 5 vezes mais por pixel que numa cena inteira) */
static inline double gpuload_rate(GpuRate *r, double ms, double px) {
  r->ns = r->ns * 0.98 + ms * 1e6; r->px = r->px * 0.98 + px;
  return r->ns / r->px;
}

/* a placa acabou uma fila do quadro `frame`, desenhada na escala `s` */
static inline void gpuload_add(GpuLoad *l, uint64_t frame, int s, GpuPx px, double ms) {
  double all = px.own + px.gen;
  if (all >= GPULOAD_MIN_PX) {
    const double k = (double)s * s, rest = ms - l->own * px.own * k / 1e6; /* numa fila mista, o que sobra do programa próprio é do geral */
    if (px.own > 0.98 * all) l->own = gpuload_rate(&l->r_own, ms, px.own * k);
    else if (px.gen > 0.3 * all && rest > 0) l->gen = gpuload_rate(&l->r_gen, rest, px.gen * k);
  }
  if (l->s != s || frame < l->last || frame - l->last >= GPULOAD_FRAMES) { for (int i = 0; i < GPULOAD_FRAMES; i++) l->ms[i] = 0; l->first = l->last = frame; l->s = s; }
  while (l->last < frame) l->ms[++l->last % GPULOAD_FRAMES] = 0;
  l->ms[frame % GPULOAD_FRAMES] += ms;
}

/* ms por quadro nos últimos GPULOAD_FRAMES quadros; 0 enquanto não há tantos na mesma escala */
static inline double gpuload_now(const GpuLoad *l) {
  if (l->last - l->first < GPULOAD_FRAMES) return 0;
  double sum = 0;
  for (int i = 0; i < GPULOAD_FRAMES; i++) sum += fmin(l->ms[i], GPULOAD_SPIKE);
  return sum / GPULOAD_FRAMES;
}

/* o custo previsto, em ms. O que ainda não foi medido não conta */
static inline double gpuload_cost(const GpuLoad *l, GpuPx px, int s) { return (l->own * px.own + l->gen * px.gen) * s * s / 1e6; }

/* a maior escala entre lo e top em que `px` cabe em `ms` (lo, se em nenhuma) */
static inline int gpuload_fit(const GpuLoad *l, GpuPx px, int lo, int top, double ms) {
  while (top > lo && gpuload_cost(l, px, top) > ms) top--;
  return top;
}

/* A escala que a placa sustenta num jogo já em andamento: `s`, ou menos quando ela passa mais de 85% do tempo ocupada. Além daí a fila só cresce, e o atraso aparece de uma vez, muitos quadros depois */
static inline int gpuload_hold(const GpuLoad *l, int s, int lo, double period) {
  double g = l->s == s ? gpuload_now(l) : 0;
  if (g <= period * 0.85 || s <= lo) return s;
  int to = (int)(s * sqrt(period * 0.7 / g));
  return to < lo ? lo : to >= s ? s - 1 : to;
}
/* um degrau acima ainda caberia? */
static inline bool gpuload_room(const GpuLoad *l, int s, double period) { return l->s != s || gpuload_now(l) * (s + 1) * (s + 1) / (s * s) <= period * 0.8; }
