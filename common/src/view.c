#include "view.h"

#include <math.h>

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
    v->vsync_on = (info.flags & SDL_RENDERER_PRESENTVSYNC) != 0;
  }
  if (v->max_tex <= 0) v->max_tex = 2048;
#if SDL_VERSION_ATLEAST(2, 0, 18)
  v->vsync_runtime = true;
#endif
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

bool view_set_vsync(View *v, bool on) {
  if (v->vsync_on == on) return true;
#if SDL_VERSION_ATLEAST(2, 0, 18)
  if (SDL_RenderSetVSync(v->ren, on ? 1 : 0) == 0) { v->vsync_on = on; return true; }
#endif
  return false;
}

SDL_Renderer *view_create_renderer(SDL_Window *win, bool vsync) {
  SDL_Renderer *ren = NULL;
  if (vsync) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
  if (!ren) ren = SDL_CreateRenderer(win, -1, 0); /* sem exigir aceleração: o SDL prefere o acelerado e cai para o de software (VM sem 3D, desktop remoto) */
  return ren;
}

double view_refresh_hz(SDL_Window *win) {
  SDL_DisplayMode m;
  int d = win ? SDL_GetWindowDisplayIndex(win) : 0;
  if (d < 0) d = 0;
  if (SDL_GetCurrentDisplayMode(d, &m) == 0 && m.refresh_rate >= 24 && m.refresh_rate <= 1000) return m.refresh_rate;
  return 60.0;
}
