#include "menu.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "font.h"
#include "frontend.h"
#include "app_version.h"

typedef enum { NAV_NONE, NAV_UP, NAV_DOWN, NAV_LEFT, NAV_RIGHT, NAV_OK, NAV_BACK, NAV_PGUP, NAV_PGDN, NAV_HOME, NAV_END } Nav;

enum { ROW_PX = 18,      /* altura de uma linha a 1x: a letra tem 16 (a mesma de sempre: as janelas de tamanho normal continuam mostrando o menu inteiro) */
       CHROME_ROWS = 6,  /* título, folga, mensagem e duas dicas, em linhas */
       MIN_COLS = 38, MAX_ROWS = 32, REPEAT_DELAY = 400, REPEAT_EVERY = 70 };

bool menu_init(Menu *m, SDL_Renderer *ren) {
  memset(m, 0, sizeof *m);
  m->px_x = m->px_y = 1.0;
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
  m->scroll = 0;
  m->held = 0;
}

void menu_pointer_scale(Menu *m, double px_x, double px_y) {
  m->px_x = px_x > 0 ? px_x : 1.0;
  m->px_y = px_y > 0 ? px_y : 1.0;
}

static Nav dpad_nav(int button) {
  switch (button) {
  case SDL_CONTROLLER_BUTTON_DPAD_UP: return NAV_UP;
  case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return NAV_DOWN;
  case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return NAV_LEFT;
  case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return NAV_RIGHT;
  default: return NAV_NONE;
  }
}

static Nav to_nav(Menu *m, const SDL_Event *e) {
  switch (e->type) {
  case SDL_KEYDOWN:
    switch (e->key.keysym.scancode) {
    case SDL_SCANCODE_UP: return NAV_UP;
    case SDL_SCANCODE_DOWN: return NAV_DOWN;
    case SDL_SCANCODE_LEFT: return NAV_LEFT;
    case SDL_SCANCODE_RIGHT: return NAV_RIGHT;
    case SDL_SCANCODE_PAGEUP: return NAV_PGUP;
    case SDL_SCANCODE_PAGEDOWN: return NAV_PGDN;
    case SDL_SCANCODE_HOME: return NAV_HOME;
    case SDL_SCANCODE_END: return NAV_END;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: return NAV_OK;
    case SDL_SCANCODE_ESCAPE: return NAV_BACK;
    default: return NAV_NONE;
    }
  case SDL_CONTROLLERBUTTONDOWN:
    switch (e->cbutton.button) {
    case SDL_CONTROLLER_BUTTON_A: return NAV_OK;
    case SDL_CONTROLLER_BUTTON_B: return NAV_BACK;
    default: return dpad_nav(e->cbutton.button);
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

static MenuResult capture_event(Menu *m, Settings *s, const SDL_Event *e, int pressed, const char *cfg_path) {
  bool done = false;
  if (e->type == SDL_KEYDOWN && !e->key.repeat) {
    SDL_Scancode sc = e->key.keysym.scancode;
    if (sc == SDL_SCANCODE_ESCAPE) { m->capturing = false; m->msg[0] = 0; return MR_NONE; }
    if (m->scr == SCR_KEYS) {
      if (bind_key(s, m->sel, sc)) done = true;
      else snprintf(m->msg, sizeof m->msg, "%s", TR(s->lang, "That key is reserved", "Essa tecla \xc3\xa9 reservada"));
    }
  } else if (m->scr == SCR_PAD) {
    if (pressed != PAD_NONE && bind_pad(s, m->sel, pressed)) done = true;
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
  m->scroll = 0;
  m->draft_set = s->clock.set;
  clock_fields(clock_naive(&s->clock, (int64_t)time(NULL)), &m->draft);
}

/* Passar para o horário específico parte da hora do PC de agora; o relógio dos jogos continua andando a partir do que for escolhido. */
static void clock_toggle(Menu *m) {
  m->draft_set = !m->draft_set;
  if (m->draft_set) { ClockCfg pc = pc_clock(); clock_fields(clock_naive(&pc, (int64_t)time(NULL)), &m->draft); }
}

static void to_main(Menu *m, int item) {
  m->scr = SCR_MAIN;
  m->sel = item;
  m->scroll = 0;
}

static MenuResult clock_event(Menu *m, Settings *s, Nav n, const char *cfg_path) {
  switch (n) {
  case NAV_UP: m->sel = (m->sel + CK_COUNT - 1) % CK_COUNT; break;
  case NAV_DOWN: m->sel = (m->sel + 1) % CK_COUNT; break;
  case NAV_HOME: m->sel = 0; break;
  case NAV_END: m->sel = CK_COUNT - 1; break;
  case NAV_PGUP: m->sel = m->sel > 0 ? m->sel - 1 : 0; break;
  case NAV_PGDN: m->sel = m->sel < CK_COUNT - 1 ? m->sel + 1 : CK_COUNT - 1; break;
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
      to_main(m, MI_CLOCK);
      snprintf(m->msg, sizeof m->msg, "%s", TR(s->lang, "Clock applied", "Rel\xc3\xb3gio aplicado"));
      return MR_CLOCK;
    } else if (m->sel == CK_BACK) to_main(m, MI_CLOCK);
    break;
  case NAV_BACK: to_main(m, MI_CLOCK); break;
  default: break;
  }
  return MR_NONE;
}

/* O relógio some nos jogos da 1ª geração; a conexão some nos testes e no modo sem janela; o reinício some onde o frontend não sabe fazê-lo. */
static bool item_visible(const Menu *m, int item) {
  if (item == MI_CLOCK && m->clock_mode == CLOCK_HIDDEN) return false;
  if (item == MI_RESTART && !m->restart_visible) return false;
#if HAS_LINK
  if (item == MI_LINK && !m->link_visible) return false;
#endif
#if HAS_SLOT2
  if ((item == MI_SLOT2 || item == MI_DLRX) && !m->slot2_visible) return false;
#endif
  return true;
}

/* Anda para o item seguinte (dir = +1) ou anterior (-1) da tela principal, pulando o que está escondido. */
static int main_step(const Menu *m, int dir) {
  int i = m->sel;
  do i = (i + MI_COUNT + dir) % MI_COUNT; while (!item_visible(m, i));
  return i;
}

/* ---- linhas da tela: a ordem em que aparecem, sem os itens escondidos ---- */

static int row_count(const Menu *m) {
  switch (m->scr) {
  case SCR_CLOCK: return CK_COUNT;
  case SCR_VIDEO: return VI_COUNT;
  case SCR_TURBO: return TI_COUNT;
  case SCR_MAIN: { int n = 0; for (int k = 0; k < MI_COUNT; k++) n += item_visible(m, k); return n; }
  case SCR_PAD: return PAD_ACT_COUNT;
  default: return ACT_COUNT;
  }
}

static int item_at_row(const Menu *m, int row) {
  if (m->scr != SCR_MAIN) return row;
  for (int k = 0, n = 0; k < MI_COUNT; k++) if (item_visible(m, k) && n++ == row) return k;
  return 0;
}

static int row_of_item(const Menu *m, int item) {
  if (m->scr != SCR_MAIN) return item;
  int n = 0;
  for (int k = 0; k < item; k++) n += item_visible(m, k);
  return n;
}

static int cycle(int v, int dir, int count) { return (v + dir + count) % count; }

#if HAS_SLOT2
/* Passa ao cartucho de GBA seguinte (dir = +1) ou anterior (-1), com "Nenhum" na volta. MR_SLOT2 se mudou; sem nenhum cartucho para escolher, só avisa. */
static MenuResult slot2_step(Menu *m, int dir, int lang) {
  if (m->slot2_n <= 0) { snprintf(m->msg, sizeof m->msg, "%s", TR(lang, "No GBA cartridge (.gba) in the folder", "Nenhum cartucho de GBA (.gba) na pasta")); return MR_NONE; }
  m->slot2_cur = cycle(m->slot2_cur + 1, dir, m->slot2_n + 1) - 1;
  return MR_SLOT2;
}
#endif

/* O item aceita esquerda e direita? (o mouse usa isso: clicar na metade esquerda diminui, na direita aumenta) */
static bool adjustable(const Menu *m, int item) {
  switch (m->scr) {
  case SCR_MAIN:
    return item == MI_VOLUME || item == MI_LANG
#if HAS_LINK
           || item == MI_LINK
#endif
#if HAS_SLOT2
           || item == MI_SLOT2 || item == MI_DLRX
#endif
        ;
  case SCR_VIDEO: return item != VI_BACK;
  case SCR_TURBO: return item != TI_BACK;
  case SCR_CLOCK: return item >= CK_MODE && item <= CK_MINUTE;
  default: return false;
  }
}

static MenuResult video_adjust(Menu *m, Settings *s, int dir, const char *cfg_path) {
  switch (m->sel) {
#if HAS_SCREENS
  case VI_LAYOUT: s->layout = cycle(s->layout, dir, LAYOUT_COUNT); break;
  case VI_SWAP: s->swap = !s->swap; break;
#endif
  case VI_SCALE: s->scale = (ScaleMode)cycle(s->scale, dir, SCALE_COUNT); break;
  case VI_FILTER: s->filter = (FilterMode)cycle(s->filter, dir, FILTER_COUNT); break;
#if HAS_HIRES
  case VI_RES: {
    if (m->hires_off) return MR_NONE;
    int i = 0;
    while (i < RESOLUTION_COUNT - 1 && RESOLUTIONS[i] != s->resolution) i++;
    s->resolution = RESOLUTIONS[cycle(i, dir, RESOLUTION_COUNT)];
    break;
  }
  case VI_SMOOTH:
    if (m->hires_off) return MR_NONE;
    s->smooth_edges = !s->smooth_edges;
    break;
#endif
#if HAS_EXTRA
  case VI_EXTRA:
    if (EXTRA_OFF(m)) return MR_NONE;
    s->extra_frame = !s->extra_frame;
    break;
#endif
  case VI_MENU_SIZE: s->menu_size = cycle(s->menu_size, dir, MENU_SIZE_COUNT); break;
  default: return MR_NONE;
  }
  save(s, cfg_path);
  return MR_NONE;
}

static MenuResult turbo_adjust(Menu *m, Settings *s, int dir, const char *cfg_path) {
  switch (m->sel) {
  case TI_SPEED: turbo_speed_step(s, dir); break;
  case TI_MODE: s->turbo_toggle = !s->turbo_toggle; break;
  case TI_AUDIO: s->turbo_audio = cycle(s->turbo_audio, dir, TURBO_AUDIO_COUNT); break;
  default: return MR_NONE;
  }
  save(s, cfg_path);
  return MR_NONE;
}

/* As telas de opções (turbo, tela e imagem) andam do mesmo jeito: setas mudam o valor, Enter avança, o último item e Esc voltam. */
static MenuResult sub_event(Menu *m, Settings *s, Nav n, const char *cfg_path, int count, int back_item, int main_item, MenuResult (*adjust)(Menu *, Settings *, int, const char *)) {
  switch (n) {
  case NAV_UP: m->sel = (m->sel + count - 1) % count; break;
  case NAV_DOWN: m->sel = (m->sel + 1) % count; break;
  case NAV_HOME: m->sel = 0; break;
  case NAV_END: m->sel = count - 1; break;
  case NAV_PGUP: m->sel = m->sel > 0 ? m->sel - 1 : 0; break;
  case NAV_PGDN: m->sel = m->sel < count - 1 ? m->sel + 1 : count - 1; break;
  case NAV_LEFT: return adjust(m, s, -1, cfg_path);
  case NAV_RIGHT: return adjust(m, s, 1, cfg_path);
  case NAV_OK:
    if (m->sel == back_item) to_main(m, main_item);
    else return adjust(m, s, 1, cfg_path);
    break;
  case NAV_BACK: to_main(m, main_item); break;
  default: break;
  }
  return MR_NONE;
}

/* Move a seleção da tela principal para a linha dada (limitada ao que existe). */
static void select_row(Menu *m, int row, int n) {
  m->sel = item_at_row(m, row < 0 ? 0 : row >= n ? n - 1 : row);
}

static MenuResult nav_apply(Menu *m, Settings *s, Nav n, const char *cfg_path, bool pad_connected) {
  m->msg[0] = 0;
  if (m->scr == SCR_CLOCK) return clock_event(m, s, n, cfg_path);
  if (m->scr == SCR_VIDEO) return sub_event(m, s, n, cfg_path, VI_COUNT, VI_BACK, MI_VIDEO, video_adjust);
  if (m->scr == SCR_TURBO) return sub_event(m, s, n, cfg_path, TI_COUNT, TI_BACK, MI_TURBO, turbo_adjust);
  if (m->scr != SCR_MAIN) {
    int page = m->vis_rows > 1 ? m->vis_rows - 1 : 1, count = row_count(m);
    switch (n) {
    case NAV_UP: m->sel = (m->sel + count - 1) % count; break;
    case NAV_DOWN: m->sel = (m->sel + 1) % count; break;
    case NAV_HOME: m->sel = 0; break;
    case NAV_END: m->sel = count - 1; break;
    case NAV_PGUP: m->sel = m->sel - page < 0 ? 0 : m->sel - page; break;
    case NAV_PGDN: m->sel = m->sel + page >= count ? count - 1 : m->sel + page; break;
    case NAV_OK:
      if (m->scr == SCR_PAD && !pad_connected) snprintf(m->msg, sizeof m->msg, "%s", TR(s->lang, "Connect a controller to remap", "Conecte um controle para remapear"));
      else m->capturing = true;
      break;
    case NAV_BACK: to_main(m, m->scr == SCR_KEYS ? MI_KEYS : MI_PAD); break;
    default: break;
    }
    return MR_NONE;
  }

  int rows = row_count(m), page = m->vis_rows > 1 ? m->vis_rows - 1 : 1;
  switch (n) {
  case NAV_UP: m->sel = main_step(m, -1); break;
  case NAV_DOWN: m->sel = main_step(m, 1); break;
  case NAV_HOME: select_row(m, 0, rows); break;
  case NAV_END: select_row(m, rows - 1, rows); break;
  case NAV_PGUP: select_row(m, row_of_item(m, m->sel) - page, rows); break;
  case NAV_PGDN: select_row(m, row_of_item(m, m->sel) + page, rows); break;
  case NAV_LEFT: case NAV_RIGHT: {
    int dir = n == NAV_RIGHT ? 1 : -1;
    if (m->sel == MI_VOLUME) { volume_step(s, dir); m->volume_changed = true; save(s, cfg_path); }
    else if (m->sel == MI_LANG) { s->lang = cycle(s->lang, dir, LANG_COUNT); save(s, cfg_path); }
#if HAS_LINK
    else if (m->sel == MI_LINK) { s->link = !s->link; save(s, cfg_path); return MR_LINK; }
#endif
#if HAS_SLOT2
    else if (m->sel == MI_SLOT2) return slot2_step(m, dir, s->lang);
    else if (m->sel == MI_DLRX) { s->dl_receive = !s->dl_receive; return MR_DLRX; }
#endif
    break;
  }
  case NAV_OK:
    switch (m->sel) {
    case MI_RESUME: return MR_RESUME;
    case MI_TURBO: m->scr = SCR_TURBO; m->sel = 0; m->scroll = 0; break;
    case MI_VIDEO: m->scr = SCR_VIDEO; m->sel = 0; m->scroll = 0; break;
    case MI_LANG: s->lang = cycle(s->lang, 1, LANG_COUNT); save(s, cfg_path); break;
#if HAS_LINK
    case MI_LINK: s->link = !s->link; save(s, cfg_path); return MR_LINK;
#endif
#if HAS_SLOT2
    case MI_SLOT2: return slot2_step(m, 1, s->lang);
    case MI_DLRX: s->dl_receive = !s->dl_receive; return MR_DLRX;
#endif
    case MI_CLOCK:
      if (m->clock_mode == CLOCK_NONE) snprintf(m->msg, sizeof m->msg, "%s", TR(s->lang, "This cartridge has no clock", "Este cartucho n\xc3\xa3o tem rel\xc3\xb3gio"));
      else if (m->clock_mode == CLOCK_ON) clock_enter(m, s);
      break;
    case MI_KEYS: m->scr = SCR_KEYS; m->sel = 0; m->scroll = 0; break;
    case MI_PAD: m->scr = SCR_PAD; m->sel = 0; m->scroll = 0; break;
    case MI_RESET: { Settings k = *s; settings_defaults(s); s->lang = k.lang; s->window = k.window; s->win_w = k.win_w; s->win_h = k.win_h; s->win_state = k.win_state; m->volume_changed = true; save(s, cfg_path); snprintf(m->msg, sizeof m->msg, "%s", TR(s->lang, "Defaults restored", "Padr\xc3\xb5" "es restaurados")); break; } /* o idioma fica: o menu não vira outra língua no meio do aviso; e o tamanho da janela, que se escolhe no launcher e não aqui */
    case MI_RESTART: return MR_RESTART;
    case MI_QUIT: return MR_QUIT;
    default: break;
    }
    break;
  case NAV_BACK: return MR_RESUME;
  default: break;
  }
  return MR_NONE;
}

/* A linha sob o ponto (em pixels do renderizador), ou -1. */
static int row_at(const Menu *m, int x, int y) {
  if (m->hit_h <= 0 || x < m->hit_x || x >= m->hit_x + m->hit_w || y < m->hit_y) return -1;
  int r = (y - m->hit_y) / m->hit_h;
  return r < m->vis_rows && m->scroll + r < m->n_rows ? m->scroll + r : -1;
}

MenuResult menu_event(Menu *m, Settings *s, const SDL_Event *e, const char *cfg_path, bool pad_connected) {
  int pressed = pad_press(e);
  if (m->capturing) return capture_event(m, s, e, pressed, cfg_path);

  if (e->type == SDL_MOUSEMOTION || e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEWHEEL) {
    if (e->type == SDL_MOUSEWHEEL) {
      if (e->wheel.y == 0) return MR_NONE;
      return nav_apply(m, s, e->wheel.y > 0 ? NAV_UP : NAV_DOWN, cfg_path, pad_connected);
    }
    int x = e->type == SDL_MOUSEMOTION ? e->motion.x : e->button.x, y = e->type == SDL_MOUSEMOTION ? e->motion.y : e->button.y;
    x = (int)(x * m->px_x);
    y = (int)(y * m->px_y);
    if (e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_RIGHT) return nav_apply(m, s, NAV_BACK, cfg_path, pad_connected);
    int row = row_at(m, x, y);
    if (row < 0) return MR_NONE;
    m->sel = item_at_row(m, row);
    if (e->type == SDL_MOUSEMOTION || e->button.button != SDL_BUTTON_LEFT) return MR_NONE;
    Nav n = NAV_OK;
    if (adjustable(m, m->sel)) n = x < m->hit_x + m->hit_w / 2 ? NAV_LEFT : NAV_RIGHT; /* metade esquerda diminui, direita aumenta */
    return nav_apply(m, s, n, cfg_path, pad_connected);
  }

  Nav n = to_nav(m, e);
  if (e->type == SDL_CONTROLLERBUTTONDOWN && dpad_nav(e->cbutton.button) != NAV_NONE) { m->held = n; m->held_axis = false; m->held_since = m->held_last = SDL_GetTicks(); }
  else if (e->type == SDL_CONTROLLERBUTTONUP && !m->held_axis && dpad_nav(e->cbutton.button) == (Nav)m->held) m->held = 0;
  else if (e->type == SDL_CONTROLLERAXISMOTION) {
    if (n != NAV_NONE) { m->held = n; m->held_axis = true; m->held_since = m->held_last = SDL_GetTicks(); }
    else if (m->held && m->held_axis && !m->stick[0] && !m->stick[1]) m->held = 0; /* o analógico voltou ao centro (o d-pad segurado não é afetado por ele) */
  }
  if (n == NAV_NONE) return pressed != PAD_NONE && pressed == s->pad[ACT_MENU] ? MR_RESUME : MR_NONE; /* o botão que abre o menu também fecha, de qualquer tela; se for um dos que navegam, navega */
  return nav_apply(m, s, n, cfg_path, pad_connected);
}

MenuResult menu_update(Menu *m, Settings *s, Uint32 now, const char *cfg_path, bool pad_connected) {
  if (!m->held || m->capturing) return MR_NONE;
  if (m->scr == SCR_MAIN && m->sel == MI_LANG && (m->held == NAV_LEFT || m->held == NAV_RIGHT)) return MR_NONE; /* só há duas línguas: segurar o botão ficaria trocando sem parar */
#if HAS_SLOT2
  if (m->scr == SCR_MAIN && (m->sel == MI_SLOT2 || m->sel == MI_DLRX) && (m->held == NAV_LEFT || m->held == NAV_RIGHT)) return MR_NONE; /* cada passo reinicia o jogo: segurar não repete */
#endif
  if (now - m->held_since < REPEAT_DELAY || now - m->held_last < REPEAT_EVERY) return MR_NONE;
  m->held_last = now;
  return nav_apply(m, s, (Nav)m->held, cfg_path, pad_connected);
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

int menu_text_cells(const char *s) { return text_cells(s); }

/* Copia src para dst cabendo em max células; se não couber, corta e termina com "...". */
static void fit_text(char *dst, size_t dn, const char *src, int max) {
  if (max < 0) max = 0;
  if (text_cells(src) <= max) { snprintf(dst, dn, "%s", src); return; }
  int keep = max > 3 ? max - 3 : 0;
  const char *p = src;
  for (int i = 0; i < keep; i++) next_cp(&p);
  size_t n = (size_t)(p - src);
  if (n > dn - 4) n = dn > 4 ? dn - 4 : 0;
  memcpy(dst, src, n);
  snprintf(dst + n, dn - n, "%s", max >= 3 ? "..." : "");
}

void menu_fit_text(char *dst, size_t dn, const char *src, int max_cells) { fit_text(dst, dn, src, max_cells); }

void menu_fit_row(const char *label, const char *value, int usable, char *lo, size_t ln, char *vo, size_t vn) {
  int lc = text_cells(label), vc = text_cells(value);
  if (lc + vc + 2 > usable) { /* não cabe: encurta o nome (até 4 células) e, se ainda não bastar, o valor */
    int lmax = usable - vc - 2 > 4 ? usable - vc - 2 : 4;
    fit_text(lo, ln, label, lmax);
    fit_text(vo, vn, value, usable - text_cells(lo) - 2 > 3 ? usable - text_cells(lo) - 2 : 3);
  } else {
    snprintf(lo, ln, "%s", label);
    snprintf(vo, vn, "%s", value);
  }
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

/* Seta de rolagem: triângulo de 4 sc de altura com a ponta para cima (up) ou para baixo. */
static void arrow(SDL_Renderer *ren, int cx, int y, int sc, bool up, SDL_Color c) {
  SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, 255);
  for (int k = 0; k < 4 * sc; k++) {
    int half = (up ? k : 4 * sc - 1 - k) / 2 + 1;
    SDL_RenderDrawLine(ren, cx - half, y + k, cx + half, y + k);
  }
}

typedef struct { char label[72], value[72]; int item; bool dim; } Row;

/* Os textos do menu têm duas línguas (settings.h): LANG_EN é o padrão e LANG_PT a tradução; TR(lang, inglês, português) escolhe. As listas de valores guardam as duas. */
static const char *const TURBO_AUDIO_LABEL[LANG_COUNT][3] = {{"Pitch changes", "Pitch kept", "Muted"}, {"Tom alterado", "Tom mantido", "Mudo"}};
static const char *const SCALE_LABEL[LANG_COUNT][3] = {{"Fill", "Integer", "Mixed"}, {"Preencher", "Inteira", "Mista"}};
static const char *const FILTER_LABEL[LANG_COUNT][3] = {{"Sharp", "Smooth", "Sharp smooth"}, {"N\xc3\xadtido", "Suave", "N\xc3\xadtido suave"}};
static const char *const MENU_SIZE_LABEL[LANG_COUNT][3] = {{"Small", "Normal", "Large"}, {"Pequeno", "Normal", "Grande"}};
#if HAS_SCREENS
static const char *const LAYOUT_LABEL[LANG_COUNT][3] = {{"Stacked", "Side by side", "Large screen"}, {"Empilhadas", "Lado a lado", "Tela grande"}};
#endif

static void set_value(Row *r, const char *fmt, const char *arg) { snprintf(r->value, sizeof r->value, fmt, arg); }
#if HAS_LINK || HAS_SLOT2
static const char *on_off(int lang, bool on) { return on ? TR(lang, "On", "Ligado") : TR(lang, "Off", "Desligado"); }
#endif

/* Monta as linhas da tela atual: texto do nome e do valor de cada uma. */
static int build_rows(const Menu *m, const Settings *s, Row *rows) {
  const int lang = s->lang;
  int n = row_count(m);
  for (int i = 0; i < n; i++) {
    Row *r = &rows[i];
    memset(r, 0, sizeof *r);
    r->item = item_at_row(m, i);
    int item = r->item;
    if (m->scr == SCR_CLOCK) {
      const char *const C[CK_COUNT] = {TR(lang, "Clock", "Rel\xc3\xb3gio"), TR(lang, "Day", "Dia"), TR(lang, "Month", "M\xc3\xaas"), TR(lang, "Year", "Ano"),
                                       TR(lang, "Hour", "Hora"), TR(lang, "Minute", "Minuto"), TR(lang, "Apply", "Aplicar"), TR(lang, "Back", "Voltar")};
      ClockCfg pc = pc_clock();
      ClockFields live;
      const ClockFields *f = &live;
      if (m->draft_set) f = &m->draft;
      else clock_fields(clock_naive(&pc, (int64_t)time(NULL)), &live);
      const int v[CK_COUNT] = {0, f->day, f->month, f->year, f->hour, f->minute, 0, 0};
      snprintf(r->label, sizeof r->label, "%s", C[i]);
      if (i == CK_MODE) snprintf(r->value, sizeof r->value, "%s", m->draft_set ? TR(lang, "< Specific time >", "< Hor\xc3\xa1rio espec" "\xc3\xad" "fico >") : TR(lang, "< Sync with the PC >", "< Sincronizar com o PC >"));
      else if (i >= CK_DAY && i <= CK_MINUTE) snprintf(r->value, sizeof r->value, m->draft_set ? (i == CK_YEAR ? "< %04d >" : "< %02d >") : (i == CK_YEAR ? "%04d" : "%02d"), v[i]);
      r->dim = !m->draft_set && i >= CK_DAY && i <= CK_MINUTE;
    } else if (m->scr == SCR_TURBO) {
      const char *const T[TI_COUNT] = {[TI_SPEED] = TR(lang, "Speed", "Velocidade"), [TI_MODE] = TR(lang, "Mode", "Modo"), [TI_AUDIO] = TR(lang, "Turbo sound", "Som no turbo"), [TI_BACK] = TR(lang, "Back", "Voltar")};
      snprintf(r->label, sizeof r->label, "%s", T[item]);
      if (item == TI_SPEED) { /* "Máx" não tem tom que faça sentido: fica sem som, e o menu diz isso */
        char t[24];
        turbo_speed_label(s->turbo_speed, t, sizeof t, lang);
        snprintf(r->value, sizeof r->value, s->turbo_speed > 0 ? "< %s >" : (lang == LANG_PT ? "< %s, mudo >" : "< %s, muted >"), t);
      }
      if (item == TI_MODE) snprintf(r->value, sizeof r->value, "%s", s->turbo_toggle ? TR(lang, "< Toggle >", "< Alternar >") : TR(lang, "< Hold >", "< Segurar >"));
      if (item == TI_AUDIO) set_value(r, "< %s >", TURBO_AUDIO_LABEL[lang][s->turbo_audio]);
    } else if (m->scr == SCR_VIDEO) {
      const char *const V[VI_COUNT] = {
#if HAS_SCREENS
          [VI_LAYOUT] = TR(lang, "Screen layout", "Disposi\xc3\xa7\xc3\xa3o das telas"), [VI_SWAP] = TR(lang, "Swap screens", "Trocar as telas"),
#endif
          [VI_SCALE] = TR(lang, "Image size", "Tamanho da imagem"), [VI_FILTER] = TR(lang, "Image filter", "Filtro da imagem"),
#if HAS_HIRES
          [VI_RES] = TR(lang, "3D resolution", "Resolu\xc3\xa7\xc3\xa3o 3D"), [VI_SMOOTH] = TR(lang, "Smooth edges", "Suavizar bordas"),
#endif
#if HAS_EXTRA
          [VI_EXTRA] = TR(lang, "Extra frame", "Quadro extra"),
#endif
          [VI_MENU_SIZE] = TR(lang, "Menu size", "Tamanho do menu"), [VI_BACK] = TR(lang, "Back", "Voltar")};
      snprintf(r->label, sizeof r->label, "%s", V[item]);
      switch (item) {
#if HAS_SCREENS
      case VI_LAYOUT: set_value(r, "< %s >", LAYOUT_LABEL[lang][s->layout]); break;
      case VI_SWAP: set_value(r, "< %s >", s->swap ? TR(lang, "Yes", "Sim") : TR(lang, "No", "N\xc3\xa3o")); break;
#endif
      case VI_SCALE: set_value(r, "< %s >", SCALE_LABEL[lang][s->scale]); break;
      case VI_FILTER: set_value(r, "< %s >", FILTER_LABEL[lang][s->filter]); break;
#if HAS_HIRES
      case VI_RES:
      case VI_SMOOTH:
        if (m->hires_off) snprintf(r->value, sizeof r->value, "%s", TR(lang, "Unavailable", "Indispon\xc3\xadvel"));
        else if (item == VI_SMOOTH) set_value(r, "< %s >", s->smooth_edges ? TR(lang, "Yes", "Sim") : TR(lang, "No", "N\xc3\xa3o"));
        else if (s->resolution == 0) set_value(r, "< %s >", TR(lang, "Automatic", "Autom\xc3\xa1tica"));
        else if (s->resolution == 1) set_value(r, "< %s >", TR(lang, "Original (1x)", "Original (1x)"));
        else snprintf(r->value, sizeof r->value, "< %dx >", s->resolution);
        break;
#endif
#if HAS_EXTRA
      case VI_EXTRA:
        if (EXTRA_OFF(m)) snprintf(r->value, sizeof r->value, "%s", TR(lang, "Unavailable", "Indispon\xc3\xadvel"));
        else set_value(r, "< %s >", s->extra_frame ? TR(lang, "Yes", "Sim") : TR(lang, "No", "N\xc3\xa3o"));
        break;
#endif
      case VI_MENU_SIZE: set_value(r, "< %s >", MENU_SIZE_LABEL[lang][s->menu_size]); break;
      default: break;
      }
    } else if (m->scr == SCR_MAIN) {
      const char *const L[MI_COUNT] = {
          [MI_RESUME] = TR(lang, "Back to the game", "Voltar ao jogo"), [MI_VOLUME] = "Volume", [MI_TURBO] = "Turbo", [MI_VIDEO] = TR(lang, "Screen and image", "Tela e imagem"),
          [MI_LANG] = TR(lang, "Language", "Idioma"), [MI_CLOCK] = TR(lang, "Date and time", "Data e hora"),
#if HAS_LINK
          [MI_LINK] = TR(lang, "Link cable", "Cabo link"),
#endif
#if HAS_SLOT2
          [MI_SLOT2] = TR(lang, "GBA cartridge", "Cartucho de GBA"), [MI_DLRX] = TR(lang, "Send via Pok\xc3\xa9 Transfer", "Enviar pelo Pok\xc3\xa9 Transfer"),
#endif
          [MI_KEYS] = TR(lang, "Remap keyboard", "Remapear teclado"), [MI_PAD] = TR(lang, "Remap controller", "Remapear controle"),
          [MI_RESET] = TR(lang, "Restore defaults", "Restaurar padr\xc3\xb5" "es"), [MI_RESTART] = TR(lang, "Restart the game", "Reiniciar o jogo"), [MI_QUIT] = TR(lang, "Quit the game", "Sair do jogo")};
#if HAS_LINK
      const char *link_text = lang == LANG_PT && m->link_label_pt ? m->link_label_pt : m->link_label; /* o jogo dá o nome do item nas duas línguas (NULL = o padrão) */
      snprintf(r->label, sizeof r->label, "%s", item == MI_LINK && link_text ? link_text : L[item]);
#else
      snprintf(r->label, sizeof r->label, "%s", L[item]);
#endif
      if (item == MI_VOLUME) {
        if (s->volume > 0) snprintf(r->value, sizeof r->value, "< %d%% >", s->volume);
        else snprintf(r->value, sizeof r->value, "%s", TR(lang, "< Muted >", "< Mudo >"));
      }
      if (item == MI_TURBO || item == MI_VIDEO) snprintf(r->value, sizeof r->value, ">");
      if (item == MI_LANG) set_value(r, "< %s >", lang_name(lang));
      if (item == MI_CLOCK) {
        if (m->clock_mode == CLOCK_NONE) { snprintf(r->value, sizeof r->value, "%s", TR(lang, "(no clock)", "(sem rel\xc3\xb3gio)")); r->dim = true; }
        else snprintf(r->value, sizeof r->value, "%s", s->clock.set ? TR(lang, "Specific time", "Hor\xc3\xa1rio espec" "\xc3\xad" "fico") : TR(lang, "Same as the PC", "Igual ao PC"));
      }
#if HAS_LINK
      if (item == MI_LINK) set_value(r, "< %s >", on_off(lang, s->link));
#endif
#if HAS_SLOT2
      if (item == MI_SLOT2) {
        if (m->slot2_cur >= 0 && m->slot2_cur < m->slot2_n) snprintf(r->value, sizeof r->value, "< %s >", m->slot2_names[m->slot2_cur]);
        else snprintf(r->value, sizeof r->value, "%s", TR(lang, "< None >", "< Nenhum >"));
      }
      if (item == MI_DLRX) set_value(r, "< %s >", on_off(lang, s->dl_receive));
#endif
    } else {
      snprintf(r->label, sizeof r->label, "%s", act_label(i, lang));
      if (m->scr == SCR_KEYS) key_label(s->key[i], r->value, sizeof r->value);
      else pad_label(s->pad[i], r->value, sizeof r->value, lang);
    }
  }
  return n;
}

/* O texto da linha `row` da tela atual (nome e valor), na língua de s->lang; false se a linha não existe. Os testes leem o texto por aqui, sem desenhar. */
bool menu_row_text(const Menu *m, const Settings *s, int row, char *label, size_t ln, char *value, size_t vn) {
  Row rows[MAX_ROWS];
  int n = build_rows(m, s, rows);
  if (row < 0 || row >= n) return false;
  snprintf(label, ln, "%s", rows[row].label);
  snprintf(value, vn, "%s", rows[row].value);
  return true;
}

/* O título do painel da tela atual, na língua dada. */
const char *menu_title(const Menu *m, int lang) {
  return m->scr == SCR_MAIN ? TR(lang, "SETTINGS", "CONFIGURA\xc3\x87\xc3\x95" "ES") : m->scr == SCR_CLOCK ? TR(lang, "DATE AND TIME", "DATA E HORA") : m->scr == SCR_VIDEO ? TR(lang, "SCREEN AND IMAGE", "TELA E IMAGEM") : m->scr == SCR_TURBO ? "TURBO" : m->scr == SCR_KEYS ? TR(lang, "REMAP KEYBOARD", "REMAPEAR TECLADO") : TR(lang, "REMAP CONTROLLER", "REMAPEAR CONTROLE");
}

/* Frase que explica o item selecionado, no lugar da mensagem (que vence quando existe); NULL se o item não tem. */
const char *menu_help(const Menu *m, int lang) {
  if (m->scr == SCR_MAIN) {
    switch (m->sel) {
    case MI_RESUME: return app_version(); /* o item selecionado quando o menu abre: a versão fica à vista para quem relata um defeito */
    case MI_TURBO: return TR(lang, "Speed, mode and sound of turbo and slow motion", "Velocidade, modo e som do turbo e da c\xc3\xa2mera lenta");
#if HAS_HIRES
    case MI_VIDEO: return TR(lang, "Layout, 3D, filter and menu size", "Telas, 3D, filtro e tamanho do menu");
#else
    case MI_VIDEO: return TR(lang, "Layout, scale, filter and menu size", "Disposi\xc3\xa7\xc3\xa3o, escala, filtro e tamanho do menu");
#endif
    case MI_LANG: return TR(lang, "Language of this menu", "Idioma deste menu");
    case MI_RESTART: return TR(lang, "Starts the game again; unsaved progress is lost", "Liga o jogo de novo; o que n\xc3\xa3o foi salvo se perde");
#if HAS_SLOT2
    case MI_SLOT2: return TR(lang, "GBA cartridge in slot 2 (Pal Park); restarts the game", "Cartucho de GBA no slot 2 (Pal Park); reinicia o jogo");
    case MI_DLRX: return TR(lang, "Sends Pok\xc3\xa9mon to a gen 5 game (Pok\xc3\xa9 Transfer); restarts the game", "Envia Pok\xc3\xa9mon a um jogo de gera\xc3\xa7\xc3\xa3o 5 (Pok\xc3\xa9 Transfer); reinicia o jogo");
#endif
    default: return NULL;
    }
  }
  if (m->scr == SCR_PAD && m->sel == ACT_MENU) return TR(lang, "Opens and closes this menu, like Esc", "Abre e fecha este menu, como o Esc");
  if (m->scr == SCR_TURBO) {
    switch (m->sel) {
    case TI_SPEED: return TR(lang, "How many times faster the game runs with turbo", "Quantas vezes mais r\xc3\xa1pido o jogo anda com o turbo");
    case TI_MODE: return TR(lang, "Hold: lasts while the button is pressed", "Segurar: vale enquanto o bot\xc3\xa3o est\xc3\xa1 apertado");
    case TI_AUDIO: return TR(lang, "Pitch changes, pitch kept or muted outside normal speed", "Tom alterado, tom mantido ou mudo fora da velocidade normal");
    default: return NULL;
    }
  }
  if (m->scr == SCR_VIDEO) {
    switch (m->sel) {
#if HAS_SCREENS
    case VI_LAYOUT: return TR(lang, "Stacked screens, side by side, or one large and one small", "Telas empilhadas, lado a lado ou uma grande e uma pequena");
    case VI_SWAP: return TR(lang, "Swaps the screens; touch follows the bottom screen", "Troca as telas de lugar; o toque vai junto com a tela de baixo");
#endif
    case VI_SCALE: return TR(lang, "Fill uses the whole window; Integer only exact multiples", "Preencher usa a janela toda; Inteira s\xc3\xb3 m\xc3\xbaltiplos exatos");
    case VI_FILTER: return TR(lang, "How pixels are enlarged in the window", "Como os pixels s\xc3\xa3o ampliados na janela");
#if HAS_HIRES
    case VI_RES:
      if (m->hires_off) return TR(lang, HIRES_OFF_EN, HIRES_OFF_PT);
      return TR(lang, "Automatic follows the window size", "A autom\xc3\xa1tica acompanha a janela");
    case VI_SMOOTH:
      if (m->hires_off) return TR(lang, HIRES_OFF_EN, HIRES_OFF_PT);
      return TR(lang, "Removes the jagged edges of 3D models", "Tira o serrilhado dos modelos 3D");
#endif
#if HAS_EXTRA
    case VI_EXTRA:
#if HAS_HIRES
      if (m->hires_off) return TR(lang, HIRES_OFF_EN, HIRES_OFF_PT);
#endif
      return TR(lang, "One more image between two of the game's, for smoother motion", "Uma imagem a mais entre duas do jogo: movimento mais liso");
#endif
    case VI_MENU_SIZE: return TR(lang, "Size of this menu's letters", "Tamanho das letras deste menu");
    default: return NULL;
    }
  }
  return NULL;
}

void menu_draw(SDL_Renderer *ren, Menu *m, const Settings *s, bool pad_connected, int w, int h) {
  const SDL_Color WHITE = {255, 255, 255, 255}, DIM = {185, 185, 200, 255}, GOLD = {255, 214, 0, 255},
                  CYAN = {120, 220, 255, 255}, ORANGE = {255, 160, 60, 255}, GRAY = {140, 140, 155, 255};
  (void)pad_connected;
  Row rows[MAX_ROWS];
  int n = build_rows(m, s, rows);
  const int lang = s->lang;
  const char *title = menu_title(m, lang);
  const char *clock_note = lang == LANG_PT && m->clock_note_pt ? m->clock_note_pt : m->clock_note; /* a dica da tela de data e hora, dada pelo jogo nas duas línguas */
  const char *h1 = m->capturing ? TR(lang, "Esc cancels", "Esc cancela") : m->scr == SCR_CLOCK ? (clock_note ? clock_note : TR(lang, "Up/Down: move  Left/Right: adjust", "Cima/Baixo: mover  Esq/Dir: ajustar")) : (m->scr == SCR_MAIN || m->scr == SCR_VIDEO || m->scr == SCR_TURBO) ? TR(lang, "Arrows/D-pad: move  Left/Right: adjust", "Setas/D-pad: mover  Esq/Dir: ajustar") : TR(lang, "Enter/A: change the chosen button", "Enter/A: trocar o bot\xc3\xa3o escolhido");
  const char *h2 = m->capturing ? "" : (m->scr == SCR_CLOCK || m->scr == SCR_MAIN || m->scr == SCR_VIDEO || m->scr == SCR_TURBO) ? TR(lang, "Enter/A: choose    Esc/B: back", "Enter/A: escolher    Esc/B: voltar") : TR(lang, "Esc/B: back", "Esc/B: voltar");

  /* largura: a maior linha (nome, folga de 2 células, valor e as margens) decide quantas colunas o painel tem */
  int cols = MIN_COLS;
  for (int i = 0; i < n; i++) {
    int need = text_cells(rows[i].label) + text_cells(rows[i].value) + 6;
    if (need > cols) cols = need;
  }
  if (text_cells(h1) + 4 > cols) cols = text_cells(h1) + 4;
  if (text_cells(h2) + 4 > cols) cols = text_cells(h2) + 4;
  if (text_cells(title) + 4 > cols) cols = text_cells(title) + 4;

  /* escala das letras: o normal é a de sempre (acompanha a janela) limitada ao que cabe; o pequeno é um degrau abaixo e o grande um degrau acima
   * (enquanto couber na largura; se a altura não bastar, a lista rola) */
  int fit = 1, wide = 1, ref = w / (cols * 8 + 8) < h / MENU_REF_H ? w / (cols * 8 + 8) : h / MENU_REF_H;
  for (int k = 1; k <= 8; k++) {
    if ((cols * 8 + 8) * k <= w) wide = k;
    if ((cols * 8 + 8) * k <= w && (n + CHROME_ROWS) * ROW_PX * k <= h) fit = k;
  }
  int base = ref < fit ? ref : fit, up = base + 1 <= wide ? base + 1 : base;
  int sc = s->menu_size == MENU_SIZE_LARGE ? up : s->menu_size == MENU_SIZE_SMALL ? base - 1 : base;
  if (sc < 1) sc = 1;
  const int cw = 8 * sc, row = ROW_PX * sc;
  if (cols * cw > w - 2 * sc) cols = (w - 2 * sc) / cw > 20 ? (w - 2 * sc) / cw : 20; /* janela estreita: o que não couber vira reticências */

  int avail = h / row - CHROME_ROWS;
  if (avail < 3) avail = 3;
  int vis = n <= avail ? n : avail;
  int sr = row_of_item(m, m->sel);
  if (m->scroll > n - vis) m->scroll = n - vis;
  if (m->scroll < 0) m->scroll = 0;
  if (sr < m->scroll) m->scroll = sr;
  if (sr >= m->scroll + vis) m->scroll = sr - vis + 1;
  m->vis_rows = vis;
  m->n_rows = n;
  m->cols = cols;

  /* de cima para baixo: título, 1 linha de respiro, os itens, meia linha, mensagem, 2 dicas, meia linha */
  SDL_Rect panel = {(w - cols * cw) / 2, (h - (vis + CHROME_ROWS) * row) / 2, cols * cw, (vis + CHROME_ROWS) * row};
  if (panel.y < 0) panel.y = 0;
  const int y_title = panel.y + row / 2, y_items = panel.y + 2 * row, y_msg = y_items + vis * row + row / 2;
  m->hit_x = panel.x + cw;
  m->hit_y = y_items;
  m->hit_w = panel.w - 2 * cw;
  m->hit_h = row;

  fill(ren, (SDL_Rect){0, 0, w, h}, 0, 0, 0, 170);
  fill(ren, panel, 14, 14, 32, 248);
  SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
  for (int i = 0; i < 2 * sc; i++) {
    SDL_Rect b = {panel.x + i, panel.y + i, panel.w - 2 * i, panel.h - 2 * i};
    SDL_RenderDrawRect(ren, &b);
  }

  char buf[96];
  fit_text(buf, sizeof buf, title, cols - 4);
  put_text(ren, m->font, panel.x + (cols - text_cells(buf)) / 2 * cw, y_title, sc, buf, GOLD);
  if (m->scroll > 0) arrow(ren, panel.x + panel.w - 2 * cw, y_title + 2 * sc, sc, true, GOLD);
  if (m->scroll + vis < n) arrow(ren, panel.x + panel.w - 2 * cw, y_items + vis * row + sc, sc, false, GOLD);

  const int usable = cols - 4; /* células entre a margem do nome e a do valor */
  for (int i = 0; i < vis; i++) {
    const Row *rw = &rows[m->scroll + i];
    char label[96], value[96];
    menu_fit_row(rw->label, rw->value, usable, label, sizeof label, value, sizeof value);
    bool sel = rw->item == m->sel;
    SDL_Rect r = {panel.x + cw, y_items + i * row, panel.w - 2 * cw, row};
    if (sel) fill(ren, r, 48, 60, 140, 255);
    int ty = r.y + (row - 16 * sc) / 2;
    put_text(ren, m->font, r.x + cw, ty, sc, label, sel ? WHITE : DIM);
    if (sel && m->capturing) {
      const char *p = m->scr == SCR_KEYS ? TR(lang, "Press a key...", "Pressione uma tecla...") : TR(lang, "Press a button...", "Pressione um bot\xc3\xa3o...");
      put_text(ren, m->font, r.x + r.w - (text_cells(p) + 1) * cw, ty, sc, p, ORANGE);
    } else {
      put_text(ren, m->font, r.x + r.w - (text_cells(value) + 1) * cw, ty, sc, value, rw->dim ? GRAY : CYAN);
    }
  }

  const char *note = m->msg[0] ? m->msg : menu_help(m, lang);
  if (note) {
    fit_text(buf, sizeof buf, note, cols - 4);
    put_text(ren, m->font, panel.x + (cols - text_cells(buf)) / 2 * cw, y_msg, sc, buf, m->msg[0] ? ORANGE : GRAY);
  }
  fit_text(buf, sizeof buf, h1, cols - 4);
  put_text(ren, m->font, panel.x + (cols - text_cells(buf)) / 2 * cw, y_msg + row + sc, sc, buf, GRAY);
  fit_text(buf, sizeof buf, h2, cols - 4);
  put_text(ren, m->font, panel.x + (cols - text_cells(buf)) / 2 * cw, y_msg + 2 * row + sc, sc, buf, GRAY);
}

void hud_draw(SDL_Renderer *ren, const Menu *m, const char *text, int w, int h) {
  (void)w;
  int sc = h / MENU_REF_H < 1 ? 1 : h / MENU_REF_H;
  SDL_Rect bg = {4 * sc, 4 * sc, (text_cells(text) + 2) * 8 * sc, 20 * sc};
  fill(ren, bg, 0, 0, 0, 170);
  put_text(ren, m->font, bg.x + 8 * sc, bg.y + 2 * sc, sc, text, (SDL_Color){255, 214, 0, 255});
}

/* Um aviso no meio da tela, por cima do jogo: o texto quebra nas palavras (e onde ele mesmo muda de linha) e embaixo vai o que fazer. */
void notice_draw(SDL_Renderer *ren, const Menu *m, const char *text, const char *hint, int w, int h) {
  enum { COLS = 44, MAX_LINES = 14 };
  char line[MAX_LINES][COLS * 4 + 1];
  int n = 0, k = 0, cells = 0, sp = -1, sp_cells = 0;
  line[0][0] = 0;
  for (const char *p = text; *p && n < MAX_LINES;) {
    int l = 1;
    while ((p[l] & 0xC0) == 0x80) l++;
    if (*p == '\n') { line[n][k] = 0; k = cells = 0; sp = -1; p++; if (++n < MAX_LINES) line[n][0] = 0; continue; }
    if (*p == ' ') { sp = k; sp_cells = cells; }
    if (l <= 4) { memcpy(line[n] + k, p, (size_t)l); k += l; cells++; }
    p += l;
    if (cells < COLS && k + 4 <= COLS * 4) continue;
    line[n][k] = 0;
    if (!*p || *p == ' ' || *p == '\n') { if (*p) p++; k = cells = 0; sp = -1; if (++n < MAX_LINES) line[n][0] = 0; continue; }
    if (++n == MAX_LINES) break;
    if (sp > 0) { /* a palavra que não coube desce inteira */
      size_t rest = (size_t)(k - sp - 1);
      memcpy(line[n], line[n - 1] + sp + 1, rest); line[n][rest] = 0; line[n - 1][sp] = 0;
      k = (int)rest; cells -= sp_cells + 1;
    } else { k = cells = 0; line[n][0] = 0; }
    sp = -1;
  }
  if (n < MAX_LINES) { line[n][k] = 0; if (k) n++; }
  int sc = 1;
  while ((COLS + 4) * 8 * (sc + 1) <= w && (n + 4) * 18 * (sc + 1) <= h && h / MENU_REF_H > sc) sc++;
  SDL_Rect r = {(w - (COLS + 4) * 8 * sc) / 2, (h - (n + 3) * 18 * sc) / 2, (COLS + 4) * 8 * sc, (n + 3) * 18 * sc};
  if (r.x < 0) r.x = 0;
  fill(ren, r, 14, 14, 32, 248);
  SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
  for (int i = 0; i < 2 * sc; i++) { SDL_Rect b = {r.x + i, r.y + i, r.w - 2 * i, r.h - 2 * i}; SDL_RenderDrawRect(ren, &b); }
  for (int i = 0; i < n; i++) put_text(ren, m->font, r.x + (r.w - text_cells(line[i]) * 8 * sc) / 2, r.y + (i * 18 + 12) * sc, sc, line[i], (SDL_Color){255, 255, 255, 255});
  put_text(ren, m->font, r.x + (r.w - text_cells(hint) * 8 * sc) / 2, r.y + r.h - 28 * sc, sc, hint, (SDL_Color){255, 214, 0, 255});
}
