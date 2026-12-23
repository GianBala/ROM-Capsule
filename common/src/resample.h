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

/* Esticamento no tempo (WSOLA): muda a velocidade do som SEM mudar o tom. Janelas de STRETCH_N quadros com a soma deslocada de STRETCH_H, cada uma
 * começando onde a continuação natural da anterior mais se parece (busca de +-STRETCH_D quadros por correlação), o que evita estalos nas emendas.
 * Vale de 0,25x a 4x (fora disso quem chama usa o reamostrador). A saída não depende de como a entrada foi dividida em chamadas. */
enum { STRETCH_N = 1024, STRETCH_H = 512, STRETCH_D = 256, STRETCH_CAP = 16384, STRETCH_OUTCAP = 8192 };
typedef struct {
  float in[2 * STRETCH_CAP];   /* entrada ainda não descartada, estéreo intercalado */
  int in_len;                  /* em quadros */
  double apos;                 /* posição nominal (em quadros, a partir do início de in) da próxima janela */
  int prev;                    /* início, em in, da janela anterior (fica negativo quando a entrada dela já foi descartada: o que vale é started) */
  int started;                 /* já saiu a primeira janela (a anterior existe e dá o modelo da busca) */
  float acc[2 * STRETCH_N];    /* soma das janelas cuja metade final ainda espera a próxima */
  float outq[2 * STRETCH_OUTCAP]; /* saída pronta e ainda não entregue */
  int out_len;
  int skip;                    /* quadros do começo da saída que não são entregues: já tocaram antes de o esticamento começar (stretcher_prime) */
} Stretcher;

void stretcher_reset(Stretcher *s);
/* Entrar e sair do esticamento sem emenda audível. prime: começa a partir dos últimos STRETCH_H quadros que já tocaram a 1x (hist), então a primeira saída continua a onda em vez
 * de nascer do silêncio. drain: ao voltar para 1x, entrega o que falta (até max_out quadros): a saída pronta e a entrada ainda não usada, a partir de onde a última janela parou. */
void stretcher_prime(Stretcher *s, const int16_t *hist);
int stretcher_drain(Stretcher *s, int16_t *out, int max_out);
/* in: n quadros estéreo. speed = quadros de entrada por quadro de saída (> 1 acelera). Escreve até max_out quadros em out e devolve quantos escreveu;
 * o que não coube fica para a chamada seguinte. Há uma latência de cerca de STRETCH_N quadros. */
int stretcher_run(Stretcher *s, const int16_t *in, int n, double speed, int16_t *out, int max_out);
