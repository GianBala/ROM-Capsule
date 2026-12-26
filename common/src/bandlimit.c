#include "bandlimit.h"

#include <math.h>

static float kernel[BAND_PHASES + 1][BAND_TAPS];
static double kernel_cut;

void band_init(double cut) {
  if (kernel_cut == cut) return;
  const double pi = 3.14159265358979323846;
  for (int p = 0; p <= BAND_PHASES; p++) {
    double h[BAND_TAPS], sum = 0;
    for (int i = 0; i < BAND_TAPS; i++) {
      double x = i - (BAND_TAPS / 2 - 1) - (double)p / BAND_PHASES, w = x / (BAND_TAPS / 2);
      double sinc = fabs(x) < 1e-9 ? cut : sin(pi * cut * x) / (pi * x);
      h[i] = fabs(w) >= 1 ? 0 : sinc * (0.42 + 0.5 * cos(pi * w) + 0.08 * cos(2 * pi * w));
      sum += h[i];
    }
    for (int i = 0; i < BAND_TAPS; i++) kernel[p][i] = (float)(h[i] / sum); /* em qualquer fração o valor chega inteiro */
  }
  kernel_cut = cut;
}

void band_add(Band *b, int c, float v, float frac) {
  float at = frac * BAND_PHASES;
  int p = (int)at;
  if (p < 0) p = 0;
  if (p >= BAND_PHASES) p = BAND_PHASES - 1;
  float f = at - (float)p, *r = b->ring[c];
  const float *k0 = kernel[p], *k1 = kernel[p + 1];
  for (int i = 0; i < BAND_TAPS; i++) r[(b->at + i) & (BAND_RING - 1)] += v * (k0[i] + (k1[i] - k0[i]) * f);
}

void band_take(Band *b, float out[2]) {
  for (int c = 0; c < 2; c++) {
    out[c] = b->ring[c][b->at];
    b->ring[c][b->at] = 0;
  }
  b->at = (b->at + 1) & (BAND_RING - 1);
}
