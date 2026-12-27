#pragma once
/* A saída de som dos jogos: uma fila como a do SDL (SDL_QueueAudio), mas que não estala quando seca. Se um quadro do jogo atrasa e o som acaba antes da hora, a fila do SDL
 * corta a onda e completa com silêncio: um estalo na ida e outro na volta. Aqui o trecho que falta é preenchido com a continuação da própria onda (o último pedaço que mais se
 * parece com o fim, repetido e sumindo aos poucos), e o som de verdade volta por cima dela sem emenda.
 * Um dispositivo por processo. As funções também aceitam um dispositivo aberto com SDL_OpenAudioDevice (os testes): aí são as do SDL, sem o preenchimento. */
#include <SDL.h>
#include <stdint.h>

SDL_AudioDeviceID snd_open(int rate);                 /* S16 estéreo; 0 = sem som. Já começa a tocar */
void snd_close(SDL_AudioDeviceID dev);
void snd_queue(SDL_AudioDeviceID dev, const int16_t *buf, int frames);
Uint32 snd_queued(SDL_AudioDeviceID dev);             /* quadros estéreo na fila */
double snd_queued_now(SDL_AudioDeviceID dev);         /* o mesmo, descontado o que já tocou do último bloco entregue: a placa consome em blocos de uns 10 ms, e o ritmo do jogo precisa do valor contínuo */
void snd_once(SDL_AudioDeviceID dev, const int16_t *buf, int frames); /* no lugar do que tocava, um som que acaba sozinho (o bipe do menu): depois dele vem silêncio, que não é uma falta */
void snd_clear(SDL_AudioDeviceID dev);                /* joga a fila fora; o que tocava some em 5 ms, sem estalo */
unsigned long snd_gaps(SDL_AudioDeviceID dev, double *ms); /* quantas vezes o som faltou desde a abertura, e por quanto tempo ao todo */

/* o preenchimento, separado do dispositivo para os testes */
enum { GAP_HIST = 4096 };
typedef struct {
  int rate;
  int16_t hist[2 * GAP_HIST];    /* o que tocou por último */
  int on;                        /* preenchendo */
  int period, pos, hold, len;    /* o pedaço repetido; onde estamos; até onde o volume é cheio; onde ele chega a zero */
  float off[2];                  /* o degrau entre o fim da onda e o começo do pedaço, desfeito no começo de cada repetição */
  int16_t src[2 * GAP_HIST];     /* a onda de que o pedaço sai */
  int join;                      /* quadros já misturados na volta do som de verdade */
} GapFill;
void gap_init(GapFill *g, int rate);
void gap_run(GapFill *g, const int16_t *in, int have, int16_t *out, int n, int hold_ms, int len_ms); /* `have` quadros de som de verdade e o resto preenchido */
