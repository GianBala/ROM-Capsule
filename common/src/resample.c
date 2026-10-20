#include "resample.h"

#include <math.h>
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
