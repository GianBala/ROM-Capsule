/* Frontend (janela SDL, áudio, menu, perfis, conexão entre janelas) dos aparelhos de uma tela: Game Boy, Game Boy Color e Game Boy Advance.
 * O que muda de um para outro está em systems/<sistema>/src/machine.h; o que não depende do aparelho está em frontend.c. */
#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "frontend.h"
#include "game.h"
#include "icon.h"
#include "machine.h"
#include "menu.h"
#include "machine_hooks.h"
#include "resample.h"
#include "settings.h"
#include "winpack.h"

static void write_ppm(const Machine *g, const char *path) {
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    uint32_t c = g->fb[i];
    fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f);
  }
  fclose(f);
}

typedef struct { int frame, hold; Buttons mask; } Press;
typedef struct { int frame; const char *path; } Shot;

static int headless(Machine *g, int frames, Press *p, int np, Shot *s, int ns) {
  Buttons keys = 0;
  for (int f = 0; f < frames; f++) {
    for (int i = 0; i < np; i++) {
      if (f == p[i].frame) keys |= p[i].mask;
      if (f == p[i].frame + p[i].hold) keys &= ~p[i].mask;
    }
    m_set_buttons(g, keys);
    m_run_frame(g);
    if (g->link.enabled) { /* conexão no modo sem janela (testes): enquanto o par não chega ao tempo permitido, espera e continua o mesmo quadro */
      link_poll(&g->link, m_ticks(g));
      for (int tries = 0; g->link_waiting && tries < 20000; tries++) { link_publish(&g->link, m_ticks(g), true); link_wait(&g->link, 2); link_poll(&g->link, m_ticks(g)); m_run_frame(g); }
      if (g->link.notice_new) { fprintf(stderr, "link: %s\n", g->link.notice); g->link.notice_new = false; }
    }
    g->apu.nbuf = 0;
    for (int i = 0; i < ns; i++) if (f == s[i].frame) write_ppm(g, s[i].path);
  }
  m_report(g, frames);
  return 0;
}

/* Desenha o quadro do jogo no maior múltiplo inteiro que cabe na janela, centralizado (pixels nítidos). */
static void draw_game(SDL_Renderer *ren, SDL_Texture *tex, const Machine *g, int w, int h) {
  int sc = w / SCREEN_W < h / SCREEN_H ? w / SCREEN_W : h / SCREEN_H;
  if (sc < 1) sc = 1;
  SDL_Rect dst = {(w - SCREEN_W * sc) / 2, (h - SCREEN_H * sc) / 2, SCREEN_W * sc, SCREEN_H * sc};
  SDL_UpdateTexture(tex, NULL, g->fb, SCREEN_W * 4);
  SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
  SDL_RenderClear(ren);
  SDL_RenderCopy(ren, tex, NULL, &dst);
}

/* Conexão com outro jogo da mesma geração (link.h). --link / --no-link valem mais que o arquivo de configurações. */
static int g_link_cli = -1; /* -1 = segue o arquivo; 0 = --no-link; 1 = --link */
static char g_link_sock[108];
static void link_setup(Machine *g, bool wanted) {
  link_init(&g->link, GAME_GEN, GAME_NAME, g_profile, GAME_LINK_WINDOW);
  if (g_link_sock[0]) link_set_path(&g->link, g_link_sock);
  link_enable(&g->link, g_link_cli >= 0 ? g_link_cli == 1 : wanted);
}

/* Título da janela com o estado da conexão e um aviso de 3 s no canto (conectou, desconectou, esperando o outro jogo). */
static void link_overlay(SDL_Window *win, SDL_Renderer *ren, const Menu *menu, bool menu_ok, Link *lk, int w, int h) {
  static char last_title[160], notice[96];
  static Uint32 until;
  char st[80], title[160];
  if (lk->enabled) snprintf(title, sizeof title, "%s - %s", window_title(), link_status(lk, st, sizeof st));
  else snprintf(title, sizeof title, "%s", window_title());
  if (strcmp(title, last_title)) { snprintf(last_title, sizeof last_title, "%s", title); SDL_SetWindowTitle(win, title); }
  if (lk->notice_new) { snprintf(notice, sizeof notice, "%s", lk->notice); lk->notice_new = false; until = SDL_GetTicks() + 3000; }
  if (!menu_ok) return;
  if (lk->state == LINK_CONNECTED && lk->peer_paused) hud_draw(ren, menu, "Aguardando o outro jogo (menu aberto)", w, h);
  else if (SDL_GetTicks() < until) hud_draw(ren, menu, notice, w, h);
}

static int window_loop(Machine *g, int scale, int max_frames, const char *config_arg) {
  /* ID da janela (antes do SDL_Init, que é quando o SDL lê isso) = <GAME_ID>.desktop, para a barra de tarefas achar o ícone */
  SDL_setenv("SDL_VIDEO_WAYLAND_WMCLASS", GAME_ID, 0);
  SDL_setenv("SDL_VIDEO_X11_WMCLASS", GAME_ID, 0);
  if (!sdl_start()) return 1;
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
  SDL_SetHint(SDL_HINT_APP_NAME, GAME_NAME);
  SDL_Window *win = SDL_CreateWindow(window_title(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     SCREEN_W * scale, SCREEN_H * scale, SDL_WINDOW_RESIZABLE);
  if (win) {
    SDL_SetWindowMinimumSize(win, M_MIN_W, M_MIN_H);
    SDL_Surface *ic = SDL_CreateRGBSurfaceWithFormatFrom((void *)ICON_RGBA, 64, 64, 32, 64 * 4, SDL_PIXELFORMAT_RGBA32);
    if (ic) { SDL_SetWindowIcon(win, ic); SDL_FreeSurface(ic); }
  }
  SDL_Renderer *ren = win ? SDL_CreateRenderer(win, -1, 0) : NULL; /* sem exigir aceleração: o SDL prefere o acelerado e cai para o de software (VM sem 3D, desktop remoto) */
  if (!ren) { fprintf(stderr, "SDL window/renderer: %s\n", SDL_GetError()); return 1; }
  SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
  if (!tex) { fprintf(stderr, "SDL texture: %s\n", SDL_GetError()); return 1; }

  SDL_AudioSpec want = {.freq = 44100, .format = AUDIO_S16SYS, .channels = 2, .samples = 512}, have;
  SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  if (dev) SDL_PauseAudioDevice(dev, 0);
  else fprintf(stderr, "audio disabled: %s\n", SDL_GetError());

  char cfg_buf[1100];
  const char *cfg_path = config_arg ? config_arg : default_config_path(cfg_buf, sizeof cfg_buf);
  Settings cfg;
  settings_defaults(&cfg);
  if (cfg_path) settings_load(&cfg, cfg_path);
  ClockCfg applied = cfg.clock; /* o relógio que o motor está usando */
  if (g_clock_cli) { /* --clock vale só nesta sessão: o arquivo continua com o que estava */
    cfg.clock_keep = cfg.clock;
    cfg.clock = (ClockCfg){true, clock_offset_for(g_clock_cli_target, (int64_t)time(NULL))};
    cfg.clock_temp = true;
  }
  clock_engine_apply(g, &applied, &cfg.clock);
  applied = cfg.clock;
  Menu menu;
  bool menu_ok = menu_init(&menu, ren);
  menu.clock_mode = clock_menu_mode(g);
  menu.clock_note = clock_menu_note(g);
  menu.link_visible = true;
  menu.link_label = "Cabo link";
  link_setup(g, cfg.link);
  Link *lk = &g->link;
  if (!menu_ok) fprintf(stderr, "menu desativado: %s\n", SDL_GetError());

  bool running = true, in_menu = false, turbo_on = false, turbo_was_down = false, kb_turbo = false;
  Buttons kb = 0, blocked = 0; /* blocked: botões do controle que estavam apertados ao sair do menu, ignorados até soltar */
  double prev_spd = 1.0;
  int skip = 0, dirty_frames = 0;
  Resampler rs;
  resampler_reset(&rs);
  unsigned long nframes = 0;
  Uint32 started = SDL_GetTicks();
  Uint64 freq = SDL_GetPerformanceFrequency(), next = SDL_GetPerformanceCounter();
  const double frame_s = M_FRAME_SECONDS;
  while (running) {
    warn_message(g->warn);
    link_poll(lk, m_ticks(g));
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) running = false;
      else if (e.type == SDL_CONTROLLERDEVICEADDED) pad_add(e.cdevice.which);
      else if (e.type == SDL_CONTROLLERDEVICEREMOVED) pad_remove(e.cdevice.which);
      else if (in_menu) {
        MenuResult r = menu_event(&menu, &cfg, &e, cfg_path, pad_count() > 0);
        if (menu.volume_changed && dev) {
          static int16_t beep[2 * 4410];
          int n = make_beep(beep, 4410, cfg.volume);
          SDL_ClearQueuedAudio(dev);
          SDL_QueueAudio(dev, beep, n * 4);
        }
        menu.volume_changed = false;
        if (r == MR_LINK) link_enable(lk, cfg.link && g_link_cli != 0);
        if (r == MR_CLOCK) { clock_engine_apply(g, &applied, &cfg.clock); applied = cfg.clock; }
        if (r == MR_QUIT) running = false;
        if (r == MR_RESUME) {
          link_set_paused(lk, false, m_ticks(g));
          bool dummy;
          in_menu = false;
          kb = 0; kb_turbo = false; turbo_on = false; turbo_was_down = false; prev_spd = 1.0;
          resampler_reset(&rs);
          blocked = pad_poll(&cfg, &dummy);
          next = SDL_GetPerformanceCounter();
          if (dev) SDL_ClearQueuedAudio(dev);
        }
      } else if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
        if (!menu_ok) { running = false; continue; }
        in_menu = true;
        menu_open(&menu);
        link_set_paused(lk, true, m_ticks(g));
        m_set_buttons(g, 0);
        m_save(g);
        if (dev) SDL_ClearQueuedAudio(dev); /* o dispositivo segue ligado: o menu toca um bipe ao mexer no volume */
      } else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
        bool down = e.type == SDL_KEYDOWN;
        SDL_Scancode k = e.key.keysym.scancode;
        int a = key_action(&cfg, k);
        if (down && !e.key.repeat && k == SDL_SCANCODE_F11)
          SDL_SetWindowFullscreen(win, (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
        else if (a == ACT_TURBO) kb_turbo = down;
        else if (a >= 0) kb = down ? (kb | ACT_MASK[a]) : (kb & ~ACT_MASK[a]);
      }
    }
    int ww, wh;
    SDL_GetRendererOutputSize(ren, &ww, &wh);
    if (in_menu) { /* jogo pausado: mostra o último quadro escurecido com o menu por cima */
      draw_game(ren, tex, g, ww, wh);
      menu_draw(ren, &menu, &cfg, pad_count() > 0, ww, wh);
      link_overlay(win, ren, &menu, menu_ok, lk, ww, wh);
      SDL_RenderPresent(ren);
      SDL_Delay(16);
      continue;
    }

    bool pad_turbo;
    Buttons pm = pad_poll(&cfg, &pad_turbo);
    blocked &= pm;
    m_set_buttons(g, kb | (pm & ~blocked));
    turbo_on = turbo_update(cfg.turbo_toggle, kb_turbo || pad_turbo, &turbo_was_down, turbo_on);
    double spd = link_connected(lk) ? 1.0 : speed_factor(&cfg, turbo_on); /* conectado, o turbo fica de fora: o outro jogo não acompanharia */

    m_run_frame(g);
    if (g->link_waiting) { /* o par ainda não chegou ao tempo que a janela permite: espera um instante sem contar nem desenhar o quadro */
      static Uint32 last_draw;
      link_publish(lk, m_ticks(g), true);
      link_wait(lk, 2);
      if (SDL_GetTicks() - last_draw > 100) { last_draw = SDL_GetTicks(); draw_game(ren, tex, g, ww, wh); link_overlay(win, ren, &menu, menu_ok, lk, ww, wh); SDL_RenderPresent(ren); }
      continue;
    }
    apply_volume(g->apu.buf, g->apu.nbuf, cfg.volume);
    if (m_save_dirty(g)) { if (++dirty_frames >= 60) { m_save(g); dirty_frames = 0; } } /* a Flash é escrita aos poucos: grava no disco quando assenta (cerca de 1 s) */
    else dirty_frames = 0;
    if (max_frames && ++nframes >= (unsigned long)max_frames) running = false;
    else if (!max_frames) nframes++;
    /* em velocidades altas desenha só parte dos quadros: o vídeo não precisa de mais que ~100 por segundo */
    int every = isfinite(spd) ? (int)(spd / 2) : 8;
    if (++skip >= (every < 1 ? 1 : every)) {
      skip = 0;
      draw_game(ren, tex, g, ww, wh);
      if (spd != 1.0 && menu_ok) {
        char hud[32];
        speed_hud(spd, hud, sizeof hud);
        hud_draw(ren, &menu, hud, ww, wh);
      }
      link_overlay(win, ren, &menu, menu_ok, lk, ww, wh);
      SDL_RenderPresent(ren);
    }

    if (!isfinite(spd)) { /* Máx: sem limite de velocidade e sem som (não existe um tom que faça sentido) */
      if (dev && isfinite(prev_spd)) SDL_ClearQueuedAudio(dev);
    } else if (dev) {
      if ((spd == 1.0) != (prev_spd == 1.0) || !isfinite(prev_spd)) resampler_reset(&rs);
      if (spd == 1.0) {
        SDL_QueueAudio(dev, g->apu.buf, g->apu.nbuf * 4);
      } else { /* o som acompanha a velocidade (mais agudo e rápido no turbo, mais grave e lento na câmera lenta) */
        static int16_t out[2 * 4096];
        int n = resampler_run(&rs, g->apu.buf, g->apu.nbuf, spd, out, 4096);
        SDL_QueueAudio(dev, out, n * 4);
      }
      /* o áudio é o relógio: espera a fila baixar para ~3 quadros de som normais (uns 50 ms) */
      Uint32 limit = spd >= 1 ? 40 : 40 + (Uint32)(2000.0 / (60.0 * spd)), t0 = SDL_GetTicks();
      Uint32 target = (Uint32)(4 * fmax(3 * 740, 3 * 735 / spd));
      while (SDL_GetQueuedAudioSize(dev) > target && SDL_GetTicks() - t0 < limit) SDL_Delay(1);
    } else {
      next += (Uint64)(frame_s / spd * freq);
      Uint64 now = SDL_GetPerformanceCounter();
      if (next > now) SDL_Delay((Uint32)((next - now) * 1000 / freq));
      else next = now;
    }
    prev_spd = spd;
    g->apu.nbuf = 0;
  }
  m_save(g);
  warn_message(g->warn);
  fprintf(stderr, "[%s] %lu frames in %.1f s = %.2f fps\n", SDL_GetCurrentVideoDriver(), nframes, (SDL_GetTicks() - started) / 1000.0,
          nframes * 1000.0 / (SDL_GetTicks() - started + 1));
  pads_close();
  link_enable(lk, false);
  menu_free(&menu);
  if (dev) SDL_CloseAudioDevice(dev);
  SDL_DestroyTexture(tex);
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}

static void usage(void) {
  fprintf(stderr,
          "usage: " GAME_BIN " ROM." M_ROM_EXT " [--scale N] [--save FILE] [--config FILE] [--perfil N] [--clock AAAA-MM-DDTHH:MM]\n"
          "       " GAME_BIN " ROM." M_ROM_EXT " --headless --frames N [--press FRAME:BUTTON[:HOLD]]... [--shot FRAME:FILE.ppm]...\n"
          "--perfil N (1 a 4): outro save, para abrir duas copias do mesmo jogo ao mesmo tempo (ex.: trocar Pokemon entre elas).\n"
          "--clock AAAA-MM-DDTHH:MM: relogio do console so nesta sessao (nao vai para o arquivo; no Game Boy Color muda o contador do save).\n"
          "--link / --no-link: liga ou desliga a conexao com outro jogo da mesma geracao (padrao: o do menu, desligado); --link-sock CAMINHO: outro ponto de encontro.\n"
          M_USAGE_KEYS);
}

int main(int argc, char **argv) {
#ifdef _WIN32
  winpack_init(&argc, &argv);
#endif
  const char *rom = NULL, *sav = NULL, *config = NULL;
  int profile = 1;
  int scale = 4, frames = 0;
  bool hl = false;
  Press press[256]; int np = 0;
  Shot shot[64]; int ns = 0;
  for (int i = 1; i < argc; i++) {
    const char *a = argv[i];
    if (!strcmp(a, "--headless")) hl = true;
    else if (!strcmp(a, "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if (!strcmp(a, "--scale") && i + 1 < argc) scale = scale_arg(argv[++i]);
    else if (!strcmp(a, "--save") && i + 1 < argc) sav = argv[++i];
    else if (!strcmp(a, "--config") && i + 1 < argc) config = argv[++i];
    else if (!strcmp(a, "--link")) g_link_cli = 1;
    else if (!strcmp(a, "--no-link")) g_link_cli = 0;
    else if (!strcmp(a, "--link-sock") && i + 1 < argc) snprintf(g_link_sock, sizeof g_link_sock, "%s", argv[++i]);
    else if (!strcmp(a, "--clock") && i + 1 < argc) {
      if (!parse_clock_arg(argv[++i], &g_clock_cli_target)) { fprintf(stderr, "--clock espera AAAA-MM-DDTHH:MM (2000 a 2099)\n"); return 2; }
      g_clock_cli = true;
    } else if (!strcmp(a, "--perfil") && i + 1 < argc) {
      profile = atoi(argv[++i]);
      if (profile < 1 || profile > 4) { fprintf(stderr, "--perfil vai de 1 a 4\n"); return 2; }
    }
    else if (!strcmp(a, "--press") && i + 1 < argc && np < 256) {
      char name[16]; int f, h = 5;
      if (sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h) < 2) { usage(); return 2; }
      Buttons m = button_by_name(name);
      if (!m) { fprintf(stderr, "unknown button '%s'\n", name); return 2; }
      press[np++] = (Press){f, h, m};
    } else if (!strcmp(a, "--shot") && i + 1 < argc && ns < 64) {
      char *arg = argv[++i], *c = strchr(arg, ':');
      if (!c) { usage(); return 2; }
      *c = 0;
      shot[ns++] = (Shot){atoi(arg), c + 1};
    } else if (a[0] != '-' && !rom) rom = a;
    else { usage(); return 2; }
  }
  if (!rom) { usage(); return 2; }

  char sav_buf[1024];
  if (!sav) {
    const char *base = strrchr(rom, '/');
    snprintf(sav_buf, sizeof sav_buf, "%s.sav", base ? base + 1 : rom);
    sav = sav_buf;
  }
  char sav_prof[1100];
  profile_path(sav_prof, sizeof sav_prof, sav, profile);
  sav = sav_prof;
  g_profile = profile;
  static Machine g; /* grande: fora da pilha */
  if (!m_load(&g, rom, sav)) {
    if (g.lock_busy && !hl) busy_message(profile);
    else if (!hl) warn_message(g.warn);
    return 1;
  }
  if (hl && g_clock_cli) {
    ClockCfg pc = {false, 0}, cli = {true, clock_offset_for(g_clock_cli_target, (int64_t)time(NULL))};
    clock_engine_apply(&g, &pc, &cli);
  }
  if (hl && g_link_cli == 1) link_setup(&g, true);
  if (hl && g_link_cli == 1) for (int i = 0; i < 10000 && !link_connected(&g.link); i++) { link_poll(&g.link, m_ticks(&g)); link_wait(&g.link, 1); } /* sem janela: espera o outro jogo (até uns 10 s) para os dois começarem juntos no quadro 0 */
  int rc = hl ? headless(&g, frames, press, np, shot, ns) : window_loop(&g, scale < 1 ? 1 : scale, frames, config);
  link_enable(&g.link, false);
  m_free(&g);
  return rc;
}
