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
static const char *const ACT_KEY[ACT_COUNT] = {BUTTONS(ACT_KEY_OF) "turbo"};
static const char *const ACT_NAME[ACT_COUNT] = {BUTTONS(ACT_NAME_OF) "Turbo"};
static const double SPEEDS[] = {0.1, 0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 2, 3, 4, 6, 8, 16, 0 /* máx */};
enum { N_SPEEDS = sizeof SPEEDS / sizeof *SPEEDS };

const char *act_name(int act) { return ACT_NAME[act]; }

void settings_defaults(Settings *s) {
  static const SDL_Scancode keys[ACT_COUNT] = {BUTTONS(ACT_SCAN_OF) SDL_SCANCODE_TAB};
  static const int pads[ACT_COUNT] = {BUTTONS(ACT_PAD_OF) PAD_RTRIG};
  memcpy(s->key, keys, sizeof keys);
  memcpy(s->pad, pads, sizeof pads);
  s->turbo_speed = 4;
  s->turbo_toggle = false;
  s->volume = 100;
  s->clock = s->clock_keep = (ClockCfg){false, 0};
#if HAS_LINK
  s->link = false; /* desligada até o jogador ligar no menu: ligada, o título mostra "aguardando outro jogo" mesmo para quem não vai trocar nada */
#endif
#if HAS_SCREENS
  s->layout = LAYOUT_VERTICAL;
  s->smooth = false;
  s->swap = false;
#endif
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

bool settings_load(Settings *s, const char *path) {
  FILE *f = fopen(path, "r");
  if (!f) return false;
  char line[256];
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
#if HAS_SCREENS
    } else if (!strcmp(name, "layout")) {
      s->layout = !strcmp(val, "horizontal") ? LAYOUT_HORIZONTAL : LAYOUT_VERTICAL;
    } else if (!strcmp(name, "filter")) {
      s->smooth = !strcmp(val, "smooth");
    } else if (!strcmp(name, "swap")) {
      s->swap = atoi(val) != 0;
#endif
    } else if (!strcmp(name, "clock")) {
      s->clock.set = !strcmp(val, "set");
    } else if (!strcmp(name, "clock_offset")) {
      char *end;
      long long v = strtoll(val, &end, 10);
      if (end != val && !*end) s->clock.offset = v;
    } else if (!strcmp(name, "turbo_mode")) {
      s->turbo_toggle = !strcmp(val, "toggle");
    } else if (!strncmp(name, "key.", 4) || !strncmp(name, "pad.", 4)) {
      for (int a = 0; a < ACT_COUNT; a++) {
        if (strcmp(name + 4, ACT_KEY[a])) continue;
        if (name[0] == 'k') { SDL_Scancode sc = SDL_GetScancodeFromName(val); if (sc != SDL_SCANCODE_UNKNOWN) s->key[a] = sc; }
        else { int c = pad_from_name(val); if (c != -2) s->pad[a] = c; }
      }
    }
  }
  fclose(f);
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
  const ClockCfg *ck = s->clock_temp ? &s->clock_keep : &s->clock; /* o relógio de --clock não vai para o arquivo */
  fprintf(f, "clock=%s\nclock_offset=%lld\n", ck->set ? "set" : "pc", (long long)ck->offset);
#if HAS_SCREENS
  fprintf(f, "layout=%s\n", s->layout == LAYOUT_HORIZONTAL ? "horizontal" : "vertical");
  fprintf(f, "filter=%s\n", s->smooth ? "smooth" : "sharp");
  fprintf(f, "swap=%d\n", s->swap ? 1 : 0);
#endif
  for (int a = 0; a < ACT_COUNT; a++) fprintf(f, "key.%s=%s\n", ACT_KEY[a], SDL_GetScancodeName(s->key[a]));
  for (int a = 0; a < ACT_COUNT; a++) fprintf(f, "pad.%s=%s\n", ACT_KEY[a], pad_to_name(s->pad[a]));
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
  for (int o = 0; o < ACT_COUNT; o++)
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

void turbo_speed_label(double speed, char *out, size_t n) {
  if (speed <= 0) { snprintf(out, n, "M\xc3\xa1x"); return; } /* "Máx" em UTF-8 */
  char t[32];
  snprintf(t, sizeof t, "%.2f", speed);
  size_t l = strlen(t);
  while (l > 1 && t[l - 1] == '0' && t[l - 2] != '.') t[--l] = 0; /* 4.00 -> 4.0, 0.25 fica */
  snprintf(out, n, "%sx", t);
}

void key_label(SDL_Scancode sc, char *out, size_t n) { snprintf(out, n, "%s", SDL_GetScancodeName(sc)); }

void pad_label(int code, char *out, size_t n) {
  static const char *const BTN[] = {"A (baixo)", "B (direita)", "X (esquerda)", "Y (cima)", "Back/Select", "Guide", "Start",
                                    "L3 (anal\xc3\xb3gico)", "R3 (anal\xc3\xb3gico)", "LB / L1", "RB / R1", "D-pad cima",
                                    "D-pad baixo", "D-pad esq.", "D-pad dir."};
  if (code == PAD_NONE) snprintf(out, n, "(nenhum)");
  else if (code == PAD_LTRIG) snprintf(out, n, "LT / L2");
  else if (code == PAD_RTRIG) snprintf(out, n, "RT / R2");
  else if (code >= 0 && code < (int)(sizeof BTN / sizeof *BTN)) snprintf(out, n, "%s", BTN[code]);
  else snprintf(out, n, "Bot\xc3\xa3o %d", code);
}
