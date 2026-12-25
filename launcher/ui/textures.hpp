#pragma once
// Os ícones dos jogos como texturas do SDL. Cada PNG de 256 px é reduzido por média de área para o tamanho (em pixels reais do monitor) que a tela pede, em degraus
// de 64, 96, 128, 192 e 256: o filtro bilinear do renderizador sozinho serrilha um ícone de 256 px desenhado em 56.
#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "imgui.h"

std::vector<uint8_t> shrink_rgba(const std::vector<uint8_t> &in, int sw, int sh, int dw, int dh);  // média de área

class Textures {
 public:
  explicit Textures(SDL_Renderer *r) : ren(r) {}
  ~Textures();
  // px = o tamanho em pixels reais em que vai ser desenhado; gray = versão em tons de cinza (jogos "em breve")
  ImTextureID get(const std::string &key, const uint8_t *png, size_t n, float px, bool gray);
  // um desenho pequeno (até 64 x 32), feito uma vez por `make` e ampliado sem suavizar: os ícones dos Pokémon. 0 se `make` disse que não há
  ImTextureID pixels(const std::string &key, int *w, int *h, const std::function<bool(uint8_t *rgba, int *w, int *h)> &make);
  SDL_Surface *surface(const uint8_t *png, size_t n);  // para o ícone da janela (o chamador libera com SDL_DestroySurface)

 private:
  struct Img { int w = 0, h = 0; std::vector<uint8_t> rgba; };
  SDL_Renderer *ren;
  std::map<std::string, Img> src;
  std::map<std::string, SDL_Texture *> tex;
  struct Px { SDL_Texture *t = nullptr; int w = 0, h = 0; };
  std::map<std::string, Px> px;
};
