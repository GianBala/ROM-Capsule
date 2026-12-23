#include "resample.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

void resampler_reset(Resampler *r) {
  r->len = 0;
  r->pos = 0;
}

static int16_t clip(double v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)lrint(v); }

int resampler_run(Resampler *r, const int16_t *in, int n, double step, int16_t *out, int max_out) {
  const int cap = (int)(sizeof r->buf / sizeof r->buf[0] / 2);
  if (n > cap - r->len) n = cap - r->len; /* não cabe: descarta o excesso (só acontece se o chamador atrasar demais) */
  for (int i = 0; i < n; i++) {
    r->buf[2 * (r->len + i)] = in[2 * i];
    r->buf[2 * (r->len + i) + 1] = in[2 * i + 1];
  }
  r->len += n;

  int produced = 0;
  while (produced < max_out) {
    double acc[2] = {0, 0};
    if (step >= 1.0) { /* acelerar: média da janela [pos, pos+step), que também filtra o que causaria chiado */
      double end = r->pos + step;
      if (end > r->len) break;
      for (int i = (int)floor(r->pos); i < (int)ceil(end); i++) {
        double lo = fmax(r->pos, i), hi = fmin(end, i + 1), w = hi - lo;
        acc[0] += r->buf[2 * i] * w;
        acc[1] += r->buf[2 * i + 1] * w;
      }
      acc[0] /= step;
      acc[1] /= step;
    } else { /* desacelerar: interpolação linear entre as duas amostras vizinhas */
      int i = (int)floor(r->pos);
      if (i + 1 >= r->len) break;
      double f = r->pos - i;
      for (int c = 0; c < 2; c++) acc[c] = r->buf[2 * i + c] * (1 - f) + r->buf[2 * (i + 1) + c] * f;
    }
    out[2 * produced] = clip(acc[0]);
    out[2 * produced + 1] = clip(acc[1]);
    produced++;
    r->pos += step;
  }

  int drop = (int)floor(r->pos);
  if (drop > r->len) drop = r->len;
  if (drop > 0) {
    memmove(r->buf, r->buf + 2 * drop, sizeof(float) * 2 * (r->len - drop));
    r->len -= drop;
    r->pos -= drop;
  }
  return produced;
}

/* ---- esticamento no tempo (WSOLA); resample.h explica o método ---- */

static float hann[STRETCH_N];
static bool hann_ready;

void stretcher_reset(Stretcher *s) {
  s->in_len = 0;
  s->apos = 0;
  s->prev = 0;
  s->started = 0;
  s->out_len = 0;
  s->skip = 0;
  memset(s->acc, 0, sizeof s->acc);
}

void stretcher_prime(Stretcher *s, const int16_t *hist) {
  stretcher_reset(s);
  for (int i = 0; i < 2 * STRETCH_H; i++) s->in[i] = hist[i];
  s->in_len = s->skip = STRETCH_H;
}

int stretcher_drain(Stretcher *s, int16_t *out, int max_out) {
  int n = 0;
  for (int i = s->skip; i < s->out_len && n < max_out; i++, n++) for (int c = 0; c < 2; c++) out[2 * n + c] = clip(s->outq[2 * i + c]);
  /* a metade que a última janela ainda deve, somada à subida de uma janela que começasse ali, é a própria entrada: segue-se dela, sem corte */
  for (int i = s->started ? s->prev + STRETCH_H : s->skip; i < s->in_len && n < max_out; i++, n++) for (int c = 0; c < 2; c++) out[2 * n + c] = clip(s->in[2 * i + c]);
  stretcher_reset(s);
  return n;
}

/* Início s (de lo a hi) da janela de entrada que mais se parece com o modelo (a continuação natural da janela anterior). Empate: o mais perto de a. */
static int best_start(const float *x, int lo, int hi, int a, const float *tmpl) {
  int best = a;
  double best_score = -1e300;
  for (int k = 0; k <= STRETCH_D; k++) {
    for (int sgn = 0; sgn < (k ? 2 : 1); sgn++) {
      int s = sgn ? a - k : a + k;
      if (s < lo || s > hi) continue;
      double dot = 0, en = 0;
      for (int i = 0; i < STRETCH_H; i += 2) {
        double m = x[2 * (s + i)] + x[2 * (s + i) + 1];
        dot += tmpl[i] * m;
        en += m * m;
      }
      double score = dot / sqrt(en + 1.0);
      if (score > best_score) { best_score = score; best = s; }
    }
  }
  return best;
}

int stretcher_run(Stretcher *s, const int16_t *in, int n, double speed, int16_t *out, int max_out) {
  if (!hann_ready) {
    for (int i = 0; i < STRETCH_N; i++) hann[i] = (float)(0.5 - 0.5 * cos(2 * 3.14159265358979323846 * i / STRETCH_N));
    hann_ready = true;
  }
  if (!(speed > 0.01)) speed = 0.01;
  if (n > STRETCH_CAP - s->in_len) n = STRETCH_CAP - s->in_len; /* não cabe: descarta o excesso (só acontece se o chamador atrasar demais) */
  for (int i = 0; i < 2 * n; i++) s->in[2 * s->in_len + i] = in[i];
  s->in_len += n;

  while (s->out_len + STRETCH_H <= STRETCH_OUTCAP) {
    int a = (int)floor(s->apos + 0.5), start;
    if (!s->started) {
      if (a + STRETCH_N > s->in_len) break;
      start = a;
    } else {
      if (a + STRETCH_D + STRETCH_N > s->in_len) break; /* sem entrada para olhar adiante: espera a próxima chamada (a saída não depende de como a entrada foi dividida) */
      float tmpl[STRETCH_H];
      for (int i = 0; i < STRETCH_H; i++) tmpl[i] = s->in[2 * (s->prev + STRETCH_H + i)] + s->in[2 * (s->prev + STRETCH_H + i) + 1];
      int lo = a - STRETCH_D < 0 ? 0 : a - STRETCH_D;
      start = best_start(s->in, lo, a + STRETCH_D, a, tmpl);
    }
    for (int i = 0; i < STRETCH_N; i++) {
      s->acc[2 * i] += hann[i] * s->in[2 * (start + i)];
      s->acc[2 * i + 1] += hann[i] * s->in[2 * (start + i) + 1];
    }
    memcpy(s->outq + 2 * s->out_len, s->acc, sizeof(float) * 2 * STRETCH_H);
    s->out_len += STRETCH_H;
    memmove(s->acc, s->acc + 2 * STRETCH_H, sizeof(float) * 2 * (STRETCH_N - STRETCH_H));
    memset(s->acc + 2 * (STRETCH_N - STRETCH_H), 0, sizeof(float) * 2 * STRETCH_H);
    s->prev = start;
    s->started = 1;
    s->apos += STRETCH_H * speed;

    int keep = s->prev + STRETCH_H; /* o que ainda serve: a continuação da janela anterior e a faixa de busca da próxima */
    int next_lo = (int)floor(s->apos + 0.5) - STRETCH_D;
    if (next_lo < keep) keep = next_lo;
    if (keep > 0) {
      if (keep > s->in_len) keep = s->in_len;
      memmove(s->in, s->in + 2 * keep, sizeof(float) * 2 * (s->in_len - keep));
      s->in_len -= keep;
      s->apos -= keep;
      s->prev -= keep;
    }
  }

  if (s->skip && s->out_len) { /* o primeiro bloco já tinha tocado */
    int k = s->skip < s->out_len ? s->skip : s->out_len;
    memmove(s->outq, s->outq + 2 * k, sizeof(float) * 2 * (s->out_len - k));
    s->out_len -= k;
    s->skip -= k;
  }
  int produced = s->out_len < max_out ? s->out_len : max_out;
  for (int i = 0; i < 2 * produced; i++) out[i] = clip(s->outq[i]);
  memmove(s->outq, s->outq + 2 * produced, sizeof(float) * 2 * (s->out_len - produced));
  s->out_len -= produced;
  return produced;
}
