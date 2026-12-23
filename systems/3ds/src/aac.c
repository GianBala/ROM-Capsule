#include "aac.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "aac_tab.h"

/* O caminho de um quadro: cabeçalho ADTS -> elementos (um canal ou um par) -> janelas, seções, fatores de escala, pulsos, TNS e coeficientes de Huffman -> dequantização -> estéreo (M/S, ruído
 * e intensidade) -> filtro TNS -> IMDCT, janela e soma com a metade guardada do quadro anterior. */

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum { MAXSFB = 51, CB_ESC = 11, CB_NOISE = 13, CB_INT2 = 14, CB_INT = 15 };
enum { LONG_SEQ, START_SEQ, SHORT_SEQ, STOP_SEQ };

typedef struct { const uint8_t *p; uint32_t pos, end; bool over; } Bits; /* em bits; passar do fim marca `over` e devolve zeros */

typedef struct { uint8_t len, order; bool down; float lpc[21]; } Filt;

typedef struct {
  uint8_t seq, shape, max_sfb, nwin, ngroup, glen[8];
  const uint16_t *swb;
} Ics;

typedef struct {
  Ics ics;
  uint8_t cb[8][MAXSFB];
  int16_t sf[8][MAXSFB];
  uint8_t nfilt[8];
  Filt filt[8][3];
  bool tns;
  float spec[1024];
} Chan;

struct Aac {
  float overlap[2][1024];
  uint8_t prev_shape[2];
  uint32_t seed;           /* o ruído (PNS) */
  Chan ch[2];
  uint8_t ms[8][MAXSFB];
  int ms_mode;
};

/* ---------------------------------------------------------------- tabelas calculadas (uma vez por processo) */
typedef struct { int16_t next[2]; } Node; /* >= 0: outro nó; < 0: ~símbolo */
typedef struct { const uint32_t *tab; int n; uint8_t dim, mod; bool sign; Node *root; } Book;
static Node g_nodes[1400];
static Book g_book[12] = {
  {HCBSF, 121, 1, 0, false, NULL},
  {HCB1, 81, 4, 3, true, NULL}, {HCB2, 81, 4, 3, true, NULL}, {HCB3, 81, 4, 3, false, NULL}, {HCB4, 81, 4, 3, false, NULL},
  {HCB5, 81, 2, 9, true, NULL}, {HCB6, 81, 2, 9, true, NULL}, {HCB7, 64, 2, 8, false, NULL}, {HCB8, 64, 2, 8, false, NULL},
  {HCB9, 169, 2, 13, false, NULL}, {HCB10, 169, 2, 13, false, NULL}, {HCB11, 289, 2, 17, false, NULL},
};
static float g_win[2][2][1024];           /* [forma: seno, KBD][longa, curta][metade que sobe] */
static float g_pow43[8192];
typedef struct { int m; float tw[512][2], rot[256][2]; uint16_t rev[512]; } Dct; /* DCT-IV de m pontos por uma FFT complexa de m/2 */
static Dct g_dct[2];

static const uint16_t *const SWB_LONG[12] = {SWBL_96, SWBL_96, SWBL_64, SWBL_48, SWBL_48, SWBL_32, SWBL_24, SWBL_24, SWBL_16, SWBL_16, SWBL_16, SWBL_8};
static const uint16_t *const SWB_SHORT[12] = {SWBS_96, SWBS_96, SWBS_64, SWBS_48, SWBS_48, SWBS_48, SWBS_24, SWBS_24, SWBS_16, SWBS_16, SWBS_16, SWBS_8};
static const uint8_t NSWB_LONG[12] = {41, 41, 47, 49, 49, 51, 47, 47, 43, 43, 43, 40}, NSWB_SHORT[12] = {12, 12, 12, 14, 14, 14, 15, 15, 15, 15, 15, 15};
static const uint8_t TNS_LONG[12] = {31, 31, 34, 40, 42, 51, 46, 46, 42, 42, 42, 39}, TNS_SHORT[12] = {9, 9, 10, 14, 14, 14, 14, 14, 14, 14, 14, 14};

static double bessel_i0(double x) {
  double s = 1, t = 1;
  for (int k = 1; k < 60; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; }
  return s;
}

static void dct_init(Dct *d, int m) {
  int h = m / 2, bits = 0;
  d->m = m;
  while (1 << bits < h) bits++;
  for (int k = 0; k < h; k++) {
    double w = -M_PI * (8 * k + 1) / (8.0 * m); /* metade antes e metade depois da FFT: juntas dão (n + k + 1/4) pi / m */
    d->tw[k][0] = (float)cos(w); d->tw[k][1] = (float)sin(w);
    int r = 0;
    for (int b = 0; b < bits; b++) if (k >> b & 1) r |= 1 << (bits - 1 - b);
    d->rev[k] = (uint16_t)r;
  }
  for (int k = 0; k < h / 2; k++) { d->rot[k][0] = (float)cos(-2 * M_PI * k / h); d->rot[k][1] = (float)sin(-2 * M_PI * k / h); }
}

static void tables_init(void) {
  static bool done;
  if (done) return;
  int nn = 0;
  for (int b = 0; b < 12; b++) {
    Book *k = &g_book[b];
    k->root = &g_nodes[nn];
    int used = 1;
    memset(k->root, 0, sizeof *k->root);
    for (int i = 0; i < k->n; i++) {
      uint32_t len = k->tab[i] >> 24, code = k->tab[i] & 0xFFFFFF;
      int at = 0;
      for (uint32_t q = len; q-- > 1;) {
        int16_t *nx = &k->root[at].next[code >> q & 1];
        if (!*nx) { memset(&k->root[used], 0, sizeof(Node)); *nx = (int16_t)used++; }
        at = *nx;
      }
      k->root[at].next[code & 1] = (int16_t)~i;
    }
    nn += used;
  }
  for (int s = 0; s < 2; s++) {
    int len = s ? 128 : 1024;
    double alpha = s ? 6 : 4, sum = 0, total = 0;
    for (int i = 0; i <= len; i++) { double t = 2.0 * i / len - 1; total += bessel_i0(M_PI * alpha * sqrt(1 - t * t)); }
    for (int i = 0; i < len; i++) {
      double t = 2.0 * i / len - 1;
      sum += bessel_i0(M_PI * alpha * sqrt(1 - t * t));
      g_win[1][s][i] = (float)sqrt(sum / total);
      g_win[0][s][i] = (float)sin(M_PI * (i + 0.5) / (2.0 * len));
    }
  }
  for (int i = 0; i < 8192; i++) g_pow43[i] = (float)pow(i, 4.0 / 3.0);
  dct_init(&g_dct[0], 1024);
  dct_init(&g_dct[1], 128);
  done = true;
}

/* ---------------------------------------------------------------- bits */
static uint32_t get(Bits *b, int n) {
  uint32_t v = 0;
  if (b->pos + (uint32_t)n > b->end) { b->over = true; b->pos = b->end; return 0; }
  while (n--) { v = v << 1 | (b->p[b->pos >> 3] >> (7 - (b->pos & 7)) & 1u); b->pos++; }
  return v;
}

static int huff(Bits *b, int book) {
  const Node *r = g_book[book].root;
  int at = 0;
  do at = r[at].next[get(b, 1)]; while (at > 0 && !b->over);
  return at < 0 ? ~at : 0;
}

/* ---------------------------------------------------------------- a sintaxe de um canal */
static bool ics_info(Bits *b, Ics *o, int rate) {
  get(b, 1);
  o->seq = (uint8_t)get(b, 2); o->shape = (uint8_t)get(b, 1);
  o->ngroup = 1; memset(o->glen, 0, sizeof o->glen); o->glen[0] = 1;
  if (o->seq == SHORT_SEQ) {
    o->max_sfb = (uint8_t)get(b, 4);
    uint32_t g = get(b, 7);
    for (int i = 6; i >= 0; i--) if (g >> i & 1) o->glen[o->ngroup - 1]++; else o->glen[o->ngroup++] = 1;
    o->nwin = 8; o->swb = SWB_SHORT[rate];
    return o->max_sfb <= NSWB_SHORT[rate];
  }
  o->max_sfb = (uint8_t)get(b, 6);
  o->nwin = 1; o->swb = SWB_LONG[rate];
  if (get(b, 1)) return false; /* previsão: não existe no perfil LC */
  return o->max_sfb <= NSWB_LONG[rate];
}

static bool sections(Bits *b, Chan *c) {
  int bits = c->ics.seq == SHORT_SEQ ? 3 : 5;
  uint32_t esc = (1u << bits) - 1;
  for (int g = 0; g < c->ics.ngroup; g++) {
    uint32_t k = 0;
    while (k < c->ics.max_sfb) {
      uint8_t cb = (uint8_t)get(b, 4);
      uint32_t len = 0, inc;
      do len += inc = get(b, bits); while (inc == esc && !b->over);
      if (b->over || cb == 12 || k + len > c->ics.max_sfb) return false;
      while (len--) c->cb[g][k++] = cb;
    }
  }
  return true;
}

static bool scale_factors(Bits *b, Chan *c, int gain) {
  int sf = gain, noise = gain - 90, is = 0;
  bool first = true;
  for (int g = 0; g < c->ics.ngroup; g++) for (int k = 0; k < c->ics.max_sfb; k++) {
    int v = 0;
    switch (c->cb[g][k]) {
    case 0: break;
    case CB_INT: case CB_INT2: v = is += huff(b, 0) - 60; break;
    case CB_NOISE: if (first) { noise += (int)get(b, 9) - 256; first = false; } else noise += huff(b, 0) - 60; v = noise; break;
    default: v = sf += huff(b, 0) - 60; if (sf < 0 || sf > 255) return false; break;
    }
    if (v < -2000 || v > 2000) return false;
    c->sf[g][k] = (int16_t)v;
  }
  return !b->over;
}

static void tns_data(Bits *b, Chan *c) {
  bool s = c->ics.seq == SHORT_SEQ;
  for (int w = 0; w < c->ics.nwin; w++) {
    c->nfilt[w] = (uint8_t)get(b, s ? 1 : 2);
    if (!c->nfilt[w]) continue;
    int res = (int)get(b, 1) + 3;
    for (int f = 0; f < c->nfilt[w]; f++) {
      Filt *t = &c->filt[w][f];
      t->len = (uint8_t)get(b, s ? 4 : 6); t->order = (uint8_t)get(b, s ? 3 : 5);
      if (!t->order) continue;
      if (t->order > 20) t->order = 20;
      t->down = get(b, 1);
      int n = res - (int)get(b, 1);
      float *a = t->lpc;
      a[0] = 1;
      for (int m = 1; m <= t->order; m++) { /* cada coeficiente de reflexão entra na recursão que dá o filtro direto */
        int v = (int)get(b, n);
        if (v >> (n - 1)) v -= 1 << n;
        double half = 1 << (res - 1);
        float r = (float)sin(v * (M_PI / 2) / (v >= 0 ? half - 0.5 : half + 0.5)), old[21];
        memcpy(old, a, sizeof(float) * (size_t)m);
        for (int i = 1; i < m; i++) a[i] = old[i] + r * old[m - i];
        a[m] = r;
      }
    }
  }
}

static bool spectrum(Bits *b, Chan *c, int npulse, const int *ppos, const int *pamp) {
  const Ics *ic = &c->ics;
  int q[1024];
  memset(q, 0, sizeof q);
  for (int g = 0, base = 0; g < ic->ngroup; base += 128 * ic->glen[g++]) for (int k = 0; k < ic->max_sfb; k++) {
    int cb = c->cb[g][k];
    if (!cb || cb > CB_ESC) continue;
    const Book *bk = &g_book[cb];
    int zero = !bk->sign ? 0 : bk->mod / 2;
    for (int w = 0; w < ic->glen[g]; w++) for (int i = ic->swb[k]; i < ic->swb[k + 1]; i += bk->dim) {
      int *o = &q[base + 128 * w + i], sym = huff(b, cb);
      for (int d = bk->dim; d--; sym /= bk->mod) o[d] = sym % bk->mod - zero;
      if (!bk->sign) for (int d = 0; d < bk->dim; d++) if (o[d] && get(b, 1)) o[d] = -o[d];
      if (cb == CB_ESC) for (int d = 0; d < 2; d++) if (abs(o[d]) == 16) {
        int n = 4;
        while (get(b, 1)) if (++n > 12) return false;
        int v = (1 << n) + (int)get(b, n);
        o[d] = o[d] < 0 ? -v : v;
      }
      if (b->over) return false;
    }
  }
  for (int i = 0; i < npulse; i++) q[ppos[i]] += q[ppos[i]] > 0 ? pamp[i] : -pamp[i];
  memset(c->spec, 0, sizeof c->spec);
  for (int g = 0, base = 0; g < ic->ngroup; base += 128 * ic->glen[g++]) for (int k = 0; k < ic->max_sfb; k++) {
    if (!c->cb[g][k] || c->cb[g][k] > CB_ESC) continue;
    float gain = (float)pow(2.0, 0.25 * (c->sf[g][k] - 100));
    for (int w = 0; w < ic->glen[g]; w++) for (int i = ic->swb[k]; i < ic->swb[k + 1]; i++) {
      int v = q[base + 128 * w + i], m = abs(v);
      if (m > 8191) return false;
      c->spec[base + 128 * w + i] = (v < 0 ? -g_pow43[m] : g_pow43[m]) * gain;
    }
  }
  return true;
}

static bool channel(Bits *b, Chan *c, const Ics *common, int rate) {
  int gain = (int)get(b, 8), npulse = 0, ppos[4], pamp[4];
  if (common) c->ics = *common; else if (!ics_info(b, &c->ics, rate)) return false;
  memset(c->cb, 0, sizeof c->cb); memset(c->sf, 0, sizeof c->sf); memset(c->nfilt, 0, sizeof c->nfilt);
  if (!sections(b, c) || !scale_factors(b, c, gain)) return false;
  if (get(b, 1)) { /* pulsos: só nas janelas longas */
    if (c->ics.seq == SHORT_SEQ) return false;
    npulse = (int)get(b, 2) + 1;
    int sfb = (int)get(b, 6);
    if (sfb >= NSWB_LONG[rate]) return false;
    int at = c->ics.swb[sfb];
    for (int i = 0; i < npulse; i++) { at += (int)get(b, 5); pamp[i] = (int)get(b, 4); ppos[i] = at; if (at > 1023) return false; }
  }
  c->tns = get(b, 1);
  if (c->tns) tns_data(b, c);
  if (get(b, 1)) return false; /* controle de ganho: só no perfil SSR */
  return spectrum(b, c, npulse, ppos, pamp) && !b->over;
}

/* ---------------------------------------------------------------- ferramentas de reconstrução */
static void noise_band(uint32_t *seed, float *o, int n, int sf) {
  float e = 0;
  for (int i = 0; i < n; i++) { *seed = *seed * 1664525u + 1013904223u; o[i] = (float)(int32_t)*seed; e += o[i] * o[i]; }
  float s = e > 0 ? (float)pow(2.0, 0.25 * sf) / sqrtf(e) : 0;
  for (int i = 0; i < n; i++) o[i] *= s;
}

static void stereo(Aac *a, int nch, bool common) {
  Chan *l = &a->ch[0], *r = &a->ch[1];
  for (int c = 0; c < nch; c++) { /* o ruído de cada canal; nas faixas marcadas em M/S os dois lados usam o mesmo */
    Chan *k = &a->ch[c];
    for (int g = 0, base = 0; g < k->ics.ngroup; base += 128 * k->ics.glen[g++]) for (int b = 0; b < k->ics.max_sfb; b++) {
      if (k->cb[g][b] != CB_NOISE) continue;
      bool same = c && common && a->ms_mode && a->ms[g][b] && l->cb[g][b] == CB_NOISE;
      for (int w = 0; w < k->ics.glen[g]; w++) {
        int at = base + 128 * w + k->ics.swb[b], n = k->ics.swb[b + 1] - k->ics.swb[b];
        if (same) { float s = (float)pow(2.0, 0.25 * (r->sf[g][b] - l->sf[g][b])); for (int i = 0; i < n; i++) r->spec[at + i] = l->spec[at + i] * s; }
        else noise_band(&a->seed, &k->spec[at], n, k->sf[g][b]);
      }
    }
  }
  if (nch < 2) return;
  for (int g = 0, base = 0; g < r->ics.ngroup; base += 128 * r->ics.glen[g++]) for (int b = 0; b < r->ics.max_sfb; b++) {
    int cr = r->cb[g][b];
    bool ms = common && a->ms_mode && a->ms[g][b];
    if (cr == CB_INT || cr == CB_INT2) {
      float s = (float)pow(0.5, 0.25 * r->sf[g][b]);
      if ((cr == CB_INT2) != (ms && a->ms_mode == 1)) s = -s;
      for (int w = 0; w < r->ics.glen[g]; w++) for (int i = base + 128 * w + r->ics.swb[b], e = i + r->ics.swb[b + 1] - r->ics.swb[b]; i < e; i++) r->spec[i] = l->spec[i] * s;
    } else if (ms && cr != CB_NOISE && l->cb[g][b] != CB_NOISE) {
      for (int w = 0; w < r->ics.glen[g]; w++) for (int i = base + 128 * w + r->ics.swb[b], e = i + r->ics.swb[b + 1] - r->ics.swb[b]; i < e; i++) {
        float m = l->spec[i], d = r->spec[i];
        l->spec[i] = m + d; r->spec[i] = m - d;
      }
    }
  }
}

static void tns_apply(Chan *c, int rate) {
  if (!c->tns) return;
  bool s = c->ics.seq == SHORT_SEQ;
  int nswb = s ? NSWB_SHORT[rate] : NSWB_LONG[rate], lim = s ? TNS_SHORT[rate] : TNS_LONG[rate];
  if (lim > c->ics.max_sfb) lim = c->ics.max_sfb;
  for (int w = 0; w < c->ics.nwin; w++) {
    int bottom = nswb;
    for (int f = 0; f < c->nfilt[w]; f++) {
      const Filt *t = &c->filt[w][f];
      int top = bottom;
      bottom = top - t->len < 0 ? 0 : top - t->len;
      if (!t->order) continue;
      int a = c->ics.swb[bottom < lim ? bottom : lim], e = c->ics.swb[top < lim ? top : lim], n = e - a, step = t->down ? -1 : 1;
      float *x = &c->spec[128 * w + (t->down ? e - 1 : a)];
      for (int i = 0; i < n; i++) for (int k = 1; k <= t->order && k <= i; k++) x[i * step] -= t->lpc[k] * x[(i - k) * step];
    }
  }
}

static void dct4(const Dct *d, const float *in, float *out) {
  int m = d->m, h = m / 2;
  float z[512][2];
  for (int k = 0; k < h; k++) {
    float a = in[2 * k], b = in[m - 1 - 2 * k], c = d->tw[k][0], s = d->tw[k][1];
    int r = d->rev[k];
    z[r][0] = a * c - b * s; z[r][1] = a * s + b * c;
  }
  for (int len = 2; len <= h; len *= 2) for (int i = 0; i < h; i += len) for (int j = 0; j < len / 2; j++) {
    const float *w = d->rot[j * (h / len)];
    float *u = z[i + j], *v = z[i + j + len / 2], re = v[0] * w[0] - v[1] * w[1], im = v[0] * w[1] + v[1] * w[0];
    v[0] = u[0] - re; v[1] = u[1] - im; u[0] += re; u[1] += im;
  }
  for (int k = 0; k < h; k++) {
    float c = d->tw[k][0], s = d->tw[k][1];
    out[2 * k] = z[k][0] * c - z[k][1] * s;
    out[m - 1 - 2 * k] = -(z[k][0] * s + z[k][1] * c);
  }
}

/* x[n] = 2/N soma(X[k] cos(2 pi / N (n + 1/2 + N/4)(k + 1/2))), com N = 2m: a DCT-IV dá a primeira metade e o resto sai por simetria */
static void imdct(const Dct *d, const float *in, float *out) {
  int m = d->m, h = m / 2;
  float y[1024], g = 1.0f / (float)m;
  dct4(d, in, y);
  for (int i = 0; i < h; i++) { out[i] = y[h + i] * g; out[m + h + i] = -y[i] * g; }
  for (int i = 0; i < m; i++) out[h + i] = -y[m - 1 - i] * g;
}

static void synth(Aac *a, int ch, int16_t *pcm) {
  Chan *c = &a->ch[ch];
  float *ov = a->overlap[ch], t[2048], sum[2048];
  const float *wp = g_win[a->prev_shape[ch]][0], *wps = g_win[a->prev_shape[ch]][1], *wn = g_win[c->ics.shape][0], *wns = g_win[c->ics.shape][1];
  if (c->ics.seq == SHORT_SEQ) {
    memset(sum, 0, sizeof sum);
    for (int w = 0; w < 8; w++) {
      imdct(&g_dct[1], &c->spec[128 * w], t);
      const float *up = w ? wns : wps;
      for (int i = 0; i < 128; i++) { sum[448 + 128 * w + i] += t[i] * up[i]; sum[576 + 128 * w + i] += t[128 + i] * wns[127 - i]; }
    }
  } else {
    imdct(&g_dct[0], c->spec, sum);
    if (c->ics.seq == STOP_SEQ) { memset(sum, 0, 448 * sizeof *sum); for (int i = 0; i < 128; i++) sum[448 + i] *= wps[i]; }
    else for (int i = 0; i < 1024; i++) sum[i] *= wp[i];
    if (c->ics.seq == START_SEQ) { for (int i = 0; i < 128; i++) sum[1472 + i] *= wns[127 - i]; memset(sum + 1600, 0, 448 * sizeof *sum); }
    else for (int i = 0; i < 1024; i++) sum[1024 + i] *= wn[1023 - i];
  }
  for (int i = 0; i < 1024; i++) {
    float v = sum[i] + ov[i];
    pcm[i] = (int16_t)(v >= 32767 ? 32767 : v <= -32768 ? -32768 : lrintf(v));
  }
  memcpy(ov, sum + 1024, 1024 * sizeof *ov);
  a->prev_shape[ch] = c->ics.shape;
}

/* ---------------------------------------------------------------- quadro */
Aac *aac_new(void) {
  Aac *a = calloc(1, sizeof *a);
  tables_init();
  if (a) aac_reset(a);
  return a;
}

void aac_free(Aac *a) { free(a); }

void aac_reset(Aac *a) { memset(a->overlap, 0, sizeof a->overlap); memset(a->prev_shape, 0, sizeof a->prev_shape); a->seed = 1; }

static int raw_block(Aac *a, Bits *b, int rate) { /* os elementos até o fim do bloco: devolve quantos canais vieram, ou -1 */
  int nch = 0;
  for (;;) {
    uint32_t id = get(b, 3);
    if (b->over) return -1;
    switch (id) {
    case 0: case 1: { /* um canal, ou um par */
      if (nch) return -1;
      get(b, 4);
      bool common = id == 1 && get(b, 1);
      Ics ic;
      a->ms_mode = 0;
      memset(a->ms, 0, sizeof a->ms);
      if (common) {
        if (!ics_info(b, &ic, rate)) return -1;
        a->ms_mode = (int)get(b, 2);
        if (a->ms_mode == 3) return -1;
        for (int g = 0; g < ic.ngroup; g++) for (int k = 0; k < ic.max_sfb; k++) a->ms[g][k] = a->ms_mode == 2 || (a->ms_mode == 1 && get(b, 1));
      }
      nch = id == 1 ? 2 : 1;
      for (int c = 0; c < nch; c++) if (!channel(b, &a->ch[c], common ? &ic : NULL, rate)) return -1;
      if (nch == 2 && !common) for (int g = 0; g < 8; g++) for (int k = 0; k < MAXSFB; k++) if (a->ch[1].cb[g][k] >= CB_INT2) return -1; /* a intensidade só existe com janela comum */
      stereo(a, nch, common);
      for (int c = 0; c < nch; c++) tns_apply(&a->ch[c], rate);
      break;
    }
    case 4: { /* dados à parte: ignorados */
      get(b, 4);
      bool align = get(b, 1);
      uint32_t n = get(b, 8);
      if (n == 255) n += get(b, 8);
      if (align) b->pos = (b->pos + 7) & ~7u;
      if (b->pos + 8 * n > b->end) return -1;
      b->pos += 8 * n;
      break;
    }
    case 6: { /* enchimento (também leva a extensão SBR, que o perfil LC ignora) */
      uint32_t n = get(b, 4);
      if (n == 15) n += get(b, 8) - 1;
      if (b->pos + 8 * n > b->end) return -1;
      b->pos += 8 * n;
      break;
    }
    case 7: return nch ? nch : -1;
    default: return -1; /* acoplamento, LFE e configuração de programa: não existem com um ou dois canais */
    }
  }
}

int aac_decode(Aac *a, const uint8_t *src, size_t len, int16_t pcm[2][AAC_FRAME], AacInfo *info) {
  if (len < 7 || src[0] != 0xFF || (src[1] & 0xF6) != 0xF0) return -1;
  uint32_t rate = src[2] >> 2 & 15, size = (src[3] & 3u) << 11 | (uint32_t)src[4] << 3 | src[5] >> 5, head = src[1] & 1 ? 7 : 9;
  if (src[2] >> 6 != 1 || rate > 11 || size < head || size > len || (src[6] & 3)) return -1; /* só o perfil LC, com um bloco por quadro */
  Bits b = {src, head * 8, size * 8, false};
  int nch = raw_block(a, &b, (int)rate);
  if (nch < 0) return -1;
  for (int c = 0; c < nch; c++) synth(a, c, pcm[c]);
  if (nch == 1) memcpy(pcm[1], pcm[0], sizeof pcm[1]);
  info->rate = (int)rate; info->channels = nch;
  return (int)size;
}
