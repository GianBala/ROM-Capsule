#pragma once
#include <stdint.h>

/* Reamostra o áudio do APU para tocar mais rápido/devagar que o normal (o tom acompanha, como numa fita). */
typedef struct {
  float buf[2 * 4096]; /* amostras estéreo intercaladas ainda não consumidas */
  int len;             /* em quadros estéreo */
  double pos;          /* posição de leitura dentro de buf */
} Resampler;

void resampler_reset(Resampler *r);
/* in: n quadros estéreo a 44100 Hz de tempo emulado. step = velocidade (quadros de entrada por quadro de saída).
 * Escreve até max_out quadros em out e devolve quantos escreveu. Chamadas sucessivas continuam de onde pararam. */
int resampler_run(Resampler *r, const int16_t *in, int n, double step, int16_t *out, int max_out);
