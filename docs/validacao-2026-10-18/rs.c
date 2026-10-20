#include <stdio.h>
#include <string.h>
#include "resample.h"
int main(void) {
  double steps[] = {0.1, 0.25, 0.5, 0.75};
  for (int k = 0; k < 4; k++) {
    static Resampler rs; resampler_reset(&rs);
    static int16_t in[2 * 735], out[2 * 4096];
    for (int i = 0; i < 735 * 2; i++) in[i] = (i * 37) & 0x3FFF;
    long total_in = 0, total_out = 0, truncados = 0; int calls = 600;
    for (int c = 0; c < calls; c++) {
      int before = rs.len;
      int cap = 4096; int aceitos = 735 > cap - before ? cap - before : 735;
      if (aceitos < 735) truncados++;
      total_in += aceitos;
      total_out += resampler_run(&rs, in, 735, steps[k], out, 4096);
    }
    printf("passo %.2f: esperado %ld amostras de saída (735/passo x %d), produzido %ld (%.0f%%), chamadas com entrada descartada %ld, pendentes %d\n",
           steps[k], (long)(735 / steps[k] * calls), calls, total_out, 100.0 * total_out / (735 / steps[k] * calls), truncados, rs.len);
  }
  return 0;
}
