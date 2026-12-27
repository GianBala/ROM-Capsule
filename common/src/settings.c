#include "game.h"
#include "settings.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "compat.h"

#define ACT_KEY_OF(a, key, ...) key,
#define ACT_NAME_OF(a, key, name, ...) name,
#define ACT_SCAN_OF(a, key, name, scan, ...) scan,
#define ACT_PAD_OF(a, key, name, scan, pad, ...) pad,
static const char *const ACT_KEY[PAD_ACT_COUNT] = {BUTTONS(ACT_KEY_OF) "turbo", "menu"};
static const char *const ACT_NAME[PAD_ACT_COUNT] = {BUTTONS(ACT_NAME_OF) "Turbo", "Abrir menu"};
static const double SPEEDS[] = {0.1, 0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 2, 3, 4, 6, 8, 16, 0 /* máx */};
enum { N_SPEEDS = sizeof SPEEDS / sizeof *SPEEDS };

const char *act_name(int act) { return ACT_NAME[act]; }

/* Os nomes dos botões vêm em português do machine.h; em inglês só as direções mudam (as letras e Start/Select são iguais). */
const char *act_label(int act, int lang) {
  static const char *const PAR[][2] = {{"Cima", "Up"}, {"Baixo", "Down"}, {"Esquerda", "Left"}, {"Direita", "Right"},
                                       {"Anal\xc3\xb3gico cima", "Analog up"}, {"Anal\xc3\xb3gico baixo", "Analog down"}, {"Anal\xc3\xb3gico esquerda", "Analog left"}, {"Anal\xc3\xb3gico direita", "Analog right"},
                                       {"Abrir menu", "Open menu"}};
  const char *pt = ACT_NAME[act];
  if (lang == LANG_PT) return pt;
  for (size_t i = 0; i < sizeof PAR / sizeof *PAR; i++) if (!strcmp(pt, PAR[i][0])) return PAR[i][1];
  return pt;
}

const char *lang_name(int lang) { return lang == LANG_PT ? "Portugu\xc3\xaas" : "English"; }

#if HAS_HIRES
const int RESOLUTIONS[RESOLUTION_COUNT] = {0, 1, 2, 3, 4, 5, 6};
#endif

void settings_defaults(Settings *s) {
  static const SDL_Scancode keys[ACT_COUNT] = {BUTTONS(ACT_SCAN_OF) SDL_SCANCODE_TAB};
  static const int pads[PAD_ACT_COUNT] = {BUTTONS(ACT_PAD_OF) PAD_RTRIG, SDL_CONTROLLER_BUTTON_RIGHTSTICK}; /* R3: nenhum dos aparelhos usa o clique do analógico direito */
  memcpy(s->key, keys, sizeof keys);
  memcpy(s->pad, pads, sizeof pads);
  s->turbo_speed = 2;
  s->turbo_toggle = false;
  s->volume = 100;
  s->clock = s->clock_keep = (ClockCfg){false, 0};
#if HAS_LINK
  s->link = false; /* desligada até o jogador ligar no menu: ligada, o título mostra "aguardando outro jogo" mesmo para quem não vai trocar nada */
#endif
#if HAS_SLOT2
  s->slot2[0] = s->slot2_dir[0] = 0; /* sem cartucho de GBA; só o jogador põe um */
  s->dl_receive = false;
#endif
#if HAS_SCREENS
  s->layout = LAYOUT_VERTICAL;
  s->swap = false;
#endif
  s->scale = SCALE_FILL;
  s->filter = FILTER_SHARP_BILINEAR;
  s->turbo_audio = TURBO_AUDIO_KEEP; /* tom mantido: no turbo e na câmera lenta o som não fica agudo nem grave (fora de 0,25x a 4x, pace.c volta ao tom alterado) */
  s->menu_size = MENU_SIZE_NORMAL;
#if HAS_HIRES
  s->resolution = 0;
  s->smooth_edges = true;
#endif
#if HAS_EXTRA
  s->extra_frame = false;
#endif
  s->window = WINDOW_DEFAULT;
  s->win_w = s->win_h = 0;
  s->win_state = WSTATE_NORMAL;
  s->lang = LANG_EN;
  s->clock_temp = false;
}

static int pad_from_name(const char *name) {
  if (!strcmp(name, "none")) return PAD_NONE;
  if (!strcmp(name, "lefttrigger")) return PAD_LTRIG;
  if (!strcmp(name, "righttrigger")) return PAD_RTRIG;
  SDL_GameControllerButton b = SDL_GameControllerGetButtonFromString(name);
  return b == SDL_CONTROLLER_BUTTON_INVALID ? -2 : (int)b; /* -2: nome desconhecido */
}

static const char *pad_to_name(int code) {
  if (code == PAD_NONE) return "none";
  if (code == PAD_LTRIG) return "lefttrigger";
  if (code == PAD_RTRIG) return "righttrigger";
  const char *n = SDL_GameControllerGetStringForButton((SDL_GameControllerButton)code);
  return n ? n : "none";
}

#if HAS_SCREENS
static const char *const LAYOUT_NAME[] = {"vertical", "horizontal", "large"};
#endif
static const char *const SCALE_NAME[] = {"fill", "integer", "mixed"};
static const char *const FILTER_NAME[] = {"sharp", "smooth", "sharp-bilinear"};
static const char *const TURBO_AUDIO_NAME[] = {"pitch", "keep", "mute"};
static const char *const MENU_SIZE_NAME[] = {"small", "normal", "large"};
static const char *const WINDOW_NAME[] = {"default", "last", "small", "medium", "large", "maximized", "fullscreen"};
static const char *const WSTATE_NAME[] = {"normal", "maximized", "fullscreen"};

/* Índice do nome na lista (que tem n nomes), ou -1 se o texto não for nenhum deles. */
static int name_index(const char *val, const char *const *names, int n) {
  for (int i = 0; i < n; i++) if (!strcmp(val, names[i])) return i;
  return -1;
}

bool settings_load(Settings *s, const char *path) {
  FILE *f = fopen(path, "r");
  if (!f) return false;
  char line[SLOT2_PATH_MAX + 64]; /* cabe o nome da opção e um caminho inteiro */
  bool scale_seen = false, filter_seen = false;
  while (fgets(line, sizeof line, f)) {
    char *eq = strchr(line, '=');
    if (line[0] == '#' || !eq) continue;
    *eq = 0;
    char *name = line, *val = eq + 1;
    val[strcspn(val, "\r\n")] = 0;
    if (!strcmp(name, "turbo_speed")) {
      if (!strcmp(val, "max")) s->turbo_speed = 0;
      else { double v = atof(val); if (v >= 0.05 && v <= 1000) s->turbo_speed = v; }
    } else if (!strcmp(name, "volume")) {
      int v = atoi(val);
      if (v >= 0 && v <= 100 && (v > 0 || val[0] == '0')) s->volume = v;
#if HAS_LINK
    } else if (!strcmp(name, "link")) {
      if (!strcmp(val, "on") || !strcmp(val, "off")) s->link = !strcmp(val, "on");
#endif
#if HAS_SLOT2
    } else if (!strcmp(name, "slot2")) {
      if (strlen(val) < sizeof s->slot2) memcpy(s->slot2, val, strlen(val) + 1);        /* um caminho que não cabe é ignorado, nunca cortado */
    } else if (!strcmp(name, "slot2_dir")) {
      if (strlen(val) < sizeof s->slot2_dir) memcpy(s->slot2_dir, val, strlen(val) + 1);
#endif
#if HAS_SCREENS
    } else if (!strcmp(name, "layout")) {
      int v = name_index(val, LAYOUT_NAME, LAYOUT_COUNT);
      if (v >= 0) s->layout = v;
    } else if (!strcmp(name, "swap")) {
      s->swap = atoi(val) != 0;
#endif
    } else if (!strcmp(name, "scale")) {
      int v = name_index(val, SCALE_NAME, SCALE_COUNT);
      if (v >= 0) { s->scale = (ScaleMode)v; scale_seen = true; }
    } else if (!strcmp(name, "filter")) {
      int v = name_index(val, FILTER_NAME, FILTER_COUNT);
      if (v >= 0) { s->filter = (FilterMode)v; filter_seen = true; }
    } else if (!strcmp(name, "turbo_audio")) {
      int v = name_index(val, TURBO_AUDIO_NAME, TURBO_AUDIO_COUNT);
      if (v >= 0) s->turbo_audio = v;
#if HAS_HIRES
    } else if (!strcmp(name, "resolution")) {
      int v = !strcmp(val, "auto") ? 0 : atoi(val);
      for (int i = 0; i < RESOLUTION_COUNT; i++) if (RESOLUTIONS[i] == v && (v || !strcmp(val, "auto"))) s->resolution = v;
    } else if (!strcmp(name, "smooth_edges")) {
      s->smooth_edges = atoi(val) != 0;
#endif
#if HAS_EXTRA
    } else if (!strcmp(name, "extra_frame")) {
      s->extra_frame = atoi(val) != 0;
#endif
    } else if (!strcmp(name, "menu_size")) {
      int v = name_index(val, MENU_SIZE_NAME, MENU_SIZE_COUNT);
      if (v >= 0) s->menu_size = v;
    } else if (!strcmp(name, "window")) {
      int v = name_index(val, WINDOW_NAME, WINDOW_COUNT);
      if (v >= 0) s->window = v;
    } else if (!strcmp(name, "window_last")) { /* LARGURAxALTURA,estado */
      int w = 0, h = 0;
      char st[16] = "";
      if (sscanf(val, "%dx%d,%15s", &w, &h, st) == 3 && w <= 32767 && h <= 32767) {
        int v = name_index(st, WSTATE_NAME, WSTATE_COUNT);
        if (v >= 0 && ((w > 0 && h > 0) || (w == 0 && h == 0 && v != WSTATE_NORMAL))) { /* 0x0: só se sabe que estava maximizada ou em tela cheia */ s->win_w = w; s->win_h = h; s->win_state = v; }
      }
    } else if (!strcmp(name, "language")) {
      static const char *const LANG_KEY[] = {"en", "pt"};
      int v = name_index(val, LANG_KEY, LANG_COUNT);
      if (v >= 0) s->lang = v;
    } else if (!strcmp(name, "clock")) {
      s->clock.set = !strcmp(val, "set");
    } else if (!strcmp(name, "clock_offset")) {
      char *end;
      long long v = strtoll(val, &end, 10);
      if (end != val && !*end) s->clock.offset = v;
    } else if (!strcmp(name, "turbo_mode")) {
      s->turbo_toggle = !strcmp(val, "toggle");
    } else if (!strncmp(name, "key.", 4) || !strncmp(name, "pad.", 4)) {
      for (int a = 0; a < (name[0] == 'k' ? ACT_COUNT : PAD_ACT_COUNT); a++) {
        if (strcmp(name + 4, ACT_KEY[a])) continue;
        if (name[0] == 'k') { SDL_Scancode sc = SDL_GetScancodeFromName(val); if (sc != SDL_SCANCODE_UNKNOWN) s->key[a] = sc; }
        else { int c = pad_from_name(val); if (c != -2) s->pad[a] = c; }
      }
    }
  }
  fclose(f);
  /* arquivo de antes do ajuste de escala: "filter=sharp" era escala inteira com pixels nítidos; "filter=smooth", preencher com filtro linear */
  if (!scale_seen && filter_seen) s->scale = s->filter == FILTER_SHARP ? SCALE_INTEGER : SCALE_FILL;
  /* arquivo de antes do botão do menu, em que outra ação já usa o R3: a escolha do jogador vale e o menu fica sem botão */
  for (int a = 0; a < ACT_COUNT; a++) if (s->pad[a] == s->pad[ACT_MENU]) s->pad[ACT_MENU] = PAD_NONE;
  /* um deslocamento que leva o relógio para fora de 2000-2099 volta para o relógio do PC */
  if (s->clock.set && !clock_cfg_ok(&s->clock, (int64_t)time(NULL))) s->clock = (ClockCfg){false, 0};
  return true;
}

bool settings_save(const Settings *s, const char *path) {
  char tmp[1100];
  snprintf(tmp, sizeof tmp, "%s.tmp", path);
  FILE *f = fopen(tmp, "w");
  if (!f) return false;
  fprintf(f, "# " GAME_DIR ": configurações (editadas pelo menu, Esc no jogo)\n");
  if (s->turbo_speed > 0) fprintf(f, "turbo_speed=%g\n", s->turbo_speed);
  else fprintf(f, "turbo_speed=max\n");
  fprintf(f, "turbo_mode=%s\n", s->turbo_toggle ? "toggle" : "hold");
  fprintf(f, "volume=%d\n", s->volume);
#if HAS_LINK
  fprintf(f, "link=%s\n", s->link ? "on" : "off");
#endif
#if HAS_SLOT2
  if (s->slot2[0]) fprintf(f, "slot2=%s\n", s->slot2);          /* dl_receive não vai para o arquivo: a janela voltaria sem jogo, esperando um distribuidor */
  if (s->slot2_dir[0]) fprintf(f, "slot2_dir=%s\n", s->slot2_dir);
#endif
  const ClockCfg *ck = s->clock_temp ? &s->clock_keep : &s->clock; /* o relógio de --clock não vai para o arquivo */
  fprintf(f, "clock=%s\nclock_offset=%lld\n", ck->set ? "set" : "pc", (long long)ck->offset);
#if HAS_SCREENS
  fprintf(f, "layout=%s\n", LAYOUT_NAME[s->layout]);
  fprintf(f, "swap=%d\n", s->swap ? 1 : 0);
#endif
  fprintf(f, "scale=%s\nfilter=%s\n", SCALE_NAME[s->scale], FILTER_NAME[s->filter]);
#if HAS_HIRES
  if (s->resolution) fprintf(f, "resolution=%d\n", s->resolution); else fprintf(f, "resolution=auto\n");
  fprintf(f, "smooth_edges=%d\n", s->smooth_edges ? 1 : 0);
#endif
#if HAS_EXTRA
  fprintf(f, "extra_frame=%d\n", s->extra_frame ? 1 : 0);
#endif
  fprintf(f, "turbo_audio=%s\nmenu_size=%s\n", TURBO_AUDIO_NAME[s->turbo_audio], MENU_SIZE_NAME[s->menu_size]);
  fprintf(f, "window=%s\n", WINDOW_NAME[s->window]);
  if ((s->win_w > 0 && s->win_h > 0) || s->win_state != WSTATE_NORMAL) fprintf(f, "window_last=%dx%d,%s\n", s->win_w, s->win_h, WSTATE_NAME[s->win_state]);
  fprintf(f, "language=%s\n", s->lang == LANG_PT ? "pt" : "en");
  for (int a = 0; a < ACT_COUNT; a++) fprintf(f, "key.%s=%s\n", ACT_KEY[a], SDL_GetScancodeName(s->key[a]));
  for (int a = 0; a < PAD_ACT_COUNT; a++) fprintf(f, "pad.%s=%s\n", ACT_KEY[a], pad_to_name(s->pad[a]));
  bool ok = fclose(f) == 0;
  return ok && rename(tmp, path) == 0;
}

bool bind_key(Settings *s, int act, SDL_Scancode sc) {
  if (sc == SDL_SCANCODE_UNKNOWN || sc == SDL_SCANCODE_ESCAPE || sc == SDL_SCANCODE_F11) return false;
  for (int o = 0; o < ACT_COUNT; o++)
    if (o != act && s->key[o] == sc) s->key[o] = s->key[act];
  s->key[act] = sc;
  return true;
}

bool bind_pad(Settings *s, int act, int code) {
  if (code < 0) return false;
  for (int o = 0; o < PAD_ACT_COUNT; o++)
    if (o != act && s->pad[o] == code) s->pad[o] = s->pad[act];
  s->pad[act] = code;
  return true;
}

void volume_step(Settings *s, int dir) {
  int v = (s->volume + 5) / 10 * 10 + dir * 10; /* arredonda para a dezena mais próxima antes de andar */
  s->volume = v < 0 ? 0 : v > 100 ? 100 : v;
}

float volume_gain(int volume) {
  float x = (volume < 0 ? 0 : volume > 100 ? 100 : volume) / 100.0f;
  return x * x;
}

void turbo_speed_step(Settings *s, int dir) {
  int cur = N_SPEEDS - 1; /* "máx" */
  if (s->turbo_speed > 0) { /* o degrau mais próximo: o arquivo pode ter um valor fora da lista */
    cur = 0;
    for (int i = 1; i < N_SPEEDS - 1; i++)
      if (fabs(log(SPEEDS[i] / s->turbo_speed)) < fabs(log(SPEEDS[cur] / s->turbo_speed))) cur = i;
  }
  cur += dir;
  s->turbo_speed = SPEEDS[cur < 0 ? 0 : cur >= N_SPEEDS ? N_SPEEDS - 1 : cur];
}

void turbo_speed_label(double speed, char *out, size_t n, int lang) {
  if (speed <= 0) { snprintf(out, n, "%s", TR(lang, "Max", "M\xc3\xa1x")); return; } /* "Máx" em UTF-8 */
  char t[32];
  snprintf(t, sizeof t, "%.2f", speed);
  size_t l = strlen(t);
  while (l > 1 && t[l - 1] == '0' && t[l - 2] != '.') t[--l] = 0; /* 4.00 -> 4.0, 0.25 fica */
  snprintf(out, n, "%sx", t);
}

void key_label(SDL_Scancode sc, char *out, size_t n) { snprintf(out, n, "%s", SDL_GetScancodeName(sc)); }

void pad_label(int code, char *out, size_t n, int lang) {
  static const char *const BTN[LANG_COUNT][15] = {
      {"A (bottom)", "B (right)", "X (left)", "Y (top)", "Back/Select", "Guide", "Start", "L3 (stick)", "R3 (stick)", "LB / L1", "RB / R1", "D-pad up", "D-pad down", "D-pad left", "D-pad right"},
      {"A (baixo)", "B (direita)", "X (esquerda)", "Y (cima)", "Back/Select", "Guide", "Start", "L3 (anal\xc3\xb3gico)", "R3 (anal\xc3\xb3gico)", "LB / L1", "RB / R1", "D-pad cima", "D-pad baixo", "D-pad esq.", "D-pad dir."}};
  if (code == PAD_NONE) snprintf(out, n, "%s", TR(lang, "(none)", "(nenhum)"));
  else if (code == PAD_LTRIG) snprintf(out, n, "LT / L2");
  else if (code == PAD_RTRIG) snprintf(out, n, "RT / R2");
  else if (code >= 0 && code < 15) snprintf(out, n, "%s", BTN[lang == LANG_PT ? LANG_PT : LANG_EN][code]);
  else snprintf(out, n, "%s %d", TR(lang, "Button", "Bot\xc3\xa3o"), code);
}
