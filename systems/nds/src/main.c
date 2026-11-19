#include <SDL.h>
#include <math.h>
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
#include "iotrace.h"
#include "statecap.h"
#include "pace.h"
#include "romsrc.h"
#include "resample.h"
#include "settings.h"
#include "view.h"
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

typedef struct { int frame, hold; uint16_t mask; } Press;
typedef struct { int frame, hold, x, y; } Touch;
typedef struct { int frame; const char *path; } Shot;

/* --press também vale na janela (para testar o turbo, o salvamento e o ritmo com jogos de verdade): o aperto vale pelo quadro do jogo, não pelo relógio, então sai igual em qualquer velocidade. */
static Press *g_press;
static int g_npress;
static uint16_t scripted_keys(unsigned long frame) {
  uint16_t k = 0;
  for (int i = 0; i < g_npress; i++) if (frame >= (unsigned long)g_press[i].frame && frame < (unsigned long)(g_press[i].frame + g_press[i].hold)) k |= g_press[i].mask;
  return k;
}

static bool g_dead; /* o reinício não conseguiu carregar de novo: o motor está vazio e ninguém deve liberá-lo outra vez */
static bool restart_machine(NDS *g, const char *rom, const char *sav, ClockCfg *applied, const ClockCfg *want);

static int g_draw_every; /* --draw-every N (só com --headless): compõe a imagem de 1 quadro a cada N, e dos quadros de --shot; os outros só mantêm o estado (para testar o turbo) */

static int headless(NDS *g, int frames, Press *p, int np, Touch *t, int nt, Shot *s, int ns, const char *rom, const char *sav, int restart_at) {
  uint16_t keys = 0;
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
    if (g->reset_requested) { fprintf(stderr, "o jogo pediu reinício no quadro %d (sem janela, segue com o estado atual)\n", f); g->reset_requested = false; }
    g->spu.nbuf = 0;
    for (int i = 0; i < ns; i++) if (f == s[i].frame) write_ppm(g, s[i].path);
  }
  fprintf(stderr, "ran %d frames, arm9 pc=%08X arm7 pc=%08X undefined=%d/%d\n", frames, g->c9.pc, g->c7.pc, g->c9.undefined_count, g->c7.undefined_count);
  return 0;
}

/* A caneta do DS é o botão esquerdo do mouse: só começa um toque dentro da tela de baixo e, enquanto o botão estiver apertado,
 * acompanha o mouse (preso à borda se ele sair da tela). sx/sy convertem a posição da janela em pixels do renderizador. */
typedef struct { bool down; int x, y; } Pen;

static void pen_event(Pen *p, const SDL_Event *e, const Rect *bot, double sx, double sy) {
  if (e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_LEFT) {
    int x, y;
    if (layout_touch(bot, (int)(e->button.x * sx), (int)(e->button.y * sy), false, &x, &y)) { p->down = true; p->x = x; p->y = y; }
  } else if (e->type == SDL_MOUSEMOTION && p->down) {
    layout_touch(bot, (int)(e->motion.x * sx), (int)(e->motion.y * sy), true, &p->x, &p->y);
  } else if (e->type == SDL_MOUSEBUTTONUP && e->button.button == SDL_BUTTON_LEFT) {
    p->down = false;
  }
}

/* Desenha as duas telas onde layout.c pôs: cada retângulo recebe o conteúdo da sua tela do aparelho (a troca de lugar já está nas posições, e o toque
 * vale em r->bot, que é sempre a tela de baixo do aparelho). */
static void draw_screens(View *v, SDL_Texture *tex, const NDS *g, const Settings *s, const ScreenRects *r) {
  static uint32_t frame[SCREEN_W * SCREEN_H * 2];
  memcpy(frame, screen_fb(g, true, false), sizeof(uint32_t) * SCREEN_W * SCREEN_H);
  memcpy(frame + SCREEN_W * SCREEN_H, screen_fb(g, false, false), sizeof(uint32_t) * SCREEN_W * SCREEN_H);
  SDL_UpdateTexture(tex, NULL, frame, SCREEN_W * 4);
  SDL_SetRenderDrawColor(v->ren, 0, 0, 0, 255);
  SDL_RenderClear(v->ren);
  SDL_Rect st = {0, 0, SCREEN_W, SCREEN_H}, sb = {0, SCREEN_H, SCREEN_W, SCREEN_H};
  SDL_Rect dt = {r->top.x, r->top.y, r->top.w, r->top.h}, db = {r->bot.x, r->bot.y, r->bot.w, r->bot.h};
  view_draw(v, 0, tex, &st, &dt, s->filter);
  view_draw(v, 1, tex, &sb, &db, s->filter);
}

static int clock_menu_mode(const NDS *g) { (void)g; return CLOCK_ON; }
static const char *clock_menu_note(void) { return NULL; }
static void clock_engine_apply(NDS *g, const ClockCfg *old, const ClockCfg *now) { (void)old; g->clock = *now; }

RomRange g_rom_range; /* --rom-offset e --rom-size: a ROM é essa faixa do arquivo dado (o executável com a ROM embutida) */

/* Liga o aparelho de novo com o mesmo cartão e o mesmo save: o item "Reiniciar o jogo" do menu e o reset do próprio jogo (L+R+Start+Select, o SoftReset do BIOS). Grava, libera o motor e carrega de novo,
 * e refaz o relógio. false = não carregou de novo: o motor ficou como depois de uma carga que falhou (sem nada a liberar), então quem chamou encerra sem tocar nele (g_dead). */
static bool restart_machine(NDS *g, const char *rom, const char *sav, ClockCfg *applied, const ClockCfg *want) {
  nds_save(g);
  nds_free(g);
  if (!nds_load_profile_at(g, rom, g_rom_range.offset, g_rom_range.size, sav, g_profile)) { warn_message(g->warn); g_dead = true; return false; }
  clock_engine_apply(g, applied, want); /* o motor novo começa sem o relógio do menu */
  *applied = *want;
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

static void apply_size(SDL_Window *win, int layout, bool swap, int scale) {
  int lw, lh, mw, mh;
  layout_logical(layout, swap, &lw, &lh);
  layout_min_window(layout, swap, &mw, &mh); /* o mínimo acompanha a disposição: com as telas em 1x nenhuma borda é cortada */
  SDL_SetWindowMinimumSize(win, mw, mh);
  SDL_SetWindowSize(win, lw * scale, lh * scale);
}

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
  ClockCfg applied = cfg.clock; /* o relógio que o motor está usando */
  if (g_clock_cli) { /* --clock vale só nesta sessão: o arquivo continua com o que estava */
    cfg.clock_keep = cfg.clock;
    cfg.clock = (ClockCfg){true, clock_offset_for(g_clock_cli_target, (int64_t)time(NULL))};
    cfg.clock_temp = true;
  }
  clock_engine_apply(g, &applied, &cfg.clock);
  applied = cfg.clock;
  if (scale <= 0) scale = auto_scale(cfg.layout, cfg.swap);
  int lw, lh;
  layout_logical(cfg.layout, cfg.swap, &lw, &lh);
  SDL_Window *win = SDL_CreateWindow(window_title(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, lw * scale, lh * scale, SDL_WINDOW_RESIZABLE);
  if (win) {
    int mw, mh;
    layout_min_window(cfg.layout, cfg.swap, &mw, &mh); /* o menu de remapeamento (13 ações) precisa de 342 pixels de altura, e as telas em 1x de 384 (vertical) ou 512 de largura (lado a lado) */
    SDL_SetWindowMinimumSize(win, mw, mh);
    SDL_Surface *ic = SDL_CreateRGBSurfaceWithFormatFrom((void *)ICON_RGBA, 64, 64, 32, 64 * 4, SDL_PIXELFORMAT_RGBA32);
    if (ic) { SDL_SetWindowIcon(win, ic); SDL_FreeSurface(ic); }
  }
  SDL_Renderer *ren = win ? view_create_renderer(win, vsync_effective(&cfg)) : NULL; /* sem exigir aceleração: o SDL prefere o acelerado e cai para o de software (VM sem 3D, desktop remoto) */
  if (!ren) { fprintf(stderr, "SDL window/renderer: %s\n", SDL_GetError()); return 1; }
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
  SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, 2 * SCREEN_H);
  if (!tex) { fprintf(stderr, "SDL texture: %s\n", SDL_GetError()); return 1; }
  View view;
  view_init(&view, ren);
  SDL_Cursor *cur_arrow = SDL_GetDefaultCursor(), *cur_cross = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);

  SDL_AudioSpec want = {.freq = 44100, .format = AUDIO_S16SYS, .channels = 2, .samples = 512}, have;
  SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  if (dev) SDL_PauseAudioDevice(dev, 0);
  else fprintf(stderr, "audio disabled: %s\n", SDL_GetError());

  Menu menu;
  bool menu_ok = menu_init(&menu, ren);
  menu.clock_mode = clock_menu_mode(g);
  menu.restart_visible = true;
  menu.clock_note = clock_menu_note();
  if (!menu_ok) fprintf(stderr, "menu desativado: %s\n", SDL_GetError());

  bool running = true, in_menu = false, turbo_on = false, turbo_was_down = false, kb_turbo = false;
  uint16_t kb = 0, blocked = 0; /* blocked: botões do controle que estavam apertados ao sair do menu, ignorados até soltar */
  Pen pen = {false, 0, 0};
  int last_layout = cfg.layout;
  bool last_swap = cfg.swap;
  int dirty_frames = 0;
  Pace pace;
  pace_init(&pace, dev, (double)FRAME_CYCLES / ARM9_HZ, 44100, view_refresh_hz(win));
  unsigned long nframes = 0;
  Uint32 started = SDL_GetTicks();
  while (running) {
    warn_message(g->warn);
    int ww, wh, winw, winh;
    SDL_GetRendererOutputSize(ren, &ww, &wh);
    SDL_GetWindowSize(win, &winw, &winh);
    ScreenRects rect = layout_compute(cfg.layout, cfg.scale, cfg.swap, ww, wh);
    double px_per_win_x = winw ? (double)ww / winw : 1.0, px_per_win_y = winh ? (double)wh / winh : 1.0;
    menu_pointer_scale(&menu, px_per_win_x, px_per_win_y);
    if (log_touch) {
      static int lw_, lh_, lww_, lwh_;
      if (ww != lw_ || wh != lh_ || winw != lww_ || winh != lwh_) fprintf(stderr, "janela %dx%d (renderizador %dx%d): tela de toque em %d,%d %dx%d\n", winw, winh, ww, wh, rect.bot.x, rect.bot.y, rect.bot.w, rect.bot.h);
      lw_ = ww; lh_ = wh; lww_ = winw; lwh_ = winh;
    }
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
        if (cfg.layout != last_layout || cfg.swap != last_swap) { apply_size(win, cfg.layout, cfg.swap, auto_scale(cfg.layout, cfg.swap)); last_layout = cfg.layout; last_swap = cfg.swap; }
        if (r == MR_CLOCK) { clock_engine_apply(g, &applied, &cfg.clock); applied = cfg.clock; }
        if (r == MR_QUIT) running = false;
        if (r == MR_RESTART) {
          if (!restart_machine(g, rom, sav, &applied, &cfg.clock)) running = false;
          else {
            bool dummy;
            in_menu = false;
            kb = 0; kb_turbo = false; turbo_on = false; turbo_was_down = false; pen.down = false; dirty_frames = 0;
            blocked = pad_poll(&cfg, &dummy);
            if (dev) SDL_ClearQueuedAudio(dev); /* o som do jogo antigo não toca no novo */
            pace_reset(&pace);
          }
        }
        if (r == MR_RESUME) {
          bool dummy;
          in_menu = false;
          kb = 0; kb_turbo = false; turbo_on = false; turbo_was_down = false; pen.down = false;
          blocked = pad_poll(&cfg, &dummy);
          pace_reset(&pace);
        }
      } else if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
        if (!menu_ok) { running = false; continue; }
        in_menu = true;
        menu_open(&menu);
        nds_set_keys(g, 0);
        nds_set_touch(g, false, 0, 0);
        pen.down = false;
        nds_save(g);
        if (dev) SDL_ClearQueuedAudio(dev); /* o dispositivo segue ligado: o menu toca um bipe ao mexer no volume */
      } else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
        bool down = e.type == SDL_KEYDOWN;
        SDL_Scancode k = e.key.keysym.scancode;
        int a = key_action(&cfg, k);
        if (down && !e.key.repeat && k == SDL_SCANCODE_F11)
          SDL_SetWindowFullscreen(win, (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
        else if (a == ACT_TURBO) kb_turbo = down;
        else if (a >= 0) kb = down ? (kb | ACT_MASK[a]) : (kb & ~ACT_MASK[a]);
      } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONUP) {
        pen_event(&pen, &e, &rect.bot, px_per_win_x, px_per_win_y);
      } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
        pen.down = false; /* o botão pode ter sido solto fora da janela, sem que o SDL avise */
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
        SDL_ClearQueuedAudio(dev);
        SDL_QueueAudio(dev, beep, n * 4);
      }
      menu.volume_changed = false;
      if (cfg.layout != last_layout || cfg.swap != last_swap) { apply_size(win, cfg.layout, cfg.swap, auto_scale(cfg.layout, cfg.swap)); last_layout = cfg.layout; last_swap = cfg.swap; }
      view_set_vsync(&view, vsync_effective(&cfg));
      draw_screens(&view, tex, g, &cfg, &rect);
      menu_draw(ren, &menu, &cfg, pad_count() > 0, ww, wh);
      SDL_RenderPresent(ren);
      SDL_Delay(16);
      continue;
    }

    bool pad_turbo;
    uint16_t pm = pad_poll(&cfg, &pad_turbo);
    blocked &= pm;
    nds_set_keys(g, kb | scripted_keys(nframes) | (pm & ~blocked));
    if (log_touch) {
      static Pen last;
      if (pen.down != last.down || (pen.down && (pen.x != last.x || pen.y != last.y))) fprintf(stderr, "touch %s %d %d\n", pen.down ? "down" : "up", pen.x, pen.y);
      last = pen;
    }
    nds_set_touch(g, pen.down, pen.x, pen.y);
    turbo_on = turbo_update(cfg.turbo_toggle, kb_turbo || pad_turbo, &turbo_was_down, turbo_on);
    double spd = speed_factor(&cfg, turbo_on);
    view_set_vsync(&view, vsync_effective(&cfg) && spd == 1.0); /* o vsync só vale na velocidade normal: fora dela a apresentação é limitada por tempo (pace.h) */

    bool draw_after;
    bool draw_now = pace_draw_next(&pace, spd, &draw_after); /* o que o monitor não mostraria nem é composto */
    nds_set_draw(g, draw_now, draw_after);
    nds_run_frame(g);
    if (g->reset_requested) { /* L+R+Start+Select nos jogos: o jogo chama o SoftReset do BIOS, que reinicia o aparelho com o mesmo cartão e save */
      if (!restart_machine(g, rom, sav, &applied, &cfg.clock)) { running = false; continue; }
      kb = 0; kb_turbo = false; pen.down = false; blocked = 0;
      pace_reset(&pace);
      continue;
    }
    apply_volume(g->spu.buf, g->spu.nbuf, cfg.volume);
    if (g->save_dirty) { if (++dirty_frames >= 60) { nds_save(g); dirty_frames = 0; } } /* a Flash é escrita aos poucos: grava no disco quando assenta (cerca de 1 s) */
    else dirty_frames = 0;
    if (max_frames && ++nframes >= (unsigned long)max_frames) running = false;
    else if (!max_frames) nframes++;
    /* fora de 1x só apresenta o que o monitor mostraria (o turbo não gasta tempo desenhando quadros que ninguém vê) */
    if (pace_present_due(&pace, spd)) {
      draw_screens(&view, tex, g, &cfg, &rect);
      if (spd != 1.0 && menu_ok) {
        char hud[40];
        speed_hud_real(spd, pace_speed(&pace), hud, sizeof hud);
        hud_draw(ren, &menu, hud, ww, wh);
      }
      SDL_RenderPresent(ren);
    }

    pace_audio(&pace, &cfg, spd, g->spu.buf, g->spu.nbuf); /* entrega o som no modo do turbo e espera o tempo do quadro */
    g->spu.nbuf = 0;
  }
  if (!g_dead) { nds_save(g); warn_message(g->warn); }
  char stats[160];
  pace_stats(&pace, (SDL_GetTicks() - started) / 1000.0, stats, sizeof stats);
  fprintf(stderr, "[%s] %lu frames in %.1f s = %.2f fps; %s; vsync %s\n", SDL_GetCurrentVideoDriver(), nframes, (SDL_GetTicks() - started) / 1000.0,
          nframes * 1000.0 / (SDL_GetTicks() - started + 1), stats, view.vsync_on ? "ligado" : "desligado");
  pads_close();
  menu_free(&menu);
  if (dev) SDL_CloseAudioDevice(dev);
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
          "--clock AAAA-MM-DDTHH:MM: relogio do console so nesta sessao (nao vai para o arquivo; no Game Boy Color muda o contador do save).\n"
          "--draw-every N (so com --headless): compoe a imagem de 1 quadro a cada N (e dos de --shot); os outros so mantem o estado, como o turbo faz (para testar).\n"
          "--restart FRAME (so com --headless): reinicia o jogo nesse quadro, como o item Reiniciar o jogo do menu (para testar).\n"
          "--vsync / --no-vsync: liga ou desliga o vsync so nesta sessao (padrao: o do menu, Tela e imagem).\n"
          "--speed N|max: roda sempre na velocidade N (0.05 a 1000) ou o mais rapido possivel, so nesta sessao (para medir o turbo).\n"
          "Esc abre o menu (disposicao das telas, remapear teclas/botoes, turbo, volume). F11 = tela cheia.\n"
          "A tela de baixo e a tela de toque: clique e arraste com o botao esquerdo do mouse.\n"
          "padrao: setas, Z=A, X=B, S=X, A=Y, Q=L, W=R, Enter=Start, Backspace=Select, Tab=turbo; controle: d-pad/analogico,\n"
          "        botao da direita=A, de baixo=B, de cima=X, da esquerda=Y, LB/RB=L/R, Start, Back=Select, gatilho direito=turbo\n");
}

int main(int argc, char **argv) {
  IOTRACE_INIT(); /* só com -DPOKE_IOTRACE (validação contra a referência) */
  STATECAP_INIT(); /* só com -DPOKE_STATECAP */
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
    else if (!strcmp(a, "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if (!strcmp(a, "--restart") && i + 1 < argc) restart_at = atoi(argv[++i]);
    else if (!strcmp(a, "--draw-every") && i + 1 < argc) g_draw_every = atoi(argv[++i]);
    else if (!strcmp(a, "--scale") && i + 1 < argc) scale = scale_arg(argv[++i]);
    else if (!strcmp(a, "--save") && i + 1 < argc) sav = argv[++i];
    else if (!strcmp(a, "--config") && i + 1 < argc) config = argv[++i];
    else if (!strcmp(a, "--rom-offset") && i + 1 < argc) g_rom_range.offset = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(a, "--rom-size") && i + 1 < argc) g_rom_range.size = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(a, "--clock") && i + 1 < argc) {
      if (!parse_clock_arg(argv[++i], &g_clock_cli_target)) { fprintf(stderr, "--clock espera AAAA-MM-DDTHH:MM (2000 a 2099)\n"); return 2; }
      g_clock_cli = true;
    } else if (!strcmp(a, "--perfil") && i + 1 < argc) {
      if (!parse_profile_arg(argv[++i], &profile, &profile_auto)) { fprintf(stderr, "--perfil vai de 1 a 4, ou auto\n"); return 2; }
    }
    else if (!strcmp(a, "--log-touch")) { log_touch = true; setvbuf(stderr, NULL, _IONBF, 0); } /* o log tem de chegar na hora a quem lê o arquivo ou o cano */
    else if (!strcmp(a, "--vsync")) g_vsync_cli = 1;
    else if (!strcmp(a, "--no-vsync")) g_vsync_cli = 0;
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
    } else if (!strcmp(a, "--shot") && i + 1 < argc && ns < 128) {
      char *arg = argv[++i], *c = strchr(arg, ':');
      if (!c) { usage(); return 2; }
      *c = 0;
      shot[ns++] = (Shot){atoi(arg), c + 1};
    } else if (a[0] != '-' && !rom) rom = a;
    else { usage(); return 2; }
  }
  if (!rom) { usage(); return 2; }
  if (g_draw_every > 1 && !hl) { fprintf(stderr, "--draw-every so vale com --headless"); fputc(10, stderr); return 2; }
  if (restart_at >= 0 && !hl) { fprintf(stderr, "--restart so vale com --headless"); fputc(10, stderr); return 2; }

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
  if (hl && g_clock_cli) {
    ClockCfg pc = {false, 0}, cli = {true, clock_offset_for(g_clock_cli_target, (int64_t)time(NULL))};
    clock_engine_apply(&g, &pc, &cli);
  }
  g_press = press; g_npress = np;
  int rc = hl ? headless(&g, frames, press, np, touch, nt, shot, ns, rom, sav, restart_at) : window_loop(&g, rom, sav, scale, frames, config);
  if (!g_dead) nds_free(&g); /* depois de um reinício que não carregou, o motor já está vazio */
  return rc;
}
