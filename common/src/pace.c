#include "pace.h"
#include "winpump.h"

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
  p->t_after = 0;
  p->acc_work = p->acc_n = 0;
  p->audible = false;
  p->sched_on = false;
  p->next = SDL_GetPerformanceCounter();
  p->last_present = 0;
  if (p->dev) SDL_ClearQueuedAudio(p->dev);
}

/* Com a borda sendo puxada, cada tamanho novo faz o SDL recriar a superfície da janela na apresentação seguinte (uns 4 a 5 ms por quadro no Direct3D). Somado aos eventos do arrasto,
 * um jogo de 3DS passa do tempo do quadro várias vezes seguidas e o som seca (até 7 falhas em 6 s no Pokémon X; medido em 23/12/2026). Pular uma apresentação devolve esse tempo
 * sem mexer no ritmo. O limite é a fila de 1,5 quadro de som: com 1 ela chegava a 3 ms do fim, e com 2 quase metade dos quadros não aparecia. */
enum { RESIZE_MS = 500 }; /* por quanto tempo depois da última mudança a janela conta como mudando de tamanho */

void pace_window(Pace *p, int w, int h) {
  if (w == p->win_w && h == p->win_h) return;
  if (p->win_w) p->resized = SDL_GetPerformanceCounter(); /* o primeiro tamanho não é uma mudança */
  p->win_w = w;
  p->win_h = h;
}

bool pace_resize_short(const Pace *p) {
  if (!p->dev || !p->resized) return false;
  if (SDL_GetPerformanceCounter() - p->resized >= p->freq * RESIZE_MS / 1000) return false;
  return SDL_GetQueuedAudioSize(p->dev) < (Uint32)(4 * p->unit * 3 / 2);
}

bool pace_present_due(Pace *p, double spd) {
  p->frames++;
  if (p->sched_on && !p->drawn) return false;
  p->skipped = spd == 1.0 && !p->skipped && pace_resize_short(p);
  if (p->skipped) return false;
  Uint64 now = SDL_GetPerformanceCounter();
  if (spd != 1.0 && !p->sched_on && (now - p->last_present) < (Uint64)(0.9 / p->present_hz * p->freq)) return false; /* sem pace_draw_next, pelo tempo */
  p->last_present = now;
  p->presented++;
  return true;
}

bool pace_draw_next(Pace *p, double spd, bool *depois) {
  Uint64 due = (Uint64)(0.9 / p->present_hz * p->freq), now = SDL_GetPerformanceCounter();
  Uint64 work = p->acc_n >= 3 ? (Uint64)(p->acc_work / p->acc_n * p->freq) : 0;
  bool cur = spd == 1.0 || (p->sched_on ? p->next_draw : (now - p->last_present) + work >= due);
  Uint64 last = cur ? now + work : p->last_present; /* o quadro seguinte acaba daqui a 2 quadros de trabalho */
  p->next_draw = spd == 1.0 || (now + 2 * work) - last >= due;
  p->sched_on = true;
  p->drawn = cur;
  if (depois) *depois = p->next_draw;
  return cur;
}

/* Sem som para esperar: o tempo do quadro, no relógio do sistema. */
static void sleep_frame(Pace *p, double spd) {
  p->next += (Uint64)(p->frame_s / spd * p->freq);
  Uint64 now = SDL_GetPerformanceCounter();
  if (p->next > now) pump_wait((Uint32)((p->next - now) * 1000 / p->freq));
  else p->next = now;
}

/* Quadros de saída que um quadro de som pode gerar: a 0,05x (a menor velocidade aceita) os 2.048 quadros de entrada do motor viram 40.960. Com menos que isso, a 0,1x
 * (uns 7.350 por quadro) o excedente se acumulava no reamostrador e a entrada era descartada: o som falhava e a câmera lenta não mantinha a velocidade (R6). */
enum { PACE_OUT_FRAMES = 40960 + 16 };

/* A medida esquece o passado com esta constante de tempo (a cada quadro, o que já havia vale exp(-trabalho do quadro / TAU) do que valia). */
enum { PACE_TAU_MS = 500 };

double pace_speed(const Pace *p) {
  if (p->acc_n < 3 || p->acc_work <= 0) return INFINITY;
  return p->acc_n * p->frame_s / p->acc_work;
}

/* Mede o trabalho do quadro que acabou de rodar: do fim da espera anterior até agora. Pausas longas (outro programa, o computador suspenso) não contam. */
static void measure_work(Pace *p) {
  Uint64 now = SDL_GetPerformanceCounter();
  if (p->t_after) {
    double w = (double)(now - p->t_after) / p->freq;
    if (w < 1e-6) w = 1e-6;
    if (w < 0.25) {
      double keep = exp(-w * 1000.0 / PACE_TAU_MS);
      p->acc_work = p->acc_work * keep + w;
      p->acc_n = p->acc_n * keep + 1;
    }
  }
}

static void deliver(Pace *p, const Settings *cfg, double spd, const int16_t *buf, int n);

void pace_audio(Pace *p, const Settings *cfg, double spd, const int16_t *buf, int n) {
  measure_work(p);
  deliver(p, cfg, spd, buf, n);
  p->t_after = SDL_GetPerformanceCounter();
}

static void deliver(Pace *p, const Settings *cfg, double spd, const int16_t *buf, int n) {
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

  /* Se o motor não alcança a velocidade pedida, o som tem de sair na que ele alcança: reamostrado pela pedida, o som produzido por segundo é menor que o
   * consumido e a fila seca (chiado e falhas). O som sai um pouco mais devagar que o jogo (3%, e até 13% com a fila vazia), então a fila se enche até o alvo, onde a
   * espera do som volta a ser o relógio. Com o motor no limite um quadro demorado esvazia uma fila de 3 quadros de som, então o alvo é de 7 (uns 120 ms: no turbo a
   * latência não importa); medido no HeartGold a 4x, 134 falhas em 21 s com o alvo curto e uma folga maior davam 31, mas o jogo andava 33% mais devagar. */
  Uint32 queued = SDL_GetQueuedAudioSize(p->dev);
  double eff = spd;
  int alvo_quadros = 3;
  if (spd > 1.0) {
    double got = pace_speed(p);
    if (got < spd) {
      alvo_quadros = 7;
      double alvo = 4.0 * alvo_quadros * p->unit; /* bytes */
      double falta = queued < alvo ? 1.0 - queued / alvo : 0.0;
      eff = fmax(got / (1.03 + 0.10 * falta), 1.0);
    }
  }

  if (p->frames > 120 && queued == 0) p->underruns++; /* a fila secou: o som falhou */
  p->q_sum += queued / 4.0 * 1000.0 / p->rate;
  p->q_n++;
  if (queued > p->q_max) p->q_max = queued;
  if (spd == 1.0) {
    SDL_QueueAudio(p->dev, buf, (Uint32)n * 4);
  } else {
    static int16_t out[2 * PACE_OUT_FRAMES];
    int k = mode == TURBO_AUDIO_KEEP ? stretcher_run(&p->st, buf, n, eff, out, PACE_OUT_FRAMES) : resampler_run(&p->rs, buf, n, eff, out, PACE_OUT_FRAMES);
    SDL_QueueAudio(p->dev, out, (Uint32)k * 4);
  }
  /* o áudio é o relógio: espera a fila baixar para ~3 quadros de som normais (uns 50 ms), ou 7 com o motor no limite */
  Uint32 limit = eff >= 1 ? 40 : 40 + (Uint32)(2000.0 / (60.0 * eff)), t0 = SDL_GetTicks();
  Uint32 target = (Uint32)(4 * fmax((double)alvo_quadros * p->unit, (double)alvo_quadros * p->unit / eff));
  while (SDL_GetQueuedAudioSize(p->dev) > target && SDL_GetTicks() - t0 < limit) pump_wait(1);
  p->prev_spd = spd;
}

void pace_stats(const Pace *p, double seconds, char *out, size_t n) {
  if (seconds < 0.001) seconds = 0.001;
  snprintf(out, n, "%lu apresentados = %.2f por s (monitor de %.0f Hz)", p->presented, p->presented / seconds, p->present_hz);
  size_t l = strlen(out);
  if (isfinite(pace_speed(p)) && l < n) { snprintf(out + l, n - l, ", motor alcan\xc3\xa7" "a %.1fx", pace_speed(p)); l = strlen(out); }
  if (p->dev && p->q_n && l < n) snprintf(out + l, n - l, ", som: fila media %.0f ms, maxima %.0f ms, %lu vezes sem som", p->q_sum / p->q_n, p->q_max / 4.0 * 1000.0 / p->rate, p->underruns);
}
