#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#ifdef _WIN32
#include <direct.h>
#endif

#include "cam.h"
#include "hires.h"
#include "frontend.h"
#include "game.h"
#include "gts.h"
#include "icon.h"
#include "layout.h"
#include "menu.h"
#include "n3ds.h"
#include "pace.h"
#include "picture.h"
#include "sound.h"
#include "resample.h"
#include "script.h"
#include "sessionlog.h"
#include "settings.h"
#include "uds.h"
#include "view.h"
#include "winpump.h"
#include "linuxpack.h"
#include "winpack.h"

/* o que é preciso para ligar o aparelho, na primeira vez e em "Reiniciar o jogo" */
static struct { const char *rom, *sav, *lang; unsigned long long off, size; bool trace; unsigned save_lento, save_lento_depois; } g_boot;
static void delay_ms_sdl(unsigned ms) { SDL_Delay(ms); }

/* Conexão com outros 3DS da mesma geração em outras janelas (uds.h). Item "Sem fio local" no menu (settings: link=on|off, desligada de início); --link / --no-link mandam mais que o menu e o arquivo;
 * --link-sock NOME: outro ponto de encontro (testes); --aparelho NOME: a identidade do console no lugar da do jogo e do perfil (testes). */
static int g_link_cli = -1; /* -1 = segue o menu e o arquivo; 0 = --no-link; 1 = --link */
static bool g_link_want;    /* o que o menu/arquivo pedem (vale quando g_link_cli = -1) */
static const char *g_link_sock, *g_who, *g_gts;
static int g_group_i, g_group_n; /* --grupo I/N: o lugar desta janela no grupo que o launcher abriu; 0 = janela solta */
static bool g_remote;       /* PN_REMOTO: a janela parada à espera de comandos conta como pausada, e quem está andando não a espera */
static bool g_windowed;     /* sem janela e sem --link nem --aparelho, o console é o padrão: as capturas de referência não mudam */
/* PROTÓTIPO: --lan, --lan-ip: os outros jogos estão em outros computadores da rede local (air_lan.inc); compilado com LAN_PROTO, o jogo com janela já abre procurando neles */
#ifdef LAN_PROTO
static bool g_lan = true;
#else
static bool g_lan;
#endif
static const char *g_lan_ip;
static bool link_on(void) { return g_link_cli >= 0 ? g_link_cli == 1 : g_link_want; }
static void link_apply(N3DS *n) {
  air_use_lan(g_lan, g_lan_ip);
  if (!link_on()) n3ds_net_close(n);
  else if (!n3ds_net_open(n, GAME_GEN, g_link_sock, GAME_NAME, g_profile)) fprintf(stderr, "sem fio local: sem o ponto de encontro com as outras janelas\n");
}
/* espera a janela mais atrasada da mesma rede; true = esperou até ela chegar (ou não havia por que esperar) */
static bool link_hold(N3DS *n, int max_ms) {
  for (int ms = 0; n3ds_net_wait(n, !g_remote); ms++) {
    if (ms >= max_ms) return false;
    SDL_Delay(1);
    uds_tick(n);
  }
  return true;
}

static bool boot_begin(N3DS *n) {
  if (!n3ds_init(n)) { fprintf(stderr, "sem memória\n"); return false; }
  n->trace_services = g_boot.trace;
  n->save_pause_ms = g_boot.save_lento;
  n->save_pause_after = g_boot.save_lento_depois;
  n->delay_ms = delay_ms_sdl;
  if (g_boot.lang && !n3ds_set_language(n, g_boot.lang)) { fprintf(stderr, "--lang espera ja, en, fr, de, it, es, zh, ko, nl, pt, ru ou tw\n"); n3ds_free(n); return false; }
  return true;
}
static bool boot_load(N3DS *n) {
  char err[300] = "", who[160], pc[40] = "";
  if (g_lan && !g_who) gts_computer(pc, sizeof pc); /* dois amigos com o mesmo jogo no mesmo perfil não podem ser o mesmo console */
  snprintf(who, sizeof who, "%s%s%s/%d", GAME_ID, *pc ? "@" : "", pc, g_profile);
  if (g_who || g_windowed || g_link_cli == 1) n3ds_set_identity(n, g_who ? g_who : who);
  if (g_gts) snprintf(n->gts_path, sizeof n->gts_path, "%s", g_gts); else if (g_windowed) gts_default_path(n->gts_path, sizeof n->gts_path, GAME_GEN);
  if (n3ds_load_at(n, g_boot.rom, g_boot.off, g_boot.size, err, sizeof err)) { link_apply(n); return true; }
  fprintf(stderr, "error: %s: %s\n", g_boot.rom, err);
  n3ds_free(n);
  return false;
}

static bool log_touch; /* --log-touch: imprime cada mudança do toque (usado para testar o mouse numa janela de verdade) */

typedef struct { int frame, hold; Buttons mask; } Press;
typedef struct { int frame, hold, x, y; } Touch;
typedef struct { int frame; const char *path; } Shot;
static bool threads_dump; /* --threads: no fim do modo sem janela, imprime o que cada thread viva está fazendo (diagnóstico de travamento) */
static int restart_at = -1; /* --restart: o quadro em que o modo sem janela reinicia o jogo, como o item do menu */
static bool tempos; /* --tempos: mede o tempo de cada quadro do modo sem janela e imprime o resumo no fim */
static const char *wav_path; /* --wav: grava o som do modo sem janela (32728 Hz, estéreo, até 2 minutos) */
static int16_t *wav_buf;
static int wav_n;
enum { WAV_MAX = 32728 * 120 };

/* Laço paralelo da GPU: threads de trabalho fixas, que pegam os índices de um trabalho um a um; a thread do motor também trabalha.
 * Um quadro tem dezenas de trabalhos de fração de milissegundo, e dormir e acordar entre um e outro custava mais do que eles, sobretudo no Linux. O trabalho atual vai num número só (`ticket`: o
 * próximo índice nos 24 bits de baixo e a quantidade nos 24 seguintes), que cada thread soma sem trava, e quem fica sem trabalho ainda o espera acordado por POOL_SPIN_US antes de dormir. */
enum { POOL_BITS = 24, POOL_SPIN_US = 60 };
#define POOL_NEXT ((1u << POOL_BITS) - 1)
static struct { void (*fn)(void *, int); void *ctx; } pool_job;
static uint64_t pool_ticket;
static int pool_done, pool_asleep; /* índices terminados; threads dormindo */
static SDL_mutex *pool_mx;
static SDL_cond *pool_work;
static bool pool_quit;
static SDL_Thread *pool_th[8];
static int pool_n;

static inline void cpu_relax(void) {
#if defined(__x86_64__) || defined(__i386__)
  __builtin_ia32_pause();
#endif
}
static bool pool_has(void) { uint64_t t = __atomic_load_n(&pool_ticket, __ATOMIC_SEQ_CST); return (t & POOL_NEXT) < (t >> POOL_BITS & POOL_NEXT); }
/* um índice do trabalho atual, ou -1. Com ele na mão o trabalho não acaba, e fn e ctx são os dele */
static int pool_take(void) {
  if (!pool_has()) return -1; /* sem trabalho nada é somado: a soma nunca chega à quantidade */
  uint64_t t = __atomic_fetch_add(&pool_ticket, 1, __ATOMIC_ACQ_REL);
  return (t & POOL_NEXT) < (t >> POOL_BITS & POOL_NEXT) ? (int)(t & POOL_NEXT) : -1;
}

static int pool_main(void *arg) {
  if (arg) pace_thread();
  const Uint64 spin = SDL_GetPerformanceFrequency() * POOL_SPIN_US / 1000000;
  while (!__atomic_load_n(&pool_quit, __ATOMIC_ACQUIRE)) {
    int i = pool_take();
    if (i >= 0) {
      pool_job.fn(pool_job.ctx, i);
      __atomic_add_fetch(&pool_done, 1, __ATOMIC_RELEASE);
      continue;
    }
    Uint64 t0 = SDL_GetPerformanceCounter();
    while (!pool_has() && SDL_GetPerformanceCounter() - t0 < spin) for (int k = 0; k < 16; k++) cpu_relax();
    if (pool_has()) continue;
    SDL_LockMutex(pool_mx);
    __atomic_add_fetch(&pool_asleep, 1, __ATOMIC_SEQ_CST); /* antes de olhar de novo: pool_for publica o trabalho antes de contar quem dorme */
    while (!pool_quit && !pool_has()) SDL_CondWait(pool_work, pool_mx);
    __atomic_sub_fetch(&pool_asleep, 1, __ATOMIC_SEQ_CST);
    SDL_UnlockMutex(pool_mx);
  }
  return 0;
}

static void (*pool_between)(void); /* na thread da janela, entre uma fatia e outra (N3DS.between) */
static void pool_for(void (*fn)(void *, int), void *ctx, int count) {
  if (count <= 0) return;
  pool_job.fn = fn; pool_job.ctx = ctx;
  __atomic_store_n(&pool_done, 0, __ATOMIC_RELAXED);
  __atomic_store_n(&pool_ticket, (uint64_t)count << POOL_BITS, __ATOMIC_SEQ_CST);
  if (count > 1 && __atomic_load_n(&pool_asleep, __ATOMIC_SEQ_CST)) { SDL_LockMutex(pool_mx); SDL_CondBroadcast(pool_work); SDL_UnlockMutex(pool_mx); }
  for (int i; (i = pool_take()) >= 0;) {
    fn(ctx, i);
    if (pool_between) pool_between();
    __atomic_add_fetch(&pool_done, 1, __ATOMIC_RELEASE);
  }
  /* o que falta já está na mão das outras; com menos núcleos do que threads, a que falta pode estar esperando a vez */
  for (int k = 0; __atomic_load_n(&pool_done, __ATOMIC_ACQUIRE) < count; k++) if (k < 2000) cpu_relax(); else SDL_Delay(0);
}

static void pool_start(N3DS *n, bool window) {
  int cpus = getenv("PN_THREADS") ? atoi(getenv("PN_THREADS")) : SDL_GetCPUCount(); /* PN_THREADS força o número de threads de rasterização (1 = tudo na thread do motor) */
  pool_n = cpus > 8 ? 8 : cpus < 1 ? 1 : cpus;
  if (pool_n < 2) return;
  pool_mx = SDL_CreateMutex(); pool_work = SDL_CreateCond();
  for (int i = 0; i < pool_n - 1; i++) pool_th[i] = SDL_CreateThread(pool_main, "raster", window ? n : NULL);
  n3ds_set_parallel(n, pool_for, pool_n);
}

/* Desliga e liga o aparelho com a mesma ROM e o mesmo save: o que não foi salvo dentro do jogo se perde. false = não ligou de novo, e não há o que liberar. */
static bool g_dead;
static bool restart_machine(N3DS *n, const ClockCfg *clock) {
  void (*breathe_fn)(void) = n->breathe, (*between_fn)(void) = n->between;
  n3ds_free(n);
  g_dead = true;
  if (!boot_begin(n)) return false;
  if (!n3ds_set_save_path(n, g_boot.sav)) { warn_message(n->warn); n3ds_free(n); return false; }
  if (!boot_load(n)) return false;
  g_dead = false;
  n->breathe = breathe_fn; n->between = between_fn;
  hires_attach(n);
  if (pool_n > 1) n3ds_set_parallel(n, pool_for, pool_n);
  n3ds_set_clock(n, clock->set ? clock->offset : 0, clock->set);
  return true;
}

/* Um quadro. Se o jogo saiu pedindo para ser aberto de novo, o aparelho é religado; clock NULL = o relógio da linha de comando. false = não ligou. */
static bool run_frame(N3DS *n, const ClockCfg *clock) {
  n3ds_run_frame(n);
  if (!n->exited || !n->reopen) return true;
  ClockCfg c = {g_clock_cli, g_clock_cli ? clock_offset_for(g_clock_cli_target, (int64_t)time(NULL)) : 0};
  return restart_machine(n, clock ? clock : &c);
}

static void pool_stop(N3DS *n) {
  if (pool_n < 2) return;
  if (!g_dead) n3ds_set_parallel(n, NULL, 0);
  SDL_LockMutex(pool_mx);
  __atomic_store_n(&pool_quit, true, __ATOMIC_RELEASE);
  SDL_CondBroadcast(pool_work);
  SDL_UnlockMutex(pool_mx);
  for (int i = 0; i < pool_n - 1; i++) SDL_WaitThread(pool_th[i], NULL);
  SDL_DestroyCond(pool_work); SDL_DestroyMutex(pool_mx);
  pool_n = 0;
}

/* As duas telas empilhadas (400x480, a de baixo centralizada) como RGBA, o formato que a janela e o --shot usam. */
static void compose(N3DS *n, uint32_t *out) {
  static uint32_t top[TOP_W * SCREEN_H], bot[BOTTOM_W * SCREEN_H];
  bool a = gpu_screen_rgba(n, 0, top), b = gpu_screen_rgba(n, 1, bot);
  for (int y = 0; y < SCREEN_H; y++) for (int x = 0; x < TOP_W; x++) out[y * TOP_W + x] = a ? top[y * TOP_W + x] : 0xFF000000u;
  for (int y = 0; y < SCREEN_H; y++) {
    for (int x = 0; x < TOP_W; x++) out[(SCREEN_H + y) * TOP_W + x] = 0xFF000000u;
    for (int x = 0; x < BOTTOM_W; x++) out[(SCREEN_H + y) * TOP_W + 40 + x] = b ? bot[y * BOTTOM_W + x] : 0xFF000000u;
  }
}

static void write_ppm(N3DS *n, const char *path) {
  static uint32_t img[TOP_W * 2 * SCREEN_H];
  compose(n, img);
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  fprintf(f, "P6\n%d %d\n255\n", TOP_W, 2 * SCREEN_H);
  for (int i = 0; i < TOP_W * 2 * SCREEN_H; i++) { fputc(img[i] & 255, f); fputc((img[i] >> 8) & 255, f); fputc((img[i] >> 16) & 255, f); }
  fclose(f);
}

/* --hires: a mesma tela pelo desenho em alta resolução, em ARQUIVO.hr.ppm; a tela que não saiu dele vem da imagem do aparelho */
static int hl_hires;
static bool hl_smooth, hl_extra; /* hl_extra (--extra): com o quadro extra, como na janela */
static void write_hires(N3DS *n, const char *path) {
  char name[600];
  int k = hl_hires, w = TOP_W * k, h = 2 * SCREEN_H * k;
  static uint32_t img[TOP_W * 2 * SCREEN_H];
  compose(n, img);
  uint32_t *o = malloc((size_t)w * (size_t)h * 4), *s = malloc((size_t)w * (size_t)SCREEN_H * (size_t)k * 4);
  snprintf(name, sizeof name, "%s.hr.ppm", path);
  FILE *f = o && s ? fopen(name, "wb") : NULL;
  if (f) {
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) o[(size_t)y * (size_t)w + (size_t)x] = img[y / k * TOP_W + x / k];
    for (int t = 0; t < 2; t++) {
      int sw = (t ? BOTTOM_W : TOP_W) * k, x0 = t ? 40 * k : 0;
      if (!hires_screen(n, t, sw, SCREEN_H * k, s, true)) { fprintf(stderr, "[hires] %s: a tela %d veio do aparelho\n", path, t); continue; }
      for (int y = 0; y < SCREEN_H * k; y++) memcpy(o + (size_t)(y + t * SCREEN_H * k) * (size_t)w + x0, s + (size_t)y * (size_t)sw, (size_t)sw * 4);
    }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (size_t i = 0; i < (size_t)w * (size_t)h; i++) { fputc((int)(o[i] & 255), f); fputc((int)(o[i] >> 8 & 255), f); fputc((int)(o[i] >> 16 & 255), f); }
    fclose(f);
  } else perror(name);
  free(o); free(s);
}

static void wav_write(void) {
  if (!wav_path || !wav_buf) return;
  FILE *f = fopen(wav_path, "wb");
  if (!f) { perror(wav_path); return; }
  uint32_t bytes = (uint32_t)wav_n * 4, rate = 32728, br = 32728 * 4, f16 = 16, sz = 36 + bytes;
  uint16_t pcm = 1, ch = 2, ba = 4, bits = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&f16, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f);
  fwrite(&rate, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
  fwrite(wav_buf, 4, (size_t)wav_n, f);
  fclose(f);
}

/* a fonte do roteiro (--roteiro): a memória do jogo e as duas telas, do mesmo jeito que o --shot as grava */
static uint32_t script_rd32(void *u, uint32_t a) { return sys_rd32((N3DS *)u, a); }
static void script_screen(void *u, uint32_t *rgba) { compose((N3DS *)u, rgba); }
static void script_shot(void *u, const char *path) { write_ppm((N3DS *)u, path); }
static uint32_t script_button(const char *name) { return button_by_name(name); }

/* O que cada thread viva faz no fim da execução: o estado, onde está (pc e lr) e, se espera, o que (o tipo do objeto, quem o criou e se já foi sinalizado). Serve para achar o evento
 * que uma thread espera e que o motor nunca sinaliza. */
/* o nome do objeto, se for um dos que o motor guarda (e portanto sinaliza): serve para saber se uma thread espera algo que o motor deveria entregar */
static const char *obj_do_motor(const N3DS *n, const KObj *o, char *buf, size_t cap) {
  if (o == n->gsp_event) return "evento do GSP";
  if (o == n->dsp_sem) return "semaforo do DSP";
  if (o == n->y2r_event) return "evento do Y2R";
  if (o == n->srv_notif_event) return "notificacoes do srv";
  if (o == n->apt_notif) return "notificacao do APT";
  if (o == n->apt_resume) return "retomada do APT";
  for (int i = 0; i < 5; i++) if (o == n->hid_ev[i]) { snprintf(buf, cap, "evento %d do HID", i); return buf; }
  for (int i = 0; i < 4; i++) if (o == n->dsp_pipe_ev[i]) { snprintf(buf, cap, "interrupcao %d do DSP", i); return buf; }
  return NULL;
}

static void threads_report(const N3DS *n) {
  static const char *const TSN[] = {"pronta", "espera", "dorme", "arbitra", "morta"};
  static const char *const KTN[] = {"?", "thread", "mutex", "semaforo", "evento", "timer", "sessao", "shmem", "arbitro", "processo", "porta", "reslimit"};
  for (int i = 0; i < MAX_THREADS; i++) {
    const Thread *t = &n->thread[i];
    if (!t->used || t->state == TS_DEAD) continue;
    fprintf(stderr, "[threads] t%d prio %d nucleo %d %s pc=%08X lr=%08X", t->id, t->prio, t->core, TSN[t->state], cpu_pc(&t->cpu), t->cpu.r[14]);
    if (t->state == TS_ARB) fprintf(stderr, " | arbitra %08X", t->arb_addr);
    if (t->state == TS_READY) { fprintf(stderr, " | sp=%08X", t->cpu.r[13]); for (int k = 0; k <= 12; k++) fprintf(stderr, " r%d=%08X", k, t->cpu.r[k]); }
    if (t->state == TS_WAIT) for (int k = 0; k < t->nwait; k++) {
      const KObj *o = t->wait[k];
      char tmp[40];
      const char *dono = o ? obj_do_motor(n, o, tmp, sizeof tmp) : NULL;
      if (o) fprintf(stderr, " | espera %s \'%s\'%s%s (%s)", KTN[o->type < 12 ? o->type : 0], o->name, dono ? " = " : "", dono ? dono : "", o->signaled ? "sinalizado" : "nao sinalizado");
    }
    if ((t->state == TS_WAIT || t->state == TS_SLEEP) && t->wake_at != ~(uint64_t)0) fprintf(stderr, " | acorda em %llu ticks", (unsigned long long)(t->wake_at > n->now ? t->wake_at - n->now : 0));
    fputc('\n', stderr);
  }
}

static uint64_t sdl_clock_ns(void) {
  uint64_t c = SDL_GetPerformanceCounter(), f = SDL_GetPerformanceFrequency();
  return (c / f) * 1000000000ull + (c % f) * 1000000000ull / f;
}

static int cmp_double(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

static double percentil(const double *ord, int nf, double p) { int k = (int)(p / 100.0 * nf + 0.999999) - 1; return ord[k < 0 ? 0 : k >= nf ? nf - 1 : k]; }

/* O resumo de --tempos: o tempo de cada quadro (média, mediana, p95, p99 e máximo), para onde ele vai (comandos GX = GPU, DSP e o resto = CPU e serviços), a média por faixa de 500 quadros
 * e o que o jogo ainda segura no fim (handles, threads e páginas da FCRAM), para ver se algo cresce com o tempo. */
static int tempos_from; /* PN_TEMPOS_FROM: o quadro em que os contadores de GPU por comando recomeçam (para medir só uma cena) */
static void tempos_report(const N3DS *n, const double *tf, const double *tg, const double *tdsp, int nf) {
  if (nf <= tempos_from) tempos_from = 0;
  if (nf <= 0) return;
  double *ord = malloc((size_t)nf * sizeof *ord), sum = 0, gsum = 0, dsum = 0;
  if (!ord) return;
  for (int i = 0; i < nf; i++) { ord[i] = tf[i]; sum += tf[i]; gsum += tg[i]; dsum += tdsp[i]; }
  qsort(ord, (size_t)nf, sizeof *ord, cmp_double);
  fprintf(stderr, "[tempos] %d quadros em %.1f s: media %.1f ms (%.1f quadros/s), mediana %.1f, p95 %.1f, p99 %.1f, maximo %.1f\n", nf, sum / 1000.0, sum / nf, 1000.0 * nf / sum,
          percentil(ord, nf, 50), percentil(ord, nf, 95), percentil(ord, nf, 99), ord[nf - 1]);
  fprintf(stderr, "[tempos] quadros mais lentos:");
  double teto = 1e30;
  for (int k = 0; k < 6 && k < nf; k++) { /* os picos: um só quadro muito longo esvazia a fila de som, e a média não mostra */
    int m = -1;
    for (int i = 0; i < nf; i++) if (tf[i] < teto && (m < 0 || tf[i] > tf[m])) m = i;
    if (m < 0) break;
    teto = tf[m];
    fprintf(stderr, "%s %d (%.0f ms, GPU %.0f)", k ? "," : "", m + 1, tf[m], tg[m]);
  }
  fputc('\n', stderr);
  fprintf(stderr, "[tempos] onde vai o tempo: CPU e servicos %.0f%%, GPU (comandos GX) %.0f%%, DSP %.0f%%\n", 100.0 * (sum - gsum - dsum) / sum, 100.0 * gsum / sum, 100.0 * dsum / sum);
  fprintf(stderr, "[tempos] GPU por comando (ms por quadro): listas %.1f, preenchimentos %.1f, transferencias de exibicao %.1f, copias de textura %.1f, DMA %.1f; %.0f desenhos e %.0f mil fragmentos por quadro (%.0f ns de parede por fragmento)\n",
          n->prof_gx_ns[1] / 1e6 / (nf - tempos_from), n->prof_gx_ns[2] / 1e6 / (nf - tempos_from), n->prof_gx_ns[3] / 1e6 / (nf - tempos_from), n->prof_gx_ns[4] / 1e6 / (nf - tempos_from), n->prof_gx_ns[0] / 1e6 / (nf - tempos_from),
          (double)pica_stat(n, 1) / (nf - tempos_from), (double)pica_stat(n, 0) / (nf - tempos_from) / 1000.0, pica_stat(n, 0) ? (double)n->prof_gx_ns[1] / (double)pica_stat(n, 0) : 0.0);
  fprintf(stderr, "[tempos] dentro dos desenhos (ms por quadro): preparo de texturas e luz %.1f, vertices e montagem %.1f, rasterizacao %.1f (soma das faixas %.1f, a mais lenta de cada desenho %.1f)\n", n->prof_pica_ns[0] / 1e6 / (nf - tempos_from), n->prof_pica_ns[1] / 1e6 / (nf - tempos_from), n->prof_pica_ns[2] / 1e6 / (nf - tempos_from), n->prof_pica_ns[3] / 1e6 / (nf - tempos_from), n->prof_pica_ns[4] / 1e6 / (nf - tempos_from));
  for (int a = 0; a < nf; a += 500) {
    int b = a + 500 < nf ? a + 500 : nf;
    double s = 0, g = 0, d = 0;
    for (int i = a; i < b; i++) { s += tf[i]; g += tg[i]; d += tdsp[i]; }
    fprintf(stderr, "[tempos] quadros %d a %d: %.1f ms por quadro (GPU %.0f%%, DSP %.0f%%)\n", a + 1, b, s / (b - a), 100.0 * g / s, 100.0 * d / s);
  }
  int hs = 0, ts = 0, mortas = 0;
  for (int i = 0; i < MAX_HANDLES; i++) hs += n->handles[i] != NULL;
  for (int i = 0; i < MAX_THREADS; i++) { ts += n->thread[i].used && n->thread[i].state != TS_DEAD; mortas += n->thread[i].used && n->thread[i].state == TS_DEAD; }
  uint32_t livres = fcram_free_pages(n), total = n->app_region_size / PAGE_SIZE;
  fprintf(stderr, "[recursos] handles vivos %d, threads vivas %d (e %d mortas ainda na tabela: a vaga so e reciclada quando falta), FCRAM da aplicacao: %u de %u paginas em uso (%.1f MiB)\n", hs, ts, mortas, total - livres, total, (double)(total - livres) * PAGE_SIZE / 1048576.0);
  free(ord);
}

/* PN_REMOTO=pasta: o jogo sem janela fica parado à espera de comandos, para avançar numa cena vendo o resultado de cada passo. Quem controla grava PASTA/cmd (de preferência com outro nome
 * e renomeando) e espera PASTA/feito, que traz o número do quadro. Um comando por linha:
 *   r N               roda N quadros sem apertar nada
 *   b A[+B] D [N]     segura os botões por D quadros e roda mais N soltos
 *   m A P N           aperta o botão por 6 quadros a cada P, durante N quadros
 *   c X Y D [N]       inclina o círculo analógico (-156 a 156) por D quadros
 *   t X Y D [N]       toca na tela de baixo
 *   s ARQ.ppm         grava as duas telas
 *   d LO HI ARQ       grava a memória do jogo de LO a HI (hexadecimal)
 *   i                 mostra o que cada thread faz ou espera e os serviços sem implementação
 *   g 0|1             liga ou desliga o rastro dos serviços (e dos desenhos)
 *   q                 termina */
/* tira o som pronto da fila do motor e, com uma gravação aberta, guarda (o que passa do limite se perde) */
static void wav_pull(N3DS *n) {
  int16_t tmp[2 * 2048];
  int k;
  if (!wav_buf) return;
  while ((k = n3ds_take_audio(n, tmp, 2048)) > 0) if (wav_n + k < WAV_MAX) { memcpy(wav_buf + 2 * wav_n, tmp, (size_t)k * 4); wav_n += k; }
}

/* PN_RITMO=1: o modo remoto anda no tempo real, como a janela, e mede o que a pessoa sentiria: "v" escreve e zera a conta */
static struct { int on; uint64_t due, t0, wait, worst, worst_wait, run; int n, worst_at, late, heavy, hist[64]; } g_real;
static uint64_t real_us(void) { return SDL_GetPerformanceCounter() * 1000000ull / SDL_GetPerformanceFrequency(); }
static void real_report(void) {
  double s = (double)(real_us() - g_real.t0) / 1e6;
  int p99 = 0, sum = 0;
  while (p99 < 63 && (sum += g_real.hist[p99]) < g_real.n - g_real.n / 100) p99++;
  if (g_real.n) fprintf(stderr, "[ritmo] %d quadros em %.1f s: %.2f q/s; espera pelo outro %.2f ms por quadro; 99 em 100 quadros em ate %d ms, o pior %.0f ms (o %d, com %.0f ms de espera); %d acima de 33 ms; emulacao %.1f ms, em %d quadros mais que um quadro\n", g_real.n, s, g_real.n / s, (double)g_real.wait / 1000 / g_real.n, p99 + 1, (double)g_real.worst / 1000, g_real.worst_at, (double)g_real.worst_wait / 1000, g_real.late, (double)g_real.run / 1000 / g_real.n, g_real.heavy);
  fflush(stderr);
  int on = g_real.on;
  memset(&g_real, 0, sizeof g_real);
  g_real.on = on;
}
static void real_pace(uint64_t begin, uint64_t ready) { /* begin: o quadro anterior acabou; ready: o outro já não segura este */
  uint64_t now = real_us(), step = 16713; /* 59,83 quadros por segundo */
  static uint64_t last;
  if (!g_real.t0) { g_real.t0 = begin; g_real.due = now; last = begin; }
  if (begin - last > 4000) { g_real.t0 += begin - last; last = begin; g_real.due = now; } /* entre dois comandos ninguém joga */
  g_real.wait += ready - begin; g_real.run += now - ready;
  g_real.due += step;
  if (g_real.due + 3 * step < now) g_real.due = now; /* como na janela, um atraso curto se recupera nos quadros seguintes (a fila de som tem uns 3) */
  g_real.heavy += now - ready > step;
#ifndef _WIN32 /* sem janela, o Windows 11 não dá o relógio de 1 ms: ali a espera é ativa */
  while (now + 2500 < g_real.due) { SDL_Delay(1); now = real_us(); }
#endif
  while (now < g_real.due) now = real_us();
  uint64_t d = now - last;
  last = now; g_real.n++;
  if (d > g_real.worst) { g_real.worst = d; g_real.worst_at = g_real.n; g_real.worst_wait = ready - begin; }
  g_real.late += d > 33000;
  g_real.hist[d / 1000 > 63 ? 63 : d / 1000]++;
}

static void remote_frame(N3DS *n, uint32_t keys, int cx, int cy, bool td, int tx, int ty) {
  int16_t fora[4096];
  uint64_t begin = g_real.on ? real_us() : 0;
  n3ds_set_input(n, keys, (int16_t)cx, (int16_t)cy, td, tx, ty);
  link_hold(n, 20000);
  for (int ms = 0; ms < 20000 && !g_real.on && n3ds_net_near(n, false); ms++) { SDL_Delay(1); uds_tick(n); if (ms % 2000 == 1999) { fprintf(stderr, "[remoto] espera um vizinho ha %d passos\n", ms); air_debug(n3ds_air(n)); fflush(stderr); } }
  uint64_t ready = g_real.on ? real_us() : 0;
  if (!run_frame(n, NULL)) exit(1);
  if (g_real.on) real_pace(begin, ready);
  wav_pull(n);
  while (n3ds_take_audio(n, fora, 2048) > 0) {}
}

/* As fotos que o jogo grava no cartão SD (o QR Code de uma Secret Base, as fotos de Alola) viram arquivos numa pasta ao lado do save. Devolve true e o caminho se saiu uma. */
static bool export_photo(N3DS *n, char *path, size_t cap) {
  const char *name;
  size_t size;
  const uint8_t *d = fsstore_photo(n, &name, &size);
  if (!d || !n->save_path[0]) return false;
  char dir[600];
  snprintf(dir, sizeof dir, "%s", n->save_path);
  char *dot = strrchr(dir, '.');
  if (dot && !strpbrk(dot, "/\\")) *dot = 0;
  size_t l = strlen(dir);
  snprintf(dir + l, sizeof dir - l, "-photos");
#ifdef _WIN32
  mkdir(dir);
#else
  mkdir(dir, 0777);
#endif
  const char *ext = strrchr(name, '.');
  if (!ext) ext = name + strlen(name);
  for (int k = 1; k < 1000; k++) { /* o jogo recomeça a numeração num save novo: nada que já está na pasta é trocado */
    if (k == 1) snprintf(path, cap, "%s/%s", dir, name);
    else snprintf(path, cap, "%s/%.*s (%d)%s", dir, (int)(ext - name), name, k, ext);
    if (access(path, F_OK) == 0) continue;
    FILE *f = fopen(path, "wb");
    bool ok = f && fwrite(d, 1, size, f) == size;
    if (f) ok = fclose(f) == 0 && ok;
    if (!ok) fprintf(stderr, "a foto do jogo nao pode ser gravada em %s\n", path);
    return ok;
  }
  return false;
}

static void circle_pad(Buttons kb_and_pad, int16_t *cx, int16_t *cy);

static bool show_picture(N3DS *n, const char *path) {
  int w, h;
  if (!strcmp(path, "0")) return n3ds_cam_picture(n, NULL, 0, 0);
  uint32_t *p = picture_load(path, &w, &h);
  bool ok = p && n3ds_cam_picture(n, p, w, h);
  free(p);
  if (!ok) fprintf(stderr, "a imagem nao pode ser lida: %s\n", path);
  return ok;
}

static int remote_loop(N3DS *n, const char *dir) {
  char cmd[600], done[600], line[600];
  g_remote = true;
  g_real.on = getenv("PN_RITMO") != NULL;
  snprintf(cmd, sizeof cmd, "%s/cmd", dir); snprintf(done, sizeof done, "%s/feito", dir);
  for (bool quit = false; !quit && !n->exited;) {
    FILE *f = fopen(cmd, "r");
    if (!f) { n3ds_net_paused(n, true); uds_tick(n); SDL_Delay(5); continue; }
    n3ds_net_paused(n, false); n3ds_net_near(n, true);
    while (!quit && fgets(line, sizeof line, f)) {
      char a[400] = "", path[400] = "";
      int v[4] = {0, 0, 0, 0};
      unsigned lo, hi;
      line[strcspn(line, "\r\n")] = 0;
      if (line[0] == 'q') quit = true;
      else if (!strcmp(line, "v")) real_report();
      else if (sscanf(line, "corta %u", &lo) == 1) { fprintf(stderr, "[ritmo] sem rede por %u ms\n", lo); air_lan_cut((int)lo); }
      else if (!strcmp(line, "i")) { threads_report(n); svc_miss_report(n, stderr); dsp_report(n, stderr); }
      else if (sscanf(line, "a %399[^\n]", path) == 1) { /* som: "a ARQUIVO" começa a gravar, "a 0" fecha o arquivo */
        static char wav_name[400];
        if (strcmp(path, "0")) { snprintf(wav_name, sizeof wav_name, "%s", path); wav_path = wav_name; wav_n = 0; if (!wav_buf) wav_buf = malloc((size_t)WAV_MAX * 4); }
        else { wav_write(); free(wav_buf); wav_buf = NULL; }
      }
      else if (sscanf(line, "g %d", &v[0]) == 1) { n->trace_services = v[0] == 1; n->trace_net = v[0] == 2; } /* 2 = só a rede local */
      else if (sscanf(line, "r %d", &v[0]) == 1) for (int i = 0; i < v[0]; i++) remote_frame(n, 0, 0, 0, false, 0, 0);
      else if (sscanf(line, "b %399s %d %d", a, &v[0], &v[1]) >= 2) {
        uint32_t k = 0;
        for (char *t = strtok(a, "+"); t; t = strtok(NULL, "+")) k |= button_by_name(t);
        for (int i = 0; i < v[0] + v[1]; i++) remote_frame(n, i < v[0] ? k : 0, 0, 0, false, 0, 0);
      } else if (sscanf(line, "m %399s %d %d", a, &v[0], &v[1]) == 3 && v[0] > 0) for (int i = 0; i < v[1]; i++) remote_frame(n, i % v[0] < 6 ? button_by_name(a) : 0, 0, 0, false, 0, 0);
      else if (sscanf(line, "c %d %d %d %d", &v[0], &v[1], &v[2], &v[3]) >= 3) for (int i = 0; i < v[2] + v[3]; i++) remote_frame(n, 0, i < v[2] ? v[0] : 0, i < v[2] ? v[1] : 0, false, 0, 0);
      else if (sscanf(line, "t %d %d %d %d", &v[0], &v[1], &v[2], &v[3]) >= 3) for (int i = 0; i < v[2] + v[3]; i++) remote_frame(n, 0, 0, 0, i < v[2], v[0], v[1]);
      else if (sscanf(line, "p %399[^\n]", path) == 1) show_picture(n, path); /* a imagem na frente da câmera; "p 0" a tira */
      else if (sscanf(line, "s %399[^\n]", path) == 1) { write_ppm(n, path); if (hl_hires) write_hires(n, path); }
      else if (sscanf(line, "d %x %x %399[^\n]", &lo, &hi, path) == 3) {
        FILE *o = fopen(path, "wb");
        for (uint32_t x = lo; o && x < hi; x += 4) { uint32_t w = sys_rd32(n, x); fwrite(&w, 4, 1, o); }
        if (o) fclose(o);
      } else if (line[0]) fprintf(stderr, "[remoto] comando desconhecido: %s\n", line);
    }
    fclose(f);
    remove(cmd);
    char photo[700];
    while (export_photo(n, photo, sizeof photo)) fprintf(stderr, "[remoto] foto: %s\n", photo);
    if ((f = fopen(done, "w"))) { fprintf(f, "%llu%s%s\n", (unsigned long long)n->frames, n->exited ? " saiu" : "", n->warn[0] ? " aviso" : ""); fclose(f); }
  }
  svc_miss_report(n, stderr);
  if (n->warn[0]) fprintf(stderr, "%s\n", n->warn);
  return 0;
}

static int headless(N3DS *n, int frames, Press *p, int np, Touch *t, int nt, Shot *s, int ns, Script *sc, const char *fail_shot) {
  if (hl_hires) {
    if (SDL_Init(SDL_INIT_VIDEO) || !hires_start(n)) { fprintf(stderr, "[hires] %s\n", hires_reason()[0] ? hires_reason() : SDL_GetError()); return 1; }
    hires_config(hl_hires, hl_smooth, 1);
  }
  if (getenv("PN_REMOTO")) return remote_loop(n, getenv("PN_REMOTO"));
  Buttons keys = 0;
  RotSource rs = {script_rd32, script_screen, script_shot, n};
  int sstate = ROT_RUNNING;
  if (wav_path) wav_buf = malloc((size_t)WAV_MAX * 4);
  double *tf = NULL, *tg = NULL, *tdsp = NULL;
  int nf = 0;
  if (tempos && frames > 0) {
    tf = calloc((size_t)frames, sizeof *tf); tg = calloc((size_t)frames, sizeof *tg); tdsp = calloc((size_t)frames, sizeof *tdsp);
    if (!tf || !tg || !tdsp) { free(tf); free(tg); free(tdsp); tf = NULL; }
    else n->clock_ns = sdl_clock_ns;
  }
  tempos_from = getenv("PN_TEMPOS_FROM") ? atoi(getenv("PN_TEMPOS_FROM")) : 0;
  unsigned gpu_from = getenv("PN_GPU_FROM") ? (unsigned)atoi(getenv("PN_GPU_FROM")) : 0, gpu_to = getenv("PN_GPU_TO") ? (unsigned)atoi(getenv("PN_GPU_TO")) : 0; /* PN_GPU_FROM/PN_GPU_TO: o rastro de cada registrador da GPU só nesta janela de quadros */
  for (int f = 0; f < frames && !n->exited; f++) {
    if (f == restart_at) { ClockCfg c = {g_clock_cli, g_clock_cli ? clock_offset_for(g_clock_cli_target, (int64_t)time(NULL)) : 0}; if (!restart_machine(n, &c)) return 1; keys = 0; }
    if (gpu_to) n->trace_gpu = (unsigned)f >= gpu_from && (unsigned)f < gpu_to;
    if (tempos_from && f == tempos_from) { memset(n->prof_gx_ns, 0, sizeof n->prof_gx_ns); memset(n->prof_pica_ns, 0, sizeof n->prof_pica_ns); pica_stat_reset(n); }
    for (int i = 0; i < np; i++) {
      if (f == p[i].frame) keys |= p[i].mask;
      if (f == p[i].frame + p[i].hold) keys &= (Buttons)~p[i].mask;
    }
    bool td = false;
    int tx = 0, ty = 0;
    for (int i = 0; i < nt; i++) if (f >= t[i].frame && f < t[i].frame + t[i].hold) { td = true; tx = t[i].x; ty = t[i].y; }
    RotInput in = {0};
    if (sc) {
      sstate = script_tick(sc, &rs, &in); /* olha o estado depois do quadro anterior e decide a entrada deste */
      if (sstate != ROT_RUNNING) break;
    }
    int16_t cx, cy;
    circle_pad(keys | (Buttons)in.keys, &cx, &cy);
    n3ds_set_input(n, (uint32_t)keys | in.keys, cx, cy, td || in.touch, in.touch ? in.x : tx, in.touch ? in.y : ty);
    link_hold(n, 20000);
    uint64_t c0 = tf ? sdl_clock_ns() : 0, g0 = n->prof_gpu_ns, d0 = n->prof_dsp_ns;
    if (!run_frame(n, NULL)) exit(1);
    if (tf) { tf[f] = (double)(sdl_clock_ns() - c0) / 1e6; tg[f] = (double)(n->prof_gpu_ns - g0) / 1e6; tdsp[f] = (double)(n->prof_dsp_ns - d0) / 1e6; nf = f + 1; }
    wav_pull(n);
    if (hl_hires && hl_extra) hires_extra(n, true);
    for (int i = 0; i < ns; i++) if (f == s[i].frame) { write_ppm(n, s[i].path); if (hl_hires) write_hires(n, s[i].path); }
  }
  hires_report(stderr);
  hires_stop(n);
  wav_write();
  if (tf) tempos_report(n, tf, tg, tdsp, nf);
  if (threads_dump) threads_report(n);
  if (getenv("PN_WATCH")) { extern void mem_watch_apply(N3DS *n); mem_watch_apply(n); } /* a última comparação das faixas vigiadas, para ver o que mudou no quadro da falha */
  if (getenv("PN_DUMP")) { /* diagnóstico: grava a memória do jogo de 0x100000 a 0x900000, ou da faixa de PN_DUMP_RANGE (código, módulos e dados; o que não está mapeado vai zerado) para desmontar depois de uma falha */
    FILE *df = fopen(getenv("PN_DUMP"), "wb");
    unsigned lo = 0x100000, hi = 0x900000;
    if (getenv("PN_DUMP_RANGE")) sscanf(getenv("PN_DUMP_RANGE"), "%x-%x", &lo, &hi); /* PN_DUMP_RANGE="lo-hi" (hexadecimal, múltiplos de 0x1000) troca a faixa */
    if (df) {
      static uint8_t pg[4096];
      for (uint32_t a = lo; a < hi; a += 4096) { if (!sys_read(n, a, pg, 4096)) memset(pg, 0, sizeof pg); fwrite(pg, 1, sizeof pg, df); }
      fclose(df);
    }
  }
  free(tf); free(tg); free(tdsp);
  fprintf(stderr, "ran %llu frames, pc=%08X exited=%d\n", (unsigned long long)n->frames, n->thread[0].used ? n->thread[0].cpu.r[15] : 0, n->exited ? 1 : 0);
  svc_miss_report(n, stderr);
  if (getenv("PN_DSPSTAT")) dsp_report(n, stderr);
  int rc = 0;
  if (sc) {
    script_report(sc, stdout);
    if (sstate != ROT_DONE) {
      rc = 1;
      if (fail_shot && sstate == ROT_FAILED) write_ppm(n, fail_shot); /* a tela onde o passo travou */
    }
  }
  if (n->warn[0]) { fprintf(stderr, "%s\n", n->warn); rc = 1; }
  return rc;
}

/* O toque é o botão esquerdo do mouse sobre a tela de baixo; enquanto apertado, acompanha o mouse (preso à borda se ele sair da tela). */
/* O botão direito prende a caneta onde ela tocou, e outro clique a solta: o Quick Link da geração 7 pede o toque nas duas janelas ao mesmo tempo, e há um mouse só. */
typedef struct { bool down, held; int x, y; } Pen;

static void pen_event(Pen *p, const SDL_Event *e, const Rect *bot, double sx, double sy) {
  if (e->type == SDL_MOUSEBUTTONDOWN && (e->button.button == SDL_BUTTON_LEFT || e->button.button == SDL_BUTTON_RIGHT)) {
    int x, y;
    bool right = e->button.button == SDL_BUTTON_RIGHT;
    if (!layout_touch(bot, (int)(e->button.x * sx), (int)(e->button.y * sy), false, &x, &y)) return;
    if (right && p->held) { p->down = p->held = false; return; }
    p->down = true; p->held = right; p->x = x; p->y = y;
  } else if (e->type == SDL_MOUSEMOTION && p->down && !p->held) {
    layout_touch(bot, (int)(e->motion.x * sx), (int)(e->motion.y * sy), true, &p->x, &p->y);
  } else if (e->type == SDL_MOUSEBUTTONUP && e->button.button == SDL_BUTTON_LEFT && !p->held) {
    p->down = false;
  }
}

/* Desenha as duas telas onde layout.c pôs: r->top recebe a tela de cima do aparelho e r->bot a de baixo (a de toque), em qualquer disposição e com a troca. */
typedef struct { SDL_Texture *tex; int w, h; uint32_t *px; bool full; } HrTex;
static HrTex g_hr[2];

/* a tela `k` pelo desenho em alta resolução, já do tamanho em que vai aparecer; false = usar a imagem do aparelho */
static bool draw_hires(View *v, N3DS *n, int k, const Rect *d, FilterMode filter) {
  HrTex *t = &g_hr[k];
  int nw = k ? BOTTOM_W : TOP_W, s = hires_scale(), w = d->w, h = d->h;
  if (s < 1) return false;
  if (nw * s < w) { w = nw * s; h = SCREEN_H * s; } /* menos resolução que a janela: a imagem inteira, ampliada com o filtro do jogador */
  if (t->w != w || t->h != h) {
    if (t->tex) SDL_DestroyTexture(t->tex);
    free(t->px);
    t->px = malloc((size_t)w * (size_t)h * 4);
    t->tex = SDL_CreateTexture(v->ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    t->w = t->tex && t->px ? w : 0; t->h = h; t->full = false;
    if (!t->w) return false;
  }
  int got = hires_screen(n, k, w, h, t->px, !t->full);
  if (!got) { t->full = false; return false; } /* depois de uma tela do aparelho, a imagem guardada é de outra cena */
  hires_done();
  if (got == 1) SDL_UpdateTexture(t->tex, NULL, t->px, w * 4);
  t->full = true;
  SDL_Rect sr = {0, 0, w, h}, dr = {d->x, d->y, d->w, d->h};
  if (w == d->w) SDL_RenderCopy(v->ren, t->tex, &sr, &dr); else view_draw(v, k, t->tex, &sr, &dr, filter);
  return true;
}

static void draw_screens(View *v, SDL_Texture *tex, N3DS *n, const Settings *s, const ScreenRects *r) {
  static uint32_t frame[TOP_W * 2 * SCREEN_H];
  bool hr = !(s->resolution == 1 && !s->smooth_edges && !s->extra_frame);
  if (!hr) n->hr = NULL; else if (!n->hr && hires_scale()) hires_attach(n);
  hires_config(s->resolution, s->smooth_edges, fmax((double)r->top.w / TOP_W, (double)r->bot.w / BOTTOM_W));
  hires_done();
  SDL_SetRenderDrawColor(v->ren, 0, 0, 0, 255);
  SDL_RenderClear(v->ren);
  bool a = hr && draw_hires(v, n, 0, &r->top, s->filter), b = hr && draw_hires(v, n, 1, &r->bot, s->filter);
  hires_done();
  if (a && b) return;
  compose(n, frame);
  SDL_UpdateTexture(tex, NULL, frame, TOP_W * 4);
  SDL_Rect st = {0, 0, TOP_W, SCREEN_H}, sb = {40, SCREEN_H, BOTTOM_W, SCREEN_H};
  SDL_Rect dt = {r->top.x, r->top.y, r->top.w, r->top.h}, db = {r->bot.x, r->bot.y, r->bot.w, r->bot.h};
  if (!a) view_draw(v, 0, tex, &st, &dt, s->filter);
  if (!b) view_draw(v, 1, tex, &sb, &db, s->filter);
}

static int auto_scale(int layout, bool swap) {
  SDL_Rect r;
  if (SDL_GetDisplayUsableBounds(0, &r) != 0) return 1;
  int lw, lh;
  layout_logical(layout, swap, &lw, &lh);
  int s = (r.w - 40) / lw < (r.h - 90) / lh ? (r.w - 40) / lw : (r.h - 90) / lh;
  return s < 1 ? 1 : s > 4 ? 4 : s;
}

static void apply_size(SDL_Window *win, const Settings *cfg) {
  int layout = cfg->layout, scale = auto_scale(cfg->layout, cfg->swap);
  bool swap = cfg->swap;
  int lw, lh, mw, mh;
  layout_logical(layout, swap, &lw, &lh);
  layout_min_window(layout, swap, &mw, &mh);
  SDL_SetWindowMinimumSize(win, mw, mh);
  if (SDL_GetWindowFlags(win) & SDL_WINDOW_MAXIMIZED) return; /* maximizada, continua assim: a imagem é que se ajusta */
  if (!window_refit(win, cfg, lw, lh, mw, mh)) SDL_SetWindowSize(win, lw * scale, lh * scale);
}

/* o círculo analógico: o primeiro controle com o analógico esquerdo fora da zona morta; as quatro teclas de inclinação somam por cima */
static void circle_pad(Buttons kb_and_pad, int16_t *cx, int16_t *cy) {
  int x = 0, y = 0;
  for (int i = 0; i < MAX_PADS; i++) {
    SDL_GameController *c = pad_at(i);
    if (!c) continue;
    int ax = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), ay = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
    if (abs(ax) > 4000 || abs(ay) > 4000) { x = ax * 156 / 32767; y = -ay * 156 / 32767; break; }
  }
  if (kb_and_pad & KEY_CPAD_RIGHT) x = 156;
  if (kb_and_pad & KEY_CPAD_LEFT) x = -156;
  if (kb_and_pad & KEY_CPAD_UP) y = 156;
  if (kb_and_pad & KEY_CPAD_DOWN) y = -156;
  if (x > 156) x = 156;
  if (x < -156) x = -156;
  if (y > 156) y = 156;
  if (y < -156) y = -156;
  *cx = (int16_t)x; *cy = (int16_t)y;
}

/* no meio do quadro: a janela arrastada acompanha o mouse, a não ser que isso custe o som */
static Pace *g_pace;
static void breathe(void) { if (!pace_resize_short(g_pace)) pump_tick(); }

/* com o quadro extra, a imagem pronta que espera a hora dela enquanto o quadro seguinte já roda (pace_present_later) */
static SDL_Renderer *g_ren;
static void present(double spd) {
  SDL_Window *w = SDL_GL_GetCurrentWindow(); /* no meio de um desenho, o contexto em uso pode ser o da alta resolução */
  SDL_GLContext c = SDL_GL_GetCurrentContext();
  pace_present_wait(g_pace, spd); /* a atualização do monitor em que ele entra */
  SDL_RenderPresent(g_ren);
  if (c && SDL_GL_GetCurrentContext() != c) SDL_GL_MakeCurrent(w, c);
}
static void present_due(void) { if (pace_later_due(g_pace)) present(1.0); }

static int64_t wall_ms(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

/* A imagem que o jogador põe na frente da câmera do console: arrastada para a janela, ou colada com Ctrl+V. */
static struct { Uint32 until; const char *en, *pt; bool was_on; } g_cam;
static void cam_say(const char *en, const char *pt, Uint32 ms) { g_cam.en = en; g_cam.pt = pt; g_cam.until = SDL_GetTicks() + ms; }
static void cam_show(N3DS *n, uint32_t *p, int w, int h) { /* fica com p */
  bool ok = p && n3ds_cam_picture(n, p, w, h);
  free(p);
  if (ok) cam_say("Image in front of the camera", "Imagem na frente da câmera", 3000);
  else cam_say("This is not a PNG, JPEG or BMP image", "Isto não é uma imagem PNG, JPEG ou BMP", 4000);
}
static void cam_paste(N3DS *n) {
  int w = 0, h = 0;
  uint32_t *p = picture_clipboard(&w, &h);
  char *text = p ? NULL : SDL_GetClipboardText(); /* o caminho de um arquivo, com ou sem file:// */
  if (text && *text) { text[strcspn(text, "\r\n")] = 0; p = picture_load(strncmp(text, "file://", 7) ? text : text + 7, &w, &h); }
  SDL_free(text);
  cam_show(n, p, w, h);
}
static void cam_overlay(SDL_Renderer *ren, const Menu *menu, N3DS *n, int w, int h, int lang) {
  bool on = n3ds_cam_on(n);
  if (on && !g_cam.was_on && !n3ds_cam_has(n)) cam_say("Camera: drop an image on this window, or copy it and press Ctrl+V", "Câmera: arraste uma imagem para esta janela, ou copie e aperte Ctrl+V", 8000);
  g_cam.was_on = on;
  static char said[2][160];
  char path[700];
  if (export_photo(n, path, sizeof path)) {
    const char *base = strrchr(path, '/'), *dir = base;
    while (dir > path && dir[-1] != '/' && dir[-1] != '\\') dir--;
    snprintf(said[0], sizeof said[0], "Photo saved next to the save: %.100s", dir);
    snprintf(said[1], sizeof said[1], "Foto salva ao lado do save: %.100s", dir);
    cam_say(said[0], said[1], 7000);
  }
  if (g_cam.until && SDL_GetTicks() < g_cam.until) hud_draw(ren, menu, TR(lang, g_cam.en, g_cam.pt), w, h);
}

/* Título da janela com o estado da conexão e um aviso de 3 s no canto quando outra janela aparece ou some. */
static void link_overlay(SDL_Window *win, SDL_Renderer *ren, const Menu *menu, bool menu_ok, N3DS *n, int w, int h, int lang) {
  static char last_title[200], notice[96];
  static Uint32 until, seen[AIR_SEATS];
  static char who[AIR_SEATS][48];
  Air *a = n3ds_air(n);
  char title[200], names[120] = "";
  bool waiting = false;
  int count = air_count(a);
  for (int k = 0; k < AIR_SEATS; k++) {
    uint32_t s = air_session(a, k);
    int prof = 1;
    const char *nm = air_name(a, k, &prof);
    if (s) {
      char one[48];
      snprintf(one, sizeof one, prof > 1 ? "%s (%d)" : "%s", nm, prof);
      size_t at = strlen(names);
      snprintf(names + at, sizeof names - at, "%s%s", at ? ", " : "", one);
      if (s != seen[k]) { snprintf(who[k], sizeof who[k], "%s", one); snprintf(notice, sizeof notice, TR(lang, "%s is in range", "%s está por perto"), one); until = SDL_GetTicks() + 3000; }
      waiting |= air_paused(a, k);
    } else if (seen[k]) { snprintf(notice, sizeof notice, TR(lang, "%s left", "%s saiu"), who[k]); until = SDL_GetTicks() + 3000; }
    seen[k] = s;
  }
  static Uint32 odd;
  int bad = air_trouble(a);
  if (bad != AIR_ODD) odd = SDL_GetTicks();
  char meter[40] = "";
#ifdef LAN_PROTO
  static Uint32 t0, shown; static int fps; /* o que o título mostra durante o teste: os quadros do jogo por segundo */
  static uint64_t f0;
  if (SDL_GetTicks() - t0 >= 1000) { fps = (int)((n->frames - f0) * 1000 / (SDL_GetTicks() - t0)); if (count && fps < 58 && t0) { fprintf(stderr, "rede: %d quadros/s\n", fps); shown++; } t0 = SDL_GetTicks(); f0 = n->frames; }
  if (count) snprintf(meter, sizeof meter, TR(lang, " | %d fps", " | %d q/s"), fps);
#endif
  if (bad == AIR_ODD) snprintf(title, sizeof title, "%s - %s", window_title(), TR(lang, "there is a game from another version on the network", "há um jogo de outra versão na rede"));
  else if (bad == AIR_DOWN) snprintf(title, sizeof title, "%s - %s", window_title(), TR(lang, "connection lost, trying again", "a conexão caiu, tentando de novo"));
  else if (a && air_seat(a) < 0 && (!air_is_lan(a) || n->frames > 600)) snprintf(title, sizeof title, "%s - %s", window_title(), TR(lang, "four games are already connected", "já há quatro jogos conectados"));
  else if (count) snprintf(title, sizeof title, TR(lang, "%s - in range of %s%s", "%s - perto de %s%s"), window_title(), names, meter);
  else if (a) snprintf(title, sizeof title, "%s - %s", window_title(), air_is_lan(a) ? TR(lang, "looking for games on the network", "procurando jogos na rede") : TR(lang, "waiting for another game", "aguardando outro jogo"));
  else snprintf(title, sizeof title, "%s", window_title());
  if (strcmp(title, last_title)) { snprintf(last_title, sizeof last_title, "%s", title); SDL_SetWindowTitle(win, title); }
  if (!menu_ok) return;
  if (bad == AIR_DOWN) hud_draw(ren, menu, TR(lang, "Connection lost, trying again", "A conexão caiu, tentando de novo"), w, h);
  else if (bad == AIR_ODD && SDL_GetTicks() - odd < 8000) hud_draw(ren, menu, TR(lang, "The other game is from another version: update both", "O outro jogo é de outra versão: atualize os dois"), w, h);
  else if (waiting && n3ds_net_peers(n) && n3ds_net_wait(n, true)) hud_draw(ren, menu, TR(lang, "Waiting for the other game (menu open)", "Aguardando o outro jogo (menu aberto)"), w, h);
  else if (SDL_GetTicks() < until) hud_draw(ren, menu, notice, w, h);
}

static int window_loop(N3DS *n, const char *rom, const char *sav, int scale, int max_frames, const char *config_arg) {
  SDL_setenv("SDL_VIDEO_WAYLAND_WMCLASS", GAME_ID, 0);
  SDL_setenv("SDL_VIDEO_X11_WMCLASS", GAME_ID, 0);
  if (!sdl_start()) return 1;
  SDL_SetHint(SDL_HINT_APP_NAME, GAME_NAME);
  SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
  char cfg_buf[1100];
  const char *cfg_path = config_arg ? config_arg : default_config_path(cfg_buf, sizeof cfg_buf);
  Settings cfg;
  settings_defaults(&cfg);
  if (cfg_path) settings_load(&cfg, cfg_path);
  window_choice(&cfg, cfg_path);
  bool own_size = scale <= 0 && !g_group_n; /* sem --scale nem --grupo: vale o tamanho escolhido no launcher */
  g_link_want = cfg.link;
  link_apply(n); /* o arquivo de configurações pode pedir a conexão ligada */
  ClockCfg applied = cfg.clock;
  if (g_clock_cli) {
    cfg.clock_keep = cfg.clock;
    cfg.clock = (ClockCfg){true, clock_offset_for(g_clock_cli_target, (int64_t)time(NULL))};
    cfg.clock_temp = true;
  }
  n3ds_set_clock(n, cfg.clock.set ? cfg.clock.offset : 0, cfg.clock.set);
  applied = cfg.clock;
  if (scale <= 0) scale = auto_scale(cfg.layout, cfg.swap);
  bool sized = own_size && cfg.window != WINDOW_DEFAULT;
  int lw, lh;
  layout_logical(cfg.layout, cfg.swap, &lw, &lh);
  SDL_Window *win = SDL_CreateWindow(window_title(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, lw * scale, lh * scale, SDL_WINDOW_RESIZABLE | (g_group_n || sized ? SDL_WINDOW_HIDDEN : 0)); /* no grupo, oculta até estar no lugar */
  if (win) {
    int mw, mh;
    layout_min_window(cfg.layout, cfg.swap, &mw, &mh);
    SDL_SetWindowMinimumSize(win, mw, mh);
    SDL_Surface *ic = SDL_CreateRGBSurfaceWithFormatFrom((void *)ICON_RGBA, 64, 64, 32, 64 * 4, SDL_PIXELFORMAT_RGBA32);
    if (ic) { SDL_SetWindowIcon(win, ic); SDL_FreeSurface(ic); }
    if (g_group_n) { group_place(win, &cfg, g_group_i, g_group_n); SDL_ShowWindow(win); }
    else if (sized) window_open(win, &cfg, lw, lh, mw, mh);
  }
  SDL_Renderer *ren = win ? view_create_renderer(win) : NULL;
  if (!ren) { fprintf(stderr, "SDL window/renderer: %s\n", SDL_GetError()); return 1; }
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
  SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, TOP_W, 2 * SCREEN_H);
  if (!tex) { fprintf(stderr, "SDL texture: %s\n", SDL_GetError()); return 1; }
  View view;
  view_init(&view, ren);
  SDL_Cursor *cur_arrow = SDL_GetDefaultCursor(), *cur_cross = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);

  session_log_env(ren);
  pace_thread();
  SDL_AudioDeviceID dev = snd_open(32728);

  Menu menu;
  bool menu_ok = menu_init(&menu, ren);
  menu.hires_off = !hires_start(n);
  if (menu.hires_off) fprintf(stderr, "sem alta resolucao: %s\n", hires_reason());
  menu.clock_mode = CLOCK_ON;
  menu.restart_visible = true;
  menu.clock_note = NULL;
  menu.link_visible = true;
  menu.link_label = "Local wireless";
  menu.link_label_pt = "Sem fio local";
  if (!menu_ok) fprintf(stderr, "menu desativado: %s\n", SDL_GetError());

  bool running = true, in_menu = false, turbo_on = false, turbo_was_down = false, kb_turbo = false;
  Buttons kb = 0, blocked = 0;
  Pen pen = {false, false, 0, 0};
  int last_layout = cfg.layout;
  bool last_swap = cfg.swap;
  Pace pace;
  pace_init(&pace, dev, (double)FRAME_CYCLES / ARM11_HZ, 32728, view_refresh(win).hz);
  unsigned long nframes = 0;
  g_pace = &pace;
  n->breathe = breathe;
  n->between = pool_between = present_due;
  g_ren = ren;
  pump_init(win); /* a janela pode ser arrastada sem parar o jogo (winpump.h) */
  WindowTrack track = {0};
  Uint32 started = SDL_GetTicks();
  while (running && !g_dead && !n->exited) {
    warn_message(n->warn);
    uds_tick(n); /* com o menu aberto o jogo não anda, mas os outros têm de saber que esta janela está viva */
    int ww, wh, winw, winh;
    SDL_GetRendererOutputSize(ren, &ww, &wh);
    SDL_GetWindowSize(win, &winw, &winh);
    window_track(&track, win, SDL_GetTicks());
    pace_window(&pace, ww, wh);
    pace_follow(&pace, win);
    ScreenRects rect = layout_compute(cfg.layout, g_group_n ? SCALE_FILL : cfg.scale, cfg.swap, ww, wh);
    double px_x = winw ? (double)ww / winw : 1.0, px_y = winh ? (double)wh / winh : 1.0;
    menu_pointer_scale(&menu, px_x, px_y);
    if (log_touch) {
      static int lw_, lh_, lww_, lwh_;
      if (ww != lw_ || wh != lh_ || winw != lww_ || winh != lwh_) fprintf(stderr, "janela %dx%d (renderizador %dx%d): tela de toque em %d,%d %dx%d\n", winw, winh, ww, wh, rect.bot.x, rect.bot.y, rect.bot.w, rect.bot.h);
      lw_ = ww; lh_ = wh; lww_ = winw; lwh_ = winh;
    }
    SDL_Event e;
    while (pump_poll(&e)) {
      /* a janela escondida da alta resolução também conta para o SDL: fechar a do jogo já não é fechar a última, e só vem o aviso dela */
      if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) running = false;
      else if (e.type == SDL_DROPFILE) { int w = 0, h = 0; uint32_t *p = picture_load(e.drop.file, &w, &h); SDL_free(e.drop.file); cam_show(n, p, w, h); }
      else if (e.type == SDL_CONTROLLERDEVICEADDED) pad_add(e.cdevice.which);
      else if (e.type == SDL_CONTROLLERDEVICEREMOVED) pad_remove(e.cdevice.which);
      else if (in_menu) {
        MenuResult r = menu_event(&menu, &cfg, &e, cfg_path, pad_count() > 0);
        if (menu.volume_changed && dev) {
          static int16_t beep[2 * 3300];
          int k = make_beep(beep, 3300, cfg.volume);
          snd_once(dev, beep, k);
        }
        menu.volume_changed = false;
        if (cfg.layout != last_layout || cfg.swap != last_swap) { apply_size(win, &cfg); last_layout = cfg.layout; last_swap = cfg.swap; }
        if (r == MR_CLOCK) { n3ds_set_clock(n, cfg.clock.set ? cfg.clock.offset : 0, cfg.clock.set); applied = cfg.clock; }
        if (r == MR_LINK) { g_link_want = cfg.link; link_apply(n); }
        if (r == MR_QUIT) running = false;
        if (r == MR_RESTART) {
          if (!restart_machine(n, &cfg.clock)) running = false;
          else r = MR_RESUME;
          if (dev) snd_clear(dev); /* o som do jogo antigo não toca no novo */
        }
        if (r == MR_RESUME) {
          bool dummy;
          in_menu = false;
          n3ds_net_paused(n, false);
          kb = 0; kb_turbo = false; turbo_on = false; turbo_was_down = false; pen.down = pen.held = false;
          blocked = pad_poll(&cfg, &dummy);
          pace_reset(&pace);
        }
      } else if ((e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE) || pad_opens_menu(&cfg, &e)) {
        if (!menu_ok) { if (e.type == SDL_KEYDOWN) running = false; continue; } /* sem menu, o Esc fecha o jogo; o botão do controle não faz nada */
        in_menu = true;
        n3ds_net_paused(n, true);
        menu_open(&menu);
        n3ds_set_input(n, 0, 0, 0, false, 0, 0);
        pen.down = pen.held = false;
        fsstore_save(n);
        if (dev) snd_clear(dev);
      } else if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_v && (e.key.keysym.mod & KMOD_CTRL) && n3ds_cam_on(n)) cam_paste(n); /* só com a câmera ligada: fora dela o V é uma tecla como as outras */
      else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
        bool down = e.type == SDL_KEYDOWN;
        SDL_Scancode k = e.key.keysym.scancode;
        int a = key_action(&cfg, k);
        if (down && !e.key.repeat && k == SDL_SCANCODE_F11) {
          pump_release(); /* a janela que está sendo arrastada é solta antes de mudar */
          SDL_SetWindowFullscreen(win, (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
        } else if (a == ACT_TURBO) kb_turbo = down;
        else if (a >= 0) kb = down ? (Buttons)(kb | ACT_MASK[a]) : (Buttons)(kb & ~ACT_MASK[a]);
      } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONUP) {
        pen_event(&pen, &e, &rect.bot, px_x, px_y);
      } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
        pen.down = pen.held; /* a caneta presa continua na tela enquanto se usa a outra janela */
      }
    }
    {
      int mx, my, tx, ty;
      SDL_GetMouseState(&mx, &my);
      bool over = layout_touch(&rect.bot, (int)(mx * px_x), (int)(my * px_y), false, &tx, &ty);
      SDL_SetCursor(over && !in_menu ? cur_cross : cur_arrow);
    }
    if (in_menu) {
      pace.later = 0;
      n3ds_net_idle(n);
      menu_update(&menu, &cfg, SDL_GetTicks(), cfg_path, pad_count() > 0); /* repete a direção segurada no controle... */
      if (menu.volume_changed && dev) { /* ...e o que a repetição mudou vale como se fosse um evento: bipe do volume e tamanho da janela */
        static int16_t beep[2 * 3300];
        int k = make_beep(beep, 3300, cfg.volume);
        snd_once(dev, beep, k);
      }
      menu.volume_changed = false;
      if (cfg.layout != last_layout || cfg.swap != last_swap) { apply_size(win, &cfg); last_layout = cfg.layout; last_swap = cfg.swap; }
      draw_screens(&view, tex, n, &cfg, &rect);
      menu_draw(ren, &menu, &cfg, pad_count() > 0, ww, wh);
      SDL_RenderPresent(ren);
      pump_wait(16);
      continue;
    }

    bool pad_turbo;
    Buttons pm = pad_poll(&cfg, &pad_turbo);
    blocked &= pm;
    Buttons all = (Buttons)(kb | (pm & ~blocked));
    int16_t cx, cy;
    circle_pad(all, &cx, &cy);
    n3ds_set_input(n, all, cx, cy, pen.down, pen.x, pen.y);
    if (log_touch) {
      static Pen last;
      if (pen.down != last.down || (pen.down && (pen.x != last.x || pen.y != last.y))) fprintf(stderr, "touch %s %d %d\n", pen.down ? "down" : "up", pen.x, pen.y);
      last = pen;
    }
    turbo_on = turbo_update(cfg.turbo_toggle, kb_turbo || pad_turbo, &turbo_was_down, turbo_on);
    double spd = n3ds_net_peers(n) ? 1.0 : speed_factor(&cfg, turbo_on); /* na mesma rede que outra janela o turbo fica de fora: a outra não acompanharia */
    if (!link_hold(n, 12)) { /* a outra janela está atrasada (ou com o menu aberto): espera sem travar esta */
      static Uint32 last_draw;
      if (SDL_GetTicks() - last_draw > 100) { last_draw = SDL_GetTicks(); draw_screens(&view, tex, n, &cfg, &rect); link_overlay(win, ren, &menu, menu_ok, n, ww, wh, cfg.lang); SDL_RenderPresent(ren); }
      continue;
    }

    n3ds_clock_sync(n, wall_ms());
    Uint64 frame_t = SDL_GetPerformanceCounter();
    if (!run_frame(n, &cfg.clock)) break;
    static int16_t snd[2 * 2048];
    int snd_n = n3ds_take_audio(n, snd, 2048);
    n3ds_take_audio(n, NULL, 0);
    apply_volume(snd, snd_n, cfg.volume);
      if (max_frames && ++nframes >= (unsigned long)max_frames) running = false;
    else if (!max_frames) nframes++;
    if (pace_later_last(&pace)) present(1.0);
    if (pace_present_due(&pace, spd)) { /* fora de 1x só apresenta o que o monitor mostraria (a rasterização do 3DS não pode pular: o jogo lê alvos de renderização) */
      SDL_GetRendererOutputSize(ren, &ww, &wh); /* a janela presa ao mouse pode ter mudado de tamanho depois da leitura de eventos (winpump.h) */
      rect = layout_compute(cfg.layout, g_group_n ? SCALE_FILL : cfg.scale, cfg.swap, ww, wh);
      hires_left(pace_left(&pace, spd));
      hires_extra(n, cfg.extra_frame && spd == 1.0);
      draw_screens(&view, tex, n, &cfg, &rect);
      if (spd != 1.0 && menu_ok) {
        char hud[40];
        speed_hud_real(spd, pace_speed(&pace), hud, sizeof hud, cfg.lang);
        hud_draw(ren, &menu, hud, ww, wh);
      }
      link_overlay(win, ren, &menu, menu_ok, n, ww, wh, cfg.lang);
      if (menu_ok) cam_overlay(ren, &menu, n, ww, wh, cfg.lang);
      if (n3ds_applet_text(n) && menu_ok) notice_draw(ren, &menu, n3ds_applet_text(n), TR(cfg.lang, "Press A to continue", "Aperte A para continuar"), ww, wh);
      if (pen.held && menu_ok) hud_draw(ren, &menu, TR(cfg.lang, "Touch held (right-click to release)", "Toque preso (botão direito solta)"), ww, wh);
      hires_paced(spd == 1.0 ? (double)(SDL_GetPerformanceCounter() - frame_t) * 1000.0 / (double)SDL_GetPerformanceFrequency() : -1);
      if (cfg.extra_frame && !menu.hires_off && pace_present_later(&pace, spd)) SDL_RenderFlush(ren);
      else present(spd);
    }
    pace_audio(&pace, &cfg, spd, snd, snd_n); /* entrega o som no modo do turbo e espera o tempo do quadro */
  }
  (void)applied; (void)rom; (void)sav;
  if (!g_dead) { fsstore_save(n); warn_message(n->warn); n->breathe = NULL; }
  n->between = pool_between = NULL;
  if (own_size && cfg_path && (!max_frames || config_arg)) window_remember(&track, &cfg, cfg_path); /* um teste com --frames não mexe nas configurações do jogador */
  char stats[256];
  pace_stats(&pace, (SDL_GetTicks() - started) / 1000.0, stats, sizeof stats);
  fprintf(stderr, "[%s] %lu frames in %.1f s = %.2f fps; %s\n", SDL_GetCurrentVideoDriver(), nframes, (SDL_GetTicks() - started) / 1000.0,
          nframes * 1000.0 / (SDL_GetTicks() - started + 1), stats);
  pump_end();
  pads_close();
  menu_free(&menu);
  if (dev) snd_close(dev);
  SDL_FreeCursor(cur_cross);
  hires_report(stderr);
  hires_stop(g_dead ? NULL : n);
  for (int k = 0; k < 2; k++) { if (g_hr[k].tex) SDL_DestroyTexture(g_hr[k].tex); free(g_hr[k].px); }
  view_free(&view);
  SDL_DestroyTexture(tex);
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}

static void usage(void) {
  fprintf(stderr,
          "usage: " GAME_BIN " ROM.3ds [--scale N] [--save FILE] [--config FILE] [--perfil N|auto] [--clock AAAA-MM-DDTHH:MM]\n"
          "       " GAME_BIN " ROM.3ds --headless --frames N [--press FRAME:BUTTON[:HOLD]]... [--touch FRAME:X:Y[:HOLD]]... [--shot FRAME:FILE.ppm]...\n"
          "       " GAME_BIN " ROM.3ds --headless --roteiro ROTEIRO.txt [--falha TELA.ppm] [--frames N]   (passos com condicao em vez de quadro fixo; sai com 1 se um passo falhar)\n"
          "--perfil N (1 a 4): outro save, para abrir duas copias do mesmo jogo ao mesmo tempo.\n"
          "--perfil auto: o primeiro perfil (1 a 4) cujo save nao esta aberto em outra janela.\n"
          "--janela padrao|ultimo|pequena|media|grande|maximizada|cheia: o tamanho em que a janela abre (o launcher passa); fica nas configuracoes.\n"
          "--clock AAAA-MM-DDTHH:MM: relogio do console so nesta sessao (nao vai para o arquivo).\n"
          "--lang CODIGO: idioma do console so nesta sessao (ja en fr de it es zh ko nl pt ru tw); o padrao e o ingles.\n"
          "--trace: imprime cada pedido de servico do sistema (depuracao).\n"
          "--threads: so com --headless: no fim, imprime o que cada thread viva esta fazendo (estado, pc, e o objeto que espera), para diagnosticar travamentos.\n"
          "--tempos: so com --headless: mede o tempo de cada quadro (media, mediana, p95, p99, maximo), a divisao entre CPU, GPU e DSP, a media por faixa de 500 quadros e os recursos que o jogo segura no fim.\n"
          "--hires N[s]: so com --headless: desenha tambem em N vezes a resolucao (s: com as bordas suavizadas) e grava cada --shot tambem em ARQUIVO.hr.ppm (para comparar).\n"
          "--extra: so com --hires: com o quadro extra do menu, como na janela.\n"
          "--link / --no-link: liga ou desliga a conexao com os outros jogos da mesma geracao (mandam mais que o menu); --link-sock NOME: outro ponto de encontro;\n"
          "--lan: os outros jogos estao em outros computadores da rede local (experimental); --lan-ip IP: procura direto naquele endereco;\n"
          "                    --aparelho NOME: a identidade do console no lugar da do jogo e do perfil (testes).\n"
          "--gts ARQUIVO: outro lugar para o deposito do GTS (com janela, o padrao e a pasta de dados do usuario; sem janela, so na memoria).\n"
          "--grupo I/N: esta e a janela I (1 a N) de um grupo de N janelas (2 a 4) lado a lado na tela (o launcher passa).\n"
          "--restart QUADRO: so com --headless: reinicia o jogo nesse quadro, como o item Reiniciar o jogo do menu (para testar).\n"
          "--rom-offset N --rom-size M: a imagem comeca no byte N do arquivo ROM e tem M bytes (o .exe do Windows passa o proprio arquivo, com a ROM no fim dele).\n"
          "--save-lento MS[:DEPOIS]: so para teste de queda de energia: segura cada gravacao do save MS milissegundos entre o arquivo temporario e a troca (so a partir da gravacao DEPOIS+1).\n"
          "--speed N|max: roda sempre na velocidade N (0.05 a 1000) ou o mais rapido possivel, so nesta sessao (para medir o turbo).\n"
          "Esc (ou R3 no controle) abre o menu (disposicao das telas, remapear teclas/botoes, turbo, volume). F11 = tela cheia.\n"
          "A tela de baixo e a tela de toque: clique e arraste com o botao esquerdo do mouse. O direito prende o toque no lugar (para tocar em duas janelas ao mesmo tempo); outro clique o solta.\n"
          "padrao: setas, Z=A, X=B, S=X, A=Y, Q=L, W=R, Enter=Start, Backspace=Select, I/K/J/L = circulo analogico, Tab=turbo;\n"
          "        controle: d-pad, analogico esquerdo = circulo, botao da direita=A, de baixo=B, de cima=X, da esquerda=Y, LB/RB=L/R, gatilho direito=turbo\n");
}

int main(int argc, char **argv) {
#ifdef _WIN32
  winpack_init(&argc, &argv);
#elif defined(__linux__)
  linuxpack_init(&argc, &argv);
#endif
  const char *rom = NULL, *sav = NULL, *config = NULL, *script_path = NULL, *fail_shot = NULL, *lang = NULL;
  int profile = 1, scale = 0, frames = 0;
  bool hl = false, trace = false, profile_auto = false;
  unsigned long long rom_offset = 0, rom_size = 0; /* a ROM começa no meio do arquivo (o .exe do Windows traz a ROM no fim dele) */
  static Press press[4096]; int np = 0;
  static Touch touch[1024]; int nt = 0;
  static Shot shot[128]; int ns = 0;
  for (int i = 1; i < argc; i++) {
    const char *a = argv[i];
    if (!strcmp(a, "--headless")) hl = true;
    else if (!strcmp(a, "--trace")) trace = true;
    else if (!strcmp(a, "--tempos")) tempos = true;
    else if (!strcmp(a, "--threads")) threads_dump = true;
    else if (!strcmp(a, "--link")) g_link_cli = 1;
    else if (!strcmp(a, "--no-link")) g_link_cli = 0;
    else if (!strcmp(a, "--grupo") && i + 1 < argc) { if (!parse_group_arg(argv[++i], &g_group_i, &g_group_n)) return 2; }
    else if (!strcmp(a, "--lan")) { g_lan = true; g_link_cli = 1; }
    else if (!strcmp(a, "--lan-ip") && i + 1 < argc) { g_lan = true; g_link_cli = 1; g_lan_ip = argv[++i]; }
    else if (!strcmp(a, "--link-sock") && i + 1 < argc) g_link_sock = argv[++i];
    else if (!strcmp(a, "--aparelho") && i + 1 < argc) g_who = argv[++i];
    else if (!strcmp(a, "--gts") && i + 1 < argc) g_gts = argv[++i];
    else if (!strcmp(a, "--hires") && i + 1 < argc) { char c = 0; if (sscanf(argv[++i], "%d%c", &hl_hires, &c) < 1 || hl_hires < 1 || hl_hires > 12) hl_hires = 1; hl_smooth = c == 's'; }
    else if (!strcmp(a, "--extra")) hl_extra = true;
    else if (!strcmp(a, "--restart") && i + 1 < argc) restart_at = atoi(argv[++i]);
    else if (!strcmp(a, "--rom-offset") && i + 1 < argc) rom_offset = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(a, "--rom-size") && i + 1 < argc) rom_size = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(a, "--save-lento") && i + 1 < argc) { if (sscanf(argv[++i], "%u:%u", &g_boot.save_lento, &g_boot.save_lento_depois) < 1) g_boot.save_lento = 0; }
    else if (!strcmp(a, "--wav") && i + 1 < argc) wav_path = argv[++i];
    else if (!strcmp(a, "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if (!strcmp(a, "--roteiro") && i + 1 < argc) script_path = argv[++i];
    else if (!strcmp(a, "--falha") && i + 1 < argc) fail_shot = argv[++i];
    else if (!strcmp(a, "--lang") && i + 1 < argc) lang = argv[++i];
    else if (!strcmp(a, "--scale") && i + 1 < argc) scale = scale_arg(argv[++i]);
    else if (!strcmp(a, "--save") && i + 1 < argc) sav = argv[++i];
    else if (!strcmp(a, "--config") && i + 1 < argc) config = argv[++i];
    else if (!strcmp(a, "--clock") && i + 1 < argc) {
      if (!parse_clock_arg(argv[++i], &g_clock_cli_target)) { fprintf(stderr, "--clock espera AAAA-MM-DDTHH:MM (2000 a 2099)\n"); return 2; }
      g_clock_cli = true;
    } else if (!strcmp(a, "--janela") && i + 1 < argc) { if (!parse_window_arg(argv[++i])) return 2;
    } else if (!strcmp(a, "--perfil") && i + 1 < argc) {
      if (!parse_profile_arg(argv[++i], &profile, &profile_auto)) { fprintf(stderr, "--perfil vai de 1 a 4, ou auto\n"); return 2; }
    } else if (!strcmp(a, "--log-touch")) { log_touch = true; setvbuf(stderr, NULL, _IONBF, 0); } /* o log tem de chegar na hora a quem lê o arquivo ou o cano */
    else if (!strcmp(a, "--speed") && i + 1 < argc) { if (!parse_speed_arg(argv[++i])) { fprintf(stderr, "--speed espera um numero de 0.05 a 1000 ou max\n"); return 2; } }
    else if (!strcmp(a, "--press") && i + 1 < argc && np < 4096) {
      char name[16]; int f, h = 5;
      if (sscanf(argv[++i], "%d:%15[a-z_]:%d", &f, name, &h) < 2) { usage(); return 2; }
      Buttons m = button_by_name(name);
      if (!m) { fprintf(stderr, "unknown button '%s'\n", name); return 2; }
      press[np++] = (Press){f, h, m};
    } else if (!strcmp(a, "--touch") && i + 1 < argc && nt < 1024) {
      int f, x, y, h = 6;
      if (sscanf(argv[++i], "%d:%d:%d:%d", &f, &x, &y, &h) < 3) { usage(); return 2; }
      touch[nt++] = (Touch){f, h, x, y};
    } else if (!strcmp(a, "--shot") && i + 1 < argc && ns < 128) {
      char *arg = argv[++i], *c = strchr(arg, ':');
      if (!c) { usage(); return 2; }
      *c = 0;
      shot[ns++] = (Shot){atoi(arg), c + 1};
    } else if (a[0] != '-' && !rom) rom = a;
    else { usage(); return 2; }
  }
  if (!rom) { usage(); return 2; }
  if (hl_extra && !(hl && hl_hires)) { fprintf(stderr, "--extra so vale com --headless --hires N\n"); return 2; }
  if (g_group_n && hl) { fprintf(stderr, "--grupo so vale com janela (sem --headless)\n"); return 2; }
  if (script_path && !hl) { fprintf(stderr, "--roteiro so vale com --headless\n"); return 2; }
  Script *script = NULL;
  if (script_path) {
    char serr[400];
    script = script_load(script_path, script_button, serr, sizeof serr);
    if (!script) { fprintf(stderr, "roteiro: %s\n", serr); return 2; }
    if (frames <= 0) frames = 200000; /* sem --frames o limite de cada passo é que manda */
  }

  char sav_buf[1024];
  if (!sav) {
    const char *base = strrchr(rom, '/');
    snprintf(sav_buf, sizeof sav_buf, "%s.sav", base ? base + 1 : rom);
    sav = sav_buf;
  }
  char sav_prof[1100];
#ifdef LAN_PROTO
  if (g_link_cli < 0 && !hl) g_link_cli = 1;
  if (hl && g_link_cli != 1) g_lan = false;
#endif

  static N3DS n;
  g_boot.rom = rom; g_boot.lang = lang; g_boot.off = rom_offset; g_boot.size = rom_size; g_boot.trace = trace;
  if (!boot_begin(&n)) return lang ? 2 : 1;
  for (;;) { /* com --perfil auto, um save aberto em outra janela manda para o perfil seguinte; n3ds_set_save_path solta a trava anterior e pode ser chamado de novo */
    profile_path(sav_prof, sizeof sav_prof, sav, profile);
    g_profile = profile;
    if (n3ds_set_save_path(&n, sav_prof)) break;
    if (!(profile = profile_after_busy(profile, profile_auto, hl))) { n3ds_free(&n); return 1; }
  }
  g_boot.sav = sav_prof;
  g_windowed = !hl;
  if (!hl && rom_size) session_log_start(sav_prof, GAME_NAME); /* o jogo montado pelo launcher, aberto sem terminal: a saída vai para o log ao lado do save (sessionlog.h) */
  if (!boot_load(&n)) return 1;
  if (hl && g_clock_cli) { int64_t t0 = (int64_t)time(NULL); n3ds_set_clock_at(&n, clock_offset_for(g_clock_cli_target, t0), true, t0); } /* um instante só: o jogo começa sempre no horário pedido */
  pool_start(&n, !hl);
  int rc = hl ? headless(&n, frames, press, np, touch, nt, shot, ns, script, fail_shot) : window_loop(&n, rom, sav_prof, scale, frames, config);
  script_free(script);
  pool_stop(&n);
  if (!g_dead) n3ds_free(&n);
  return rc;
}
