#pragma once
// O controle no launcher: lê os controles ligados e entrega à View os botões apertados. O que cada um faz está em View::pad_frame e View::handle_pad.
// A leitura é feita aqui, e não pelo backend da ImGui, por três motivos: o launcher solta o controle quando perde o foco (é o jogo que está usando), um botão que já
// vinha apertado de outra janela não vale até ser solto, e parado o laço continua dormindo entre uma leitura e outra.
#include <SDL3/SDL.h>

#include <vector>

class Pad {
 public:
  enum Btn : unsigned { Up = 1, Down = 2, Left = 4, Right = 8, Ok = 16, Back = 32, Third = 64, LB = 128, RB = 256, LT = 512, RT = 1024, Start = 2048, Dirs = 15 };

  Pad() = default;
  ~Pad() { close(); }
  Pad(const Pad &) = delete;

  bool init(bool only_virtual = false);  // sem controle no sistema (ou se a SDL não conseguir), o launcher segue igual; only_virtual: os testes não ouvem o controle de quem está usando o computador
  bool update(bool focus);               // lê agora; focus: a janela do launcher está em uso. Devolve se há algo apertado ou mudado (a tela tem de ser redesenhada)
  bool present() const { return !pads.empty(); }
  unsigned take() { unsigned h = hit; hit = 0; return h; }  // o que foi apertado desde a última vez
  unsigned down = 0;                     // o que está apertado agora (o analógico esquerdo conta como direcional)
  float scroll = 0;                      // o analógico direito, de -1 (para cima) a 1

 private:
  bool on = false, virt = false;
  std::vector<SDL_Gamepad *> pads;
  unsigned hit = 0, held = 0;            // held: já vinha apertado quando a janela ganhou o foco
  bool fresh = true;                     // a próxima leitura é a primeira desde que a janela ganhou o foco
  void close();
};
