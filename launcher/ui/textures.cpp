#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "textures.hpp"

#include <cmath>
#include <cstring>

#include "../third_party/stb/stb_image.h"

Textures::~Textures() {
  for (auto &kv : tex) SDL_DestroyTexture(kv.second);
  for (auto &kv : px) if (kv.second.t) SDL_DestroyTexture(kv.second.t);
}

ImTextureID Textures::pixels(const std::string &key, int *w, int *h, const std::function<bool(uint8_t *, int *, int *)> &make) {
  auto it = px.find(key);
  if (it == px.end()) {
    Px p;
    static uint8_t rgba[64 * 56 * 4];  // PKN_ICON_W x PKN_ICON_H
    if (make(rgba, &p.w, &p.h) && (p.t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, p.w, p.h))) {
      SDL_UpdateTexture(p.t, nullptr, rgba, p.w * 4);
      SDL_SetTextureBlendMode(p.t, SDL_BLENDMODE_BLEND);
      SDL_SetTextureScaleMode(p.t, SDL_SCALEMODE_NEAREST);
    }
    it = px.emplace(key, p).first;
  }
  *w = it->second.w;
  *h = it->second.h;
  return (ImTextureID)(intptr_t)it->second.t;
}

// média de área (com o alfa como peso, para a borda transparente não escurecer o ícone)
std::vector<uint8_t> shrink_rgba(const std::vector<uint8_t> &in, int sw, int sh, int dw, int dh) {
  std::vector<uint8_t> out((size_t)dw * dh * 4);
  double fx = (double)sw / dw, fy = (double)sh / dh;
  for (int y = 0; y < dh; y++)
    for (int x = 0; x < dw; x++) {
      double x0 = x * fx, x1 = (x + 1) * fx, y0 = y * fy, y1 = (y + 1) * fy;
      double r = 0, g = 0, b = 0, a = 0, wsum = 0;
      for (int yy = (int)y0; yy < (int)std::ceil(y1) && yy < sh; yy++) {
        double wy = std::min(y1, yy + 1.0) - std::max(y0, (double)yy);
        for (int xx = (int)x0; xx < (int)std::ceil(x1) && xx < sw; xx++) {
          double w = wy * (std::min(x1, xx + 1.0) - std::max(x0, (double)xx));
          const uint8_t *p = &in[((size_t)yy * sw + xx) * 4];
          double al = p[3] / 255.0;
          r += p[0] * al * w; g += p[1] * al * w; b += p[2] * al * w; a += al * w; wsum += w;
        }
      }
      uint8_t *o = &out[((size_t)y * dw + x) * 4];
      if (a > 1e-6 && wsum > 0) {
        o[0] = (uint8_t)std::lround(r / a); o[1] = (uint8_t)std::lround(g / a); o[2] = (uint8_t)std::lround(b / a);
        o[3] = (uint8_t)std::lround(255.0 * a / wsum);
      } else o[0] = o[1] = o[2] = o[3] = 0;
    }
  return out;
}

SDL_Surface *Textures::surface(const uint8_t *png, size_t n) {
  int w, h, c;
  uint8_t *d = stbi_load_from_memory(png, (int)n, &w, &h, &c, 4);
  if (!d) return nullptr;
  SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
  if (s) for (int y = 0; y < h; y++) memcpy((uint8_t *)s->pixels + (size_t)y * s->pitch, d + (size_t)y * w * 4, (size_t)w * 4);
  stbi_image_free(d);
  return s;
}

ImTextureID Textures::get(const std::string &key, const uint8_t *png, size_t n, float px, bool gray) {
  if (!png) return 0;
  static const int bucket[] = {64, 96, 128, 192, 256};
  int size = 256;
  for (int b : bucket) if (b >= (int)std::ceil(px)) { size = b; break; }
  std::string k = key + "#" + std::to_string(size) + (gray ? "g" : "");
  auto it = tex.find(k);
  if (it != tex.end()) return (ImTextureID)(intptr_t)it->second;
  auto sit = src.find(key);
  if (sit == src.end()) {
    int w, h, c;
    uint8_t *d = stbi_load_from_memory(png, (int)n, &w, &h, &c, 4);
    if (!d) return 0;
    Img im;
    im.w = w; im.h = h;
    im.rgba.assign(d, d + (size_t)w * h * 4);
    stbi_image_free(d);
    sit = src.emplace(key, std::move(im)).first;
  }
  const Img &im = sit->second;
  std::vector<uint8_t> px4 = size == im.w ? im.rgba : shrink_rgba(im.rgba, im.w, im.h, size, size);
  if (gray)
    for (size_t i = 0; i < px4.size(); i += 4) {
      uint8_t l = (uint8_t)std::lround(0.299 * px4[i] + 0.587 * px4[i + 1] + 0.114 * px4[i + 2]);
      px4[i] = px4[i + 1] = px4[i + 2] = l;
    }
  SDL_Texture *t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, size, size);
  if (!t) return 0;
  SDL_UpdateTexture(t, nullptr, px4.data(), size * 4);
  SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
  SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
  tex[k] = t;
  return (ImTextureID)(intptr_t)t;
}
