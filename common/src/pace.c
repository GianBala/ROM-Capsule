#ifdef _WIN32
#include <windows.h>
#endif
#include "pace.h"
#include "sound.h"
#include "winpump.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* O SDL pede ao Windows esperas de 1 ms, mas o Windows 11 ignora o pedido de um programa sem janela à vista: com o jogo minimizado ou coberto por outra janela, cada espera durava 15,6 ms (medido em
 * 30/12/2026), e os quadros saíam em pares, com 30 ms de buraco. Esta chamada diz a ele para valer sempre; num Windows que não a conhece, falha sem efeito. */
void pace_timer(void) {
#ifdef _WIN32
  struct { ULONG version, control, state; } s = {1, 4 /* IGNORE_TIMER_RESOLUTION */, 0};
  union { FARPROC p; BOOL (WINAPI *f)(HANDLE, int, void *, DWORD); } set = {GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetProcessInformation")};
  SDL_InitSubSystem(SDL_INIT_TIMER);
  if (set.p) set.f(GetCurrentProcess(), 4 /* ProcessPowerThrottling */, &s, sizeof s);
#endif
}

void pace_thread(void) { pace_timer(); SDL_SetThreadPriority(SDL_THREAD_PRIORITY_HIGH); } /* sem permissão no Linux nada muda, e o jogo segue como antes */

void pace_init(Pace *p, SDL_AudioDeviceID dev, double frame_s, int rate, double present_hz) {
  *p = (Pace){0};
  p->dev = dev;
  p->frame_s = frame_s;
  p->rate = rate;
  p->unit = (int)(rate * frame_s + 0.5);
  p->freq = SDL_GetPerformanceFrequency();
  p->shown = -INFINITY;
  pace_refresh(p, (Refresh){present_hz, 0});
  p->next = SDL_GetPerformanceCounter();
  p->prev_spd = 1.0;
  resampler_reset(&p->rs);
  stretcher_reset(&p->st);
}

void pace_reset(Pace *p) {
  resampler_reset(&p->rs);
  stretcher_reset(&p->st);
  p->prev_spd = 1.0;
  p->hist_n = 0;
  p->fill = 0;
  p->t_after = 0;
  p->acc_work = p->acc_n = p->fast_work = p->fast_n = 0;
  p->cost[0] = p->cost[1] = 0;
  p->audible = false;
  p->sched_on = false;
  p->later = 0;
  p->next = SDL_GetPerformanceCounter();
  p->shown = -INFINITY;
  p->held = 0;
  p->due = 0;
  p->beat = false;
  p->beat_last = 0;
  if (p->dev) snd_clear(p->dev);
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
  return snd_queued(p->dev) < (Uint32)(p->unit * 3 / 2);
}

/* Um quadro que fica pronto quase no fim de uma atualização conta para a seguinte (pace_present_wait espera por ela): um atraso de nada o jogaria para lá de qualquer jeito, às vezes sim e às
 * vezes não, e o monitor ficaria ora com dois quadros, ora sem nenhum. */
enum { EDGE_US = 1000 };

static double slot_at(const Pace *p, double t) {
  double edge = fmin(EDGE_US * 1e-6 * (double)p->freq, p->per * 0.15);
  return floor((t + edge - p->grid) / p->per);
}

void pace_refresh(Pace *p, Refresh r) {
  double hz = r.hz >= 24 ? r.hz : 60.0, per = (double)p->freq / hz, grid = r.start > 0 ? r.start : hz == p->present_hz ? p->grid : (double)SDL_GetPerformanceCounter();
  if (isfinite(p->shown)) p->shown = floor((p->grid + (p->shown + 0.5) * p->per - grid) / per); /* a mesma atualização, com o número novo */
  p->present_hz = hz;
  p->per = per;
  p->grid = grid;
}

/* O jogo faz mais quadros por segundo que o monitor (na velocidade pedida, ou na que o motor alcança)? Então nem todos aparecem. */
static bool beyond(const Pace *p, double spd) { return spd != 1.0 && fmin(spd, pace_speed(p)) > p->present_hz * p->frame_s * 1.001; }

void pace_monitor(Pace *p, SDL_Window *win, bool front) {
  Refresh r = view_refresh(win);
  /* com quadros de sobra, a entrega de cada um prenderia o motor até o monitor aceitar; e uma janela atrás de outra ficaria presa ao ritmo do jogo da frente */
  p->leads = view_vsync(win, front && r.hz * p->frame_s >= 1 && !beyond(p, p->prev_spd));
  if (p->leads) r.start = 0; /* as atualizações começam com as imagens, e não quando o compositor da tela diz */
  pace_refresh(p, r);
}

void pace_follow(Pace *p, SDL_Window *win) {
  Uint64 now = SDL_GetPerformanceCounter();
  if (p->looked && now - p->looked < p->freq / 2) return;
  p->looked = now;
  pace_monitor(p, win, win && (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS));
}

bool pace_present_due(Pace *p, double spd) {
  p->frames++;
  if (p->sched_on && !p->drawn) return false;
  p->skipped = spd == 1.0 && !p->skipped && pace_resize_short(p);
  if (p->skipped) return false;
  if (!p->sched_on && beyond(p, spd) && slot_at(p, (double)SDL_GetPerformanceCounter()) <= p->shown) return false; /* sem pace_draw_next, pelo tempo */
  p->presented++;
  return true;
}

/* Quanto o motor costuma gastar num quadro (desenhado ou não), em unidades do relógio; sem medida desse tipo, a média de todos. */
static double cost_of(const Pace *p, bool drawn) {
  double s = p->cost[drawn] > 0 ? p->cost[drawn] : p->acc_n >= 3 ? p->acc_work / p->acc_n : 0;
  return s * (double)p->freq;
}

bool pace_draw_next(Pace *p, double spd, bool *depois) {
  double now = (double)SDL_GetPerformanceCounter(), full = cost_of(p, true);
  bool all = !beyond(p, spd), cur = all || (p->sched_on ? p->next_draw : slot_at(p, now + full) > p->shown);
  double last = cur ? fmax(p->shown + 1, slot_at(p, now + full)) : p->shown;
  double then = fmax(now + cost_of(p, cur), isfinite(spd) && p->beat ? (double)p->next : 0) + full; /* o quadro seguinte começa na hora dele, ou quando este acabar */
  p->next_draw = all || slot_at(p, then) > last;
  p->sched_on = true;
  p->drawn = cur;
  if (depois) *depois = p->next_draw;
  return cur;
}

void pace_present_wait(Pace *p, double spd) {
  double now = (double)SDL_GetPerformanceCounter(), k = slot_at(p, now), limit = p->per / 2;
  if (k <= p->shown) {
    k = p->shown + 1;
    if (!beyond(p, spd)) { /* o monitor dá conta de todos os quadros do jogo */
      bool room = spd == 1.0 || pace_speed(p) > 1.3 * spd; /* num motor no limite, esperar é perder velocidade: só o que sobra até a hora do quadro seguinte */
      limit = p->present_hz * p->frame_s < 1 ? 0 : room ? p->per * 1.2 : p->beat ? (double)p->next - now : 0; /* monitor mais lento que o jogo: este quadro substitui o anterior */
    }
  }
  double from = p->grid + k * p->per;
  if (from - now <= limit)
    for (Uint64 t = (Uint64)now; (double)t < from; t = SDL_GetPerformanceCounter()) { /* as esperas do sistema são de 1 ms ou mais */
      pump_wait(1);
      p->held += SDL_GetPerformanceCounter() - t;
    }
  p->shown = k;
  if (p->leads && !beyond(p, spd)) { p->grid = fmax((double)SDL_GetPerformanceCounter(), from); p->shown = 0; }
}

/* A distância que serve para quase todos (uns 98%), achada aos poucos; os mais demorados saem assim que ficam prontos. Mais que `most` quadros não: é atraso nos comandos.
 * Devolve a hora de apresentar o quadro que acabou de ficar pronto (0 = já). Um que passou de `odd` quadros não ensina nada: outro programa na frente, a janela arrastada. */
static double even_at(Pace *p, double spd, Uint64 now, double most, double odd) {
  if (spd != 1.0 || !p->beat || !p->due) return 0;
  double f = (double)p->freq, work = now > p->due ? (double)(now - p->due) / f : 0;
  if (work > p->frame_s * odd) return 0;
  p->lead = p->lead <= 0 ? work : work > p->lead ? p->lead + 0.000245 : p->lead - 0.000005;
  return (double)p->due + fmin(p->lead, p->frame_s * most) * f;
}

static void even_wait(Pace *p, Uint64 t, double to) {
  for (Uint64 now = t; (double)now < to; now = SDL_GetPerformanceCounter()) {
    if (to - (double)now > (double)p->freq * 0.002) pump_wait(1); else SDL_Delay(0); /* a espera do sistema passa da hora em até 1 ms */
  }
  p->held += SDL_GetPerformanceCounter() - t;
}

void pace_present_even(Pace *p, double spd, double late) {
  Uint64 t = SDL_GetPerformanceCounter();
  double to = even_at(p, spd, t, 0.92, 1.5); /* o quadro seguinte ainda tem de começar na hora; o que a resolução automática aceita num quadro (reslimit.h) cabe aqui */
  if (to > 0 && late > 0) to = fmin(to + late * p->frame_s * (double)p->freq, (double)p->due + 1.2 * p->frame_s * (double)p->freq); /* o que passar da hora do quadro seguinte ele recupera */
  even_wait(p, t, to);
}

bool pace_present_later(Pace *p, double spd) {
  Uint64 t = SDL_GetPerformanceCounter();
  double to = even_at(p, spd, t, 1.6, 1.9);
  p->later = 0;
  if (to > (double)t && to > (double)p->next) { p->later = (Uint64)to; return true; }
  even_wait(p, t, to);
  return false;
}

bool pace_later_due(Pace *p) {
  if (!p->later || SDL_GetPerformanceCounter() < p->later) return false;
  p->later = 0;
  return true;
}

bool pace_later_last(Pace *p) {
  if (!p->later) return false;
  even_wait(p, SDL_GetPerformanceCounter(), fmin((double)p->later, (double)p->next));
  p->later = 0;
  return true;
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

/* Mede o trabalho do quadro que acabou de rodar: do fim da espera anterior até agora, sem o que ele esperou pelo monitor. Pausas longas (outro programa, o computador suspenso) não contam. */
static void measure_work(Pace *p) {
  Uint64 now = SDL_GetPerformanceCounter();
  if (p->t_after) {
    double w = (double)(now - p->t_after - SDL_min(p->held, now - p->t_after)) / p->freq;
    if (w < 1e-6) w = 1e-6;
    if (w < 0.25) {
      double keep = exp(-w * 1000.0 / PACE_TAU_MS);
      p->acc_work = p->acc_work * keep + w;
      p->acc_n = p->acc_n * keep + 1;
      double *c = &p->cost[p->drawn];
      *c = *c > 0 ? *c + 0.1 * (w - *c) : w;
      double k4 = keep * keep * keep * keep;
      p->fast_work = p->fast_work * k4 + w;
      p->fast_n = p->fast_n * k4 + 1;
    }
  }
}

static void deliver(Pace *p, const Settings *cfg, double spd, const int16_t *buf, int n);

/* A fila de som pretendida, em quadros de jogo (16,7 ms cada). A 1x são 4 (uns 67 ms: a latência importa), e até 4 a mais enquanto o som falta. No turbo são 8: o motor trabalha perto do limite, o tempo de cada quadro
 * varia muito e a média não mostra isso. Com 3, bastavam alguns quadros pesados seguidos para a fila secar e o som estalar, mesmo num computador que dá conta da velocidade pedida:
 * 49 vezes em 15 s no Alpha Sapphire a 2x e 85 em 14 s no Platinum a 4x (medido em 23/12/2026). Na volta para 1x a fila desce aos poucos, para o jogo não engasgar esperando. */
enum { FILL_1X = 4, FILL_TURBO = 8, CUSHION = 4 };

/* Espera a hora do quadro e marca a do seguinte, um período depois. O período é o do jogo, corrigido pelo que há na fila: 3% por quadro de som a mais ou a menos (ninguém nota, e segue
 * o relógio da placa de som), e a metade enquanto faltar mais de um quadro, para refazer a reserva depois de um atraso. Um quadro que demora e o seguinte que não custa nada (os jogos de 30
 * quadros por segundo) cabem nos dois períodos; um atraso maior que isso não vira dívida. */
static Uint64 wait_until(Uint64 t, Uint64 freq) {
  Uint64 now = SDL_GetPerformanceCounter();
  while (now + freq / 2000 < t) {
    pump_wait((Uint32)((t - now) * 1000 / freq > 2 ? (t - now) * 1000 / freq - 1 : 1));
    now = SDL_GetPerformanceCounter();
  }
  return now;
}

/* debt: o atraso (em quadros a 1x) que ainda se recupera correndo; mais que isso, a contagem recomeça agora */
static Uint64 beat_reach(Pace *p, double debt) {
  Uint64 now = SDL_GetPerformanceCounter();
  if (!p->beat || (now > p->next && (double)(now - p->next) > debt * p->frame_s * (double)p->freq)) p->next = now;
  p->beat = true;
  return wait_until(p->next, p->freq);
}

static void beat_wait(Pace *p) {
  Uint64 now = beat_reach(p, 1.5);
  double level = snd_queued_now(p->dev) + ((double)now - (double)p->next) / (double)p->freq * p->rate, err = level / p->unit - p->fill + p->phase, k = err < -1 ? -0.5 : err > 8 ? 0 : fmin(0.03 * err, 0.1);
  p->due = p->next;
  p->next += (Uint64)(p->frame_s * (double)p->freq * (1 + k)); /* mais de 8 quadros de sobra: a placa parou de tocar, e a fila não serve de relógio */
  if (p->beat_last) { double e = ((double)(now - p->beat_last) / (double)p->freq - p->frame_s) * 1000; p->beat_sq += e * e; p->beat_n++; }
  p->beat_last = now;
}

/* Fora de 1x: a mesma hora marcada, a cada quadro dividido pela velocidade. Esperar a fila de som descer até a pretendida, como antes, soltava os quadros em rajadas: a placa a consome em blocos de
 * uns 10 ms, e a 2x o monitor de 144 Hz recebia 53 quadros por segundo em vez de 119, com buracos de até 38 ms (medido em 26/12/2026).
 * A fila corrige o período em até 25%. Com ela no alvo e o motor mais lento que o pedido, o período é o da velocidade em que o som sai (eff): senão ela cresceria sem fim. */
static void beat_turbo(Pace *p, double spd, double eff) {
  Uint64 now = beat_reach(p, 1.5);
  double one = p->unit / fmin(eff, 1.0); /* na câmera lenta cada quadro rende mais som, e a fila sobe e desce nesse tanto */
  double err = (snd_queued_now(p->dev) + ((double)now - (double)p->next) / (double)p->freq * p->rate) / one - p->fill;
  p->level = p->beat_last ? p->level + 0.1 * (err - p->level) : err;
  p->beat_last = now;
  double k = p->level > 8 ? 0 : fmax(-0.25, fmin(0.05 * p->level, 0.25));
  p->next += (Uint64)(p->frame_s / (p->level >= 0 ? eff : spd) * (double)p->freq * (1 + k));
}

double pace_left(const Pace *p, double spd) {
  Uint64 now = SDL_GetPerformanceCounter();
  double ms;
  if (p->beat && p->prev_spd == spd) ms = ((double)p->next - (double)now) * 1000.0 / (double)p->freq;
  else ms = 1000.0 * p->frame_s / spd - (p->t_after ? (double)(now - p->t_after) * 1000.0 / (double)p->freq : 0);
  return ms > 0 ? ms : 0;
}

/* guarda o fim do som entregue a 1x */
static void remember(Pace *p, const int16_t *buf, int n) {
  if (n > STRETCH_H) { buf += 2 * (n - STRETCH_H); n = STRETCH_H; }
  int keep = p->hist_n + n > STRETCH_H ? STRETCH_H - n : p->hist_n;
  memmove(p->hist, p->hist + 2 * (p->hist_n - keep), sizeof(int16_t) * 2 * (size_t)keep);
  memcpy(p->hist + 2 * keep, buf, sizeof(int16_t) * 2 * (size_t)n);
  p->hist_n = keep + n;
}

void pace_audio(Pace *p, const Settings *cfg, double spd, const int16_t *buf, int n) {
  measure_work(p);
  deliver(p, cfg, spd, buf, n);
  p->t_after = SDL_GetPerformanceCounter();
  p->held = 0;
}

static void deliver(Pace *p, const Settings *cfg, double spd, const int16_t *buf, int n) {
  bool fin = isfinite(spd);
  bool mute = !fin || (spd != 1.0 && cfg->turbo_audio == TURBO_AUDIO_MUTE);
  if (mute || !p->dev) { /* "máx" e o turbo mudo: sem som e sem fila; no "máx" também sem limite de velocidade */
    if (p->dev && p->audible) { snd_clear(p->dev); p->audible = false; }
    p->hist_n = 0;
    if (p->prev_spd != spd || !fin) { p->beat = false; p->beat_last = 0; }
    if (fin) { beat_reach(p, 1.5); p->next += (Uint64)(p->frame_s / spd * (double)p->freq); }
    p->prev_spd = spd;
    return;
  }
  int mode = spd == 1.0 ? -1 : cfg->turbo_audio == TURBO_AUDIO_KEEP && spd >= 0.25 && spd <= 4.0 ? TURBO_AUDIO_KEEP : TURBO_AUDIO_PITCH;
  if (mode != p->prev_mode || !p->audible) {
    static int16_t rest[2 * (STRETCH_OUTCAP + STRETCH_CAP)];
    if (p->audible && p->prev_mode == TURBO_AUDIO_KEEP) snd_queue(p->dev, rest, stretcher_drain(&p->st, rest, STRETCH_OUTCAP + STRETCH_CAP));
    resampler_reset(&p->rs);
    if (p->audible && mode == TURBO_AUDIO_KEEP && p->hist_n == STRETCH_H) stretcher_prime(&p->st, p->hist); else stretcher_reset(&p->st);
    p->hist_n = 0;
    p->prev_mode = mode;
  }
  p->audible = true;
  if (p->prev_spd != spd) { p->beat = false; p->beat_last = 0; }

  /* Se o motor não alcança a velocidade pedida, o som tem de sair na que ele alcança: reamostrado pela pedida, o som produzido por segundo é menor que o
   * consumido e a fila seca (chiado e falhas). O som sai um pouco mais devagar que o jogo, então a fila se enche até o alvo, onde a
   * espera do som volta a ser o relógio. Medido no HeartGold a 4x: uma folga maior que essa dava menos falhas com a fila curta, mas o jogo andava 33% mais devagar. */
  Uint32 queued = snd_queued(p->dev) * 4;
  double eff = spd;
  p->fill = spd > 1.0 ? FILL_TURBO : fmax(FILL_1X + p->cushion, p->fill - 0.1);
  if (spd > 1.0) {
    /* com a fila abaixo do pretendido o som é esticado um pouco mais: 3% de sobra perto do alvo e até 50% com ela quase vazia. Com o tom mantido isso não se ouve, e é o que segura uma
     * sequência de quadros pesados; com o tom alterado cada variação muda a nota, então a folga é de 10% no máximo */
    double got = pace_speed(p);
    if (p->fast_n >= 3) got = fmin(got, p->fast_n * p->frame_s / p->fast_work);
    double falta = fmax(0.0, 1.0 - queued / (4.0 * p->fill * p->unit)), k = mode == TURBO_AUDIO_KEEP ? 0.5 * falta * falta : 0.10 * falta;
    if (got < spd) eff = fmax(fmin(got / (1.03 + k), spd), 1.0);
    else if (falta > 0.5 && mode == TURBO_AUDIO_KEEP) eff = fmax(spd / (1.0 + k), 1.0);
  }

  unsigned long gaps = snd_gaps(p->dev, NULL);
  if (p->frames > 120 && (gaps != p->gaps || (!gaps && queued == 0))) { /* a fila secou: o som falhou */
    p->underruns++;
    if (spd == 1.0) p->cushion = fmin(p->cushion + 1.0, CUSHION);
  } else p->cushion = fmax(p->cushion - 1.0 / 3600, 0);
  p->gaps = gaps;
  p->q_sum += queued / 4.0 * 1000.0 / p->rate;
  p->q_n++;
  if (queued > p->q_max) p->q_max = queued;
  if (spd == 1.0) {
    snd_queue(p->dev, buf, n);
    remember(p, buf, n);
    beat_wait(p);
    p->prev_spd = spd;
    return;
  }
  {
    static int16_t out[2 * PACE_OUT_FRAMES];
    int k = mode == TURBO_AUDIO_KEEP ? stretcher_run(&p->st, buf, n, eff, out, PACE_OUT_FRAMES) : resampler_run(&p->rs, buf, n, eff, out, PACE_OUT_FRAMES);
    snd_queue(p->dev, out, k);
  }
  beat_turbo(p, spd, eff);
  p->prev_spd = spd;
}

void pace_stats(const Pace *p, double seconds, char *out, size_t n) {
  if (seconds < 0.001) seconds = 0.001;
  snprintf(out, n, "%lu apresentados = %.2f por s (monitor de %.0f Hz)", p->presented, p->presented / seconds, p->present_hz);
  size_t l = strlen(out);
  if (isfinite(pace_speed(p)) && l < n) { snprintf(out + l, n - l, ", motor alcan\xc3\xa7" "a %.1fx", pace_speed(p)); l = strlen(out); }
  if (p->dev && p->q_n && l < n) snprintf(out + l, n - l, ", som: fila media %.0f ms, maxima %.0f ms, %lu vezes sem som", p->q_sum / p->q_n, p->q_max / 4.0 * 1000.0 / p->rate, p->underruns);
  double lost = 0;
  snd_gaps(p->dev, &lost);
  l = strlen(out);
  if (lost > 0 && l < n) snprintf(out + l, n - l, " (%.0f ms preenchidos)", lost);
  l = strlen(out);
  if (p->beat_n && l < n) snprintf(out + l, n - l, ", ritmo: desvio de %.1f ms", sqrt(p->beat_sq / p->beat_n));
}
