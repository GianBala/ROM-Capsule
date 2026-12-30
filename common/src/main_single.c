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
#include "layout.h"
#include "machine.h"
#include "menu.h"
#include "romsrc.h"
#include "machine_hooks.h"
#include "sessionlog.h"

RomRange g_rom_range; /* --rom-offset e --rom-size: a ROM é essa faixa do arquivo dado (o executável com a ROM embutida) */
#include "pace.h"
#include "sound.h"
#include "resample.h"
#include "settings.h"
#include "view.h"
#include "winpump.h"
#include "linuxpack.h"
#include "winpack.h"

static bool g_extra; /* --extra (com --headless): as imagens do --shot são as do quadro extra */
#if HAS_EXTRA
static const uint32_t *picture(const Machine *g) { const uint32_t *p = m_extra(g); return p ? p : g->fb; }
#else
static const uint32_t *picture(const Machine *g) { return g->fb; }
#endif

static void write_ppm(const Machine *g, const char *path) {
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    uint32_t c = picture(g)[i];
    fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f);
  }
  fclose(f);
}

typedef struct { int frame, hold; Buttons mask; } Press;
typedef struct { int frame; const char *path; } Shot;

/* --press também vale na janela (para testar o turbo, o salvamento e o ritmo com jogos de verdade): o aperto vale pelo quadro do jogo, não pelo relógio, então sai igual em qualquer velocidade. */
static Press *g_press;
static int g_npress;
static Buttons scripted_keys(unsigned long frame) {
  Buttons k = 0;
  for (int i = 0; i < g_npress; i++) if (frame >= (unsigned long)g_press[i].frame && frame < (unsigned long)(g_press[i].frame + g_press[i].hold)) k |= g_press[i].mask;
  return k;
}

static int g_draw_every; /* --draw-every N (só com --headless): compõe a imagem de 1 quadro a cada N, e dos quadros de --shot; os outros só mantêm o estado (para testar o turbo) */

static bool g_dead; /* o reinício não conseguiu carregar de novo: o motor está vazio e ninguém deve liberá-lo outra vez */
static bool restart_machine(Machine *g, const char *rom, const char *sav, ClockCfg *applied, const ClockCfg *want, bool link_wanted);

static int headless(Machine *g, int frames, Press *p, int np, Shot *s, int ns, const char *rom, const char *sav, int restart_at) {
  Buttons keys = 0;
  /* PROTÓTIPO, ensaio: POKE_RITMO=N roda sem janela a N vezes a velocidade real e conta os quadros que passaram da folga do som (67 ms) */
  double ritmo = getenv("POKE_RITMO") ? atof(getenv("POKE_RITMO")) : 0, prazo = (double)link_us(), pior = 0;
  int atrasos = 0;
  for (int f = 0; f < frames; f++) {
    if (ritmo > 0) {
      prazo += M_FRAME_SECONDS * 1e6 / ritmo;
      double agora = (double)link_us(), falta = prazo - agora;
      if (-falta > pior) pior = -falta;
      if (falta < -67000) { atrasos++; prazo = agora; if (atrasos < 20) fprintf(stderr, "ritmo: quadro %d atrasou %.0f ms (host=%d par=%d espera=%.0f ms transf=%llu)\n", f, -falta / 1000, g->link.host, link_connected(&g->link), g->lan.frame_wait / 1000.0, (unsigned long long)g->lan.nx); }
      if (falta > 2500) SDL_Delay((Uint32)((falta - 1500) / 1000));
      while ((double)link_us() < prazo) SDL_Delay(0);
    }
    if (f == restart_at) { /* --restart: o mesmo reinício do item "Reiniciar o jogo" do menu, para testar sem janela */
      ClockCfg pc = {false, 0}, want = g_clock_cli ? (ClockCfg){true, clock_offset_for(g_clock_cli_target, (int64_t)time(NULL))} : pc;
      if (!restart_machine(g, rom, sav, &pc, &want, false)) return 1;
      keys = 0;
    }
    for (int i = 0; i < np; i++) {
      if (f == p[i].frame) keys |= p[i].mask;
      if (f == p[i].frame + p[i].hold) keys &= ~p[i].mask;
    }
    m_set_buttons(g, keys);
    if (g_draw_every > 1) {
      bool d = (f + 1) % g_draw_every == 0;
      for (int i = 0; i < ns; i++) if (f == s[i].frame) d = true;
      m_set_draw(g, d);
    }
#if HAS_EXTRA
    m_set_extra(g, g_extra);
#endif
    m_run_frame(g);
    if (g->link.enabled) { /* conexão no modo sem janela (testes): enquanto o par não chega ao tempo permitido, espera e continua o mesmo quadro */
      link_poll(&g->link, m_ticks(g));
      for (int tries = 0; g->link_waiting && tries < 20000; tries++) { link_publish(&g->link, m_ticks(g), true); link_wait(&g->link, 2); link_poll(&g->link, m_ticks(g)); m_run_frame(g); }
      if (g->link.notice_new) { fprintf(stderr, "link: %s\n", g->link.notice); g->link.notice_new = false; }
    }
    g->apu.nbuf = 0;
    for (int i = 0; i < ns; i++) if (f == s[i].frame) write_ppm(g, s[i].path);
  }
  if (ritmo > 0) fprintf(stderr, "ritmo: %.2fx, %d falhas de som, pior atraso %.1f ms\n", ritmo, atrasos, pior / 1000);
  m_report(g, frames);
  return 0;
}

/* Desenha o quadro do jogo centralizado, com a proporção exata, no tamanho que o ajuste de escala dá (layout.h) e o filtro escolhido (view.h). */
static void draw_game(View *v, SDL_Texture *tex, const Machine *g, const Settings *cfg, int w, int h) {
  Rect r = fit_rect(SCREEN_W, SCREEN_H, cfg->scale, w, h);
  SDL_Rect src = {0, 0, SCREEN_W, SCREEN_H}, dst = {r.x, r.y, r.w, r.h};
  SDL_UpdateTexture(tex, NULL, picture(g), SCREEN_W * 4);
  SDL_SetRenderDrawColor(v->ren, 0, 0, 0, 255);
  SDL_RenderClear(v->ren);
  view_draw(v, 0, tex, &src, &dst, cfg->filter);
}

/* Conexão com outro jogo da mesma geração (link.h). --link / --no-link valem mais que o arquivo de configurações. */
static int g_link_cli = -1; /* -1 = segue o arquivo; 0 = --no-link; 1 = --link */
static char g_link_sock[108];
/* PROTÓTIPO: --lan, --lan-ip; compilado com LAN_PROTO, o jogo com janela já abre procurando na rede local */
#ifdef LAN_PROTO
static bool g_lan = true;
#else
static bool g_lan;
#endif
static const char *g_lan_ip;
static bool g_lan_tc; /* --time-capsule: geração 1 com a 2 (só entre dois jogos abertos assim) */
static char g_lan_info[80]; /* o que o título mostra durante o teste */

/* uma vez por segundo: quadros por segundo e quanto do quadro se gastou esperando o outro computador */
static void lan_meter(const Machine *g) {
  static Uint32 t0; static uint64_t w0, n0; static int q; static int quiet;
  Uint32 t = SDL_GetTicks();
  q++;
  if (t - t0 < 1000) return;
  if (g->link.lan && link_connected(&g->link) && g->lan.frame_wait >= w0 && g->lan.nx >= n0) {
    double fps = q * 1000.0 / (t - t0), w = (g->lan.frame_wait - w0) / 1000.0 / q, tr = (double)(g->lan.nx - n0) / q;
    snprintf(g_lan_info, sizeof g_lan_info, TR(g->link.lang, " | %.0f fps | wait %.1f ms/frame | delay %d", " | %.0f q/s | espera %.1f ms/quadro | folga %d"), fps, w, g->lan.d);
    if (tr > 0 && (fps < 58 || ++quiet % 5 == 0)) fprintf(stderr, "rede: %.1f q/s, espera %.2f ms por quadro, %.1f transferencias por quadro, folga %d, desfeita %u, conferencia %u\n", fps, w, tr, g->lan.d, g->lan.resets, g->lan.echo_bad);
  } else g_lan_info[0] = 0;
  w0 = g->lan.frame_wait; n0 = g->lan.nx; t0 = t; q = 0;
}
static void link_setup(Machine *g, bool wanted) {
  link_init(&g->link, g_lan_tc && !strncmp(GAME_GEN, "gb", 2) && GAME_GEN[2] != 'a' ? "gbtc" : GAME_GEN, GAME_NAME, g_profile, GAME_LINK_WINDOW);
  if (g_link_sock[0]) link_set_path(&g->link, g_link_sock);
  if (g_lan) link_set_lan(&g->link, g_lan_ip);
  link_enable(&g->link, g_link_cli >= 0 ? g_link_cli == 1 : wanted);
}

/* Reiniciar o jogo sem fechar a janela: é desligar e ligar o aparelho com o mesmo cartucho e o mesmo save. Grava, solta a conexão, libera o motor e carrega de novo, e refaz o que se faz depois
 * de carregar (relógio e conexão). false = não carregou de novo: o motor ficou como depois de uma carga que falhou (sem nada a liberar), então quem chamou encerra sem tocar nele (g_dead). */
static bool restart_machine(Machine *g, const char *rom, const char *sav, ClockCfg *applied, const ClockCfg *want, bool link_wanted) {
  m_save(g);
  link_enable(&g->link, false);
  m_free(g);
  if (!m_load(g, rom, sav)) { warn_message(g->warn); g_dead = true; return false; }
  clock_engine_apply(g, applied, want);
  *applied = *want;
  link_setup(g, link_wanted);
  return true;
}

/* Sem janela: espera o outro jogo por até max_ms de relógio real, para os dois começarem juntos no quadro 0. Contar voltas de link_wait(1) não serve: no Windows o
 * poll de 1 ms dorme uns 15 ms (granularidade do relógio), e 10.000 voltas viravam 156 s; sem a pasta do ponto de encontro o laço girava sem dormir. */
static bool link_wait_peer(Machine *g, Uint32 max_ms) {
  for (Uint32 t0 = SDL_GetTicks(); SDL_GetTicks() - t0 < max_ms;) {
    link_poll(&g->link, m_ticks(g));
    if (link_connected(&g->link)) return true;
    link_wait(&g->link, 1);
    SDL_Delay(1);
  }
  return link_connected(&g->link);
}

/* Título da janela com o estado da conexão e um aviso de 3 s no canto (conectou, desconectou, esperando o outro jogo). */
static void link_overlay(SDL_Window *win, SDL_Renderer *ren, const Menu *menu, bool menu_ok, Link *lk, int w, int h, int lang) {
  static char last_title[256], notice[96];
  static Uint32 until;
  char st[80], title[256];
  if (lk->enabled) snprintf(title, sizeof title, "%s - %s%s", window_title(), link_status(lk, st, sizeof st), lk->state == LINK_CONNECTED ? g_lan_info : "");
  else snprintf(title, sizeof title, "%s", window_title());
  if (strcmp(title, last_title)) { snprintf(last_title, sizeof last_title, "%s", title); SDL_SetWindowTitle(win, title); }
  if (lk->notice_new) { snprintf(notice, sizeof notice, "%s", lk->notice); lk->notice_new = false; until = SDL_GetTicks() + 3000; }
  if (!menu_ok) return;
  if (lk->state == LINK_CONNECTED && lk->susp_ms) hud_draw(ren, menu, TR(lang, "Network problem: reconnecting...", "Falha na rede: reconectando..."), w, h);
  else if (lk->state == LINK_CONNECTED && lk->peer_paused && (!lk->lan || lk->lan_held)) hud_draw(ren, menu, TR(lang, "Waiting for the other game (menu open)", "Aguardando o outro jogo (menu aberto)"), w, h);
  else if (SDL_GetTicks() < until) hud_draw(ren, menu, notice, w, h);
}

static int g_group_i, g_group_n; /* --grupo I/N: o lugar desta janela no par que o launcher abriu; 0 = janela solta */
static int window_loop(Machine *g, const char *rom, const char *sav, int scale, int max_frames, const char *config_arg) {
  /* ID da janela (antes do SDL_Init, que é quando o SDL lê isso) = <GAME_ID>.desktop, para a barra de tarefas achar o ícone */
  SDL_setenv("SDL_VIDEO_WAYLAND_WMCLASS", GAME_ID, 0);
  SDL_setenv("SDL_VIDEO_X11_WMCLASS", GAME_ID, 0);
  if (!sdl_start()) return 1;
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
  SDL_SetHint(SDL_HINT_APP_NAME, GAME_NAME);
  char cfg_buf[1100];
  const char *cfg_path = config_arg ? config_arg : default_config_path(cfg_buf, sizeof cfg_buf);
  Settings cfg;
  settings_defaults(&cfg);
  if (cfg_path) settings_load(&cfg, cfg_path);
  window_choice(&cfg, cfg_path);
  bool own_size = scale <= 0 && !g_group_n; /* sem --scale nem --grupo: vale o tamanho escolhido no launcher, e o do fim da sessão é lembrado (o do grupo pode ter encolhido para caber: não é uma escolha) */
  if (scale <= 0) scale = 4;
  bool sized = own_size && cfg.window != WINDOW_DEFAULT;
  SDL_Window *win = SDL_CreateWindow(window_title(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     SCREEN_W * scale, SCREEN_H * scale, SDL_WINDOW_RESIZABLE | (g_group_n || sized ? SDL_WINDOW_HIDDEN : 0)); /* oculta até estar no lugar e no tamanho dela */
  if (win) {
    SDL_SetWindowMinimumSize(win, M_MIN_W, M_MIN_H);
    SDL_Surface *ic = SDL_CreateRGBSurfaceWithFormatFrom((void *)ICON_RGBA, 64, 64, 32, 64 * 4, SDL_PIXELFORMAT_RGBA32);
    if (ic) { SDL_SetWindowIcon(win, ic); SDL_FreeSurface(ic); }
    if (g_group_n) { group_place(win, &cfg, g_group_i, g_group_n, SCREEN_W, SCREEN_H, M_MIN_W, M_MIN_H, SCREEN_W * scale, SCREEN_H * scale); SDL_ShowWindow(win); }
    else if (sized) window_open(win, &cfg, SCREEN_W, SCREEN_H, M_MIN_W, M_MIN_H);
  }
  SDL_Renderer *ren = win ? view_create_renderer(win) : NULL; /* sem exigir aceleração: o SDL prefere o acelerado e cai para o de software (VM sem 3D, desktop remoto) */
  if (!ren) { fprintf(stderr, "SDL window/renderer: %s\n", SDL_GetError()); return 1; }
  SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
  if (!tex) { fprintf(stderr, "SDL texture: %s\n", SDL_GetError()); return 1; }
  View view;
  view_init(&view, ren);
  session_log_env(ren);

  pace_thread();
  SDL_AudioDeviceID dev = snd_open(44100);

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
  menu.clock_note = clock_menu_note(g, LANG_EN);
  menu.clock_note_pt = clock_menu_note(g, LANG_PT);
  menu.link_visible = true;
  menu.link_label = "Link cable";
  menu.link_label_pt = "Cabo link";
  menu.restart_visible = true;
  link_setup(g, cfg.link);
  Link *lk = &g->link;
  if (!menu_ok) fprintf(stderr, "menu desativado: %s\n", SDL_GetError());

  bool running = true, in_menu = false, turbo_on = false, turbo_was_down = false, kb_turbo = false;
  Buttons kb = 0, blocked = 0; /* blocked: botões do controle que estavam apertados ao sair do menu, ignorados até soltar */
  int dirty_frames = 0;
  Pace pace;
  pace_init(&pace, dev, M_FRAME_SECONDS, 44100, view_refresh(win).hz);
  unsigned long nframes = 0;
  pump_init(win); /* a janela pode ser arrastada sem parar o jogo (winpump.h) */
  Uint32 started = SDL_GetTicks();
  WindowTrack track = {0};
  while (running) {
    window_track(&track, win, SDL_GetTicks());
    warn_message(g->warn);
    lk->lang = cfg.lang;   /* os avisos e o título da conexão seguem o idioma do menu (o link_init zera o campo a cada reinício) */
    link_poll(lk, m_ticks(g));
    int ww, wh, winw, winh;
    SDL_GetRendererOutputSize(ren, &ww, &wh);
    SDL_GetWindowSize(win, &winw, &winh);
    pace_window(&pace, ww, wh);
    pace_follow(&pace, win);
    menu_pointer_scale(&menu, winw ? (double)ww / winw : 1.0, winh ? (double)wh / winh : 1.0);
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
        if (r == MR_LINK) link_enable(lk, cfg.link && g_link_cli != 0);
        if (r == MR_CLOCK) { clock_engine_apply(g, &applied, &cfg.clock); applied = cfg.clock; }
        if (r == MR_QUIT) running = false;
        if (r == MR_RESTART) {
          if (!restart_machine(g, rom, sav, &applied, &cfg.clock, cfg.link)) running = false;
          else {
            bool dummy;
            in_menu = false;
            kb = 0; kb_turbo = false; turbo_on = false; turbo_was_down = false; dirty_frames = 0;
            blocked = pad_poll(&cfg, &dummy);
            if (dev) snd_clear(dev); /* o som do jogo antigo não toca no novo */
            pace_reset(&pace);
          }
        }
        if (r == MR_RESUME) {
          link_set_paused(lk, false, m_ticks(g));
          bool dummy;
          in_menu = false;
          kb = 0; kb_turbo = false; turbo_on = false; turbo_was_down = false;
          blocked = pad_poll(&cfg, &dummy);
          pace_reset(&pace);
        }
      } else if ((e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE) || pad_opens_menu(&cfg, &e)) {
        if (!menu_ok) { if (e.type == SDL_KEYDOWN) running = false; continue; } /* sem menu, o Esc fecha o jogo; o botão do controle não faz nada */
        in_menu = true;
        menu_open(&menu);
        link_set_paused(lk, true, m_ticks(g));
        m_set_buttons(g, 0);
        m_save(g);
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
      }
    }
    if (in_menu) { /* jogo pausado: mostra o último quadro escurecido com o menu por cima */
      MenuResult rr = menu_update(&menu, &cfg, SDL_GetTicks(), cfg_path, pad_count() > 0); /* repete a direção segurada no controle */
      if (rr == MR_LINK) link_enable(lk, cfg.link && g_link_cli != 0);
      if (menu.volume_changed && dev) { /* o volume mudou pela repetição do d-pad: bipe, como num evento */
        static int16_t beep[2 * 4410];
        int n = make_beep(beep, 4410, cfg.volume);
        snd_once(dev, beep, n);
      }
      menu.volume_changed = false;
      draw_game(&view, tex, g, &cfg, ww, wh);
      menu_draw(ren, &menu, &cfg, pad_count() > 0, ww, wh);
      link_overlay(win, ren, &menu, menu_ok, lk, ww, wh, cfg.lang);
      SDL_RenderPresent(ren);
      pump_wait(16);
      continue;
    }

    bool pad_turbo;
    Buttons pm = pad_poll(&cfg, &pad_turbo);
    blocked &= pm;
    m_set_buttons(g, kb | scripted_keys(nframes) | (pm & ~blocked));
    turbo_on = turbo_update(cfg.turbo_toggle, kb_turbo || pad_turbo, &turbo_was_down, turbo_on);
    double spd = link_connected(lk) ? 1.0 : speed_factor(&cfg, turbo_on); /* conectado, o turbo fica de fora: o outro jogo não acompanharia */

    m_set_draw(g, pace_draw_next(&pace, spd, NULL)); /* o que o monitor não mostraria nem é composto */
#if HAS_EXTRA
    m_set_extra(g, cfg.extra_frame && spd == 1.0);
#endif
    m_run_frame(g);
    if (g->link_waiting) { /* o par ainda não chegou ao tempo que a janela permite: espera um instante sem contar nem desenhar o quadro */
      static Uint32 last_draw;
      link_publish(lk, m_ticks(g), true);
      link_wait(lk, 2);
      if (SDL_GetTicks() - last_draw > 100) { last_draw = SDL_GetTicks(); draw_game(&view, tex, g, &cfg, ww, wh); link_overlay(win, ren, &menu, menu_ok, lk, ww, wh, cfg.lang); SDL_RenderPresent(ren); }
      continue;
    }
    lan_meter(g);
    apply_volume(g->apu.buf, g->apu.nbuf, cfg.volume);
    if (m_save_dirty(g)) { if (++dirty_frames >= 60) { m_save(g); dirty_frames = 0; } } /* a Flash é escrita aos poucos: grava no disco quando assenta (cerca de 1 s) */
    else dirty_frames = 0;
    if (max_frames && ++nframes >= (unsigned long)max_frames) running = false;
    else if (!max_frames) nframes++;
    /* fora de 1x só apresenta o que o monitor mostraria (o turbo não gasta tempo desenhando quadros que ninguém vê) */
    bool show = pace_present_due(&pace, spd);
#if HAS_EXTRA
    if (cfg.extra_frame && spd == 1.0 && m_extra_skip(g)) show = false;
#endif
    if (show) {
      SDL_GetRendererOutputSize(ren, &ww, &wh); /* a janela presa ao mouse pode ter mudado de tamanho depois da leitura de eventos (winpump.h) */
      draw_game(&view, tex, g, &cfg, ww, wh);
      if (spd != 1.0 && menu_ok) {
        char hud[40];
        speed_hud_real(spd, pace_speed(&pace), hud, sizeof hud, cfg.lang);
        hud_draw(ren, &menu, hud, ww, wh);
      }
      link_overlay(win, ren, &menu, menu_ok, lk, ww, wh, cfg.lang);
#if HAS_EXTRA
      if (cfg.extra_frame) pace_present_even(&pace, spd, m_extra_late(g));
#endif
      pace_present_wait(&pace, spd); /* a atualização do monitor em que ele entra */
      SDL_RenderPresent(ren);
    }

    pace_audio(&pace, &cfg, spd, g->apu.buf, g->apu.nbuf); /* entrega o som no modo do turbo e espera o tempo do quadro */
    g->apu.nbuf = 0;
  }
  if (!g_dead) { m_save(g); warn_message(g->warn); }
  if (own_size && cfg_path && (!max_frames || config_arg)) window_remember(&track, &cfg, cfg_path); /* um teste com --frames não mexe nas configurações do jogador */
  char stats[256];
  pace_stats(&pace, (SDL_GetTicks() - started) / 1000.0, stats, sizeof stats);
  fprintf(stderr, "[%s] %lu frames in %.1f s = %.2f fps; %s\n", SDL_GetCurrentVideoDriver(), nframes, (SDL_GetTicks() - started) / 1000.0,
          nframes * 1000.0 / (SDL_GetTicks() - started + 1), stats);
  pump_end();
  pads_close();
  if (!g_dead) link_enable(lk, false);
  menu_free(&menu);
  if (dev) snd_close(dev);
  view_free(&view);
  SDL_DestroyTexture(tex);
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}

static void usage(void) {
  fprintf(stderr,
          "usage: " GAME_BIN " ROM." M_ROM_EXT " [--scale N] [--save FILE] [--config FILE] [--perfil N|auto] [--clock AAAA-MM-DDTHH:MM]\n"
          "       " GAME_BIN " ROM." M_ROM_EXT " --headless --frames N [--press FRAME:BUTTON[:HOLD]]... [--shot FRAME:FILE.ppm]...\n"
          "--speed N|max: roda sempre na velocidade N (0.05 a 1000) ou o mais rapido possivel, so nesta sessao (para medir o turbo).\n"
          "--rom-offset N --rom-size M: a ROM comeca no byte N do arquivo dado e tem M bytes (o executavel com a ROM embutida passa o proprio arquivo; sem isto, a ROM e o arquivo inteiro).\n"
          "--perfil N (1 a 4): outro save, para abrir duas copias do mesmo jogo ao mesmo tempo (ex.: trocar Pokemon entre elas).\n"
          "--perfil auto: o primeiro perfil (1 a 4) cujo save nao esta aberto em outra janela.\n"
          "--janela padrao|ultimo|pequena|media|grande|maximizada|cheia: o tamanho em que a janela abre (o launcher passa); fica nas configuracoes.\n"
          "--grupo I/N: esta e a janela I (1 a N) de um grupo de N janelas: cada uma no centro da sua parte da tela, com o tamanho escolhido se ele couber (o launcher passa).\n"
          "--clock AAAA-MM-DDTHH:MM: relogio do console so nesta sessao (nao vai para o arquivo; no Game Boy Color muda o contador do save).\n"
          "--draw-every N (so com --headless): compoe a imagem de 1 quadro a cada N (e dos de --shot); os outros so mantem o estado, como o turbo faz (para testar).\n"
#if HAS_EXTRA
          "--extra (so com --headless): as imagens de --shot saem com o quadro extra do menu, como na janela.\n"
#endif
          "--restart FRAME (so com --headless): reinicia o jogo nesse quadro, como o item \"Reiniciar o jogo\" do menu (para testar).\n"
          "--lan: a conexao procura o outro jogo em outro computador da rede local (experimental, so Game Boy, Color e Advance); --lan-ip IP: procura direto naquele endereco; --time-capsule: geracao 1 com a 2 pela rede, nos dois jogos.\n"
          "--link / --no-link: liga ou desliga a conexao com outro jogo da mesma geracao (padrao: o do menu, desligado); --link-sock CAMINHO: outro ponto de encontro.\n"
          M_USAGE_KEYS);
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
  Press press[256]; int np = 0;
  Shot shot[64]; int ns = 0;
  int restart_at = -1;
  for (int i = 1; i < argc; i++) {
    const char *a = argv[i];
    if (!strcmp(a, "--headless")) hl = true;
    else if (!strcmp(a, "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if (!strcmp(a, "--restart") && i + 1 < argc) restart_at = atoi(argv[++i]);
    else if (!strcmp(a, "--extra")) g_extra = true;
    else if (!strcmp(a, "--draw-every") && i + 1 < argc) g_draw_every = atoi(argv[++i]);
    else if (!strcmp(a, "--scale") && i + 1 < argc) scale = scale_arg(argv[++i]);
    else if (!strcmp(a, "--save") && i + 1 < argc) sav = argv[++i];
    else if (!strcmp(a, "--config") && i + 1 < argc) config = argv[++i];
    else if (!strcmp(a, "--rom-offset") && i + 1 < argc) g_rom_range.offset = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(a, "--rom-size") && i + 1 < argc) g_rom_range.size = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(a, "--link")) g_link_cli = 1;
    else if (!strcmp(a, "--no-link")) g_link_cli = 0;
    else if (!strcmp(a, "--lan")) { g_lan = true; g_link_cli = 1; }
    else if (!strcmp(a, "--time-capsule")) { g_lan = true; g_link_cli = 1; g_lan_tc = true; }
    else if (!strcmp(a, "--lan-ip") && i + 1 < argc) { g_lan = true; g_link_cli = 1; g_lan_ip = argv[++i]; }
    else if (!strcmp(a, "--speed") && i + 1 < argc) { if (!parse_speed_arg(argv[++i])) { fprintf(stderr, "--speed espera um numero de 0.05 a 1000 ou max\n"); return 2; } }
    else if (!strcmp(a, "--link-sock") && i + 1 < argc) snprintf(g_link_sock, sizeof g_link_sock, "%s", argv[++i]);
    else if (!strcmp(a, "--clock") && i + 1 < argc) {
      if (!parse_clock_arg(argv[++i], &g_clock_cli_target)) { fprintf(stderr, "--clock espera AAAA-MM-DDTHH:MM (2000 a 2099)\n"); return 2; }
      g_clock_cli = true;
    } else if (!strcmp(a, "--janela") && i + 1 < argc) { if (!parse_window_arg(argv[++i])) return 2;
    } else if (!strcmp(a, "--grupo") && i + 1 < argc) { if (!parse_group_arg(argv[++i], &g_group_i, &g_group_n)) return 2;
    } else if (!strcmp(a, "--perfil") && i + 1 < argc) {
      if (!parse_profile_arg(argv[++i], &profile, &profile_auto)) { fprintf(stderr, "--perfil vai de 1 a 4, ou auto\n"); return 2; }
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
  if (g_extra && !(HAS_EXTRA && hl)) { fprintf(stderr, "--extra so vale com --headless, nos jogos que tem o quadro extra\n"); return 2; }
  if (g_draw_every > 1 && !hl) { fprintf(stderr, "--draw-every so vale com --headless\n"); return 2; }
  if (restart_at >= 0 && (!hl || g_link_cli == 1)) { fprintf(stderr, "--restart so vale com --headless e sem --link\n"); return 2; }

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
  static Machine g; /* grande: fora da pilha */
  for (;;) { /* com --perfil auto, um save aberto em outra janela manda para o perfil seguinte; o m_load que falha por trava ocupada já liberou tudo */
    profile_path(sav_prof, sizeof sav_prof, sav, profile);
    g_profile = profile;
    if (m_load(&g, rom, sav_prof)) break;
    if (!g.lock_busy) { if (!hl) warn_message(g.warn); return 1; }
    if (!(profile = profile_after_busy(profile, profile_auto, hl))) return 1;
  }
  sav = sav_prof;
  if (!hl && g_rom_range.size) session_log_start(sav, GAME_NAME); /* o jogo montado pelo launcher, aberto sem terminal: a saída vai para o log ao lado do save (sessionlog.h) */
  if (hl && g_clock_cli) {
    ClockCfg pc = {false, 0}, cli = {true, clock_offset_for(g_clock_cli_target, (int64_t)time(NULL))};
    clock_engine_apply(&g, &pc, &cli);
  }
  if (hl && g_link_cli == 1) link_setup(&g, true);
  if (hl && g_link_cli == 1) link_wait_peer(&g, 10000);
  g_press = press; g_npress = np;
  int rc = hl ? headless(&g, frames, press, np, shot, ns, rom, sav, restart_at) : window_loop(&g, rom, sav, scale, frames, config);
  if (!g_dead) { link_enable(&g.link, false); m_free(&g); } /* depois de um reinício que não carregou, o motor já está vazio */
  return rc;
}
