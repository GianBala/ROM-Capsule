/* Um som periódico só tem o tom e os múltiplos dele. O que sobra tirando esses é chiado: a conversão de taxa dobrando para dentro o que passa de 22 kHz, ou amostras
 * saindo fora da hora. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

/* `n` quadros estéreo a `rate` Hz, lado esquerdo: o resto em dB abaixo do som. amp: a amplitude do tom f0. */
static double tone_residue(const int16_t *buf, int n, double rate, double f0, double *amp) {
  double *x = malloc((size_t)n * sizeof *x), total = 0, rest = 0, first = 0;
  for (int i = 0; i < n; i++) x[i] = buf[2 * i];
  const double tau = 6.283185307179586;
  for (int i = n / 8; i < n - n / 8; i++) total += x[i] * x[i];
  for (int pass = 0; pass < 3; pass++)
    for (int k = 0; k * f0 < rate / 2; k++) {
      double c = 0, s = 0, w = 0, om = tau * k * f0 / rate;
      for (int i = 0; i < n; i++) { double h = 1 - cos(tau * (i + 0.5) / n); c += h * x[i] * cos(om * i); s += h * x[i] * sin(om * i); w += h; }
      double m = k ? 2 : 1;
      c *= m / w; s *= m / w;
      for (int i = 0; i < n; i++) x[i] -= c * cos(om * i) + s * sin(om * i);
      if (k == 1 && pass == 0) first = hypot(c, s);
    }
  for (int i = n / 8; i < n - n / 8; i++) rest += x[i] * x[i];
  free(x);
  if (amp) *amp = first;
  return 10 * log10((rest + 1e-9) / (total + 1e-9));
}
