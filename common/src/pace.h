#pragma once
/* Ritmo do jogo no frontend: o som é o relógio (a fila do SDL), a apresentação do quadro segue o monitor no turbo e o som no turbo tem três modos.
 * Comum a todos os motores; o laço de cada um só chama pace_present_due depois de rodar o quadro e pace_audio no fim. */
#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>

#include "resample.h"
#include "settings.h"

typedef struct {
  SDL_AudioDeviceID dev;  /* 0 = sem som: o relógio do jogo é o do sistema */
  Resampler rs;
  Stretcher st;
  double frame_s;         /* duração de um quadro do jogo a 1x, em segundos */
  int rate;               /* taxa do som, em quadros estéreo por segundo */
  int unit;               /* quadros de som por quadro de vídeo a 1x: define quanto som fica na fila (cerca de 3 quadros, ~50 ms) */
  double present_hz;      /* atualização do monitor: teto da apresentação fora de 1x */
  double prev_spd;
  bool audible;           /* há som tocando (false no turbo mudo e em "máx") */
  int prev_mode;
  Uint64 freq, next, last_present;
  /* estatísticas, impressas no fim da sessão */
  unsigned long presented, frames, underruns, q_n;
  double q_sum;
  Uint32 q_max;
} Pace;

void pace_init(Pace *p, SDL_AudioDeviceID dev, double frame_s, int rate, double present_hz);
/* Recomeça o ritmo (depois do menu ou de um reinício do jogo): zera os reamostradores e o relógio, e limpa a fila de som. */
void pace_reset(Pace *p);
/* O quadro que acabou de rodar deve ser apresentado? Em 1x sempre (com vsync ligado quem espera o monitor é o próprio SDL_RenderPresent); fora de 1x,
 * só quando passou o tempo de um quadro do monitor, para o turbo não desenhar mais do que o monitor mostra. */
bool pace_present_due(Pace *p, double spd);
/* Depois de rodar o quadro: entrega o som (buf, n quadros estéreo, no tempo do jogo) à fila no modo escolhido e espera o tempo do quadro.
 * spd: velocidade (1 = normal, INFINITY = "máx", sem limite e sem som). */
void pace_audio(Pace *p, const Settings *cfg, double spd, const int16_t *buf, int n);
/* Resumo da sessão para o stderr: quadros apresentados por segundo, vezes em que a fila de som secou e o tamanho médio e máximo da fila. */
void pace_stats(const Pace *p, double seconds, char *out, size_t n);
