#include "view.h"

#include <math.h>
#include <string.h>

#if SDL_VERSION_ATLEAST(2, 0, 12)
#define HAVE_SCALE_MODE 1
static void scale_mode(SDL_Texture *t, SDL_ScaleMode m) { SDL_SetTextureScaleMode(t, m); }
#else
#define HAVE_SCALE_MODE 0
#define scale_mode(t, m) ((void)0)
#endif

void view_init(View *v, SDL_Renderer *ren) {
  *v = (View){0};
  v->ren = ren;
  SDL_RendererInfo info;
  if (SDL_GetRendererInfo(ren, &info) == 0) {
    v->targets = (info.flags & SDL_RENDERER_TARGETTEXTURE) != 0;
    v->max_tex = info.max_texture_width < info.max_texture_height ? info.max_texture_width : info.max_texture_height;
  }
  if (v->max_tex <= 0) v->max_tex = 2048;
}

void view_free(View *v) {
  for (int i = 0; i < 2; i++) if (v->pre[i]) SDL_DestroyTexture(v->pre[i]);
  *v = (View){0};
}

double view_ratio(const SDL_Rect *src, const SDL_Rect *dst) {
  double rx = src->w > 0 ? dst->w / (double)src->w : 1, ry = src->h > 0 ? dst->h / (double)src->h : 1;
  return rx > ry ? rx : ry;
}

int view_prescale(double ratio) {
  if (ratio <= 1.0 + 1e-6) return 0;
  double k = ceil(ratio - 1e-6);
  if (fabs(ratio - k) < 1e-6) return 0; /* razão inteira: o vizinho mais próximo já é exato */
  return (int)k;
}

void view_draw(View *v, int slot, SDL_Texture *tex, const SDL_Rect *src, const SDL_Rect *dst, FilterMode filter) {
  SDL_Renderer *ren = v->ren;
  if (filter == FILTER_SHARP_BILINEAR) {
    int k = view_prescale(view_ratio(src, dst));
    if (k > 0 && v->targets && HAVE_SCALE_MODE && slot >= 0 && slot < 2 && src->w * k <= v->max_tex && src->h * k <= v->max_tex) {
      int pw = src->w * k, ph = src->h * k;
      if (v->pre[slot] && (v->pre_w[slot] != pw || v->pre_h[slot] != ph)) { SDL_DestroyTexture(v->pre[slot]); v->pre[slot] = NULL; }
      if (!v->pre[slot]) {
        v->pre[slot] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, pw, ph);
        v->pre_w[slot] = pw;
        v->pre_h[slot] = ph;
        if (v->pre[slot]) scale_mode(v->pre[slot], SDL_ScaleModeLinear);
      }
      if (v->pre[slot]) {
        scale_mode(tex, SDL_ScaleModeNearest);
        SDL_SetRenderTarget(ren, v->pre[slot]);
        SDL_RenderCopy(ren, tex, src, NULL);
        SDL_SetRenderTarget(ren, NULL);
        SDL_RenderCopy(ren, v->pre[slot], NULL, dst);
        return;
      }
    }
    filter = k > 0 || view_ratio(src, dst) < 1.0 ? FILTER_SMOOTH : FILTER_SHARP; /* sem como ampliar antes: linear (menor que 1x ou sem alvo) ou nítido (inteira) */
  }
  scale_mode(tex, filter == FILTER_SMOOTH ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
  SDL_RenderCopy(ren, tex, src, dst);
}

#ifdef _WIN32
#include <SDL_syswm.h>
#include <windows.h>
#include <dwmapi.h>

static HWND handle(SDL_Window *win) {
  SDL_SysWMinfo info;
  SDL_VERSION(&info.version);
  return win && SDL_GetWindowWMInfo(win, &info) && info.subsystem == SDL_SYSWM_WINDOWS ? info.info.win.window : NULL;
}

/* Uma função da dwmapi.dll, carregada na hora: num Windows sem ela, o jogo abre do mesmo jeito. */
static void *dwm(const char *name) {
  static void *dll;
  if (!dll) dll = SDL_LoadObject("dwmapi.dll");
  return dll ? SDL_LoadFunction(dll, name) : NULL;
}

/* Com os cantos arredondados do Windows 11 a imagem da janela passa pelo compositor da tela, e o G-Sync só age em tela cheia ou maximizada; com cantos retos, em qualquer tamanho (medido em
 * 26/12/2026). O Windows 10 não conhece o atributo e recusa, sem efeito. */
static void square_corners(SDL_Window *win) {
  HRESULT(WINAPI *set)(HWND, DWORD, LPCVOID, DWORD);
  HWND h = handle(win);
  *(void **)&set = dwm("DwmSetWindowAttribute");
  DWORD square = 1; /* DWMWCP_DONOTROUND */
  if (h && set) set(h, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &square, sizeof square);
}
#endif

SDL_Renderer *view_create_renderer(SDL_Window *win) {
#ifdef _WIN32
  /* O Direct3D 9, o primeiro da lista do SDL, entrega a imagem por cópia, e com ela o G-Sync não age (medido em 26/12/2026: o monitor fica em 144 Hz fixos). Sem Direct3D 11, o SDL tenta os outros.
   * A variável de ambiente SDL_RENDER_DRIVER continua valendo mais que isto. */
  SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "direct3d11", SDL_HINT_DEFAULT);
  square_corners(win);
#endif
  SDL_Renderer *ren = SDL_CreateRenderer(win, -1, 0); /* sem exigir aceleração: o SDL prefere o acelerado e cai para o de software (VM sem 3D, desktop remoto) */
  return ren;
}

bool view_vsync(SDL_Window *win, bool on) {
#if defined(_WIN32) && SDL_VERSION_ATLEAST(2, 0, 18)
  SDL_Renderer *ren = win ? SDL_GetRenderer(win) : NULL;
  SDL_RendererInfo info;
  if (!ren || SDL_GetRendererInfo(ren, &info) != 0 || strcmp(info.name, "direct3d11") != 0) return false;
  bool is = (info.flags & SDL_RENDERER_PRESENTVSYNC) != 0;
  return is == on || SDL_RenderSetVSync(ren, on) == 0 ? on : is;
#else
  (void)win; (void)on;
  return false;
#endif
}

#ifdef _WIN32
/* A SDL só diz a taxa inteira, e a que o monitor tinha quando o programa abriu. A do Windows vale para agora. */
static double screen_hz(SDL_Window *win) {
  HWND h = handle(win);
  if (!h) return 0;
  MONITORINFOEXW mon;
  DEVMODEW mode;
  SDL_zero(mon); SDL_zero(mode);
  mon.cbSize = sizeof mon;
  mode.dmSize = sizeof mode;
  if (!GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), (MONITORINFO *)&mon)) return 0;
  return EnumDisplaySettingsW(mon.szDevice, ENUM_CURRENT_SETTINGS, &mode) ? (double)mode.dmDisplayFrequency : 0;
}

/* Quando o monitor começou uma atualização e quanto cada uma dura, segundo quem compõe a tela. */
static bool screen_beat(double *start, double *period) {
  static HRESULT(WINAPI *timing)(HWND, DWM_TIMING_INFO *);
  static bool tried;
  if (!tried) {
    tried = true;
    *(void **)&timing = dwm("DwmGetCompositionTimingInfo");
  }
  DWM_TIMING_INFO t;
  SDL_zero(t);
  t.cbSize = sizeof t;
  if (!timing || timing(NULL, &t) != S_OK || !t.qpcRefreshPeriod || !t.qpcVBlank) return false;
  *start = (double)t.qpcVBlank;
  *period = (double)t.qpcRefreshPeriod;
  return true;
}
#endif

Refresh view_refresh(SDL_Window *win) {
  Refresh r = {60.0, 0};
  double hz = 0;
#ifdef _WIN32
  hz = screen_hz(win);
#endif
  if (hz < 24 || hz > 1000) { /* 0 e 1 no Windows querem dizer "a padrão do aparelho" */
    SDL_DisplayMode m;
    int d = win ? SDL_GetWindowDisplayIndex(win) : 0;
    if (SDL_GetCurrentDisplayMode(d < 0 ? 0 : d, &m) == 0) hz = m.refresh_rate;
  }
  if (hz >= 24 && hz <= 1000) r.hz = hz == 59 ? 60 / 1.001 : hz; /* o Windows corta a fração, e 59 é menos que o jogo faz */
#ifdef _WIN32
  double start, period;
  if (screen_beat(&start, &period)) {
    double real = (double)SDL_GetPerformanceFrequency() / period;
    if (fabs(real - r.hz) < 1.5) { r.hz = real; r.start = start; } /* outra taxa: a janela está num monitor que não é o da composição */
  }
#endif
  return r;
}
