#pragma once
// A interface do launcher (Dear ImGui), a mesma do protótipo aprovado: lista de jogos à esquerda, painel do jogo à direita, ação fixa no rodapé do painel.
// Toda a lógica está em app.cpp; aqui só se desenha e se chamam os métodos do App.
#include <SDL3/SDL.h>

#include <mutex>
#include <string>
#include <vector>

#include "app.hpp"
#include "browser.hpp"
#include "nativedlg.hpp"
#include "textures.hpp"

class View {
 public:
  enum class Dlg { None, Remove, Migrate, About };

  View(App &a, SDL_Window *w, SDL_Renderer *r);
  void frame();  // desenha um quadro (entre o NewFrame e o Render da ImGui)
  void select(int gi);
  void on_drop_begin() { dragging = true; }
  void on_drop_end() { dragging = false; }
  void on_drop(const std::string &path);
  bool animating() const;  // há algo se mexendo (barra, ponto pulsando, aviso): o laço não pode dormir
  void open_dialog(Dlg d) { dlg = d; dlg_open_now = true; }
  void show_licenses(bool on) { about_lic = on; lic_lines.clear(); }  // o "Sobre" com os textos das licenças (o teste e as capturas usam)
  void ask_rom();     // Ctrl+O
  void ask_folder();  // "Procurar…"
  SDL_Surface *window_icon();

  bool force_builtin = false;  // usa sempre o navegador do próprio launcher (testes e capturas)
  Browser br;
  int br_kind = 0;  // 0 ROM, 1 pasta
  int br_game = -1;
  Dlg dlg = Dlg::None;
  bool menu_open_now = false;
  bool scroll_bottom = false;  // só as capturas e os testes: mantém o painel rolado até o fim
  double now = 0;

 private:
  struct Group { int gen; std::vector<int> games; };
  App &app;
  SDL_Window *win;
  SDL_Renderer *ren;
  Textures tex;
  std::vector<Group> groups;
  char query[128] = "";
  bool focus_search = false, scroll_top = false, dragging = false, dlg_open_now = false;
  bool rm_saves = false;
  bool about_lic = false;                  // o "Sobre" mostra os textos das licenças em vez do resumo
  std::vector<std::string> lic_lines;      // o texto das licenças já quebrado na largura da caixa
  float lic_w = 0;
  float about_body_h = 0;                 // a altura do corpo do "Sobre" no quadro anterior
  char rm_text[64] = "";
  float actions_h = 100;
  bool content_scrolls = false;  // o conteúdo do painel tem barra de rolagem (a barra de ação respeita a largura que ela tira)
  // diálogos nativos (a resposta chega de outra thread)
  std::mutex mu;
  struct Pending { bool ready = false, ok = false, error = false; std::string path; } pend;
  bool native_busy = false;
  int native_kind = 0, native_game = -1;
  std::string filter_label, filter_pat;

  static void SDLCALL on_native(void *ud, const char *const *list, int filter);
  void native_done(DlgResult r, const std::string &path);  // a resposta do seletor moderno do Windows (de outra thread)
  void consume_pending();
  void open_builtin(int kind, int gi);
  bool want_dark() const;

  void draw_appbar(float w, float h);
  void draw_list(float w, float h);
  void draw_card(int gi, float cw, float ch);
  void draw_pane(float w, float h);
  void draw_content(Game &g);
  void draw_actions(Game &g);
  void sec_rom(Game &g);
  void sec_path(Game &g);
  void sec_shortcuts(Game &g);
  void sec_connect(Game &g);
  void sec_group(Game &g);
  void draw_footer(float w, float h);
  void draw_modals();
  void draw_toast();
  void handle_keys();
};
