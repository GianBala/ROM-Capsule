#include "menu.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "font.h"

typedef enum { NAV_NONE, NAV_UP, NAV_DOWN, NAV_LEFT, NAV_RIGHT, NAV_OK, NAV_BACK } Nav;

bool menu_init(Menu *m, SDL_Renderer *ren) {
  memset(m, 0, sizeof *m);
  SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, 16 * 8, 14 * 16, 32, SDL_PIXELFORMAT_RGBA32);
  if (!s) return false;
  Uint32 *px = s->pixels;
  int stride = s->pitch / 4;
  for (int g = 0; g < 224; g++)
    for (int y = 0; y < 16; y++)
      for (int x = 0; x < 8; x++)
        px[((g / 16) * 16 + y) * stride + (g % 16) * 8 + x] = (FONT8X16[g][y] >> (7 - x)) & 1 ? 0xFFFFFFFFu : 0x00FFFFFFu;
  m->font = SDL_CreateTextureFromSurface(ren, s);
  SDL_FreeSurface(s);
  if (!m->font) return false;
  SDL_SetTextureBlendMode(m->font, SDL_BLENDMODE_BLEND);
  return true;
}

void menu_free(Menu *m) {
  if (m->font) SDL_DestroyTexture(m->font);
  m->font = NULL;
}

void menu_open(Menu *m) {
  m->scr = SCR_MAIN;
  m->sel = 0;
  m->capturing = false;
  m->msg[0] = 0;
  m->volume_changed = false;
  m->stick[0] = m->stick[1] = 0;
}

static Nav to_nav(Menu *m, const SDL_Event *e) {
  switch (e->type) {
  case SDL_KEYDOWN:
    switch (e->key.keysym.scancode) {
    case SDL_SCANCODE_UP: return NAV_UP;
    case SDL_SCANCODE_DOWN: return NAV_DOWN;
    case SDL_SCANCODE_LEFT: return NAV_LEFT;
    case SDL_SCANCODE_RIGHT: return NAV_RIGHT;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: return NAV_OK;
    case SDL_SCANCODE_ESCAPE: return NAV_BACK;
    default: return NAV_NONE;
    }
  case SDL_CONTROLLERBUTTONDOWN:
    switch (e->cbutton.button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return NAV_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return NAV_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return NAV_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return NAV_RIGHT;
    case SDL_CONTROLLER_BUTTON_A: return NAV_OK;
    case SDL_CONTROLLER_BUTTON_B: return NAV_BACK;
    default: return NAV_NONE;
    }
  case SDL_CONTROLLERAXISMOTION: {
    int ax = e->caxis.axis;
    if (ax != SDL_CONTROLLER_AXIS_LEFTX && ax != SDL_CONTROLLER_AXIS_LEFTY) return NAV_NONE;
    int i = ax == SDL_CONTROLLER_AXIS_LEFTY, d = e->caxis.value > STICK_DEAD ? 1 : e->caxis.value < -STICK_DEAD ? -1 : 0;
    int prev = m->stick[i];
    m->stick[i] = d;
    if (!d || d == prev) return NAV_NONE;
    return i ? (d < 0 ? NAV_UP : NAV_DOWN) : (d < 0 ? NAV_LEFT : NAV_RIGHT);
  }
  default: return NAV_NONE;
  }
}

static void save(const Settings *s, const char *path) {
  if (path) settings_save(s, path);
}

static MenuResult capture_event(Menu *m, Settings *s, const SDL_Event *e, const char *cfg_path) {
  bool done = false;
  if (e->type == SDL_KEYDOWN && !e->key.repeat) {
    SDL_Scancode sc = e->key.keysym.scancode;
    if (sc == SDL_SCANCODE_ESCAPE) { m->capturing = false; m->msg[0] = 0; return MR_NONE; }
    if (m->scr == SCR_KEYS) {
      if (bind_key(s, m->sel, sc)) done = true;
      else snprintf(m->msg, sizeof m->msg, "Essa tecla \xc3\xa9 reservada");
    }
  } else if (m->scr == SCR_PAD) {
    int code = -1;
    if (e->type == SDL_CONTROLLERBUTTONDOWN) code = e->cbutton.button;
    else if (e->type == SDL_CONTROLLERAXISMOTION && e->caxis.value > STICK_DEAD) {
      if (e->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) code = PAD_LTRIG;
      else if (e->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) code = PAD_RTRIG;
    }
    if (code >= 0 && bind_pad(s, m->sel, code)) done = true;
  }
  if (done) { m->capturing = false; m->msg[0] = 0; save(s, cfg_path); }
  return MR_NONE;
}

/* ---- data e hora ---- */

static ClockCfg pc_clock(void) { return (ClockCfg){false, 0}; }

/* A tela abre mostrando o relógio que está valendo agora. */
static void clock_enter(Menu *m, const Settings *s) {
  m->scr = SCR_CLOCK;
  m->sel = CK_MODE;
  m->draft_set = s->clock.set;
  clock_fields(clock_naive(&s->clock, (int64_t)time(NULL)), &m->draft);
}

/* Passar para o horário específico parte da hora do PC de agora; o relógio dos jogos continua andando a partir do que for escolhido. */
static void clock_toggle(Menu *m) {
  m->draft_set = !m->draft_set;
  if (m->draft_set) { ClockCfg pc = pc_clock(); clock_fields(clock_naive(&pc, (int64_t)time(NULL)), &m->draft); }
}

static MenuResult clock_event(Menu *m, Settings *s, Nav n, const char *cfg_path) {
  switch (n) {
  case NAV_UP: m->sel = (m->sel + CK_COUNT - 1) % CK_COUNT; break;
  case NAV_DOWN: m->sel = (m->sel + 1) % CK_COUNT; break;
  case NAV_LEFT: case NAV_RIGHT:
    if (m->sel == CK_MODE) clock_toggle(m);
    else if (m->sel >= CK_DAY && m->sel <= CK_MINUTE) {
      if (!m->draft_set) clock_toggle(m); /* mexer num campo é pedir um horário específico */
      clock_field_step(&m->draft, m->sel - CK_DAY, n == NAV_RIGHT ? 1 : -1);
    }
    break;
  case NAV_OK:
    if (m->sel == CK_MODE) clock_toggle(m);
    else if (m->sel == CK_APPLY) {
      s->clock = m->draft_set ? (ClockCfg){true, clock_offset_for(clock_from_fields(&m->draft), (int64_t)time(NULL))} : pc_clock();
      s->clock_temp = false;
      save(s, cfg_path);
      m->scr = SCR_MAIN;
      m->sel = MI_CLOCK;
      snprintf(m->msg, sizeof m->msg, "Rel\xc3\xb3gio aplicado");
      return MR_CLOCK;
    } else if (m->sel == CK_BACK) { m->scr = SCR_MAIN; m->sel = MI_CLOCK; }
    break;
  case NAV_BACK: m->scr = SCR_MAIN; m->sel = MI_CLOCK; break;
  default: break;
  }
  return MR_NONE;
}

/* O relógio some nos jogos da 1ª geração; a conexão some nos testes e no modo sem janela. */
static bool item_visible(const Menu *m, int item) {
  if (item == MI_CLOCK && m->clock_mode == CLOCK_HIDDEN) return false;
#if HAS_LINK
  if (item == MI_LINK && !m->link_visible) return false;
#endif
  return true;
}

/* Anda para o item seguinte (dir = +1) ou anterior (-1) da tela principal, pulando o que está escondido. */
static int main_step(const Menu *m, int dir) {
  int i = m->sel;
  do i = (i + MI_COUNT + dir) % MI_COUNT; while (!item_visible(m, i));
  return i;
}

MenuResult menu_event(Menu *m, Settings *s, const SDL_Event *e, const char *cfg_path, bool pad_connected) {
  if (m->capturing) return capture_event(m, s, e, cfg_path);
  Nav n = to_nav(m, e);
  if (n == NAV_NONE) return MR_NONE;
  m->msg[0] = 0;

  if (m->scr == SCR_CLOCK) return clock_event(m, s, n, cfg_path);
  if (m->scr != SCR_MAIN) {
    switch (n) {
    case NAV_UP: m->sel = (m->sel + ACT_COUNT - 1) % ACT_COUNT; break;
    case NAV_DOWN: m->sel = (m->sel + 1) % ACT_COUNT; break;
    case NAV_OK:
      if (m->scr == SCR_PAD && !pad_connected) snprintf(m->msg, sizeof m->msg, "Conecte um controle para remapear");
      else m->capturing = true;
      break;
    case NAV_BACK: m->sel = m->scr == SCR_KEYS ? MI_KEYS : MI_PAD; m->scr = SCR_MAIN; break;
    default: break;
    }
    return MR_NONE;
  }

  switch (n) {
  case NAV_UP: m->sel = main_step(m, -1); break;
  case NAV_DOWN: m->sel = main_step(m, 1); break;
  case NAV_LEFT: case NAV_RIGHT:
    if (m->sel == MI_VOLUME) { volume_step(s, n == NAV_RIGHT ? 1 : -1); m->volume_changed = true; save(s, cfg_path); }
    else if (m->sel == MI_SPEED) { turbo_speed_step(s, n == NAV_RIGHT ? 1 : -1); save(s, cfg_path); }
    else if (m->sel == MI_MODE) { s->turbo_toggle = !s->turbo_toggle; save(s, cfg_path); }
#if HAS_LINK
    else if (m->sel == MI_LINK) { s->link = !s->link; save(s, cfg_path); return MR_LINK; }
#endif
#if HAS_SCREENS
    else if (m->sel == MI_LAYOUT) { s->layout = (s->layout + 1) % LAYOUT_COUNT; save(s, cfg_path); }
    else if (m->sel == MI_FILTER) { s->smooth = !s->smooth; save(s, cfg_path); }
    else if (m->sel == MI_SWAP) { s->swap = !s->swap; save(s, cfg_path); }
#endif
    break;
  case NAV_OK:
    switch (m->sel) {
    case MI_RESUME: return MR_RESUME;
    case MI_MODE: s->turbo_toggle = !s->turbo_toggle; save(s, cfg_path); break;
#if HAS_LINK
    case MI_LINK: s->link = !s->link; save(s, cfg_path); return MR_LINK;
#endif
#if HAS_SCREENS
    case MI_LAYOUT: s->layout = (s->layout + 1) % LAYOUT_COUNT; save(s, cfg_path); break;
    case MI_FILTER: s->smooth = !s->smooth; save(s, cfg_path); break;
    case MI_SWAP: s->swap = !s->swap; save(s, cfg_path); break;
#endif
    case MI_CLOCK:
      if (m->clock_mode == CLOCK_NONE) snprintf(m->msg, sizeof m->msg, "Este cartucho n\xc3\xa3o tem rel\xc3\xb3gio");
      else if (m->clock_mode == CLOCK_ON) clock_enter(m, s);
      break;
    case MI_KEYS: m->scr = SCR_KEYS; m->sel = 0; break;
    case MI_PAD: m->scr = SCR_PAD; m->sel = 0; break;
    case MI_RESET: settings_defaults(s); m->volume_changed = true; save(s, cfg_path); snprintf(m->msg, sizeof m->msg, "Padr\xc3\xb5" "es restaurados"); break;
    case MI_QUIT: return MR_QUIT;
    default: break;
    }
    break;
  case NAV_BACK: return MR_RESUME;
  default: break;
  }
  return MR_NONE;
}

/* ---- desenho ---- */

static int next_cp(const char **p) {
  unsigned char c = (unsigned char)**p;
  if (c < 0x80) { (*p)++; return c; }
  if ((c == 0xC2 || c == 0xC3) && ((*p)[1] & 0xC0) == 0x80) {
    int cp = ((c & 0x1F) << 6) | ((*p)[1] & 0x3F);
    *p += 2;
    return cp;
  }
  do (*p)++; while (((unsigned char)**p & 0xC0) == 0x80); /* fora do Latin-1: um "?" */
  return '?';
}

static int text_cells(const char *s) {
  int n = 0;
  while (*s) { next_cp(&s); n++; }
  return n;
}

static void put_text(SDL_Renderer *ren, SDL_Texture *font, int x, int y, int sc, const char *s, SDL_Color c) {
  SDL_SetTextureColorMod(font, c.r, c.g, c.b);
  while (*s) {
    int cp = next_cp(&s), g = cp >= 0x20 && cp <= 0xFF ? cp - 0x20 : '?' - 0x20;
    SDL_Rect src = {(g % 16) * 8, (g / 16) * 16, 8, 16}, dst = {x, y, 8 * sc, 16 * sc};
    SDL_RenderCopy(ren, font, &src, &dst);
    x += 8 * sc;
  }
}

static void fill(SDL_Renderer *ren, SDL_Rect r, Uint8 R, Uint8 G, Uint8 B, Uint8 A) {
  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
  SDL_SetRenderDrawColor(ren, R, G, B, A);
  SDL_RenderFillRect(ren, &r);
}

void menu_draw(SDL_Renderer *ren, const Menu *m, const Settings *s, bool pad_connected, int w, int h) {
  const SDL_Color WHITE = {255, 255, 255, 255}, DIM = {185, 185, 200, 255}, GOLD = {255, 214, 0, 255},
                  CYAN = {120, 220, 255, 255}, ORANGE = {255, 160, 60, 255}, GRAY = {140, 140, 155, 255};
  int sc = w / 320 < h / MENU_REF_H ? w / 320 : h / MENU_REF_H;
  if (sc < 1) sc = 1;
  const int cw = 8 * sc, row = 18 * sc, cols = 38;
  int vis[MI_COUNT], n = 0; /* itens visíveis da tela principal (o relógio some nos jogos da 1ª geração) */
  for (int k = 0; k < MI_COUNT; k++) if (item_visible(m, k)) vis[n++] = k;
  if (m->scr == SCR_CLOCK) n = CK_COUNT;
  else if (m->scr != SCR_MAIN) n = ACT_COUNT;
  /* de cima para baixo: título, 1 linha de respiro, n itens, meia linha, mensagem, 2 dicas, meia linha */
  SDL_Rect panel = {(w - cols * cw) / 2, (h - (n + 6) * row) / 2, cols * cw, (n + 6) * row};
  const int y_title = panel.y + row / 2, y_items = panel.y + 2 * row, y_msg = y_items + n * row + row / 2;

  fill(ren, (SDL_Rect){0, 0, w, h}, 0, 0, 0, 170);
  fill(ren, panel, 14, 14, 32, 248);
  SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
  for (int i = 0; i < 2 * sc; i++) {
    SDL_Rect b = {panel.x + i, panel.y + i, panel.w - 2 * i, panel.h - 2 * i};
    SDL_RenderDrawRect(ren, &b);
  }

  const char *title = m->scr == SCR_MAIN ? "CONFIGURA\xc3\x87\xc3\x95" "ES" : m->scr == SCR_CLOCK ? "DATA E HORA" : m->scr == SCR_KEYS ? "REMAPEAR TECLADO" : "REMAPEAR CONTROLE";
  put_text(ren, m->font, panel.x + (cols - text_cells(title)) / 2 * cw, y_title, sc, title, GOLD);

  for (int i = 0; i < n; i++) {
    char label[48] = "", value[48] = "";
    int item = m->scr == SCR_MAIN ? vis[i] : i;
    bool dim = false; /* valor sem efeito: aparece apagado */
    if (m->scr == SCR_CLOCK) {
      static const char *const C[CK_COUNT] = {"Rel\xc3\xb3gio", "Dia", "M\xc3\xaas", "Ano", "Hora", "Minuto", "Aplicar", "Voltar"};
      ClockCfg pc = pc_clock();
      ClockFields live, *f = &live;
      if (m->draft_set) f = (ClockFields *)&m->draft;
      else clock_fields(clock_naive(&pc, (int64_t)time(NULL)), &live);
      const int v[CK_COUNT] = {0, f->day, f->month, f->year, f->hour, f->minute, 0, 0};
      snprintf(label, sizeof label, "%s", C[i]);
      if (i == CK_MODE) snprintf(value, sizeof value, m->draft_set ? "< Horário específico >" : "< Sincronizar com o PC >");
      else if (i >= CK_DAY && i <= CK_MINUTE) snprintf(value, sizeof value, m->draft_set ? (i == CK_YEAR ? "< %04d >" : "< %02d >") : (i == CK_YEAR ? "%04d" : "%02d"), v[i]);
      dim = !m->draft_set && i >= CK_DAY && i <= CK_MINUTE;
    } else if (m->scr == SCR_MAIN) {
      static const char *const L[MI_COUNT] = {
          [MI_RESUME] = "Voltar ao jogo", [MI_VOLUME] = "Volume", [MI_SPEED] = "Velocidade do turbo", [MI_MODE] = "Modo do turbo",
#if HAS_SCREENS
          [MI_LAYOUT] = "Disposi\xc3\xa7\xc3\xa3o das telas", [MI_FILTER] = "Filtro da imagem", [MI_SWAP] = "Trocar as telas",
#endif
          [MI_CLOCK] = "Data e hora",
#if HAS_LINK
          [MI_LINK] = "Cabo link",
#endif
          [MI_KEYS] = "Remapear teclado", [MI_PAD] = "Remapear controle", [MI_RESET] = "Restaurar padr\xc3\xb5" "es", [MI_QUIT] = "Sair do jogo"};
#if HAS_LINK
      snprintf(label, sizeof label, "%s", item == MI_LINK && m->link_label ? m->link_label : L[item]);
#else
      snprintf(label, sizeof label, "%s", L[item]);
#endif
      if (item == MI_VOLUME) {
        if (s->volume > 0) snprintf(value, sizeof value, "< %d%% >", s->volume);
        else snprintf(value, sizeof value, "< Mudo >");
      }
      if (item == MI_SPEED) { /* "Máx" não tem tom que faça sentido: fica sem som, e o menu diz isso */
        char t[24];
        turbo_speed_label(s->turbo_speed, t, sizeof t);
        snprintf(value, sizeof value, s->turbo_speed > 0 ? "< %s >" : "< %s, mudo >", t);
      }
      if (item == MI_MODE) snprintf(value, sizeof value, s->turbo_toggle ? "< Alternar >" : "< Segurar >");
#if HAS_SCREENS
      if (item == MI_LAYOUT) snprintf(value, sizeof value, s->layout == LAYOUT_HORIZONTAL ? "< Lado a lado >" : "< Empilhadas >");
      if (item == MI_FILTER) snprintf(value, sizeof value, s->smooth ? "< Suave >" : "< N\xc3\xadtido >");
      if (item == MI_SWAP) snprintf(value, sizeof value, s->swap ? "< Sim >" : "< N\xc3\xa3o >");
#endif
      if (item == MI_CLOCK) { if (m->clock_mode == CLOCK_NONE) { snprintf(value, sizeof value, "(sem relógio)"); dim = true; } else snprintf(value, sizeof value, s->clock.set ? "Horário específico" : "Igual ao PC"); }
#if HAS_LINK
      if (item == MI_LINK) snprintf(value, sizeof value, s->link ? "< Ligado >" : "< Desligado >");
#endif
    } else {
      snprintf(label, sizeof label, "%s", act_name(i));
      if (m->scr == SCR_KEYS) key_label(s->key[i], value, sizeof value);
      else pad_label(s->pad[i], value, sizeof value);
    }
    bool sel = item == m->sel;
    SDL_Rect r = {panel.x + cw, y_items + i * row, panel.w - 2 * cw, row};
    if (sel) fill(ren, r, 48, 60, 140, 255);
    int ty = r.y + sc;
    put_text(ren, m->font, r.x + cw, ty, sc, label, sel ? WHITE : DIM);
    if (sel && m->capturing) {
      const char *p = m->scr == SCR_KEYS ? "Pressione uma tecla..." : "Pressione um bot\xc3\xa3o...";
      put_text(ren, m->font, r.x + r.w - (text_cells(p) + 1) * cw, ty, sc, p, ORANGE);
    } else {
      put_text(ren, m->font, r.x + r.w - (text_cells(value) + 1) * cw, ty, sc, value, dim ? GRAY : CYAN);
    }
  }

  if (m->msg[0]) put_text(ren, m->font, panel.x + (cols - text_cells(m->msg)) / 2 * cw, y_msg, sc, m->msg, ORANGE);
  const char *h1 = m->capturing ? "Esc cancela" : m->scr == SCR_CLOCK ? (m->clock_note ? m->clock_note : "Cima/Baixo: mover  Esq/Dir: ajustar") : m->scr == SCR_MAIN ? "Setas/D-pad: mover  Esq/Dir: ajustar" : "Enter/A: trocar o bot\xc3\xa3o escolhido";
  const char *h2 = m->capturing ? "" : m->scr == SCR_CLOCK ? "Enter/A: escolher    Esc/B: voltar" : m->scr == SCR_MAIN ? "Enter/A: escolher    Esc/B: voltar" : "Esc/B: voltar";
  (void)pad_connected;
  put_text(ren, m->font, panel.x + (cols - text_cells(h1)) / 2 * cw, y_msg + row + sc, sc, h1, GRAY);
  put_text(ren, m->font, panel.x + (cols - text_cells(h2)) / 2 * cw, y_msg + 2 * row + sc, sc, h2, GRAY);
}

void hud_draw(SDL_Renderer *ren, const Menu *m, const char *text, int w, int h) {
  (void)w;
  int sc = h / MENU_REF_H < 1 ? 1 : h / MENU_REF_H;
  SDL_Rect bg = {4 * sc, 4 * sc, (text_cells(text) + 2) * 8 * sc, 20 * sc};
  fill(ren, bg, 0, 0, 0, 170);
  put_text(ren, m->font, bg.x + 8 * sc, bg.y + 2 * sc, sc, text, (SDL_Color){255, 214, 0, 255});
}
