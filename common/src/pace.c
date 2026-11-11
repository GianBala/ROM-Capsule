#include "pace.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void pace_init(Pace *p, SDL_AudioDeviceID dev, double frame_s, int rate, double present_hz) {
  *p = (Pace){0};
  p->dev = dev;
  p->frame_s = frame_s;
  p->rate = rate;
  p->unit = (int)(rate * frame_s + 0.5);
  p->present_hz = present_hz >= 24 ? present_hz : 60.0;
  p->freq = SDL_GetPerformanceFrequency();
  p->next = SDL_GetPerformanceCounter();
  p->prev_spd = 1.0;
  resampler_reset(&p->rs);
  stretcher_reset(&p->st);
}

void pace_reset(Pace *p) {
  resampler_reset(&p->rs);
  stretcher_reset(&p->st);
  p->prev_spd = 1.0;
  p->audible = false;
  p->next = SDL_GetPerformanceCounter();
  p->last_present = 0;
  if (p->dev) SDL_ClearQueuedAudio(p->dev);
}

bool pace_present_due(Pace *p, double spd) {
  p->frames++;
  Uint64 now = SDL_GetPerformanceCounter();
  if (spd != 1.0 && (now - p->last_present) < (Uint64)(0.9 / p->present_hz * p->freq)) return false;
  p->last_present = now;
  p->presented++;
  return true;
}

/* Sem som para esperar: o tempo do quadro, no relógio do sistema. */
static void sleep_frame(Pace *p, double spd) {
  p->next += (Uint64)(p->frame_s / spd * p->freq);
  Uint64 now = SDL_GetPerformanceCounter();
  if (p->next > now) SDL_Delay((Uint32)((p->next - now) * 1000 / p->freq));
  else p->next = now;
}

/* Quadros de saída que um quadro de som pode gerar: a 0,05x (a menor velocidade aceita) os 2.048 quadros de entrada do motor viram 40.960. Com menos que isso, a 0,1x
 * (uns 7.350 por quadro) o excedente se acumulava no reamostrador e a entrada era descartada: o som falhava e a câmera lenta não mantinha a velocidade (R6). */
enum { PACE_OUT_FRAMES = 40960 + 16 };

void pace_audio(Pace *p, const Settings *cfg, double spd, const int16_t *buf, int n) {
  bool fin = isfinite(spd);
  bool mute = !fin || (spd != 1.0 && cfg->turbo_audio == TURBO_AUDIO_MUTE);
  if (mute || !p->dev) { /* "máx" e o turbo mudo: sem som e sem fila; no "máx" também sem limite de velocidade */
    if (p->dev && p->audible) { SDL_ClearQueuedAudio(p->dev); p->audible = false; }
    if (!p->dev || fin) {
      if (p->prev_spd != spd) p->next = SDL_GetPerformanceCounter();
      if (fin) sleep_frame(p, spd);
    }
    p->prev_spd = spd;
    return;
  }
  int mode = spd == 1.0 ? -1 : cfg->turbo_audio == TURBO_AUDIO_KEEP && spd >= 0.25 && spd <= 4.0 ? TURBO_AUDIO_KEEP : TURBO_AUDIO_PITCH;
  if (mode != p->prev_mode || !p->audible) { resampler_reset(&p->rs); stretcher_reset(&p->st); p->prev_mode = mode; }
  p->audible = true;

  Uint32 queued = SDL_GetQueuedAudioSize(p->dev);
  if (p->frames > 120 && queued == 0) p->underruns++; /* a fila secou: o som falhou */
  p->q_sum += queued / 4.0 * 1000.0 / p->rate;
  p->q_n++;
  if (queued > p->q_max) p->q_max = queued;
  if (spd == 1.0) {
    SDL_QueueAudio(p->dev, buf, (Uint32)n * 4);
  } else {
    static int16_t out[2 * PACE_OUT_FRAMES];
    int k = mode == TURBO_AUDIO_KEEP ? stretcher_run(&p->st, buf, n, spd, out, PACE_OUT_FRAMES) : resampler_run(&p->rs, buf, n, spd, out, PACE_OUT_FRAMES);
    SDL_QueueAudio(p->dev, out, (Uint32)k * 4);
  }
  /* o áudio é o relógio: espera a fila baixar para ~3 quadros de som normais (uns 50 ms) */
  Uint32 limit = spd >= 1 ? 40 : 40 + (Uint32)(2000.0 / (60.0 * spd)), t0 = SDL_GetTicks();
  Uint32 target = (Uint32)(4 * fmax(3.0 * p->unit, 3.0 * p->unit / spd));
  while (SDL_GetQueuedAudioSize(p->dev) > target && SDL_GetTicks() - t0 < limit) SDL_Delay(1);
  p->prev_spd = spd;
}

void pace_stats(const Pace *p, double seconds, char *out, size_t n) {
  if (seconds < 0.001) seconds = 0.001;
  snprintf(out, n, "%lu apresentados = %.2f por s (monitor de %.0f Hz)", p->presented, p->presented / seconds, p->present_hz);
  size_t l = strlen(out);
  if (p->dev && p->q_n && l < n) snprintf(out + l, n - l, ", som: fila media %.0f ms, maxima %.0f ms, %lu vezes sem som", p->q_sum / p->q_n, p->q_max / 4.0 * 1000.0 / p->rate, p->underruns);
}
