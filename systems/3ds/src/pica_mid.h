/* O quadro extra do 3DS: os jogos entregam 30 cenas por segundo, e entre duas delas a janela mostra uma no meio do caminho. Aqui os vértices de cada desenho, já em coordenadas de recorte, ficam
 * guardados até a cena seguinte; o desenho igual de lá (os mesmos buffers, a mesma textura e o mesmo programa) dá a outra ponta. A média de duas posições nessas coordenadas é a posição vista por uma
 * câmera no meio, e vale também para o que se deforma (o esqueleto já foi aplicado). Só o espelho em alta resolução desenha o resultado: nada disto chega à memória do jogo. Incluído só por pica.c. */
#pragma once
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pica_rast.h"

typedef struct { uint64_t key; const CV *v; uint32_t nv; bool persp, used, paired; float from[4], to[4]; } MidDraw; /* from, to: a posição média na cena anterior e nesta */
typedef struct { float m[4][4]; } MidGo; /* quanto anda cada coordenada de um ponto parado: m[k] . (x, y, w, 1) */
/* os vértices de uma cena ficam em blocos reaproveitados pela cena de duas adiante: pedir e devolver megabytes ao sistema a cada cena custaria mais do que as contas */
enum { MID_BLOCK = 16384, MID_BLOCKS = 256 };
typedef struct { CV *v; uint32_t n, cap; } MidBlock;
typedef struct { MidDraw *d; uint32_t n, cap; MidBlock b[MID_BLOCKS]; int nb; } MidScene;
typedef struct Mid {
  MidScene s[2];                  /* a cena sendo desenhada (cur) e a anterior */
  int cur;
  int delim, seen[2];             /* a tela cuja transferência separa uma cena da outra, e as transferências de cada uma na cena atual */
  struct { uint32_t v, d, good_v, good_d; } st[2]; /* o 3D de cada cena: vértices e desenhos, e quantos deles têm par perto */
  MidGo now;                      /* o quanto andou mesmo, pelos desenhos dela até aqui (mid_run); exact: já dava para saber */
  bool exact;
  MidGo go;                       /* o quanto o cenário anda nesta cena, pelo que andou na anterior */
  bool cut;                       /* a cena anterior mostra outra coisa (outro lugar, outra câmera): não há meio entre as duas */
} Mid;
enum { MID_DRAWS = 4096 };        /* desenhos por cena; os que passam disso ficam sem par */
#define MID_FAR 0.35f             /* quanto um desenho pode andar de uma cena para a outra, em metades da largura da tela */

static inline uint64_t mid_hash(uint64_t h, uint64_t v) { h = (h ^ v) * 0x9E3779B97F4A7C15ull; return h ^ h >> 29; }

static inline void mid_clear(MidScene *s) {
  for (int i = 0; i < s->nb; i++) s->b[i].n = 0;
  s->n = 0;
}
static inline void mid_free(Mid *m) {
  if (!m) return;
  for (int k = 0; k < 2; k++) { for (int i = 0; i < m->s[k].nb; i++) free(m->s[k].b[i].v); free(m->s[k].d); }
  free(m);
}

/* lugar para os vértices de um desenho da cena atual, que valem até a cena de duas adiante; NULL = não coube */
static inline CV *mid_room(Mid *m, uint32_t nv) {
  MidScene *s = &m->s[m->cur];
  MidBlock *b = NULL;
  if (!nv || s->n >= MID_DRAWS) return NULL;
  for (int i = 0; i < s->nb && !b; i++) if (s->b[i].cap - s->b[i].n >= nv) b = &s->b[i];
  if (!b) {
    if (s->nb == MID_BLOCKS) return NULL;
    uint32_t cap = nv > MID_BLOCK ? nv : MID_BLOCK;
    CV *v = malloc(cap * sizeof *v);
    if (!v) return NULL;
    b = &s->b[s->nb++];
    *b = (MidBlock){v, 0, cap};
  }
  b->n += nv;
  return b->v + b->n - nv;
}

/* Quanto o desenho andou, em metades da largura da tela: a média de alguns vértices, dividida pela distância média deles à câmera (um chão passa por trás dela, e a posição de cada um na tela não teria
 * sentido). A distância também conta: um giro grande a muda mesmo com o objeto parado no meio da tela. No 2D só vale o que está perto da tela: as faixas em volta de uma abertura em círculo vão até
 * trinta telas para fora, e lá andam muito. */
/* a escala de um ponto: w sozinho zera no plano da câmera, e um chão grande passa por ele */
static inline float mid_size(const float *p) { return fabsf(p[3]) + 0.5f * (fabsf(p[0]) + fabsf(p[1])); }

/* onde um ponto parado do cenário devia estar agora (s = 1), ou de quanto para trás ele veio (s negativo) */
static inline void mid_move(const MidGo *g, const float p[4], float s, float o[4]) {
  float d[4];
  for (int k = 0; k < 4; k++) d[k] = g->m[k][0] * p[0] + g->m[k][1] * p[1] + g->m[k][2] * p[3] + g->m[k][3];
  for (int k = 0; k < 4; k++) o[k] = p[k] + d[k] * s;
}

static inline float mid_near(float x, float w) { return w > 0 ? fminf(fmaxf(x / w, -1.5f), 1.5f) * w : x; }
static inline float mid_dist(const CV *a, const CV *b, uint32_t nv, bool persp, const MidGo *go) { /* go: `a` visto de onde a câmera está agora, ou NULL */
  uint32_t step = nv > 16 ? nv / 16 : 1;
  float d = 0, w = 0;
  for (uint32_t i = 0; i < nv; i += step) {
    float p[4];
    if (go) mid_move(go, a[i].p, 1, p); else memcpy(p, a[i].p, sizeof p);
    for (int k = 0; k < 2; k++) d += persp ? fabsf(p[k] - b[i].p[k]) : fabsf(mid_near(a[i].p[k], a[i].p[3]) - mid_near(b[i].p[k], b[i].p[3]));
    d += fabsf(p[3] - b[i].p[3]);
    w += persp ? (mid_size(a[i].p) + mid_size(b[i].p)) * 0.5f : (fabsf(a[i].p[3]) + fabsf(b[i].p[3])) * 0.5f;
  }
  return w > 0 && d == d ? d / w : 1e9f;
}

/* O desenho girou demais? Os jogos viram um personagem de uma vez, e a média de duas poses opostas é um fio. Entre vértices vizinhos, a distância na horizontal só muda com o giro (a câmera que anda ou
 * se aproxima não a altera nestas coordenadas): a soma dos produtos cai com o cosseno do ângulo. */
static inline bool mid_turned(const CV *a, const CV *b, uint32_t nv) {
  uint32_t step = nv > 128 ? nv / 128 : 1;
  float ab = 0, aa = 0, bb = 0;
  for (uint32_t i = step; i < nv; i += step) {
    if (a[i].p[3] == 0 || b[i].p[3] == 0 || a[i - step].p[3] == 0 || b[i - step].p[3] == 0) continue; /* recolhido num ponto só: não é um giro (mid_parts) */
    float x = a[i].p[0] - a[i - step].p[0], y = b[i].p[0] - b[i - step].p[0];
    ab += x * y; aa += x * x; bb += y * y;
  }
  return ab < 0.7f * (aa > bb ? aa : bb);
}

/* Guarda na cena atual o desenho com os vértices `v` (de mid_room) e devolve os do par dele na cena anterior, ou NULL. */
static inline const CV *mid_push(Mid *m, uint64_t key, const CV *v, uint32_t nv) {
  MidScene *c = &m->s[m->cur], *o = &m->s[!m->cur];
  if (c->n >= MID_DRAWS || !nv) return NULL;
  if (c->n == c->cap) {
    uint32_t nc = c->cap ? c->cap * 2 : 128;
    MidDraw *p = realloc(c->d, nc * sizeof *p);
    if (!p) return NULL;
    c->d = p; c->cap = nc;
  }
  bool persp = false;
  for (uint32_t i = 1; i < nv && !persp; i++) persp = fabsf(v[i].p[3] - v[0].p[3]) > 1e-4f * fabsf(v[0].p[3]);
  /* a mesma malha aparece várias vezes (árvores, cercas, tufos de capim): o par é o que está mais perto de onde devia. Com a câmera andando, o que está parado anda todo junto, e só a distância casaria
   * um tufo com o vizinho, que apareceria na frente do personagem por um quadro. */
  const MidGo *go = persp ? &m->go : NULL;
  MidDraw *best = NULL;
  float bd = 1e9f;
  uint32_t same = 0;
  for (uint32_t i = 0; i < o->n; i++) {
    MidDraw *d = &o->d[i];
    if (d->key != key || d->nv != nv) continue;
    same++;
    if (d->used) continue;
    float x = mid_dist(d->v, v, nv, persp, go);
    if (!best || x < bd) { best = d; bd = x; }
  }
  /* a que entrou agora na tela não tem par, e está mais longe do que ele devia que as vizinhas umas das outras */
  if (best && persp && same > 1) for (uint32_t i = 0; i < o->n && best; i++) {
    const MidDraw *d = &o->d[i];
    if (d != best && d->key == key && d->nv == nv && bd > 0.5f * mid_dist(d->v, best->v, nv, true, NULL)) best = NULL;
  }
  bool good = best && mid_dist(best->v, v, nv, persp, NULL) <= MID_FAR && !(persp && mid_turned(best->v, v, nv));
  MidDraw *e = &c->d[c->n++];
  *e = (MidDraw){.key = key, .v = v, .nv = nv, .persp = persp, .paired = good};
  if (good) for (uint32_t i = 0; i < nv; i++) for (int k = 0; k < 4; k++) { e->from[k] += best->v[i].p[k] / (float)nv; e->to[k] += v[i].p[k] / (float)nv; }
  if (persp) { m->st[m->cur].v += nv; m->st[m->cur].d++; if (good) { m->st[m->cur].good_v += nv; m->st[m->cur].good_d++; } }
  if (!good) return NULL;
  best->used = true;
  if (!persp) /* no 2D, outra coordenada de textura é outro desenho no lugar (uma letra, um quadro da animação) */
    for (uint32_t i = 0; i < nv; i++) for (int k = A_T0; k < A_TW; k++) if (fabsf(v[i].a[k] - best->v[i].a[k]) > 1e-4f) return NULL;
  return best->v;
}

/* os vértices no meio do caminho entre `a` e `b`; false = nada mudou, e vale o desenho como está */
static inline bool mid_mix(const CV *a, const CV *b, uint32_t nv, CV *o) {
  bool moved = false, slide = true;
  for (uint32_t i = 0; i < nv && !moved; i++) moved = memcmp(a[i].p, b[i].p, sizeof a[i].p) || memcmp(a[i].a, b[i].a, sizeof a[i].a);
  if (!moved) return false;
  /* a textura que corre (a água) anda junto; a que pula para outro pedaço da imagem (os olhos), ou dá a volta, fica como está na cena nova */
  for (uint32_t i = 0; i < nv && slide; i++) for (int k = A_T0; k < A_TW; k++) if (!(fabsf(a[i].a[k] - b[i].a[k]) <= 0.1f)) slide = false;
  for (uint32_t i = 0; i < nv; i++) {
    const CV *x = &a[i], *y = &b[i];
    CV *r = &o[i];
    const float *qa = x->a + A_Q, *qb = y->a + A_Q;
    float s = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3] < 0 ? -0.5f : 0.5f; /* q e -q são a mesma rotação */
    for (int k = 0; k < 4; k++) r->p[k] = (x->p[k] + y->p[k]) * 0.5f;
    for (int k = 0; k < A_N; k++) r->a[k] = (x->a[k] + y->a[k]) * 0.5f;
    for (int k = 0; k < 4; k++) r->a[A_Q + k] = qa[k] * s + qb[k] * 0.5f;
    if (!slide) memcpy(r->a + A_T0, y->a + A_T0, sizeof(float) * (A_TW + 1 - A_T0));
  }
  return true;
}

/* em que parte da cena se está: quais telas já ficaram prontas nela */
static inline uint64_t mid_part(const Mid *m) { return (uint64_t)(m->seen[0] > 0) | (uint64_t)(m->seen[1] > 0) << 1; }

/* Um buffer pode juntar vários objetos parados (os tufos de capim à vista), e o jogo troca a ordem deles quando um sai da tela: aí o vértice de mesmo número é de outro tufo, e a média o põe onde não há
 * nenhum. Os fora da tela ficam recolhidos num ponto só, e o meio do caminho até lá os cola na câmera, na frente de tudo. Procura os pedaços soltos da malha que estão onde outro pedaço da cena anterior
 * devia estar agora, com o cenário andando `go`: esses passam a ter o par certo, e os que acabaram de entrar acompanham o cenário. Só vale para o que é feito de objetos parados: quase todos os pedaços onde
 * deviam, um que trocou de lugar com outro ou um recolhido; se `go` é só o da cena anterior (!exact), só os recolhidos. `o` é o resultado de mid_mix. */
enum { MID_PARTS = 512 };
typedef struct { float a[4], b[4]; uint32_t n, first; } MidPart;
static inline float mid_off(const float *a, const float *b, const MidGo *go) { /* a distância entre onde `a` devia estar e `b` */
  float p[4];
  mid_move(go, a, 1, p);
  float d = fabsf(p[0] - b[0]) + fabsf(p[1] - b[1]) + fabsf(p[3] - b[3]);
  return d / (mid_size(b) + 1e-6f);
}
static inline uint32_t mid_root(uint32_t *up, uint32_t i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; }
static inline void mid_parts(const CV *a, const CV *b, uint32_t nv, const uint32_t *slot, uint32_t count, int topo, const MidGo *go, bool exact, CV *o) {
  float ma[4] = {0}, mb[4] = {0}, own[4], w = 0, far = 0;
  for (uint32_t i = 0; i < nv; i++) { for (int k = 0; k < 4; k++) { ma[k] += a[i].p[k] / (float)nv; mb[k] += b[i].p[k] / (float)nv; } w += fabsf(b[i].p[3]) / (float)nv; }
  for (int k = 0; k < 4; k++) own[k] = mb[k] - ma[k];
  for (uint32_t i = 0; i < nv; i++) far = fmaxf(far, fabsf(b[i].p[0] - a[i].p[0] - own[0]) + fabsf(b[i].p[1] - a[i].p[1] - own[1]) + fabsf(b[i].p[3] - a[i].p[3] - own[3]));
  if (!(far > 0.04f * w)) return; /* o caso comum: tudo andou junto */
  uint32_t *up = malloc(nv * 3 * sizeof *up), *of = up + nv, *next = of + nv, np = 0;
  MidPart *q = up ? malloc(MID_PARTS * sizeof *q) : NULL;
  if (!q) { free(up); return; }
  for (uint32_t i = 0; i < nv; i++) up[i] = i;
  const uint32_t step = topo == 0 || topo == 3 ? 3 : 1;
  for (uint32_t i = 0; i + 2 < count; i += step) {
    const uint32_t c[3] = {topo == 2 ? 0 : i, i + 1, i + 2}, x = slot ? slot[c[0]] : c[0], y = slot ? slot[c[1]] : c[1], z = slot ? slot[c[2]] : c[2]; /* sem índices, cada vértice é o da vez */
    if (x == y || y == z || x == z) continue; /* as emendas de uma tira */
    up[mid_root(up, x)] = mid_root(up, y); up[mid_root(up, y)] = mid_root(up, z);
  }
  /* cada pedaço: a posição média nas duas cenas, e os vértices dele em ordem */
  for (uint32_t i = 0; i < nv; i++) next[i] = of[i] = ~0u;
  for (uint32_t i = nv; i-- > 0 && np <= MID_PARTS;) {
    uint32_t root = mid_root(up, i);
    if (of[root] == ~0u) { if (np == MID_PARTS) { np++; break; } of[root] = np; q[np++] = (MidPart){.first = ~0u}; }
    MidPart *p = &q[of[root]];
    for (int k = 0; k < 4; k++) { p->a[k] += a[i].p[k]; p->b[k] += b[i].p[k]; }
    p->n++; next[i] = p->first; p->first = i;
  }
  if (np > 1 && np <= MID_PARTS) {
    for (uint32_t i = 0; i < np; i++) for (int k = 0; k < 4; k++) { q[i].a[k] /= (float)q[i].n; q[i].b[k] /= (float)q[i].n; }
    uint32_t still = 0;
    for (uint32_t i = 0; i < np; i++) still += mid_off(q[i].a, q[i].b, go) < 0.005f;
    bool torn = still * 2 > np;
    if (exact && still * 4 < np) torn = false, np = 0; /* anda por conta própria */
    for (uint32_t i = 0; i < np; i++) torn |= mid_size(q[i].a) < 1e-3f * w || mid_size(q[i].b) < 1e-3f * w;
    for (int pass = 0; pass < 2; pass++) for (uint32_t i = 0; i < np; i++) {
      float d = mid_off(q[i].a, q[i].b, go), bd = d * 0.35f;
      if (d < 0.02f) continue; /* está onde devia */
      if (!exact && mid_size(q[i].a) >= 1e-3f * w && mid_size(q[i].b) >= 1e-3f * w) continue;
      const MidPart *p = NULL;
      for (uint32_t j = 0; j < np; j++) { float x = q[j].n == q[i].n && j != i ? mid_off(q[j].a, q[i].b, go) : 1e9f; if (x < bd && x < 0.02f) { bd = x; p = &q[j]; } }
      if (!pass) { torn |= p != NULL; continue; }
      if (!torn) break;
      for (uint32_t v = q[i].first, u = p ? p->first : 0; v != ~0u; v = next[v], u = p ? next[u] : 0) {
        if (p) for (int k = 0; k < 4; k++) o[v].p[k] = (a[u].p[k] + b[v].p[k]) * 0.5f; else mid_move(go, b[v].p, -0.5f, o[v].p);
        memcpy(o[v].a, b[v].a, sizeof o[v].a);
      }
    }
  }
  free(q); free(up);
}

static int mid_less(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }

/* Como o cenário andou na cena `s`. Nestas coordenadas, uma câmera que anda e gira muda um ponto parado por uma conta de primeiro grau, que os desenhos com par dão por mínimos quadrados; os que não a
 * seguem (os personagens) saem da conta aos poucos. false = sem um acordo da metade deles. */
static inline bool mid_fit(const MidScene *s, MidGo *out) {
  static float err[MID_DRAWS], sort[MID_DRAWS];
  MidGo g = {0};
  float lim = 1e9f, med = 1e9f;
  uint32_t n = 0;
  for (uint32_t i = 0; i < s->n; i++) err[i] = 0;
  for (int pass = 0; pass < 6; pass++) {
    double q[4][8] = {{0}}; /* a matriz das equações e, à direita, os quatro resultados */
    n = 0;
    for (uint32_t i = 0; i < s->n; i++) {
      const MidDraw *d = &s->d[i];
      if (!d->persp || !d->paired || err[i] > lim) continue;
      double w = 1.0 / (fabs(d->from[3]) + fabs(d->from[0]) * 0.5 + fabs(d->from[1]) * 0.5 + 1), x[4] = {d->from[0] * w, d->from[1] * w, d->from[3] * w, w};
      for (int a = 0; a < 4; a++) { for (int b = 0; b < 4; b++) q[a][b] += x[a] * x[b]; for (int k = 0; k < 4; k++) q[a][4 + k] += x[a] * (d->to[k] - d->from[k]) * w; }
      n++;
    }
    if (n < 12) return false; /* a primeira fila é quase só o céu, que gira mas não anda */
    for (int a = 0; a < 3; a++) q[a][a] += 1e-7 * n; /* com tudo no mesmo plano, a câmera só anda */
    for (int a = 0; a < 4; a++) {
      int best = a;
      for (int b = a + 1; b < 4; b++) if (fabs(q[b][a]) > fabs(q[best][a])) best = b;
      for (int k = 0; k < 8; k++) { double t = q[a][k]; q[a][k] = q[best][k]; q[best][k] = t; }
      if (fabs(q[a][a]) < 1e-30) return false;
      for (int b = 0; b < 4; b++) if (b != a) { double f = q[b][a] / q[a][a]; for (int k = a; k < 8; k++) q[b][k] -= f * q[a][k]; }
    }
    for (int k = 0; k < 4; k++) for (int a = 0; a < 4; a++) g.m[k][a] = (float)(q[a][4 + k] / q[a][a]);
    uint32_t all = 0;
    for (uint32_t i = 0; i < s->n; i++) if (s->d[i].persp && s->d[i].paired) sort[all++] = err[i] = mid_off(s->d[i].from, s->d[i].to, &g);
    qsort(sort, all, sizeof *sort, mid_less);
    med = sort[all / 2];
    lim = fmaxf(2.5f * med, 0.0005f);
  }
  if (!(med < 0.0005f)) return false; /* o cenário obedece com folga; o céu e o chão misturados, não */
  *out = g;
  return true;
}

/* A imagem da tela `k` (0 = de cima) ficou pronta. Uma cena termina na transferência da mesma tela; se ela para de ser desenhada, a outra passa a contar. */
static inline void mid_next(Mid *m, int k) {
  if (++m->seen[k] > 1) m->delim = k;
  const int c = m->cur;
  if (m->s[c].n) {
    uint32_t v = m->st[c].v < m->st[!c].v ? m->st[c].v : m->st[!c].v, d = m->st[c].d < m->st[!c].d ? m->st[c].d : m->st[!c].d; /* um pedaço novo do mapa não tem par, e não é outra cena */
    m->cut = m->st[c].good_v * 2 < v || m->st[c].good_d * 2 < d || !m->s[!c].n;
  }
  if (k != m->delim) return;
  if (m->cut || !mid_fit(&m->s[c], &m->go)) memset(&m->go, 0, sizeof m->go);
  m->cur = !c;
  mid_clear(&m->s[m->cur]);
  for (uint32_t i = 0; i < m->s[c].n; i++) m->s[c].d[i].used = false;
  memset(&m->st[m->cur], 0, sizeof m->st[0]);
  m->seen[0] = m->seen[1] = 0;
}
