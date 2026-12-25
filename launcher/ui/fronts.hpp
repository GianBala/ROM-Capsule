#pragma once
// O desenho de frente de cada Pokémon na aba Transferir. Quem lê a ROM (e, no X, no Y e em parte do Omega Ruby e do Alpha Sapphire, desenha o modelo 3D) são algumas threads;
// a tela pede o desenho a cada quadro e recebe a textura quando ele fica pronto. Só o que está à vista é desenhado, e o que sai da vista há muito tempo é esquecido.
#include <SDL3/SDL.h>

#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "imgui.h"
#include "transfer.hpp"

class Fronts {
 public:
  explicit Fronts(SDL_Renderer *r) : ren(r) {}
  ~Fronts();
  Fronts(const Fronts &) = delete;

  enum class St { Wait, Ready, None };  // None: este jogo não tem o desenho (a tela usa o ícone)
  struct Tex { ImTextureID id = 0; float w = 0, h = 0; bool late = false; };  // w e h em pixels do monitor; late: ainda não veio e já demora
  // bw x bh: o espaço, em pixels do monitor; even: a mesma ampliação para todos os do jogo, para os tamanhos serem comparáveis entre si (o cartão)
  St get(const std::shared_ptr<TrRom> &rom, const PknMonInfo &m, float bw, float bh, Tex *out, bool even = false);
  void frame();  // uma vez por quadro
  bool busy();   // há desenho a caminho

 private:
  struct Img {
    std::shared_ptr<TrRom> rom;
    PknMonInfo m{};
    int size = 0;
    St st = St::Wait;
    bool taken = false;  // uma thread já pegou
    int seen = 0, w = 0, h = 0, frame = 0;
    uint64_t t0 = 0;
    std::vector<uint8_t> px;
  };
  struct Scaled { SDL_Texture *t = nullptr; int w = 0, h = 0, seen = 0; };
  SDL_Renderer *ren;
  std::mutex mu;
  std::condition_variable cv;
  std::map<std::string, Img> img;
  std::map<std::string, Scaled> tex;
  std::vector<std::thread> th;
  int now = 0;
  bool stop = false;
  void work();
};
