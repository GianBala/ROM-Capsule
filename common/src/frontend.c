/* Parte do frontend que não depende do aparelho: controles, turbo, volume, perfil, título da janela, --clock. */
#include "frontend.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "game.h"
#include "layout.h"
#include "winpump.h"

/* Máscara do aparelho de cada ação remapeável (ACT_TURBO, a última, não é um botão do aparelho). */
#define ACT_MASK_OF(a, key, name, scan, pad, mask) mask,
const Buttons ACT_MASK[ACT_COUNT] = {BUTTONS(ACT_MASK_OF) 0};

Buttons button_by_name(const char *name) {
#define BUTTON_NAMED(a, key, ...) if (!strcmp(name, key)) return ACT_MASK[ACT_##a];
  BUTTONS(BUTTON_NAMED)
#undef BUTTON_NAMED
  return 0;
}

bool sdl_start(void) {
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMECONTROLLER) != 0) {
    fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return false;
  }
  if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) fprintf(stderr, "audio disabled: %s\n", SDL_GetError()); /* SDL_OpenAudioDevice falha em seguida e o jogo segue sem som */
  return true;
}

int scale_arg(const char *s) {
  long v = strtol(s, NULL, 10);
  return v > MAX_SCALE ? MAX_SCALE : v < 0 ? 0 : (int)v;
}

/* Controles (SDL_GameController: Xbox, PlayStation, 8BitDo...). Teclado e controles somam o estado. */
static SDL_GameController *pads[MAX_PADS];
static bool trig_down[MAX_PADS][2]; /* gatilhos esquerdo e direito de cada controle, segundo os eventos (pad_press) */

int g_profile = 1;
bool g_clock_cli;
int64_t g_clock_cli_target;

int key_action(const Settings *s, SDL_Scancode k) {
  for (int a = 0; a < ACT_COUNT; a++)
    if (s->key[a] == k) return a;
  return -1;
}

void pad_add(int device_index) {
  if (!SDL_IsGameController(device_index) || SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(device_index))) return;
  for (int i = 0; i < MAX_PADS; i++) {
    if (pads[i]) continue;
    pads[i] = SDL_GameControllerOpen(device_index);
    trig_down[i][0] = trig_down[i][1] = false;
    if (pads[i]) fprintf(stderr, "controle conectado: %s\n", SDL_GameControllerName(pads[i]));
    return;
  }
}

void pad_remove(SDL_JoystickID id) {
  for (int i = 0; i < MAX_PADS; i++) {
    if (pads[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i])) == id) {
      SDL_GameControllerClose(pads[i]);
      pads[i] = NULL;
    }
  }
}

SDL_GameController *pad_at(int i) { return pads[i]; }

int pad_count(void) {
  int n = 0;
  for (int i = 0; i < MAX_PADS; i++) n += pads[i] != NULL;
  return n;
}

static bool pad_active(SDL_GameController *c, int code) {
  if (code == PAD_NONE) return false;
  if (code == PAD_LTRIG) return SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > STICK_DEAD;
  if (code == PAD_RTRIG) return SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > STICK_DEAD;
  return SDL_GameControllerGetButton(c, (SDL_GameControllerButton)code);
}

int pad_press(const SDL_Event *e) {
  if (e->type == SDL_CONTROLLERBUTTONDOWN) return e->cbutton.button;
  if (e->type != SDL_CONTROLLERAXISMOTION) return PAD_NONE;
  bool right = e->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
  if (!right && e->caxis.axis != SDL_CONTROLLER_AXIS_TRIGGERLEFT) return PAD_NONE;
  int i = MAX_PADS - 1;
  while (i > 0 && !(pads[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i])) == e->caxis.which)) i--;
  bool down = e->caxis.value > STICK_DEAD, was = trig_down[i][right];
  trig_down[i][right] = down;
  return down && !was ? (right ? PAD_RTRIG : PAD_LTRIG) : PAD_NONE;
}

bool pad_opens_menu(const Settings *s, const SDL_Event *e) {
  int code = pad_press(e);
  return code != PAD_NONE && code == s->pad[ACT_MENU];
}

/* Botões do aparelho pressionados em qualquer controle, segundo o mapeamento; *turbo = entrada do turbo.
 * O analógico esquerdo funciona como direcional (STICK_AS_DPAD), além do que estiver mapeado. */
Buttons pad_poll(const Settings *s, bool *turbo) {
  Buttons m = 0;
  *turbo = false;
  for (int i = 0; i < MAX_PADS; i++) {
    SDL_GameController *c = pads[i];
    if (!c) continue;
#ifndef STICK_AS_DPAD
#define STICK_AS_DPAD 1 /* o 3DS põe 0: o analógico é o círculo analógico, entrada própria, e não aperta o direcional */
#endif
#if STICK_AS_DPAD
    int lx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), ly = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
    if (lx > STICK_DEAD) m |= ACT_MASK[ACT_RIGHT];
    if (lx < -STICK_DEAD) m |= ACT_MASK[ACT_LEFT];
    if (ly < -STICK_DEAD) m |= ACT_MASK[ACT_UP];
    if (ly > STICK_DEAD) m |= ACT_MASK[ACT_DOWN];
#endif
    for (int a = 0; a < ACT_COUNT - 1; a++)
      if (pad_active(c, s->pad[a])) m |= ACT_MASK[a];
    if (pad_active(c, s->pad[ACT_TURBO])) *turbo = true;
  }
  return m;
}

/* Estado do turbo. Segurar: vale enquanto o botão está apertado. Alternar: cada clique (borda de subida) inverte. */
bool turbo_update(bool toggle, bool down, bool *was_down, bool on) {
  bool r = toggle ? (down && !*was_down ? !on : on) : down;
  *was_down = down;
  return r;
}

/* Velocidade em múltiplos do normal: 1 sem turbo, INFINITY = sem limite (o mais rápido possível). */
double speed_factor(const Settings *s, bool turbo_on) {
  if (g_speed_cli_on) return g_speed_cli;
  return !turbo_on ? 1.0 : s->turbo_speed > 0 ? s->turbo_speed : INFINITY;
}

bool g_speed_cli_on;
double g_speed_cli;
bool parse_speed_arg(const char *a) {
  if (!strcmp(a, "max")) { g_speed_cli = INFINITY; g_speed_cli_on = true; return true; }
  char *end;
  double v = strtod(a, &end);
  if (end == a || *end || !(v >= 0.05 && v <= 1000)) return false;
  g_speed_cli = v;
  g_speed_cli_on = true;
  return true;
}

void speed_hud(double spd, char *out, size_t n, int lang) {
  char t[24];
  turbo_speed_label(isinf(spd) ? 0 : spd, t, sizeof t, lang);
  snprintf(out, n, "%s %s", spd < 1 ? "<<" : ">>", t);
}

void speed_hud_real(double spd, double got, char *out, size_t n, int lang) {
  if (isinf(spd)) {
    if (isfinite(got)) snprintf(out, n, ">> %s (%.1fx)", TR(lang, "Max", "M\xc3\xa1x"), got);
    else speed_hud(spd, out, n, lang);
  } else if (spd > 1.0 && got < 0.9 * spd) {
    char t[24];
    turbo_speed_label(spd, t, sizeof t, lang);
    snprintf(out, n, ">> %.1fx (%s %s)", got, TR(lang, "requested", "pedido"), t);
  } else speed_hud(spd, out, n, lang);
}

/* Volume do jogo, aplicado no áudio do APU antes de qualquer reamostragem. */
void apply_volume(int16_t *buf, int frames, int volume) {
  if (volume >= 100) return;
  float g = volume_gain(volume);
  for (int i = 0; i < 2 * frames; i++) buf[i] = (int16_t)(buf[i] * g);
}

/* Bipe curto (100 ms, 440 Hz) no volume escolhido, para ouvir o ajuste enquanto o jogo está pausado no menu.
 * A amplitude-base é parecida com a dos picos da música do jogo. Devolve quantos quadros estéreo escreveu. */
int make_beep(int16_t *out, int max_frames, int volume) {
  int n = 4410 < max_frames ? 4410 : max_frames;
  float amp = 8000.0f * volume_gain(volume);
  for (int i = 0; i < n; i++) {
    float env = fminf(1.0f, fminf(i, n - 1 - i) / 441.0f); /* sobe e desce em 10 ms, sem estalo */
    out[2 * i] = out[2 * i + 1] = (int16_t)(sinf(2 * 3.14159265f * 440.0f * i / 44100.0f) * amp * env);
  }
  return n;
}

void profile_path(char *out, size_t n, const char *path, int profile) {
  if (profile <= 1) { snprintf(out, n, "%s", path); return; }
  const char *slash = strrchr(path, '/'), *dot = strrchr(slash ? slash : path, '.');
  snprintf(out, n, "%.*s-perfil%d%s", (int)(dot ? dot - path : (long)strlen(path)), path, profile, dot ? dot : "");
}

bool parse_profile_arg(const char *a, int *profile, bool *automatic) {
  if (!strcmp(a, "auto")) { *profile = 1; *automatic = true; return true; }
  char *end;
  long v = strtol(a, &end, 10);
  if (end == a || *end || v < 1 || v > 4) return false;
  *profile = (int)v;
  *automatic = false;
  return true;
}

const char *window_title(void) {
  static char t[96];
  if (g_profile > 1) snprintf(t, sizeof t, "%s (perfil %d)", GAME_NAME, g_profile);
  else snprintf(t, sizeof t, "%s", GAME_NAME);
  return t;
}

#ifdef _WIN32
#define AUTO_HINT " (é o que o atalho \"" GAME_NAME "\", ao lado do .exe, já faz)"
#else
#define AUTO_HINT ""
#endif

/* O save já está aberto em outra janela: sem janela própria o SDL ainda mostra uma caixa de mensagem (a mesma frase vai para o terminal). */
void busy_message(int profile) {
  int other = profile % 4 + 1;
  char msg[800];
  snprintf(msg, sizeof msg,
           "Este jogo já está aberto com o save do perfil %d.\n\n"
           "Para abrir uma segunda cópia (por exemplo, para trocar Pokémon entre duas cópias do mesmo jogo), use outro perfil:\n"
           "  ./jogar --perfil %d\n"
           "No AppImage: botão direito no ícone > \"Abrir perfil %d\", ou rode o arquivo com --perfil %d.\n\n"
           "Com --perfil auto o jogo escolhe sozinho o primeiro perfil livre" AUTO_HINT ".",
           profile, other, other, other);
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, GAME_NAME, msg, NULL);
}

/* Os quatro perfis estão em uso (com --perfil auto não sobra onde abrir). */
static void busy_all_message(void) {
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, GAME_NAME,
                           "Os quatro perfis deste jogo já estão abertos em outras janelas.\n\nFeche uma delas para abrir outra.", NULL);
}

int profile_after_busy(int profile, bool automatic, bool headless) {
  if (!automatic) {
    if (!headless) busy_message(profile);
    return 0;
  }
  if (profile >= 4) {
    fprintf(stderr, "os quatro perfis já estão em uso\n");
    fflush(stderr); /* no Windows o stderr redirecionado para arquivo tem buffer: sem isto a linha se perde se o processo for encerrado à força */
    if (!headless) busy_all_message();
    return 0;
  }
  fprintf(stderr, "perfil %d em uso; usando o perfil %d\n", profile, profile + 1);
  fflush(stderr);
  return profile + 1;
}

/* Aviso do motor para o usuário (erro ao gravar o save, save de tamanho inesperado...): a mesma frase já foi para o terminal quando o motor a escreveu. */
void warn_message(char *warn) {
  if (!warn[0]) return;
  pump_release(); /* com o mouse preso à janela arrastada, a caixa não receberia os cliques */
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, GAME_NAME, warn, NULL);
  warn[0] = 0;
}

bool parse_clock_arg(const char *a, int64_t *naive) {
  ClockFields f;
  char extra;
  if (sscanf(a, "%d-%d-%dT%d:%d%c", &f.year, &f.month, &f.day, &f.hour, &f.minute, &extra) != 5) return false;
  if (f.year < CLOCK_MIN_YEAR || f.year > CLOCK_MAX_YEAR || f.month < 1 || f.month > 12 || f.day < 1 || f.day > clock_days_in_month(f.year, f.month) ||
      f.hour < 0 || f.hour > 23 || f.minute < 0 || f.minute > 59) return false;
  *naive = clock_from_fields(&f);
  return true;
}

const char *default_config_path(char *buf, size_t n) {
  char *dir = SDL_GetPrefPath("", GAME_DIR); /* ~/.local/share/<jogo>-native/, a mesma pasta dos saves */
  if (!dir) return NULL;
  snprintf(buf, n, "%ssettings.cfg", dir);
  SDL_free(dir);
  return buf;
}

void pads_close(void) {
  for (int i = 0; i < MAX_PADS; i++) if (pads[i]) { SDL_GameControllerClose(pads[i]); pads[i] = NULL; }
}

#if HAS_SCREENS /* só os aparelhos de duas telas abrem em grupo */
/* --grupo I/N: põe esta janela no lugar dela na grade do grupo, na tela onde está o mouse (quem acabou de clicar em Jogar), dentro da área útil (sem a barra de tarefas): todas do mesmo tamanho, em simetria,
 * inteiras, num tamanho intermediário (GROUP_WINDOW_PCT do maior que cabe, com folga em volta) e com a proporção exata do jogo (sem faixa preta: a imagem as preenche, mesmo que a escala das configurações seja a inteira). A conta é a de layout.c (group_cell e
 * group_window, testadas sem janela); aqui só se medem as bordas da janela e a tela. Vale a disposição das telas das configurações; o tamanho vem da grade, então --scale não conta. */
#ifdef _WIN32
enum { GROUP_GAP = 0 };  /* o Windows já deixa cerca de 14 pixels invisíveis entre duas janelas coladas (as bordas de redimensionar) */
#else
enum { GROUP_GAP = 6 };
#endif
void group_place(SDL_Window *win, const Settings *cfg, int i, int n) {
  int mx = 0, my = 0, disp = 0;
  SDL_GetGlobalMouseState(&mx, &my);
  for (int d = 0, nd = SDL_GetNumVideoDisplays(); d < nd; d++) {
    SDL_Rect b;
    if (SDL_GetDisplayBounds(d, &b) == 0 && mx >= b.x && mx < b.x + b.w && my >= b.y && my < b.y + b.h) { disp = d; break; }
  }
  SDL_Rect u;
  if (SDL_GetDisplayUsableBounds(disp, &u) != 0 || u.w < 1 || u.h < 1) return;
  int bt = 0, bl = 0, bb = 0, br = 0;
  if (SDL_GetWindowBordersSize(win, &bt, &bl, &bb, &br) != 0) { bt = 31; bl = br = bb = 8; } /* o sistema não diz (Wayland, alguns X11): um palpite de borda comum, melhor que janelas sobrepostas */
  int lw, lh, mw, mh;
  layout_logical(cfg->layout, cfg->swap, &lw, &lh);
  layout_min_window(cfg->layout, cfg->swap, &mw, &mh);
  Rect cell = group_cell((Rect){u.x, u.y, u.w, u.h}, n, i, lw, lh, bl + br, bt + bb, GROUP_GAP);
  Rect w = group_window(cell, lw, lh, bl, bt, br, bb, mw, mh, GROUP_WINDOW_PCT);
  SDL_SetWindowSize(win, w.w, w.h);
  SDL_SetWindowPosition(win, w.x, w.y);
}

bool parse_group_arg(const char *a, int *i, int *n) {
  int gi = 0, gn = 0;
  char extra;
  if (sscanf(a, "%d/%d%c", &gi, &gn, &extra) != 2 || gn < 2 || gn > 4 || gi < 1 || gi > gn) { fprintf(stderr, "--grupo espera I/N: a janela I (1 a N) de um grupo de N janelas (2 a 4)\n"); return false; }
  *i = gi - 1; *n = gn;
  return true;
}
#endif
