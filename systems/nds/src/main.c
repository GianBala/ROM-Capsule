#include <SDL.h>
#include <dirent.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "frontend.h"
#include "icon.h"
#include "game.h"
#include "layout.h"
#include "menu.h"
#include "nds.h"
#include "wifi_ar.h"
#ifdef DS_LINK_ENSAIO /* F0.7: medida do custo do lockstep (link_ensaio.h); só nos executáveis de medida */
#include "link_ensaio.h"
static Ensaio g_ens;
static unsigned long long g_ens_w;
#endif
#include "hires.h"
#include "pace.h"
#include "sound.h"
#include "romsrc.h"
#include "sessionlog.h"
#include "resample.h"
#include "settings.h"
#include "view.h"
#include "winpump.h"
#include "linuxpack.h"
#include "winpack.h"

static bool log_touch; /* --log-touch: imprime cada mudança da caneta (usado para testar o mouse numa janela de verdade) */

/* A tela de cima é o motor A quando o bit 15 de POWCNT1 está ligado; o ajuste "trocar as telas" inverte isso. */
static const uint32_t *screen_fb(const NDS *g, bool top, bool swap) {
  bool a_on_top = ((g->powcnt1 & 0x8000) != 0) != swap;
  return g->fb[top == a_on_top ? 0 : 1];
}

static void write_ppm(const NDS *g, const char *path) {
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, 2 * SCREEN_H);
  for (int s = 0; s < 2; s++) {
    const uint32_t *fb = screen_fb(g, s == 0, false);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { fputc(fb[i] >> 16, f); fputc(fb[i] >> 8, f); fputc(fb[i], f); }
  }
  fclose(f);
}

/* ---- alta resolução do 3D (hires.h) ----
 * As threads dela: o desenho da cena começa no VBlank e corre enquanto o motor roda o quadro seguinte; na hora de esperar, quem espera também trabalha. */
typedef struct { void (*fn)(void *, int); void *ctx; int count, next, done; } PoolJob;
static SDL_mutex *pool_mx;
static SDL_cond *pool_work, *pool_idle;
static PoolJob pool_job;
static bool pool_quit;
static SDL_Thread *pool_th[8];
static int pool_n;              /* quantas threads além da principal */
static Uint64 pool_waited;      /* o tempo (contador do SDL) em que a principal ficou por conta da alta resolução */
static Hires *g_hires;
static int hl_hires;            /* --hires N[s] (só com --headless) */
static bool hl_smooth;
static bool hl_extra;           /* --extra (com --hires): o quadro extra */
static bool normal_speed = true; /* fora dela não há quadro extra: o turbo já dá mais cenas por segundo */

static bool pool_step(void) { /* faz uma tarefa, com a trava na mão; false = não há mais nenhuma para começar */
  if (pool_job.next >= pool_job.count) return false;
  int i = pool_job.next++;
  void (*fn)(void *, int) = pool_job.fn;
  void *ctx = pool_job.ctx;
  SDL_UnlockMutex(pool_mx);
  fn(ctx, i);
  SDL_LockMutex(pool_mx);
  if (++pool_job.done == pool_job.count) SDL_CondSignal(pool_idle);
  return true;
}

static int pool_main(void *arg) {
  (void)arg;
  pace_thread();
  SDL_LockMutex(pool_mx);
  while (!pool_quit) if (!pool_step()) SDL_CondWait(pool_work, pool_mx);
  SDL_UnlockMutex(pool_mx);
  return 0;
}

static void pool_begin(void (*fn)(void *, int), void *ctx, int count) {
  SDL_LockMutex(pool_mx);
  pool_job = (PoolJob){fn, ctx, count, 0, 0};
  SDL_CondBroadcast(pool_work);
  SDL_UnlockMutex(pool_mx);
}

static void pool_finish(void) {
  SDL_LockMutex(pool_mx);
  while (pool_step()) {}
  while (pool_job.done < pool_job.count) SDL_CondWait(pool_idle, pool_mx);
  SDL_UnlockMutex(pool_mx);
}

static void pool_wait(void) {
  Uint64 t = SDL_GetPerformanceCounter();
  pool_finish();
  pool_waited += SDL_GetPerformanceCounter() - t;
}

/* o desenho da imagem do aparelho (g3_set_parallel): o motor espera por ele, e nenhum da alta resolução está correndo nessa hora */
static void pool_run(void (*fn)(void *, int), void *ctx, int count) { pool_begin(fn, ctx, count); pool_finish(); }

/* PN_THREADS força o número de threads do desenho (1 = tudo na thread do motor); com um grupo de janelas (--grupo) cada uma fica com a parte dela */
static void hires_open(int windows) {
  g_hires = hires_new();
  int cpus = SDL_getenv("PN_THREADS") ? atoi(SDL_getenv("PN_THREADS")) : SDL_GetCPUCount() / (windows > 1 ? windows : 1);
  int want = cpus > 9 ? 8 : cpus - 1;
  if (want < 1) return;
  pool_mx = SDL_CreateMutex(); pool_work = SDL_CreateCond(); pool_idle = SDL_CreateCond();
  if (!pool_mx || !pool_work || !pool_idle) return;
  pool_quit = false;
  for (pool_n = 0; pool_n < want; pool_n++) if (!(pool_th[pool_n] = SDL_CreateThread(pool_main, "hires", NULL))) break;
  if (!pool_n) return;
  if (g_hires) hires_set_pool(g_hires, pool_begin, pool_wait);
  g3_set_parallel(pool_run);
}

static void hires_close(NDS *g) { /* g: NULL quando o motor já foi liberado */
  if (g) hires_detach(g_hires, g);
  hires_free(g_hires); /* espera o que estiver correndo */
  g_hires = NULL;
  g3_set_parallel(NULL);
  if (pool_n) {
    SDL_LockMutex(pool_mx);
    pool_quit = true;
    SDL_CondBroadcast(pool_work);
    SDL_UnlockMutex(pool_mx);
    for (int i = 0; i < pool_n; i++) SDL_WaitThread(pool_th[i], NULL);
  }
  if (pool_work) SDL_DestroyCond(pool_work);
  if (pool_idle) SDL_DestroyCond(pool_idle);
  if (pool_mx) SDL_DestroyMutex(pool_mx);
  pool_work = pool_idle = NULL; pool_mx = NULL; pool_n = 0;
}

/* --hires: as duas telas empilhadas na resolução da imagem, em ARQUIVO.hr.ppm; a tela sem 3D (e tudo, num quadro sem 3D) é a do aparelho com os pixels repetidos */
static void write_hires(const NDS *g, const char *path) {
  int w = 0, h = 0;
  const uint32_t *hr = hires_image(g_hires, &w, &h);
  int k = hr ? w / SCREEN_W : hl_hires;
  char p[1200];
  snprintf(p, sizeof p, "%s.hr.ppm", path);
  FILE *f = fopen(p, "wb");
  if (!f) { perror(p); return; }
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W * k, 2 * SCREEN_H * k);
  for (int s = 0; s < 2; s++) {
    const uint32_t *fb = screen_fb(g, s == 0, false);
    for (int y = 0; y < SCREEN_H * k; y++) for (int x = 0; x < SCREEN_W * k; x++) {
      uint32_t c = hr && fb == g->fb[0] ? hr[y * w + x] : fb[y / k * SCREEN_W + x / k];
      fputc(c >> 16 & 255, f); fputc(c >> 8 & 255, f); fputc(c & 255, f);
    }
  }
  fclose(f);
  if (!hr) fprintf(stderr, "[hires] %s: sem 3D neste quadro, a imagem veio do aparelho\n", path);
}

typedef struct { int frame, hold; uint16_t mask; } Press;
typedef struct { int frame, hold, x, y; } Touch;
typedef struct { int frame; const char *path; } Shot;
typedef struct { int frame; uint32_t addr, size; const char *path; } Dump; /* --dump FRAME:ENDERECO:TAMANHO:ARQUIVO (F0.11 do plano da conexao do DS): bytes lidos pelo barramento do ARM9 */
static Dump g_dump[16]; static int g_ndump;

/* Despeja a memoria no fim do quadro f (so sem janela). Le pelo barramento do ARM9 byte a byte; faixas fora da RAM leem o que o barramento devolver. */
static void do_dumps(NDS *g, int f) {
  for (int i = 0; i < g_ndump; i++) {
    if (g_dump[i].frame != f) continue;
    FILE *fp = fopen(g_dump[i].path, "wb");
    if (!fp) { fprintf(stderr, "--dump: nao abriu %s\n", g_dump[i].path); continue; }
    for (uint32_t k = 0; k < g_dump[i].size; k++) fputc((int)(bus9_rd8(g, g_dump[i].addr + k) & 0xFF), fp);
    fclose(fp);
  }
}

/* --press também vale na janela (para testar o turbo, o salvamento e o ritmo com jogos de verdade): o aperto vale pelo quadro do jogo, não pelo relógio, então sai igual em qualquer velocidade. */
static Press *g_press;
static int g_npress;
static uint16_t scripted_keys(unsigned long frame) {
  uint16_t k = 0;
  for (int i = 0; i < g_npress; i++) if (frame >= (unsigned long)g_press[i].frame && frame < (unsigned long)(g_press[i].frame + g_press[i].hold)) k |= g_press[i].mask;
  return k;
}

static bool g_dead; /* o reinício não conseguiu carregar de novo: o motor está vazio e ninguém deve liberá-lo outra vez */

/* Conexão com outro DS da mesma geração (dslink.h, wifi_ar.c; plano da conexão do DS, seção 4). Item "Sem fio local" no menu (settings: link=on|off, desligada de início);
 * --link / --no-link mandam mais que o menu e o arquivo; --link-sock CAMINHO: outro ponto de encontro (testes). */
static int g_link_cli = -1; /* -1 = segue o menu e o arquivo; 0 = --no-link; 1 = --link */
static bool g_link_want;    /* o que o menu/arquivo pedem (vale quando g_link_cli = -1); o reinício do jogo refaz a conexão com isto */
static char g_link_sock[108];
static int g_link_peers = 1; /* --link-peers N: quantas outras janelas esperar no modo sem janela antes do primeiro quadro (padrão 1; o grupo vai a 3) */
static bool g_dl_receive;   /* --receber-download: esta janela é o outro aparelho do Poké Transfer: em vez de rodar o jogo, faz o papel do Download Play (dlplay.c) e depois roda o programa baixado */
static int g_group_i = -1, g_group_n; /* --grupo I/N: esta é a janela I (0 a N-1 aqui; 1 a N na linha de comando) de um grupo de N janelas lado a lado (o launcher passa); 0 = janela solta */
static const char *g_slot2_rom, *g_slot2_sav; /* --slot2 e --slot2-save: o cartucho de GBA do slot 2 (Pal Park) e o save dele */
static uint64_t g_slot2_off, g_slot2_size;    /* --slot2-offset e --slot2-size: a ROM do GBA é essa faixa do arquivo (o executável do jogo de GBA com a ROM embutida) */
/* PROTÓTIPO: --lan, --lan-ip: os outros jogos estão em outros computadores da rede local (ds_net.h); compilado com LAN_PROTO, o jogo com janela já abre procurando neles */
#ifdef LAN_PROTO
static bool g_lan = true;
#else
static bool g_lan;
#endif
static const char *g_lan_ip;
static void link_setup(NDS *g) { dsnet_use(g_lan, g_lan_ip); nds_group_init(g, g_dl_receive ? "nds5" : GAME_GEN, GAME_NAME, GAME_LINK_WINDOW, g_link_sock, g_link_cli >= 0 ? g_link_cli == 1 : g_link_want); } /* quem recebe o Poké Transfer procura o distribuidor, que é de geração 5: o ponto de encontro dele (nds5) */
static bool restart_machine(NDS *g, const char *rom, const char *sav, ClockCfg *applied, const ClockCfg *want);

void air_lan_cut(int ms); /* air.h (os nomes dos tipos de quadro de lá são os do 3DS e não cabem junto com os do chip) */
static const char *g_remote_dir; /* --remote DIR (só com --headless): o motor obedece a comandos de DIR/cmd.txt (remote_loop) */
/* sem janela e pela rede local: os dois aparelhos não andam travados um no outro, então cada um tem de andar na velocidade do jogo (POKE_LAN_VEL: quantas vezes ela) */
static void lan_beat(NDS *g) {
  static double next, vel, fase;
  if (!g->lan.on) return;
  if (vel <= 0) { pace_timer(); const char *e = getenv("POKE_LAN_VEL"); vel = e && atof(e) > 0 ? atof(e) : 1; }
  double t = (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency();
  if (t - next > 34) next = t; /* depois de uma espera não corre atrás do que perdeu: passaria do outro e pararia de novo */
  double um = (double)FRAME_CYCLES * 1000.0 / ARM9_HZ / vel, passo = (g->wlan.fase - fase) * 0.03; /* na mesma medida em que pace.c mexe no ritmo */
  fase += passo;
  next += um * (1 + passo);
  while (t < next) { SDL_Delay(next - t > 2 && !nds_lan_idle(g) ? (Uint32)(next - t - 1) : 1); t = (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency(); }
  g->wlan.hora = dsnet_us() + (int64_t)((next + um - t) * 1000) - 500; /* a contar da hora marcada, não de agora: senão um quadro que passou dela atrasaria todos os outros */
}

static int g_draw_every; /* --draw-every N (só com --headless): compõe a imagem de 1 quadro a cada N, e dos quadros de --shot; os outros só mantêm o estado (para testar o turbo) */

static int headless(NDS *g, int frames, Press *p, int np, Touch *t, int nt, Shot *s, int ns, const char *rom, const char *sav, int restart_at) {
  uint16_t keys = 0;
  if (g->link.enabled && !nds_link_wait_peers(g, g_link_peers, 10000)) fprintf(stderr, "%s", TR(g->link.lang, "link: no other game in 10 s, going on alone\n", "link: nenhum outro jogo em 10 s, segue sozinho\n")); /* os dois começam juntos no quadro 0 */
#ifdef DS_LINK_ENSAIO
  double ens_t0 = 0;
  if (g->ensaio) { if (!ensaio_wait_peer(g, 10000)) fprintf(stderr, "ensaio: nenhum par em 10 s, segue sozinho\n"); ens_t0 = ensaio_now_ms(); }
#endif
  for (int f = 0; f < frames; f++) {
    if (f == restart_at) { /* --restart: o mesmo reinício do item "Reiniciar o jogo" do menu, para testar sem janela */
      ClockCfg pc = {false, 0}, want = g_clock_cli ? (ClockCfg){true, clock_offset_for(g_clock_cli_target, (int64_t)time(NULL))} : pc;
      if (!restart_machine(g, rom, sav, &pc, &want)) return 1;
      keys = 0;
    }
    for (int i = 0; i < np; i++) {
      if (f == p[i].frame) keys |= p[i].mask;
      if (f == p[i].frame + p[i].hold) keys &= ~p[i].mask;
    }
    for (int i = 0; i < nt; i++) {
      if (f == t[i].frame) nds_set_touch(g, true, t[i].x, t[i].y);
      if (f == t[i].frame + t[i].hold) nds_set_touch(g, false, 0, 0);
    }
    nds_set_keys(g, keys);
    if (g_draw_every > 1) {
      bool d = (f + 1) % g_draw_every == 0, d2 = (f + 2) % g_draw_every == 0; /* este quadro e o seguinte (o 3D é renderizado no VBlank do anterior) */
      for (int i = 0; i < ns; i++) { if (f == s[i].frame) d = true; if (f + 1 == s[i].frame) d2 = true; }
      nds_set_draw(g, d, d2);
    }
    nds_run_frame(g);
    if (g->link.enabled) { /* conexão no modo sem janela (testes): enquanto o par não chega ao tempo permitido, espera e continua o mesmo quadro */
      nds_link_poll(g);
      for (int tries = 0; g->link_waiting && tries < 20000; tries++) { nds_link_wait(g); nds_run_frame(g); }
      if (g->link.notice_new) { fprintf(stderr, "link: %s\n", g->link.notice); g->link.notice_new = false; }
    }
#ifdef DS_LINK_ENSAIO
    while (g->link_waiting) { ensaio_wait(g); nds_run_frame(g); } /* no limite do par: espera e continua o mesmo quadro */
#endif
    if (g->reset_requested) { fprintf(stderr, "o jogo pediu reinício no quadro %d (sem janela, segue com o estado atual)\n", f); g->reset_requested = false; }
    g->spu.nbuf = 0;
    lan_beat(g);
    for (int i = 0; i < ns; i++) if (f == s[i].frame) { write_ppm(g, s[i].path); if (hl_hires) write_hires(g, s[i].path); }
    do_dumps(g, f);
  }
#ifdef DS_LINK_ENSAIO
  if (g->ensaio) ensaio_report(g, frames, ensaio_now_ms() - ens_t0);
#endif
  if (g_wifilog) wifi_log_dump(g); /* F0.5: inventário do Wi-Fi (POKE_WIFI_LOG=1) */
  fprintf(stderr, "ran %d frames, arm9 pc=%08X arm7 pc=%08X undefined=%d/%d\n", frames, g->c9.pc, g->c7.pc, g->c9.undefined_count, g->c7.undefined_count);
  if (g->link.enabled && getenv("POKE_LINK_DEBUG")) fprintf(stderr, "link: now=%lld peer_t=%llu base=%llu state=%d\n", (long long)g->now, (unsigned long long)g->link.peer_t, (unsigned long long)g->link.base, (int)g->link.state);
  return 0;
}

/* Modo remoto (testes, só com --headless): em vez de um roteiro fixo, o motor lê comandos de DIR/cmd.txt, um por linha, e responde em DIR/out.txt. Serve para dirigir um jogo, ou os dois de um par
 * conectado, passo a passo e ao vivo (olhando a tela entre os comandos). Cada linha é "ID comando argumentos": "run N" (roda N quadros), "key NOME HOLD" (aperta o botão por HOLD quadros a partir de
 * agora), "tap X Y HOLD" (toque na tela de baixo), "shot ARQUIVO.ppm" (grava a imagem do último quadro rodado), "save" (grava o save no disco), "info", "quit". A resposta é "ID ok f=QUADRO ...".
 * A execução é a mesma do modo com roteiro (nada depende do relógio do PC), então uma sequência de comandos se repete igual. */
typedef struct { uint16_t mask; unsigned long until; } RemoteHold;

static bool remote_poll(const char *path, long *off, char *line, size_t n) {
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  bool ok = false;
  if (fseek(f, *off, SEEK_SET) == 0 && fgets(line, (int)n, f)) {
    size_t l = strlen(line);
    if (l && line[l - 1] == '\n') { *off += (long)l; ok = true; }
  }
  fclose(f);
  return ok;
}

static void remote_reply(const char *path, const char *fmt, ...) {
  FILE *f = fopen(path, "ab");
  if (!f) return;
  va_list ap;
  va_start(ap, fmt);
  vfprintf(f, fmt, ap);
  va_end(ap);
  fputc(10, f);
  fclose(f);
}

/* --show (só com --headless --remote): abre uma janela só para VER o que o piloto faz. Desenha cada quadro e segue o tempo real (POKE_SHOW_SPEED=N muda a velocidade); ignora teclado e mouse,
 * porque quem dirige é o piloto, e não muda nada do que o jogo faz (o mesmo piloto, com e sem janela, dá o mesmo resultado). */
static bool g_remote_show;
typedef struct { SDL_Window *win; SDL_Renderer *ren; SDL_Texture *tex; Uint64 next; double period; } RemoteView;
static bool rv_open(RemoteView *v, const NDS *g) {
  memset(v, 0, sizeof *v);
  if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "--show: %s\n", SDL_GetError()); return false; }
  SDL_Rect r;
  int scale = SDL_GetDisplayUsableBounds(0, &r) == 0 && r.h < 900 ? 1 : 2;
  int w = SCREEN_W * scale, h = 2 * SCREEN_H * scale;
  char title[240];
  snprintf(title, sizeof title, "%s (perfil %d) - o piloto dirige esta janela", GAME_NAME, (int)g->profile);
  v->win = SDL_CreateWindow(title, 30 + ((int)g->profile - 1) * (w + 24), 40, w, h, SDL_WINDOW_SHOWN);
  v->ren = v->win ? SDL_CreateRenderer(v->win, -1, SDL_RENDERER_ACCELERATED) : NULL;
  v->tex = v->ren ? SDL_CreateTexture(v->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, 2 * SCREEN_H) : NULL;
  if (!v->tex) { fprintf(stderr, "--show: %s\n", SDL_GetError()); return false; }
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
  SDL_RenderSetLogicalSize(v->ren, SCREEN_W, 2 * SCREEN_H);
  const char *sp = getenv("POKE_SHOW_SPEED");
  double speed = sp && atof(sp) > 0 ? atof(sp) : 1.0;
  v->period = (double)SDL_GetPerformanceFrequency() / 59.8261 / speed;
  v->next = SDL_GetPerformanceCounter();
  return true;
}
static void rv_events(void) { SDL_Event e; while (SDL_PollEvent(&e)) {} } /* só mantém a janela viva: nada do que chega vale */
static void rv_frame(RemoteView *v, const NDS *g) {
  static uint32_t frame[SCREEN_W * SCREEN_H * 2];
  memcpy(frame, screen_fb(g, true, false), sizeof(uint32_t) * SCREEN_W * SCREEN_H);
  memcpy(frame + SCREEN_W * SCREEN_H, screen_fb(g, false, false), sizeof(uint32_t) * SCREEN_W * SCREEN_H);
  SDL_UpdateTexture(v->tex, NULL, frame, SCREEN_W * 4);
  SDL_RenderClear(v->ren);
  SDL_RenderCopy(v->ren, v->tex, NULL, NULL);
  SDL_RenderPresent(v->ren);
  rv_events();
  v->next += (Uint64)v->period;
  Uint64 now = SDL_GetPerformanceCounter();
  if (now < v->next) { double ms = (double)(v->next - now) * 1000.0 / (double)SDL_GetPerformanceFrequency(); if (ms >= 1.0) SDL_Delay((Uint32)ms); }
  else if (now - v->next > (Uint64)(v->period * 10)) v->next = now; /* ficou muito para trás (a máquina não alcança): não corre atrás */
}
static void rv_close(RemoteView *v) {
  if (v->tex) SDL_DestroyTexture(v->tex);
  if (v->ren) SDL_DestroyRenderer(v->ren);
  if (v->win) SDL_DestroyWindow(v->win);
  memset(v, 0, sizeof *v);
}

static int remote_loop(NDS *g, const char *dir) {
  char cmdp[600], outp[600], line[512];
  snprintf(cmdp, sizeof cmdp, "%s/cmd.txt", dir);
  snprintf(outp, sizeof outp, "%s/out.txt", dir);
  long off = 0;
  unsigned long frame = 0;
  RemoteHold hold[16];
  int nh = 0;
  unsigned long touch_until = 0;
  int dg_x0 = 0, dg_y0 = 0, dg_x1 = 0, dg_y1 = 0;   /* drag: a caneta anda em linha reta de (x0, y0) a (x1, y1) em dg_until - dg_from quadros */
  unsigned long dg_from = 0, dg_until = 0, dg_move = 0;   /* dg_move = quadros de movimento; o resto até dg_until a caneta fica parada no fim (ainda apertada) */
  int tx = 0, ty = 0;
  RemoteView rv;
  bool show = g_remote_show && rv_open(&rv, g);
  if (g->link.enabled && !nds_link_wait_peers(g, g_link_peers, 20000)) fprintf(stderr, "%s", TR(g->link.lang, "link: no other game in 20 s, going on alone\n", "link: nenhum outro jogo em 20 s, segue sozinho\n"));
  remote_reply(outp, "0 pronto");
  for (;;) {
    bool idle = false;
    if (!remote_poll(cmdp, &off, line, sizeof line)) {
      /* Ocioso entre dois comandos (quem dirige pode levar segundos): avisa o par que está parado (como o menu aberto), para ele não contar o tempo limite e derrubar a conexão, e
       * continua atendendo o socket (aceita, lê, nota o fechamento do outro lado). */
      /* Pela rede local, não: lá cada aparelho anda no próprio relógio, e ninguém fica parado esperando quem dirige. */
      idle = g->lan.on;
      if (!idle && g->link.enabled) { nds_link_set_paused(g, true); nds_link_poll(g); }
      if (show) rv_events();
      if (!idle) { SDL_Delay(2); continue; }
      strcpy(line, "0 run 1");
    }
    char cmd[32] = "", a1[300] = "";
    unsigned id = 0;
    int c = 0, b = 0, h = 0;
    unsigned long n = 0;
    if (sscanf(line, "%u %31s %299s", &id, cmd, a1) < 2) continue;
    if (!strcmp(cmd, "quit")) { remote_reply(outp, "%u ok f=%lu", id, frame); if (show) rv_close(&rv); break; }
    if (!strcmp(cmd, "run")) {
      n = strtoul(a1, NULL, 10);
      if (g->link.enabled) nds_link_set_paused(g, false); /* volta a andar com o grupo (no-op se já andava) */
      for (unsigned long i = 0; i < n; i++) {
        uint16_t keys = 0;
        for (int k = 0; k < nh; k++) if (frame < hold[k].until) keys |= hold[k].mask;
        nds_set_keys(g, keys);
        if (frame < dg_until) {
          unsigned long span = dg_move, k = frame - dg_from, den = span > 1 ? span - 1 : 1;
          if (k > den) k = den;
          nds_set_touch(g, true, dg_x0 + (int)(((long)dg_x1 - dg_x0) * (long)k / (long)den), dg_y0 + (int)(((long)dg_y1 - dg_y0) * (long)k / (long)den));
        } else if (frame < touch_until) nds_set_touch(g, true, tx, ty); else nds_set_touch(g, false, 0, 0);
        if (show) nds_set_draw(g, true, true); else nds_set_draw(g, !idle && i + 1 == n, i + 2 == n); /* só o último quadro (e o 3D do anterior) é composto: o resto só mantém o estado; com --show, todos */
        nds_run_frame(g);
        if (g->link.enabled) {
          nds_link_poll(g);
          for (int tries = 0; g->link_waiting && tries < (idle && !g->wlan.dormindo ? 5 : 200000); tries++) { nds_link_wait(g); nds_run_frame(g); }
          if (g->link.notice_new) { fprintf(stderr, "link: %s\n", g->link.notice); g->link.notice_new = false; }
          if (idle && g->link_waiting) break;
        }
        if (g->reset_requested) { fprintf(stderr, "o jogo pediu reinício no quadro %lu (segue com o estado atual)\n", frame); g->reset_requested = false; }
        g->spu.nbuf = 0;
        if (show) rv_frame(&rv, g);
        lan_beat(g);
#if defined POKE_TRACE || defined POKE_LANLOG
        { static const char *cut; static bool seen; /* POKE_LAN_CORTA=QUADRO:MS,...: sem a rede por MS a partir daquele quadro */
          if (!seen) { seen = true; cut = getenv("POKE_LAN_CORTA"); }
          unsigned long at; int ms, used;
          if (cut && sscanf(cut, "%lu:%d%n", &at, &ms, &used) == 2 && frame >= at) { fprintf(stderr, "corte de %d ms no quadro %lu\n", ms, frame); air_lan_cut(ms); cut += used; cut += *cut == ','; } }
#endif
        frame++;
      }
      if (!idle) remote_reply(outp, "%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "key")) {
      uint16_t m = button_by_name(a1);
      if (sscanf(line, "%u %31s %299s %d", &id, cmd, a1, &h) < 4) h = 4;
      if (!m) { remote_reply(outp, "%u erro botao=%s", id, a1); continue; }
      int slot = -1;
      for (int k = 0; k < nh; k++) if (hold[k].mask == m) slot = k;
      if (slot < 0) { if (nh < 16) slot = nh++; else slot = 0; }
      hold[slot].mask = m; hold[slot].until = frame + (unsigned long)h;
      remote_reply(outp, "%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "tap")) {
      if (sscanf(line, "%u %31s %d %d %d", &id, cmd, &c, &b, &h) < 5) h = 8;
      tx = c; ty = b; touch_until = frame + (unsigned long)h;
      remote_reply(outp, "%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "drag")) { /* drag X0 Y0 X1 Y1 QUADROS [PARADA]: a caneta toca em (X0, Y0), anda em linha reta até (X1, Y1) em QUADROS quadros (pelo menos 2), fica PARADA quadros ali (padrão 0) e solta */
      int x0 = 0, y0 = 0, x1 = 0, y1 = 0, fr = 0, hd = 0;
      if (sscanf(line, "%u %*s %d %d %d %d %d %d", &id, &x0, &y0, &x1, &y1, &fr, &hd) < 6 || fr < 2 || hd < 0) { remote_reply(outp, "%u erro drag", id); continue; }
      dg_x0 = x0; dg_y0 = y0; dg_x1 = x1; dg_y1 = y1; dg_from = frame; dg_move = (unsigned long)fr; dg_until = frame + (unsigned long)fr + (unsigned long)hd;
      remote_reply(outp, "%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "release")) { /* release: solta a caneta agora (o fim de um drag com PARADA longa, ou de um tap) */
      dg_until = frame; touch_until = frame;
      remote_reply(outp, "%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "shot")) {
      write_ppm(g, a1);
      if (hl_hires) write_hires(g, a1);
      remote_reply(outp, "%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "corta")) { /* ensaio: sem a rede por MS */
      unsigned ms = 0;
      if (sscanf(line, "%*u %*s %u", &ms) == 1) air_lan_cut((int)ms);
      remote_reply(outp, "%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "save")) {
      nds_save(g);
      remote_reply(outp, "%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "info")) {
      remote_reply(outp, "%u ok f=%lu now=%lld arm9=%08X arm7=%08X link=%d pow=%04X peers=%d rxmax=%u rxlost=%u volta=%.2f max=%u n=%u vazias=%u ciclos=%u", id, frame, (long long)g->now, g->c9.pc, g->c7.pc, (int)g->link.state, (unsigned)g->powcnt1,
                   g->lan.on ? dsnet_count(&g->lan) : g->grp_on ? dsgroup_nup(&g->grp) : (dslink_connected(&g->link) ? 1 : 0), g->wifi.mac.rxq_max, g->wifi.mac.rxq_lost, g->wlan.volta_n ? (double)g->wlan.volta_soma / g->wlan.volta_n : 0, g->wlan.volta_max, g->wlan.volta_n, g->wlan.vazias, g->wlan.ciclos); /* volta: em quantos ciclos a resposta de um convidado chega ao pai (LAN); peers: quantas janelas estão no grupo; rxmax e rxlost: a fila de recepção do chip (o máximo e o que se perdeu) */
    } else if (!strcmp(cmd, "dump")) { /* dump CPU ENDERECO TAMANHO ARQUIVO (CPU 9 ou 7; endereço e tamanho em decimal ou 0x...) */
      int cpu = 9;
      char addr_s[40] = "", size_s[40] = "", path[300] = "";
      if (sscanf(line, "%u %*s %d %39s %39s %299s", &id, &cpu, addr_s, size_s, path) < 5) { remote_reply(outp, "%u erro dump", id); continue; }
      uint32_t addr = (uint32_t)strtoull(addr_s, NULL, 0), size = (uint32_t)strtoull(size_s, NULL, 0);
      FILE *fp = size && size <= (64u << 20) ? fopen(path, "wb") : NULL;
      if (!fp) { remote_reply(outp, "%u erro dump nao abriu %s", id, path); continue; }
      for (uint32_t k = 0; k < size; k++) fputc((int)((cpu == 7 ? bus7_rd8(g, addr + k) : bus9_rd8(g, addr + k)) & 0xFF), fp);
      fclose(fp);
      remote_reply(outp, "%u ok dump %u bytes", id, (unsigned)size);
#ifdef POKE_TRACE
    } else if (!strcmp(cmd, "trace")) { /* trace CPU N ARQUIVO: nas próximas N instruções do núcleo (com a máquina inteira rodando), grava pc/cpsr/r0/r1 em binário (4 palavras de 32 bits por instrução) */
      extern FILE *g_tr_file; extern int g_tr_cpu; extern long g_tr_left;
      int cpu = 9, cnt = 0;
      char path[300] = "";
      if (sscanf(line, "%u %*s %d %d %299s", &id, &cpu, &cnt, path) < 4 || cnt <= 0) { remote_reply(outp, "%u erro trace", id); continue; }
      if (g_tr_file) fclose(g_tr_file);
      g_tr_file = fopen(path, "wb"); g_tr_cpu = cpu; g_tr_left = g_tr_file ? cnt : 0;
      remote_reply(outp, "%u %s trace %d", id, g_tr_file ? "ok" : "erro", cnt);
#endif
    } else if (!strcmp(cmd, "step")) { /* step CPU N ARQUIVO: roda N instruções de um núcleo sozinho (sem avançar o resto da máquina) e grava pc, cpsr, instrução e r0-r3 de cada uma (depuração de paradas) */
      int cpu = 9, cnt = 0;
      char path[300] = "";
      if (sscanf(line, "%u %*s %d %d %299s", &id, &cpu, &cnt, path) < 4 || cnt <= 0 || cnt > 1000000) { remote_reply(outp, "%u erro step", id); continue; }
      FILE *fp = fopen(path, "w");
      if (!fp) { remote_reply(outp, "%u erro step nao abriu %s", id, path); continue; }
      Cpu *sc = cpu == 7 ? &g->c7 : &g->c9;
      for (int k = 0; k < cnt; k++) {
        bool th = (sc->cpsr >> 5) & 1;
        uint32_t op = th ? (cpu == 7 ? bus7_rd16(g, sc->pc) : bus9_rd16(g, sc->pc)) : (cpu == 7 ? bus7_rd32(g, sc->pc) : bus9_rd32(g, sc->pc));
        fprintf(fp, "%08X %08X %s %08X r0=%08X r1=%08X r2=%08X r3=%08X h=%d\n", sc->pc, sc->cpsr, th ? "T" : "A", op, sc->r[0], sc->r[1], sc->r[2], sc->r[3], sc->halted);
        cpu_run(sc, sc->time + 1);
      }
      fclose(fp);
      remote_reply(outp, "%u ok step %d pc=%08X cpsr=%08X", id, cnt, sc->pc, sc->cpsr);
    } else if (!strcmp(cmd, "regs")) { /* r0 a r12, sp, lr, pc, cpsr dos dois núcleos (depuração de paradas) */
      char b9[400], b7[400];
      int n9 = 0, n7 = 0;
      for (int k = 0; k < 15; k++) { n9 += snprintf(b9 + n9, sizeof b9 - (size_t)n9, "%08X ", g->c9.r[k]); n7 += snprintf(b7 + n7, sizeof b7 - (size_t)n7, "%08X ", g->c7.r[k]); }
      remote_reply(outp, "%u ok a9=%spc=%08X cpsr=%08X a7=%spc=%08X cpsr=%08X | st9 halted=%d irq=%d t=%lld ie=%08X if=%08X ime=%u | st7 halted=%d irq=%d t=%lld ie=%08X if=%08X ime=%u | now=%lld gx fifo=%d cnt=%u halted=%d free=%lld",
                   id, b9, g->c9.pc, g->c9.cpsr, b7, g->c7.pc, g->c7.cpsr,
                   g->c9.halted, g->c9.irq_line, (long long)g->c9.time, g->ie[0], g->iflag[0], (unsigned)g->ime[0],
                   g->c7.halted, g->c7.irq_line, (long long)g->c7.time, g->ie[1], g->iflag[1], (unsigned)g->ime[1],
                   (long long)g->now, (int)g->g3.gx_fifo, (unsigned)g->g3.gx_cnt, g->g3.gx_halted, (long long)g->g3.gx_free);
    } else {
      remote_reply(outp, "%u erro comando=%s", id, cmd);
    }
  }
  if (g_wifilog) wifi_log_dump(g);
  fprintf(stderr, "remote: %lu quadros, arm9 pc=%08X arm7 pc=%08X\n", frame, g->c9.pc, g->c7.pc);
  nds_link_close(g);
  return 0;
}

/* A caneta do DS é o botão esquerdo do mouse: só começa um toque dentro da tela de baixo e, enquanto o botão estiver apertado,
 * acompanha o mouse (preso à borda se ele sair da tela). sx/sy convertem a posição da janela em pixels do renderizador. */
typedef struct { bool down; int x, y; bool pin; int pin_x, pin_y; } Pen;

/* O segundo dedo: a tela de toque do aparelho é resistiva e, com dois dedos, devolve o PONTO MÉDIO deles (o Sync Check do Feeling Check, no C-Gear > IR da geração 5, pede
 * dois polegares ao mesmo tempo e não anda com um só). Com um mouse só há um ponteiro, então o botão DIREITO fixa um dedo onde está o ponteiro (de novo: solta) e o esquerdo
 * continua sendo o outro dedo, que anda; com os dois, o jogo lê o ponto médio. Só o dedo fixo: o toque fica naquele ponto, como um polegar parado. */
static bool pen_point(const Pen *p, int *x, int *y) {
  if (p->pin && p->down) { *x = (p->x + p->pin_x) / 2; *y = (p->y + p->pin_y) / 2; return true; }
  if (p->pin) { *x = p->pin_x; *y = p->pin_y; return true; }
  *x = p->x; *y = p->y;
  return p->down;
}
/* Solta os dois dedos (menu, perda de foco, reinício: o botão pode ter sido solto onde o SDL não avisa). */
static void pen_release(Pen *p) { p->down = false; p->pin = false; }

static void pen_event(Pen *p, const SDL_Event *e, const Rect *bot, double sx, double sy) {
  if (e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_LEFT) {
    int x, y;
    if (layout_touch(bot, (int)(e->button.x * sx), (int)(e->button.y * sy), false, &x, &y)) { p->down = true; p->x = x; p->y = y; }
  } else if (e->type == SDL_MOUSEMOTION && p->down) {
    layout_touch(bot, (int)(e->motion.x * sx), (int)(e->motion.y * sy), true, &p->x, &p->y);
  } else if (e->type == SDL_MOUSEBUTTONUP && e->button.button == SDL_BUTTON_LEFT) {
    p->down = false;
  } else if (e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_RIGHT) {
    int x, y;
    if (p->pin) p->pin = false; /* o segundo clique direito, onde for, solta o dedo fixo */
    else if (layout_touch(bot, (int)(e->button.x * sx), (int)(e->button.y * sy), false, &x, &y)) { p->pin = true; p->pin_x = x; p->pin_y = y; }
  }
}

/* Marca na tela de toque onde está o dedo fixo (sem isso o usuário não saberia que há um toque parado): uma cruz branca com contorno escuro, em pixels do renderizador. */
static void pen_marker_draw(SDL_Renderer *ren, const Rect *bot, const Pen *p) {
  if (!p->pin || bot->w <= 0 || bot->h <= 0) return;
  int cx = bot->x + (p->pin_x * bot->w + SCR_BOT_W / 2) / SCR_BOT_W, cy = bot->y + (p->pin_y * bot->h + SCR_BOT_H / 2) / SCR_BOT_H, r = 7;
  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
  for (int pass = 0; pass < 2; pass++) { /* 0 = contorno escuro (1 px de cada lado), 1 = traço claro */
    if (pass == 0) SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); else SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
    for (int d = pass == 0 ? -1 : 0; d <= (pass == 0 ? 1 : 0); d++) {
      SDL_RenderDrawLine(ren, cx - r, cy + d, cx + r, cy + d);
      SDL_RenderDrawLine(ren, cx + d, cy - r, cx + d, cy + r);
    }
  }
}

/* Desenha as duas telas onde layout.c pôs: cada retângulo recebe o conteúdo da sua tela do aparelho (a troca de lugar já está nas posições, e o toque
 * vale em r->bot, que é sempre a tela de baixo do aparelho). */
/* A tela com o 3D em alta resolução; false = o quadro não a tem, e vale a do aparelho. A textura só é enviada quando a imagem muda. */
static SDL_Texture *hr_tex;
static int hr_w, hr_h;
static unsigned hr_serial;
static bool draw_hires(View *v, int slot, const SDL_Rect *dst, FilterMode filter) {
  int w, h;
  const uint32_t *px = hires_image(g_hires, &w, &h);
  if (!px) return false;
  if (!hr_tex || hr_w != w || hr_h != h) {
    if (hr_tex) SDL_DestroyTexture(hr_tex);
    hr_tex = SDL_CreateTexture(v->ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    hr_w = w; hr_h = h; hr_serial = hires_serial(g_hires) - 1;
    if (!hr_tex) return false;
  }
  if (hr_serial != hires_serial(g_hires)) { SDL_UpdateTexture(hr_tex, NULL, px, w * 4); hr_serial = hires_serial(g_hires); }
  SDL_Rect src = {0, 0, w, h};
  view_draw(v, slot, hr_tex, &src, dst, filter);
  return true;
}

static void draw_screens(View *v, SDL_Texture *tex, NDS *g, const Settings *s, const ScreenRects *r) {
  bool a_on_top = screen_fb(g, true, false) == g->fb[0];
  if (s->resolution == 1 && !s->smooth_edges && !s->extra_frame) hires_detach(g_hires, g);
  else {
    const Rect *a = a_on_top ? &r->top : &r->bot;
    hires_config(g_hires, s->resolution, s->smooth_edges, fmax((double)a->w / SCREEN_W, (double)a->h / SCREEN_H));
    hires_attach(g_hires, g);
  }
  g3_extra(g, s->extra_frame && normal_speed && g->hr);
  static uint32_t frame[SCREEN_W * SCREEN_H * 2];
  memcpy(frame, screen_fb(g, true, false), sizeof(uint32_t) * SCREEN_W * SCREEN_H);
  memcpy(frame + SCREEN_W * SCREEN_H, screen_fb(g, false, false), sizeof(uint32_t) * SCREEN_W * SCREEN_H);
  SDL_UpdateTexture(tex, NULL, frame, SCREEN_W * 4);
  SDL_SetRenderDrawColor(v->ren, 0, 0, 0, 255);
  SDL_RenderClear(v->ren);
  SDL_Rect st = {0, 0, SCREEN_W, SCREEN_H}, sb = {0, SCREEN_H, SCREEN_W, SCREEN_H};
  SDL_Rect dt = {r->top.x, r->top.y, r->top.w, r->top.h}, db = {r->bot.x, r->bot.y, r->bot.w, r->bot.h};
  if (!(a_on_top && draw_hires(v, 0, &dt, s->filter))) view_draw(v, 0, tex, &st, &dt, s->filter);
  if (!(!a_on_top && draw_hires(v, 1, &db, s->filter))) view_draw(v, 1, tex, &sb, &db, s->filter);
}

static int clock_menu_mode(const NDS *g) { (void)g; return CLOCK_ON; }
static const char *clock_menu_note(void) { return NULL; }
static void clock_engine_apply(NDS *g, const ClockCfg *old, const ClockCfg *now) { (void)old; g->clock = *now; }

RomRange g_rom_range; /* --rom-offset e --rom-size: a ROM é essa faixa do arquivo dado (o executável com a ROM embutida) */

/* ---- cartucho de GBA e Poké Transfer pelo menu (D5 do plano da conexão do DS) ----
 * "Cartucho de GBA" passa pelos .gba da pasta (Settings.slot2_dir, ou a "GameBoyAdvance" ao lado da pasta da ROM) e pelo "Nenhum"; cada passo grava o escolhido em Settings.slot2 e reinicia o jogo,
 * porque o jogo só vê o cartucho quando liga. O save do cartucho é "slot2-<nome do .gba>.sav", na pasta do save do DS (--slot2-save manda mais). "Enviar pelo Poké Transfer" liga o modo de
 * recepção do Download Play (dlplay.c) só nesta sessão e também reinicia; precisa do "Sem fio local" ligado. */
#define SLOT2_MAX 48
static char g_s2_path[SLOT2_MAX][SLOT2_PATH_MAX]; /* os .gba que o menu oferece: caminho inteiro... */
static char g_s2_label[SLOT2_MAX][64];            /* ...e o nome para mostrar (sem a pasta nem o .gba) */
static const char *g_s2_names[SLOT2_MAX];
static char g_s2_sav_buf[SLOT2_PATH_MAX + 40];
/* O cartucho que a linha de comando mandou (o launcher passa o executável do jogo de GBA, com a ROM no fim, a faixa dela e o save de verdade): guardado inteiro, porque o menu o oferece na lista
 * ao lado dos .gba da pasta e, escolhido outro e depois ele de novo, tem de voltar a ele com a faixa e o save certos (um caminho só não basta: o arquivo todo não é a ROM). */
static bool g_s2_cli;
static char g_s2_cli_rom[SLOT2_PATH_MAX], g_s2_cli_sav[SLOT2_PATH_MAX];
static uint64_t g_s2_cli_off, g_s2_cli_size;

static const char *path_base(const char *p) {
  const char *a = strrchr(p, '/'), *b = strrchr(p, '\\'), *s = a > b ? a : b;
  return s ? s + 1 : p;
}

static bool ends_gba(const char *n) {
  size_t l = strlen(n);
  return l > 4 && (n[l - 4] == '.') && (n[l - 3] | 32) == 'g' && (n[l - 2] | 32) == 'b' && (n[l - 1] | 32) == 'a';
}

static int ci_cmp(const char *a, const char *b) {
  for (; *a && *b; a++, b++) { int d = ((*a | 32) - (*b | 32)); if (d) return d; }
  return (unsigned char)*a - (unsigned char)*b;
}

static void s2_label_of(const char *path, char *out, size_t n) { /* o nome do arquivo sem a extensão, cortado se não couber */
  const char *b = path_base(path);
  size_t l = strlen(b);
  if (l > 4) l -= 4;
  if (l >= n) l = n - 1;
  memcpy(out, b, l);
  out[l] = 0;
}

/* A pasta onde procurar: a das configurações, ou "<pasta da ROM>/../GameBoyAdvance". */
static void s2_dir_for(const Settings *cfg, const char *rom, char *out, size_t n) {
  if (cfg->slot2_dir[0]) { snprintf(out, n, "%s", cfg->slot2_dir); return; }
  snprintf(out, n, "%s", rom);
  char *cut = (char *)path_base(out);
  if (cut > out) cut[-1] = 0; else out[0] = 0;
  size_t l = strlen(out);
  snprintf(out + l, n - l, "%s../GameBoyAdvance", l ? "/" : "");
}

static void s2_keep(int *n, const char *p) { /* põe `p` na lista se ainda não estiver */
  int k = 0;
  while (k < *n && strcmp(g_s2_path[k], p)) k++;
  if (k == *n && *n < SLOT2_MAX) { snprintf(g_s2_path[*n], SLOT2_PATH_MAX, "%s", p); (*n)++; }
}

/* Enche a lista do menu: os .gba da pasta em ordem alfabética (mais o do arquivo de configurações e o da linha de comando, se ficarem de fora), e marca o que está em uso. */
static void slot2_refresh(Menu *m, const Settings *cfg, const char *rom) {
  int n = 0;
  char dir[SLOT2_PATH_MAX];
  s2_dir_for(cfg, rom, dir, sizeof dir);
  DIR *d = opendir(dir);
  if (d) {
    struct dirent *e;
    while (n < SLOT2_MAX && (e = readdir(d))) {
      size_t ld = strlen(dir), le = strlen(e->d_name);
      if (!ends_gba(e->d_name) || ld + 1 + le >= SLOT2_PATH_MAX) continue;
      memcpy(g_s2_path[n], dir, ld);
      g_s2_path[n][ld] = '/';
      memcpy(g_s2_path[n] + ld + 1, e->d_name, le + 1);
      n++;
    }
    closedir(d);
  }
  if (cfg->slot2[0]) s2_keep(&n, cfg->slot2); /* o que está em uso fica na lista mesmo vindo de outra pasta */
  if (g_s2_cli) s2_keep(&n, g_s2_cli_rom);    /* e o cartucho do launcher (ou da linha de comando): sem ele o menu diria "nenhum cartucho" com um cartucho dentro, e depois de trocar por outro não haveria como voltar a ele */
  for (int i = 1; i < n; i++) { /* inserção, por nome sem diferenciar maiúsculas */
    char t[SLOT2_PATH_MAX]; snprintf(t, sizeof t, "%s", g_s2_path[i]);
    int j = i;
    while (j > 0 && ci_cmp(path_base(g_s2_path[j - 1]), path_base(t)) > 0) { memcpy(g_s2_path[j], g_s2_path[j - 1], SLOT2_PATH_MAX); j--; }
    memcpy(g_s2_path[j], t, sizeof t);
  }
  m->slot2_cur = -1;
  for (int i = 0; i < n; i++) {
    s2_label_of(g_s2_path[i], g_s2_label[i], sizeof g_s2_label[i]);
    g_s2_names[i] = g_s2_label[i];
    if (g_slot2_rom && !strcmp(g_s2_path[i], g_slot2_rom)) m->slot2_cur = i; /* o marcado é o que está ligado de verdade (g_slot2_rom), não o que as configurações guardam */
  }
  m->slot2_names = g_s2_names;
  m->slot2_n = n;
}

/* Põe o cartucho das configurações no lugar do --slot2 (ou tira o cartucho); ds_sav = o save do DS, ao lado de quem fica o do cartucho. */
static void slot2_apply(const Settings *cfg, const char *ds_sav) {
  g_slot2_off = g_slot2_size = 0;
  if (!cfg->slot2[0]) { g_slot2_rom = g_slot2_sav = NULL; return; }
  g_slot2_rom = cfg->slot2;
  char stem[64], dir[SLOT2_PATH_MAX];
  s2_label_of(cfg->slot2, stem, sizeof stem);
  snprintf(dir, sizeof dir, "%s", ds_sav ? ds_sav : "");
  char *cut = (char *)path_base(dir);
  if (cut > dir) cut[-1] = 0; else dir[0] = 0;
  snprintf(g_s2_sav_buf, sizeof g_s2_sav_buf, "%s%sslot2-%s.sav", dir, dir[0] ? "/" : "", stem);
  g_slot2_sav = g_s2_sav_buf;
}

/* O cartucho que a linha de comando mandou fica guardado inteiro (g_s2_cli_*, declarado junto das outras variáveis do slot 2): ver slot2_choose. */
static void slot2_remember_cli(void) { /* chamada uma vez, depois de ler a linha de comando */
  g_s2_cli = g_slot2_rom != NULL;
  if (!g_s2_cli) return;
  snprintf(g_s2_cli_rom, sizeof g_s2_cli_rom, "%s", g_slot2_rom);
  snprintf(g_s2_cli_sav, sizeof g_s2_cli_sav, "%s", g_slot2_sav ? g_slot2_sav : "");
  g_s2_cli_off = g_slot2_off;
  g_s2_cli_size = g_slot2_size;
}

/* O jogador trocou o cartucho no menu (m->slot2_cur: -1 = nenhum): grava a escolha e põe o cartucho no lugar do --slot2. O da linha de comando não se grava nas configurações (vale só nesta sessão,
 * quem manda nele é o launcher); os outros, sim. */
static void slot2_choose(const Menu *m, Settings *cfg, const char *ds_sav) {
  const char *pick = m->slot2_cur >= 0 ? g_s2_path[m->slot2_cur] : "";
  bool cli = g_s2_cli && pick[0] && !strcmp(pick, g_s2_cli_rom);
  snprintf(cfg->slot2, sizeof cfg->slot2, "%s", cli ? "" : pick);
  slot2_apply(cfg, ds_sav);
  if (cli) {
    g_slot2_rom = g_s2_cli_rom;
    g_slot2_sav = g_s2_cli_sav[0] ? g_s2_cli_sav : NULL;
    g_slot2_off = g_s2_cli_off;
    g_slot2_size = g_s2_cli_size;
  }
}

/* Liga o aparelho de novo com o mesmo cartão e o mesmo save: o item "Reiniciar o jogo" do menu e o reset do próprio jogo (L+R+Start+Select, o SoftReset do BIOS). Grava, libera o motor e carrega de novo,
 * e refaz o relógio. false = não carregou de novo: o motor ficou como depois de uma carga que falhou (sem nada a liberar), então quem chamou encerra sem tocar nele (g_dead). */
static bool restart_machine(NDS *g, const char *rom, const char *sav, ClockCfg *applied, const ClockCfg *want) {
  nds_save(g);
  nds_link_close(g);
  bool hr = g->hr != NULL;
  if (hr) hires_detach(g_hires, g);
  nds_free(g);
  if (!nds_load_profile_at(g, rom, g_rom_range.offset, g_rom_range.size, sav, g_profile)) { warn_message(g->warn); g_dead = true; return false; }
  clock_engine_apply(g, applied, want); /* o motor novo começa sem o relógio do menu */
  *applied = *want;
  if (g_slot2_rom && !nds_slot2_attach(g, g_slot2_rom, g_slot2_off, g_slot2_size, g_slot2_sav)) { warn_message(g->warn); nds_free(g); g_dead = true; return false; }
  link_setup(g);
  if (hr) hires_attach(g_hires, g);
  return true;
}

/* Tamanho inicial da janela: a maior escala inteira que cabe na área útil do monitor (deixando espaço para a barra de título). */
static int auto_scale(int layout, bool swap) {
  SDL_Rect r;
  if (SDL_GetDisplayUsableBounds(0, &r) != 0) return 2;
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
  layout_min_window(layout, swap, &mw, &mh); /* o mínimo acompanha a disposição: com as telas em 1x nenhuma borda é cortada */
  SDL_SetWindowMinimumSize(win, mw, mh);
  if (SDL_GetWindowFlags(win) & SDL_WINDOW_MAXIMIZED) return; /* maximizada, continua assim: a imagem é que se ajusta */
  if (!window_refit(win, cfg, lw, lh, mw, mh)) SDL_SetWindowSize(win, lw * scale, lh * scale);
}

/* Título da janela com o estado da conexão e um aviso de 3 s no canto (conectou, desconectou, esperando o outro jogo). */
static unsigned long g_win_frames; /* quadros do jogo desde que a janela abriu */
static void link_overlay(SDL_Window *win, SDL_Renderer *ren, const Menu *menu, bool menu_ok, DsLink *lk, int w, int h, int lang) {
  static char last_title[260], notice[96];
  static Uint32 until;
  char st[160], title[260];
  char meter[40] = "";
#ifdef LAN_PROTO
  static Uint32 t0, slow;                                          /* o que o título mostra durante o teste: os quadros do jogo por segundo */
  static unsigned long f0;
  static int fps;
  if (SDL_GetTicks() - t0 >= 1000) {
    fps = (int)((g_win_frames - f0) * 1000.0 / (SDL_GetTicks() - t0) + 0.5);
    if (lk->state == DSLINK_CONNECTED && fps < 58 && t0) { fprintf(stderr, "rede: %d quadros/s (%u)\n", fps, ++slow); }
    t0 = SDL_GetTicks(); f0 = g_win_frames;
  }
  if (lk->state == DSLINK_CONNECTED) snprintf(meter, sizeof meter, TR(lang, " | %d fps", " | %d q/s"), fps);
#endif
  if (lk->enabled) snprintf(title, sizeof title, "%s - %s%s", window_title(), g_lan && lk->state != DSLINK_CONNECTED ? TR(lang, "looking for games on the network", "procurando jogos na rede") : dslink_status(lk, st, sizeof st), meter);
  else snprintf(title, sizeof title, "%s", window_title());
  if (strcmp(title, last_title)) { snprintf(last_title, sizeof last_title, "%s", title); SDL_SetWindowTitle(win, title); }
  if (lk->notice_new) { snprintf(notice, sizeof notice, "%s", lk->notice); lk->notice_new = false; until = SDL_GetTicks() + 3000; }
  if (!menu_ok) return;
  if (lk->state == DSLINK_CONNECTED && lk->peer_paused) hud_draw(ren, menu, TR(lang, "Waiting for the other game (menu open)", "Aguardando o outro jogo (menu aberto)"), w, h);
  else if (SDL_GetTicks() < until) hud_draw(ren, menu, notice, w, h);
}

#ifdef POKE_LINKSTAT
/* só em build de ensaio (-DPOKE_LINKSTAT): para onde vai o tempo de cada quadro da janela (emulação, espera do par, desenho e apresentação, espera do ritmo/som) e quantos quadros
 * estouram o orçamento de 16,7 ms. Mede o acoplamento de duas janelas pelo lockstep (relatório de 26/11/2026 sobre os 0,97x do par com janela). */
static Uint64 wl_run, wl_wait, wl_draw, wl_pace, wl_t_pace_end;
static unsigned long wl_loops, wl_frames, wl_hist[8];
/* POKE_LINK_TRACE=arquivo: uma linha por quadro (emulação, espera do par, desenho, espera do ritmo, em ms, e a fila de som em ms antes de entregar o quadro), gravada na saída */
enum { WL_TRACE_MAX = 40000 };
static float wl_tr[WL_TRACE_MAX][5];
static double wl_ts[WL_TRACE_MAX]; /* relógio do sistema (ms) no começo do quadro: o mesmo nas duas janelas, para ver o desencontro entre elas */
static Uint64 wl_fr, wl_fw, wl_fd;
static unsigned wl_tsl[WL_TRACE_MAX], wl_twl[WL_TRACE_MAX], wl_tto[WL_TRACE_MAX]; /* por quadro: esperas que dormiram no poll, voltas do laço de espera, polls que estouraram o tempo */
static float wl_tsu[WL_TRACE_MAX]; /* ms dentro do poll no quadro */
static unsigned wl_tlo[WL_TRACE_MAX]; /* campainhas perdidas no quadro */
static unsigned long long wl_s0, wl_l0, wl_to0, wl_su0, wl_lo0;
#define WL_NOW() SDL_GetPerformanceCounter()
#endif
static int window_loop(NDS *g, const char *rom, const char *sav, int scale, int max_frames, const char *config_arg) {
  /* ID da janela (antes do SDL_Init, que é quando o SDL lê isso) = pokemon-<jogo>.desktop, para a barra de tarefas achar o ícone */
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
  if (g_link_cli < 0 && cfg.link && !g->link.enabled) nds_link_enable(g, true); /* o arquivo de configurações pede a conexão ligada */
  cfg.dl_receive = g_dl_receive; /* --receber-download já deixou o motor em recepção; o menu mostra "Ligado" */
  ClockCfg applied = cfg.clock; /* o relógio que o motor está usando */
  if (g_clock_cli) { /* --clock vale só nesta sessão: o arquivo continua com o que estava */
    cfg.clock_keep = cfg.clock;
    cfg.clock = (ClockCfg){true, clock_offset_for(g_clock_cli_target, (int64_t)time(NULL))};
    cfg.clock_temp = true;
  }
  clock_engine_apply(g, &applied, &cfg.clock);
  applied = cfg.clock;
  if (scale <= 0) scale = auto_scale(cfg.layout, cfg.swap);
  bool sized = own_size && cfg.window != WINDOW_DEFAULT;
  int lw, lh;
  layout_logical(cfg.layout, cfg.swap, &lw, &lh);
  SDL_Window *win = SDL_CreateWindow(window_title(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, lw * scale, lh * scale, SDL_WINDOW_RESIZABLE | (g_group_n || sized ? SDL_WINDOW_HIDDEN : 0)); /* no grupo, oculta até estar no lugar: a janela não pula pela tela */
  if (win) {
    int mw, mh;
    layout_min_window(cfg.layout, cfg.swap, &mw, &mh); /* o menu de remapeamento (13 ações) precisa de 342 pixels de altura, e as telas em 1x de 384 (vertical) ou 512 de largura (lado a lado) */
    SDL_SetWindowMinimumSize(win, mw, mh);
    if (g_group_n) { group_place(win, &cfg, g_group_i, g_group_n); SDL_ShowWindow(win); }
    else if (sized) window_open(win, &cfg, lw, lh, mw, mh);
    SDL_Surface *ic = SDL_CreateRGBSurfaceWithFormatFrom((void *)ICON_RGBA, 64, 64, 32, 64 * 4, SDL_PIXELFORMAT_RGBA32);
    if (ic) { SDL_SetWindowIcon(win, ic); SDL_FreeSurface(ic); }
  }
  SDL_Renderer *ren = win ? view_create_renderer(win) : NULL; /* sem exigir aceleração: o SDL prefere o acelerado e cai para o de software (VM sem 3D, desktop remoto) */
  if (!ren) { fprintf(stderr, "SDL window/renderer: %s\n", SDL_GetError()); return 1; }
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
  SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, 2 * SCREEN_H);
  if (!tex) { fprintf(stderr, "SDL texture: %s\n", SDL_GetError()); return 1; }
  View view;
  view_init(&view, ren);
  session_log_env(ren);
  SDL_Cursor *cur_arrow = SDL_GetDefaultCursor(), *cur_cross = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);

  pace_thread();
  SDL_AudioDeviceID dev = snd_open(44100);

  Menu menu;
  bool menu_ok = menu_init(&menu, ren);
  menu.clock_mode = clock_menu_mode(g);
  menu.restart_visible = true;
  menu.link_visible = true;
  menu.link_label = "Local wireless";
  menu.link_label_pt = "Sem fio local";
  menu.slot2_visible = true;
  menu.clock_note = clock_menu_note();
  if (!menu_ok) fprintf(stderr, "menu desativado: %s\n", SDL_GetError());
  if (!g_slot2_rom && cfg.slot2[0] && !g_dl_receive) { /* o arquivo de configurações guarda um cartucho de GBA e a linha de comando não mandou outro: liga o aparelho de novo com ele */
    slot2_apply(&cfg, sav);
    if (!restart_machine(g, rom, sav, &applied, &cfg.clock)) return 1;
  }

  bool running = true, in_menu = false, turbo_on = false, turbo_was_down = false, kb_turbo = false;
  uint16_t kb = 0, blocked = 0; /* blocked: botões do controle que estavam apertados ao sair do menu, ignorados até soltar */
  Pen pen = {false, 0, 0, false, 0, 0};
  int last_layout = cfg.layout;
  bool last_swap = cfg.swap;
  int dirty_frames = 0;
  Pace pace;
  pace_init(&pace, dev, (double)FRAME_CYCLES / ARM9_HZ, 44100, view_refresh(win).hz);
  unsigned long nframes = 0;
  hires_open(g_group_n); /* sem memória para ela, a imagem fica na resolução do aparelho */
  menu.hires_off = !g_hires;
  pump_init(win); /* a janela pode ser arrastada sem parar o jogo (winpump.h) */
  WindowTrack track = {0};
  Uint32 started = SDL_GetTicks();
  while (running) {
    warn_message(g->warn);
    g->link.lang = cfg.lang;   /* os avisos e o título da conexão seguem o idioma do menu (o dslink_init zera o campo a cada reinício) */
    if (g->link.enabled) nds_link_poll(g);
    int ww, wh, winw, winh;
    SDL_GetRendererOutputSize(ren, &ww, &wh);
    SDL_GetWindowSize(win, &winw, &winh);
    window_track(&track, win, SDL_GetTicks());
    pace_window(&pace, ww, wh);
    pace_follow(&pace, win);
    ScreenRects rect = layout_compute(cfg.layout, g_group_n ? SCALE_FILL : cfg.scale, cfg.swap, ww, wh); /* no grupo a janela tem a proporção exata do jogo e a imagem a preenche (a escala inteira deixaria faixas) */
    double px_per_win_x = winw ? (double)ww / winw : 1.0, px_per_win_y = winh ? (double)wh / winh : 1.0;
    menu_pointer_scale(&menu, px_per_win_x, px_per_win_y);
    if (log_touch) {
      static int lw_, lh_, lww_, lwh_;
      if (ww != lw_ || wh != lh_ || winw != lww_ || winh != lwh_) fprintf(stderr, "janela %dx%d (renderizador %dx%d): tela de toque em %d,%d %dx%d\n", winw, winh, ww, wh, rect.bot.x, rect.bot.y, rect.bot.w, rect.bot.h);
      lw_ = ww; lh_ = wh; lww_ = winw; lwh_ = winh;
    }
    SDL_Event e;
    while (pump_poll(&e)) {
      if (e.type == SDL_QUIT) running = false;
      else if (e.type == SDL_CONTROLLERDEVICEADDED) pad_add(e.cdevice.which);
      else if (e.type == SDL_CONTROLLERDEVICEREMOVED) pad_remove(e.cdevice.which);
      else if (in_menu) {
        MenuResult r = menu_event(&menu, &cfg, &e, cfg_path, pad_count() > 0);
        if (menu.volume_changed && dev) {
          static int16_t beep[2 * 4410];
          int n = make_beep(beep, 4410, cfg.volume);
          snd_once(dev, beep, n);
        }
        menu.volume_changed = false;
        if (cfg.layout != last_layout || cfg.swap != last_swap) { apply_size(win, &cfg); last_layout = cfg.layout; last_swap = cfg.swap; }
        if (r == MR_CLOCK) { clock_engine_apply(g, &applied, &cfg.clock); applied = cfg.clock; }
        if (r == MR_LINK) { g_link_want = cfg.link; nds_link_enable(g, g_link_cli >= 0 ? g_link_cli == 1 : cfg.link); }   /* o item "Sem fio local" liga ou desliga; --link/--no-link mandam mais que o menu */
        if (r == MR_SLOT2) { /* trocou o cartucho de GBA: grava a escolha e liga o aparelho de novo com ele */
          slot2_choose(&menu, &cfg, sav);
          if (cfg_path) settings_save(&cfg, cfg_path);
          r = MR_RESTART;
        }
        if (r == MR_DLRX) { /* Enviar pelo Poké Transfer: precisa da conexão ligada; reinicia para entrar (ou sair) do modo de recepção */
          if (cfg.dl_receive && !g->link.enabled) { cfg.dl_receive = false; snprintf(menu.msg, sizeof menu.msg, "%s", TR(cfg.lang, "Turn on Local wireless first", "Ligue o Sem fio local antes")); r = MR_NONE; }
          else { g_dl_receive = cfg.dl_receive; r = MR_RESTART; }   /* link_setup, no reinício, usa o ponto de encontro de quem recebe (nds5) ou o do jogo (nds4) */
        }
        if (r == MR_QUIT) running = false;
        if (r == MR_RESTART) {
          if (!restart_machine(g, rom, sav, &applied, &cfg.clock)) running = false;
          else {
            bool dummy;
            if (cfg.dl_receive) nds_dl_start(g); /* o modo de recepção vale para cada reinício enquanto estiver ligado */
            in_menu = false;
            kb = 0; kb_turbo = false; turbo_on = false; turbo_was_down = false; pen_release(&pen); dirty_frames = 0;
            blocked = pad_poll(&cfg, &dummy);
            if (dev) snd_clear(dev); /* o som do jogo antigo não toca no novo */
            pace_reset(&pace);
          }
        }
        if (r == MR_RESUME) {
          if (g->link.enabled) nds_link_set_paused(g, false);
          bool dummy;
          in_menu = false;
          kb = 0; kb_turbo = false; turbo_on = false; turbo_was_down = false; pen_release(&pen);
          blocked = pad_poll(&cfg, &dummy);
          pace_reset(&pace);
        }
      } else if ((e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE) || pad_opens_menu(&cfg, &e)) {
        if (!menu_ok) { if (e.type == SDL_KEYDOWN) running = false; continue; } /* sem menu, o Esc fecha o jogo; o botão do controle não faz nada */
        in_menu = true;
        menu_open(&menu);
        slot2_refresh(&menu, &cfg, rom);
        if (g->link.enabled) nds_link_set_paused(g, true);
        nds_set_keys(g, 0);
        nds_set_touch(g, false, 0, 0);
        pen_release(&pen);
        nds_save(g);
        if (dev) snd_clear(dev); /* o dispositivo segue ligado: o menu toca um bipe ao mexer no volume */
      } else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
        bool down = e.type == SDL_KEYDOWN;
        SDL_Scancode k = e.key.keysym.scancode;
        int a = key_action(&cfg, k);
        if (down && !e.key.repeat && k == SDL_SCANCODE_F11) {
          pump_release(); /* a janela que está sendo arrastada é solta antes de mudar */
          SDL_SetWindowFullscreen(win, (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
        } else if (a == ACT_TURBO) kb_turbo = down;
        else if (a >= 0) kb = down ? (kb | ACT_MASK[a]) : (kb & ~ACT_MASK[a]);
      } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONUP) {
        pen_event(&pen, &e, &rect.bot, px_per_win_x, px_per_win_y);
      } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
        pen_release(&pen); /* o botão pode ter sido solto fora da janela, sem que o SDL avise */
      }
    }
    /* cursor em cruz sobre a tela de toque */
    {
      int mx, my, tx, ty;
      SDL_GetMouseState(&mx, &my);
      bool over = layout_touch(&rect.bot, (int)(mx * px_per_win_x), (int)(my * px_per_win_y), false, &tx, &ty);
      SDL_SetCursor(over && !in_menu ? cur_cross : cur_arrow);
    }
    if (in_menu) { /* jogo pausado: mostra o último quadro escurecido com o menu por cima */
      menu_update(&menu, &cfg, SDL_GetTicks(), cfg_path, pad_count() > 0); /* repete a direção segurada no controle... */
      if (menu.volume_changed && dev) { /* ...e o que a repetição mudou vale como se fosse um evento: bipe do volume e tamanho da janela */
        static int16_t beep[2 * 4410];
        int n = make_beep(beep, 4410, cfg.volume);
        snd_once(dev, beep, n);
      }
      menu.volume_changed = false;
      if (cfg.layout != last_layout || cfg.swap != last_swap) { apply_size(win, &cfg); last_layout = cfg.layout; last_swap = cfg.swap; }
      draw_screens(&view, tex, g, &cfg, &rect);
      menu_draw(ren, &menu, &cfg, pad_count() > 0, ww, wh);
      SDL_RenderPresent(ren);
      pump_wait(16);
      continue;
    }

    bool pad_turbo;
    uint16_t pm = pad_poll(&cfg, &pad_turbo);
    blocked &= pm;
    nds_set_keys(g, kb | scripted_keys(nframes) | (pm & ~blocked));
    int tdx, tdy;
    bool tdown = pen_point(&pen, &tdx, &tdy); /* um dedo (esquerdo), o dedo fixo (direito) ou o ponto médio dos dois */
    if (log_touch) {
      static struct { bool down; int x, y; } last;
      if (tdown != last.down || (tdown && (tdx != last.x || tdy != last.y))) fprintf(stderr, "touch %s %d %d\n", tdown ? "down" : "up", tdx, tdy);
      last.down = tdown; last.x = tdx; last.y = tdy;
    }
    nds_set_touch(g, tdown, tdx, tdy);
    turbo_on = turbo_update(cfg.turbo_toggle, kb_turbo || pad_turbo, &turbo_was_down, turbo_on);
    static Uint32 wait_ms; /* desde quando este quadro espera pelos outros */
    double spd = dslink_connected(&g->link) ? 1.0 : speed_factor(&cfg, turbo_on); /* conectado, o turbo fica de fora: o outro jogo não acompanharia */

    bool draw_after;
    normal_speed = spd == 1.0;
    bool draw_now = pace_draw_next(&pace, spd, &draw_after); /* o que o monitor não mostraria nem é composto */
    nds_set_draw(g, draw_now, draw_after);
#ifdef POKE_LINKSTAT
    Uint64 wl_a = WL_NOW();
#endif
    Uint64 frame_t = SDL_GetPerformanceCounter();
    pool_waited = 0;
    nds_run_frame(g);
    while (g->link_waiting && g->wlan.dormindo) { /* pela rede, o convidado espera aqui a hora do quadro, e não depois dele (wifi_lan.h): não é trabalho do motor */
      Uint64 t0 = SDL_GetPerformanceCounter();
      pump_wait(1);
      nds_lan_idle(g);
      t0 = SDL_GetPerformanceCounter() - t0;
      pace.held += t0; frame_t += t0;
      nds_run_frame(g);
    }
#ifdef POKE_LINKSTAT
    wl_run += WL_NOW() - wl_a; wl_fr += WL_NOW() - wl_a;
#endif
    g_win_frames += !g->link_waiting;
    if (g->link_waiting) { /* o par ainda não chegou ao tempo que a janela permite: espera um instante sem contar nem desenhar o quadro */
      static Uint32 last_draw;
      if (!wait_ms) wait_ms = SDL_GetTicks() | 1;
#ifdef POKE_LINKSTAT
      Uint64 wl_w = WL_NOW();
#endif
      nds_link_wait(g);
#ifdef POKE_LINKSTAT
      wl_wait += WL_NOW() - wl_w; wl_fw += WL_NOW() - wl_w; wl_loops++;
#endif
      if (SDL_GetTicks() - last_draw > 100) { last_draw = SDL_GetTicks(); draw_screens(&view, tex, g, &cfg, &rect); link_overlay(win, ren, &menu, menu_ok, &g->link, ww, wh, cfg.lang); SDL_RenderPresent(ren); }
      continue;
    }
    if (wait_ms && g->lan.on && SDL_GetTicks() - wait_ms > 34) pace_reset(&pace); /* uma parada da rede não se recupera correndo: o ritmo recomeça daqui */
    wait_ms = 0;
    if (g->reset_requested) { /* L+R+Start+Select nos jogos: o jogo chama o SoftReset do BIOS, que reinicia o aparelho com o mesmo cartão e save */
      if (!restart_machine(g, rom, sav, &applied, &cfg.clock)) { running = false; continue; }
      kb = 0; kb_turbo = false; pen_release(&pen); blocked = 0;
      pace_reset(&pace);
      continue;
    }
    apply_volume(g->spu.buf, g->spu.nbuf, cfg.volume);
    if (g->save_dirty || g->s2.dirty) { if (++dirty_frames >= 60) { nds_save(g); dirty_frames = 0; } } /* a Flash é escrita aos poucos: grava no disco quando assenta (cerca de 1 s) */
    else dirty_frames = 0;
    if (max_frames && ++nframes >= (unsigned long)max_frames) running = false;
    else if (!max_frames) nframes++;
    /* fora de 1x só apresenta o que o monitor mostraria (o turbo não gasta tempo desenhando quadros que ninguém vê) */
#ifdef POKE_LINKSTAT
    Uint64 wl_d = WL_NOW();
#endif
    if (pace_present_due(&pace, spd)) {
      SDL_GetRendererOutputSize(ren, &ww, &wh); /* a janela presa ao mouse pode ter mudado de tamanho depois da leitura de eventos (winpump.h) */
      rect = layout_compute(cfg.layout, g_group_n ? SCALE_FILL : cfg.scale, cfg.swap, ww, wh);
      draw_screens(&view, tex, g, &cfg, &rect);
      pen_marker_draw(ren, &rect.bot, &pen);
      if (spd != 1.0 && menu_ok) {
        char hud[40];
        speed_hud_real(spd, pace_speed(&pace), hud, sizeof hud, cfg.lang);
        hud_draw(ren, &menu, hud, ww, wh);
      }
      link_overlay(win, ren, &menu, menu_ok, &g->link, ww, wh, cfg.lang);
      double ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
      if (draw_now && spd == 1.0) hires_waited(g_hires, (double)pool_waited * ms, (double)(SDL_GetPerformanceCounter() - frame_t) * ms);
      if (g->g3.mid) pace_present_even(&pace, spd, 0);
      pace_present_wait(&pace, spd); /* a atualização do monitor em que ele entra */
      SDL_RenderPresent(ren);
    }
#ifdef POKE_LINKSTAT
    wl_draw += WL_NOW() - wl_d; wl_fd = WL_NOW() - wl_d;
    Uint64 wl_p = WL_NOW();
    Uint32 wl_q0 = dev ? snd_queued(dev) : 0; /* a fila de som antes de entregar o quadro: zero aqui é uma falta de som */
    if (wl_t_pace_end) { /* do fim da espera do quadro anterior até aqui: o trabalho do quadro */
      double ms = (double)(wl_p - wl_t_pace_end) * 1000.0 / (double)SDL_GetPerformanceFrequency();
      wl_hist[ms < 4 ? 0 : ms < 8 ? 1 : ms < 12 ? 2 : ms < 16 ? 3 : ms < 20 ? 4 : ms < 24 ? 5 : ms < 32 ? 6 : 7]++;
    }
#endif

    pace.phase = g->wlan.fase;
    for (Uint64 t0 = SDL_GetPerformanceCounter(); spd == 1.0 && pace_left(&pace, spd) > 2 && nds_lan_idle(g); ) { pump_wait(1); pace.held += SDL_GetPerformanceCounter() - t0; t0 = SDL_GetPerformanceCounter(); }
    pace_audio(&pace, &cfg, spd, g->spu.buf, g->spu.nbuf); /* entrega o som no modo do turbo e espera o tempo do quadro */
    g->spu.nbuf = 0;
    g->wlan.hora = g->lan.on ? dsnet_us() + (int64_t)(pace_left(&pace, spd) * 1000) - 500 : 0;
#ifdef POKE_LINKSTAT
    wl_pace += WL_NOW() - wl_p; wl_t_pace_end = WL_NOW();
    if (wl_frames < WL_TRACE_MAX) {
      double ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
      wl_tr[wl_frames][0] = (float)(wl_fr * ms); wl_tr[wl_frames][1] = (float)(wl_fw * ms); wl_tr[wl_frames][2] = (float)(wl_fd * ms);
      wl_tr[wl_frames][3] = (float)((WL_NOW() - wl_p) * ms);
      wl_tr[wl_frames][4] = (float)(wl_q0 / 4.0 * 1000.0 / 44100.0);
    }
    if (wl_frames < WL_TRACE_MAX) {
      wl_ts[wl_frames] = (double)wl_t_pace_end * 1000.0 / (double)SDL_GetPerformanceFrequency();
      wl_tsl[wl_frames] = (unsigned)(dslink_stat_sleeps() - wl_s0); wl_s0 = dslink_stat_sleeps();
      wl_twl[wl_frames] = (unsigned)(wl_loops - wl_l0); wl_l0 = wl_loops;
      wl_tto[wl_frames] = (unsigned)(dslink_stat_timeouts() - wl_to0); wl_to0 = dslink_stat_timeouts();
      wl_tsu[wl_frames] = (float)((double)(dslink_stat_sleep_us() - wl_su0) / 1000.0); wl_su0 = dslink_stat_sleep_us();
      wl_tlo[wl_frames] = (unsigned)(dslink_stat_lost() - wl_lo0); wl_lo0 = dslink_stat_lost();
    }
    wl_fr = wl_fw = wl_fd = 0; wl_frames++;
#endif
  }
  if (!g_dead) { nds_save(g); warn_message(g->warn); }
  if (own_size && cfg_path && (!max_frames || config_arg)) window_remember(&track, &cfg, cfg_path); /* um teste com --frames não mexe nas configurações do jogador */
  char stats[256];
  pace_stats(&pace, (SDL_GetTicks() - started) / 1000.0, stats, sizeof stats);
  fprintf(stderr, "[%s] %lu frames in %.1f s = %.2f fps; %s\n", SDL_GetCurrentVideoDriver(), nframes, (SDL_GetTicks() - started) / 1000.0,
          nframes * 1000.0 / (SDL_GetTicks() - started + 1), stats);
#ifdef POKE_LINKSTAT
  if (wl_frames && getenv("POKE_LINK_TRACE")) {
    char tp[400];
    snprintf(tp, sizeof tp, "%s.%s.csv", getenv("POKE_LINK_TRACE"), GAME_BIN); /* um arquivo por jogo: as duas janelas herdam a mesma variável */
    FILE *tf = fopen(tp, "w");
    if (tf) {
      for (unsigned long i = 0; i < wl_frames && i < WL_TRACE_MAX; i++) fprintf(tf, "%lu,%.3f,%.3f,%.3f,%.3f,%.2f,%.3f,%u,%u,%u,%.3f,%u\n", i, wl_tr[i][0], wl_tr[i][1], wl_tr[i][2], wl_tr[i][3], wl_tr[i][4], wl_ts[i], wl_tsl[i], wl_twl[i], wl_tto[i], wl_tsu[i], wl_tlo[i]);
      fclose(tf);
    }
  }
  if (wl_frames) {
    double f = (double)SDL_GetPerformanceFrequency(), n = (double)wl_frames;
    fprintf(stderr, "janela(depuracao), ms por quadro: emulacao %.2f, espera do par %.2f (%lu esperas), desenho e apresentacao %.2f, espera do ritmo %.2f; trabalho do quadro (ms) <4:%lu <8:%lu <12:%lu <16:%lu <20:%lu <24:%lu <32:%lu mais:%lu\n",
            wl_run * 1000.0 / f / n, wl_wait * 1000.0 / f / n, wl_loops, wl_draw * 1000.0 / f / n, wl_pace * 1000.0 / f / n, wl_hist[0], wl_hist[1], wl_hist[2], wl_hist[3], wl_hist[4], wl_hist[5], wl_hist[6], wl_hist[7]);
  }
#endif
  pump_end();
  pads_close();
  hires_close(g_dead ? NULL : g);
  if (hr_tex) { SDL_DestroyTexture(hr_tex); hr_tex = NULL; }
  if (!g_dead) nds_link_close(g);
  menu_free(&menu);
  if (dev) snd_close(dev);
  SDL_FreeCursor(cur_cross);
  view_free(&view);
  SDL_DestroyTexture(tex);
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}

static void usage(void) {
  fprintf(stderr,
          "usage: " GAME_BIN " ROM.nds [--scale N] [--save FILE] [--config FILE] [--perfil N|auto] [--clock AAAA-MM-DDTHH:MM]\n"
          "       " GAME_BIN " ROM.nds --headless --frames N [--press FRAME:BUTTON[:HOLD]]... [--touch FRAME:X:Y[:HOLD]]... [--shot FRAME:FILE.ppm]...\n"
          "--rom-offset N --rom-size M: a ROM comeca no byte N do arquivo dado e tem M bytes (o executavel com a ROM embutida passa o proprio arquivo; sem isto, a ROM e o arquivo inteiro).\n"
          "--perfil N (1 a 4): outro save, para abrir duas copias do mesmo jogo ao mesmo tempo (ex.: trocar Pokemon entre elas).\n"
          "--perfil auto: o primeiro perfil (1 a 4) cujo save nao esta aberto em outra janela.\n"
          "--janela padrao|ultimo|pequena|media|grande|maximizada|cheia: o tamanho em que a janela abre (o launcher passa); fica nas configuracoes.\n"
          "--clock AAAA-MM-DDTHH:MM: relogio do console so nesta sessao (nao vai para o arquivo; no Game Boy Color muda o contador do save).\n"
          "--draw-every N (so com --headless): compoe a imagem de 1 quadro a cada N (e dos de --shot); os outros so mantem o estado, como o turbo faz (para testar).\n"
          "--hires N[s]: so com --headless: desenha o 3D tambem em N vezes a resolucao (1 a 6; s: com as bordas suavizadas) e grava cada --shot tambem em ARQUIVO.hr.ppm (para comparar).\n"
          "--extra: so com --headless --hires: com o quadro extra do menu, como na janela.\n"
          "--restart FRAME (so com --headless): reinicia o jogo nesse quadro, como o item Reiniciar o jogo do menu (para testar).\n"
          "--dump FRAME:ENDERECO:TAMANHO:ARQUIVO (so com --headless): grava a memoria (lida pelo barramento do ARM9, ex.: 0x02000000) no fim desse quadro (para testar).\n"
          "--remote DIR (so com --headless): obedece a comandos de DIR/cmd.txt (run N, key BOTAO HOLD, tap X Y HOLD, drag X0 Y0 X1 Y1 QUADROS [PARADA], release, shot ARQ.ppm, save, info, quit) e responde em DIR/out.txt (para dirigir o jogo ao vivo em testes).\n"
          "--slot2 CAMINHO.gba [--slot2-save ARQUIVO] [--slot2-offset N --slot2-size M]: poe um cartucho de GBA no slot 2 (Pal Park); o save e a Flash de 128 KiB (131072 bytes), com trava e gravacao atomica; sem --slot2-save a Flash comeca apagada e nao vai para o disco; --slot2-offset/--slot2-size dizem onde a ROM esta num executavel com ela embutida.\n"
          "--show (so com --headless --remote): abre uma janela so para ver o piloto (desenha todos os quadros no tempo real; POKE_SHOW_SPEED=N muda a velocidade; ignora teclado e mouse).\n"
          "--grupo I/N: esta e a janela I (1 a N) de um grupo de N janelas (2 a 4) lado a lado: cada uma toma o seu lugar numa grade simetrica da tela, inteira e com a proporcao do jogo (o launcher passa; --scale nao conta).\n"
          "--link / --no-link: liga ou desliga a conexao com outro jogo da mesma geracao (padrao: desligada; ainda sem item no menu); --link-sock CAMINHO: outro ponto de encontro.\n"
          "--lan: os outros jogos estao em outros computadores da rede local (experimental); --lan-ip IP: procura direto naquele endereco.\n"
          "--speed N|max: roda sempre na velocidade N (0.05 a 1000) ou o mais rapido possivel, so nesta sessao (para medir o turbo).\n"
          "Esc (ou R3 no controle) abre o menu (disposicao das telas, remapear teclas/botoes, turbo, volume). F11 = tela cheia.\n"
          "A tela de baixo e a tela de toque: clique e arraste com o botao esquerdo do mouse.\n"
          "padrao: setas, Z=A, X=B, S=X, A=Y, Q=L, W=R, Enter=Start, Backspace=Select, Tab=turbo; controle: d-pad/analogico,\n"
          "        botao da direita=A, de baixo=B, de cima=X, da esquerda=Y, LB/RB=L/R, Start, Back=Select, gatilho direito=turbo\n");
}

int main(int argc, char **argv) {
#ifdef _WIN32
  winpack_init(&argc, &argv);
#elif defined(__linux__)
  linuxpack_init(&argc, &argv);
#endif
  const char *rom = NULL, *sav = NULL, *config = NULL;
  int profile = 1;
  bool profile_auto = false;
  int scale = 0, frames = 0;
  bool hl = false;
  static Press press[4096]; int np = 0;
  static Touch touch[1024]; int nt = 0;
  static Shot shot[128]; int ns = 0;
  int restart_at = -1;
  for (int i = 1; i < argc; i++) {
    const char *a = argv[i];
    if (!strcmp(a, "--headless")) hl = true;
    else if (!strcmp(a, "--extra")) hl_extra = true;
    else if (!strcmp(a, "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if (!strcmp(a, "--restart") && i + 1 < argc) restart_at = atoi(argv[++i]);
    else if (!strcmp(a, "--hires") && i + 1 < argc) { char c = 0; if (sscanf(argv[++i], "%d%c", &hl_hires, &c) < 1 || hl_hires < 1 || hl_hires > 6) hl_hires = 1; hl_smooth = c == 's'; }
    else if (!strcmp(a, "--draw-every") && i + 1 < argc) g_draw_every = atoi(argv[++i]);
    else if (!strcmp(a, "--scale") && i + 1 < argc) scale = scale_arg(argv[++i]);
    else if (!strcmp(a, "--save") && i + 1 < argc) sav = argv[++i];
    else if (!strcmp(a, "--config") && i + 1 < argc) config = argv[++i];
    else if (!strcmp(a, "--rom-offset") && i + 1 < argc) g_rom_range.offset = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(a, "--rom-size") && i + 1 < argc) g_rom_range.size = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(a, "--clock") && i + 1 < argc) {
      if (!parse_clock_arg(argv[++i], &g_clock_cli_target)) { fprintf(stderr, "--clock espera AAAA-MM-DDTHH:MM (2000 a 2099)\n"); return 2; }
      g_clock_cli = true;
    } else if (!strcmp(a, "--janela") && i + 1 < argc) { if (!parse_window_arg(argv[++i])) return 2;
    } else if (!strcmp(a, "--perfil") && i + 1 < argc) {
      if (!parse_profile_arg(argv[++i], &profile, &profile_auto)) { fprintf(stderr, "--perfil vai de 1 a 4, ou auto\n"); return 2; }
    }
    else if (!strcmp(a, "--log-touch")) { log_touch = true; setvbuf(stderr, NULL, _IONBF, 0); } /* o log tem de chegar na hora a quem lê o arquivo ou o cano */
    else if (!strcmp(a, "--remote") && i + 1 < argc) g_remote_dir = argv[++i];
    else if (!strcmp(a, "--show")) g_remote_show = true;
    else if (!strcmp(a, "--link")) g_link_cli = 1;
    else if (!strcmp(a, "--no-link")) g_link_cli = 0;
    else if (!strcmp(a, "--lan")) { g_lan = true; g_link_cli = 1; }
    else if (!strcmp(a, "--lan-ip") && i + 1 < argc) { g_lan = true; g_link_cli = 1; g_lan_ip = argv[++i]; }
    else if (!strcmp(a, "--grupo") && i + 1 < argc) { if (!parse_group_arg(argv[++i], &g_group_i, &g_group_n)) return 2; }
    else if (!strcmp(a, "--link-sock") && i + 1 < argc) snprintf(g_link_sock, sizeof g_link_sock, "%s", argv[++i]);
    else if (!strcmp(a, "--link-peers") && i + 1 < argc) { g_link_peers = atoi(argv[++i]); if (g_link_peers < 1) g_link_peers = 1; if (g_link_peers > 3) g_link_peers = 3; }
    else if (!strcmp(a, "--slot2") && i + 1 < argc) g_slot2_rom = argv[++i];
    else if (!strcmp(a, "--receber-download")) g_dl_receive = true;
    else if (!strcmp(a, "--slot2-save") && i + 1 < argc) g_slot2_sav = argv[++i];
    else if (!strcmp(a, "--slot2-offset") && i + 1 < argc) g_slot2_off = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(a, "--slot2-size") && i + 1 < argc) g_slot2_size = strtoull(argv[++i], NULL, 10);
#ifdef DS_LINK_ENSAIO
    else if (!strcmp(a, "--link-ensaio") && i + 1 < argc) g_ens_w = strtoull(argv[++i], NULL, 10);
#endif
    else if (!strcmp(a, "--speed") && i + 1 < argc) { if (!parse_speed_arg(argv[++i])) { fprintf(stderr, "--speed espera um numero de 0.05 a 1000 ou max\n"); return 2; } }
    else if (!strcmp(a, "--press") && i + 1 < argc && np < 4096) {
      char name[16]; int f, h = 5;
      if (sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h) < 2) { usage(); return 2; }
      uint16_t m = 0;
      m = button_by_name(name);
      if (!m) { fprintf(stderr, "unknown button '%s'\n", name); return 2; }
      press[np++] = (Press){f, h, m};
    } else if (!strcmp(a, "--touch") && i + 1 < argc && nt < 1024) {
      int f, x, y, h = 6;
      if (sscanf(argv[++i], "%d:%d:%d:%d", &f, &x, &y, &h) < 3) { usage(); return 2; }
      touch[nt++] = (Touch){f, h, x, y};
    } else if (!strcmp(a, "--dump") && i + 1 < argc && g_ndump < 16) { /* FRAME:ENDERECO:TAMANHO:ARQUIVO, endereco e tamanho em decimal ou 0x... */
      char *arg = argv[++i], *c1 = strchr(arg, ':'), *c2 = c1 ? strchr(c1 + 1, ':') : NULL, *c3 = c2 ? strchr(c2 + 1, ':') : NULL;
      if (!c3) { usage(); return 2; }
      *c1 = *c2 = *c3 = 0;
      unsigned long long sz = strtoull(c2 + 1, NULL, 0);
      if (sz == 0 || sz > (64u << 20)) { fprintf(stderr, "--dump: tamanho de 1 a 64 MiB\n"); return 2; }
      g_dump[g_ndump++] = (Dump){atoi(arg), (uint32_t)strtoull(c1 + 1, NULL, 0), (uint32_t)sz, c3 + 1};
    } else if (!strcmp(a, "--shot") && i + 1 < argc && ns < 128) {
      char *arg = argv[++i], *c = strchr(arg, ':');
      if (!c) { usage(); return 2; }
      *c = 0;
      shot[ns++] = (Shot){atoi(arg), c + 1};
    } else if (a[0] != '-' && !rom) rom = a;
    else { usage(); return 2; }
  }
  if (!rom) { usage(); return 2; }
  if (g_remote_dir && !hl) { fprintf(stderr, "--remote so vale com --headless\n"); return 2; }
  if (g_remote_show && !g_remote_dir) { fprintf(stderr, "--show so vale com --headless --remote\n"); return 2; }
  if (g_draw_every > 1 && !hl) { fprintf(stderr, "--draw-every so vale com --headless"); fputc(10, stderr); return 2; }
  if (restart_at >= 0 && !hl) { fprintf(stderr, "--restart so vale com --headless"); fputc(10, stderr); return 2; }
  if (restart_at >= 0 && g_link_cli == 1) { fprintf(stderr, "--restart so vale sem --link\n"); return 2; }
  if (hl_extra && !(hl && hl_hires)) { fprintf(stderr, "--extra so vale com --headless --hires N\n"); return 2; }
  if (g_group_n && hl) { fprintf(stderr, "--grupo so vale com janela (sem --headless)\n"); return 2; }
  if (g_ndump && !hl) { fprintf(stderr, "--dump so vale com --headless\n"); return 2; }
  if ((g_slot2_sav || g_slot2_off || g_slot2_size) && !g_slot2_rom) { fprintf(stderr, "--slot2-save, --slot2-offset e --slot2-size precisam de --slot2 CAMINHO\n"); return 2; }
  slot2_remember_cli();

  char sav_buf[1024];
  if (!sav) {
    const char *base = strrchr(rom, '/');
    snprintf(sav_buf, sizeof sav_buf, "%s.sav", base ? base + 1 : rom);
    sav = sav_buf;
  }
  char sav_prof[1100];
  static NDS g; /* grande: fora da pilha */
  for (;;) { /* com --perfil auto, um save aberto em outra janela manda para o perfil seguinte; o nds_load_profile que falha por trava ocupada já liberou tudo */
    profile_path(sav_prof, sizeof sav_prof, sav, profile);
    g_profile = profile;
    if (nds_load_profile_at(&g, rom, g_rom_range.offset, g_rom_range.size, sav_prof, profile)) break;
    if (!g.lock_busy) { if (!hl) warn_message(g.warn); return 1; }
    if (!(profile = profile_after_busy(profile, profile_auto, hl))) return 1;
  }
  sav = sav_prof;
  if (!hl && g_rom_range.size) session_log_start(sav, GAME_NAME); /* o jogo montado pelo launcher, aberto sem terminal: a saída vai para o log ao lado do save (sessionlog.h) */
  { /* POKE_CLOCK_EMU=1 (só sem janela): o RTC anda com o tempo emulado, e o --clock vale a partir do instante 0 (a mesma base nas duas contas) */
    const char *ce = getenv("POKE_CLOCK_EMU");
    if (hl && ce && *ce == '1') { g.clock_emu = true; g.clock_emu_base = (int64_t)time(NULL); }
  }
  if (hl && g_clock_cli) {
    ClockCfg pc = {false, 0}, cli = {true, clock_offset_for(g_clock_cli_target, g.clock_emu ? g.clock_emu_base : (int64_t)time(NULL))};
    clock_engine_apply(&g, &pc, &cli);
  }
#ifdef DS_LINK_ENSAIO
  if (g_ens_w && !ensaio_init(&g, &g_ens, g_ens_w, g_link_sock[0] ? g_link_sock : NULL, profile)) return 1;
#endif
  if (g_slot2_rom && !nds_slot2_attach(&g, g_slot2_rom, g_slot2_off, g_slot2_size, g_slot2_sav)) { if (!hl) warn_message(g.warn); nds_free(&g); return 1; }
  link_setup(&g);
  if (g_dl_receive) {
    if (!g.link.enabled) { fprintf(stderr, "--receber-download precisa de --link\n"); nds_free(&g); return 2; }
    nds_dl_start(&g);
  }
  g_press = press; g_npress = np;
  if (hl && hl_hires) {
    hires_open(1);
    if (!g_hires) { fprintf(stderr, "[hires] sem memoria\n"); return 1; }
    hires_config(g_hires, hl_hires, hl_smooth, hl_hires);
    hires_attach(g_hires, &g);
    g3_extra(&g, hl_extra);
  }
  int rc = hl ? (g_remote_dir ? remote_loop(&g, g_remote_dir) : headless(&g, frames, press, np, touch, nt, shot, ns, rom, sav, restart_at)) : window_loop(&g, rom, sav, scale, frames, config);
  if (hl && hl_hires) hires_close(g_dead ? NULL : &g);
  if (!g_dead) nds_free(&g); /* depois de um reinício que não carregou, o motor já está vazio */
  return rc;
}
