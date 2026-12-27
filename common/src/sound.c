#include "sound.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ o preenchimento */
void gap_init(GapFill *g, int rate) {
  memset(g, 0, sizeof *g);
  g->rate = rate;
}

/* O pedaço a repetir: a distância, entre 5 e 30 ms, em que a onda mais se parece com o seu próprio fim (correlação normalizada de 8 ms). Uma distância que serve a um som com várias notas é
 * melhor que a menor de todas, e por isso a busca vai até 30 ms. */
static int gap_period(const GapFill *g) {
  const int lo = g->rate / 200, hi = g->rate * 3 / 100, m = g->rate / 125, end = GAP_HIST;
  float x[GAP_HIST];
  for (int i = 0; i < GAP_HIST; i++) x[i] = (float)g->src[2 * i] + (float)g->src[2 * i + 1];
  double best = -2;
  int at = lo;
  for (int p = lo; p <= hi; p++) {
    double xy = 0, yy = 1, xx = 1;
    for (int i = end - m; i < end; i += 2) { xy += (double)x[i] * x[i - p]; yy += (double)x[i - p] * x[i - p]; xx += (double)x[i] * x[i]; }
    double c = xy / sqrt(xx * yy);
    if (c > best + 1e-3) { best = c; at = p; }
  }
  return at;
}

static void gap_start(GapFill *g, int hold_ms, int len_ms) {
  memcpy(g->src, g->hist, sizeof g->src);
  g->on = 1; g->pos = 0; g->join = 0;
  g->hold = g->rate * hold_ms / 1000; g->len = g->rate * len_ms / 1000;
  g->period = gap_period(g);
  for (int c = 0; c < 2; c++) g->off[c] = (float)g->src[2 * (GAP_HIST - 1) + c] - (float)g->src[2 * (GAP_HIST - 1 - g->period) + c];
}

static void gap_next(GapFill *g, float v[2]) {
  if (g->pos >= g->len) { v[0] = v[1] = 0; return; }
  const int k = g->pos % g->period, xf = g->rate / 500;
  const float gain = g->pos < g->hold ? 1.0f : 1.0f - (float)(g->pos - g->hold) / (float)(g->len - g->hold), fix = k < xf ? 1.0f - (float)(k + 1) / (float)xf : 0.0f;
  for (int c = 0; c < 2; c++) v[c] = ((float)g->src[2 * (GAP_HIST - g->period + k) + c] + g->off[c] * fix) * gain;
  g->pos++;
}

static int16_t clip16(float v) { return (int16_t)lrintf(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }

void gap_run(GapFill *g, const int16_t *in, int have, int16_t *out, int n, int hold_ms, int len_ms) {
  const int join = g->rate / 250; /* 4 ms */
  int i = 0;
  for (; i < have && i < n; i++) {
    if (!g->on) break;
    float v[2], t = (float)(g->join + 1) / (float)(join + 1);
    gap_next(g, v);
    for (int c = 0; c < 2; c++) out[2 * i + c] = clip16(v[c] * (1 - t) + (float)in[2 * i + c] * t);
    if (++g->join >= join) g->on = 0;
  }
  if (i < have && i < n) { int k = (have < n ? have : n) - i; memcpy(out + 2 * i, in + 2 * i, (size_t)k * 4); i += k; }
  /* o histórico guarda o que saiu, já com a mistura */
  int k = i < GAP_HIST ? i : GAP_HIST;
  memmove(g->hist, g->hist + 2 * k, (size_t)(GAP_HIST - k) * 4);
  memcpy(g->hist + 2 * (GAP_HIST - k), out + 2 * (i - k), (size_t)k * 4);
  if (i >= n) return;
  if (!g->on) gap_start(g, hold_ms, len_ms);
  else if (g->join) { /* faltou de novo no meio da volta: o preenchimento recomeça do que acabou de sair */
    int hold = g->hold - g->pos, len = g->len - g->pos;
    gap_start(g, hold_ms, len_ms);
    if (hold < 0) hold = 0;
    if (len < 1) len = 1;
    if (g->hold > hold + g->rate / 100) g->hold = hold + g->rate / 100;
    if (g->len > len + g->rate / 50) g->len = len + g->rate / 50;
    if (g->hold >= g->len) g->hold = g->len - 1;
  }
  const int first = i;
  for (; i < n; i++) { float v[2]; gap_next(g, v); out[2 * i] = clip16(v[0]); out[2 * i + 1] = clip16(v[1]); }
  k = n - first < GAP_HIST ? n - first : GAP_HIST;
  memmove(g->hist, g->hist + 2 * k, (size_t)(GAP_HIST - k) * 4);
  memcpy(g->hist + 2 * (GAP_HIST - k), out + 2 * (n - k), (size_t)k * 4);
}

/* ------------------------------------------------------------------ o dispositivo */
enum { CAP = 1 << 18 }; /* quadros estéreo: a câmera lenta de 0,05x põe quase um segundo de som por quadro */
static struct {
  SDL_AudioDeviceID dev;
  int rate;
  int16_t ring[2 * CAP];
  uint32_t r, w;                 /* contadores corridos */
  int block;                     /* o tamanho do último bloco pedido pela placa */
  Uint64 at;                     /* e quando */
  bool idle, cut;                /* a fila foi esvaziada de propósito, ou o que está nela acaba sozinho: o silêncio que vem não é uma falta; o que tocava ainda tem de sumir */
  unsigned long gaps;
  double lost;
  GapFill gap;
} A;

static void SDLCALL play(void *u, Uint8 *out, int len) {
  (void)u;
  static int16_t in[2 * 8192];
  int n = len / 4;
  int16_t *o = (int16_t *)(void *)out;
  A.block = n;
  A.at = SDL_GetPerformanceCounter();
  if (A.cut) { if (!A.gap.on) gap_start(&A.gap, 0, 5); A.cut = false; }
  while (n > 0) {
    int m = n < 8192 ? n : 8192, have = (int)(A.w - A.r);
    if (have > m) have = m;
    for (int i = 0; i < have; i++) { uint32_t p = (A.r + (uint32_t)i) % CAP; in[2 * i] = A.ring[2 * p]; in[2 * i + 1] = A.ring[2 * p + 1]; }
    A.r += (uint32_t)have;
    if (have < m && !A.idle) {
      if (!A.gap.on || A.gap.join) A.gaps++;
      A.lost += (m - have) * 1000.0 / A.rate;
    }
    gap_run(&A.gap, in, have, o, m, A.idle ? 0 : 12, A.idle ? 0 : 70); /* cheio por 12 ms e sumindo até 70: um quadro atrasado não se ouve, e uma parada longa não vira um zumbido. Um som que acabou não continua */
    o += 2 * m; n -= m;
  }
}

SDL_AudioDeviceID snd_open(int rate) {
  memset(&A, 0, sizeof A);
  A.rate = rate;
  A.idle = true;
  gap_init(&A.gap, rate);
  SDL_AudioSpec want = {.freq = rate, .format = AUDIO_S16SYS, .channels = 2, .samples = 512, .callback = play}, have;
  SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  A.dev = dev;
  if (dev) SDL_PauseAudioDevice(dev, 0); else fprintf(stderr, "audio disabled: %s\n", SDL_GetError());
  return dev;
}

void snd_close(SDL_AudioDeviceID dev) {
  if (dev) SDL_CloseAudioDevice(dev);
  if (dev == A.dev) A.dev = 0;
}

static bool mine(SDL_AudioDeviceID dev) { return dev && dev == A.dev; }

void snd_queue(SDL_AudioDeviceID dev, const int16_t *buf, int frames) {
  if (!dev || frames <= 0) return;
  if (!mine(dev)) { SDL_QueueAudio(dev, buf, (Uint32)frames * 4); return; }
  SDL_LockAudioDevice(dev);
  uint32_t room = CAP - (A.w - A.r);
  if ((uint32_t)frames > room) frames = (int)room;
  for (int i = 0; i < frames; i++) { uint32_t p = (A.w + (uint32_t)i) % CAP; A.ring[2 * p] = buf[2 * i]; A.ring[2 * p + 1] = buf[2 * i + 1]; }
  A.w += (uint32_t)frames;
  A.idle = false;
  SDL_UnlockAudioDevice(dev);
}

Uint32 snd_queued(SDL_AudioDeviceID dev) {
  if (!dev) return 0;
  if (!mine(dev)) return SDL_GetQueuedAudioSize(dev) / 4;
  SDL_LockAudioDevice(dev);
  Uint32 q = A.w - A.r;
  SDL_UnlockAudioDevice(dev);
  return q;
}

double snd_queued_now(SDL_AudioDeviceID dev) {
  if (!mine(dev)) return snd_queued(dev);
  SDL_LockAudioDevice(dev);
  double q = A.w - A.r, done = A.at ? (double)(SDL_GetPerformanceCounter() - A.at) / (double)SDL_GetPerformanceFrequency() * A.rate : 0;
  q += A.block - (done < A.block ? done : A.block);
  SDL_UnlockAudioDevice(dev);
  return q;
}

void snd_clear(SDL_AudioDeviceID dev) {
  if (!dev) return;
  if (!mine(dev)) { SDL_ClearQueuedAudio(dev); return; }
  SDL_LockAudioDevice(dev);
  if (!A.idle || A.w != A.r) A.cut = true;
  A.r = A.w;
  A.idle = true;
  SDL_UnlockAudioDevice(dev);
}

void snd_once(SDL_AudioDeviceID dev, const int16_t *buf, int frames) {
  if (!dev) return;
  SDL_LockAudioDevice(dev); /* a trava conta quantas vezes foi pedida: a placa não toca no meio */
  snd_clear(dev);
  snd_queue(dev, buf, frames);
  if (mine(dev)) A.idle = true;
  SDL_UnlockAudioDevice(dev);
}

unsigned long snd_gaps(SDL_AudioDeviceID dev, double *ms) {
  unsigned long n = 0;
  if (ms) *ms = 0;
  if (!mine(dev)) return 0;
  SDL_LockAudioDevice(dev);
  n = A.gaps;
  if (ms) *ms = A.lost;
  SDL_UnlockAudioDevice(dev);
  return n;
}
