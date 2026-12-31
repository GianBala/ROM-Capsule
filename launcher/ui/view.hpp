#pragma once
// A interface do launcher (Dear ImGui), a mesma do protótipo aprovado: lista de jogos à esquerda, painel do jogo à direita, ação fixa no rodapé do painel.
// Toda a lógica está em app.cpp; aqui só se desenha e se chamam os métodos do App.
#include <SDL3/SDL.h>

#include <array>
#include <mutex>
#include <string>
#include <vector>

#include "app.hpp"
#include "browser.hpp"
#include "nativedlg.hpp"
#include "pad.hpp"
#include "textures.hpp"
#include "fronts.hpp"
#include "transfer.hpp"

class View {
 public:
  enum class Dlg { None, Remove, Migrate, About, Transfer };

  View(App &a, SDL_Window *w, SDL_Renderer *r);
  void frame();  // desenha um quadro (entre o NewFrame e o Render da ImGui)
  void select(int gi);
  void on_drop_begin() { dragging = true; }
  void on_drop_end() { dragging = false; }
  void on_drop(const std::string &path);
  bool animating();  // há algo se mexendo (barra, ponto pulsando, aviso): o laço não pode dormir
  bool drawing() { return fronts.busy(); }  // aba Transferir: há desenho de Pokémon a caminho
  void open_dialog(Dlg d) { dlg = d; dlg_open_now = true; }
  void show_licenses(bool on) { about_lic = on; lic_lines.clear(); }  // o "Sobre" com os textos das licenças (o teste e as capturas usam)
  void ask_rom();     // Ctrl+O
  void ask_folder();  // "Procurar…"
  SDL_Surface *window_icon();

  // as seções que abrem e fecham no painel de um jogo pronto; o estado é por jogo e começa tudo fechado
  enum Sec { SecGroup = 0, SecConnect = 1, SecConfig = 2, SecHow = 3, SecCapsule = 4, SecLan = 5, SecCount = 6 };
  void open_section(int gi, int sec, bool open);
  bool section_open(int gi, int sec) const;

  int tab = 0;      // 0 Jogos, 1 Transferir
  void set_tab(int i);
  Transfer tr;

  Pad pad;
  void pad_frame();                 // antes do NewFrame da ImGui: passa a ela o que é navegação e guarda o resto para handle_pad
  void on_key() { pad_on = false; }  // uma tecla de verdade: a mão está no teclado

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
  Fronts fronts;  // depois de `tr` e de `tex`: as suas threads terminam antes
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
  int scroll_to_sec = -1;  // a seção que acabou de abrir: o painel rola até o título dela
  std::vector<std::array<signed char, SecCount>> sec_state;  // por jogo: 0 fechada, 1 aberta (Sec)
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
  float draw_tabs(float x, float y);     // devolve onde as abas terminam
  void draw_search(float x, float w);
  // a aba Transferir (view_transfer.cpp)
  int drag_k = -1, drag_pos = -1;        // quem está sendo arrastado: o lado (-1 ninguém) e a vaga
  bool drag_done = false;                // soltou neste quadro: não conta também como clique
  int drop_side = -1, drop_pos[2] = {-1, -1};
  double flip_at = -1;                   // quando a seta sob o mouse vira a caixa (arrastando)
  bool flip_seen = false;
  void draw_transfer(float w, float h);
  void tr_side(int k, float x, float y, float w, float h);
  void tr_slot(int k, int pos, ImVec2 a, ImVec2 b);
  void tr_tip(int fs, const PknMonInfo &m, const char *why, ImVec2 a, ImVec2 b);  // o quadro que aparece com o mouse parado num Pokémon; why: por que ele não pode ir
  void egg_icon(ImDrawList *dl, int k, const PknMonInfo &m, ImVec2 center);         // o ícone pequeno da espécie que está no ovo
  void item_icon(ImDrawList *dl, int k, int item, ImVec2 center, float side);     // o desenho do item na ROM, ou uma mochila onde o jogo não tem nenhum
  void tr_middle(float x, float y, float w, float h);
  void tr_modal();
  void sprite(ImDrawList *dl, int k, const PknMonInfo &m, ImVec2 center, float bw, float bh, float alpha, bool even = false);
  void draw_list(float w, float h);
  void draw_card(int gi, float cw, float ch);
  void draw_pane(float w, float h);
  void draw_content(Game &g);
  void draw_actions(Game &g);
  void sec_rom(Game &g);
  void rom_verdict(Game &g);             // o aviso do que se achou na ROM (verificada, com aviso, de outro jogo, danificada...)
  void sec_path(Game &g, bool step);     // onde guardar; step = com o número do passo (jogo ainda sem build) ou como parte da configuração
  void sec_shortcuts(Game &g, bool step);
  void sec_summary(Game &g);             // jogo pronto: a ROM e a pasta dos saves, numa linha cada
  void sec_connect(Game &g);             // jogo de DS de geração 4: o cartucho de GBA (Pal Park) e o Poké Transfer
  void sec_group(Game &g);               // o grupo: 2 a 4 janelas (DS e 3DS) ou 2 (GB, GBC e GBA)
  void sec_lan(Game &g);                 // jogar em rede: só este jogo, com os de outros aparelhos da rede local
  void sec_capsule(Game &g);             // Red a Crystal: este jogo com um da outra geração, pela Time Capsule
  struct RowDims { float W, labw, gapx, chipw, fh, fw; bool wide; };
  RowDims row_dims() const;
  void row_self(const Game &g, const RowDims &d);
  int row_other(const char *fid, int num, const std::string &key, const std::vector<std::pair<std::string, std::string>> &opts, int profile, const std::function<bool(int)> &taken, const RowDims &d, int *pick);
  std::vector<std::pair<std::string, std::string>> game_options(const std::vector<int> &ch) const;
  void grid_hint(int gi, const std::string &outro);
  bool section_head(Game &g, int sec, const char *id, const char *title, const char *summary);
  void sec_config(Game &g);              // jogo pronto: onde guardar, atalhos e a build (recriar, remover)
  int GameField(const char *id, const std::string &cur, const std::vector<std::pair<std::string, std::string>> &opts, float w, bool icons = true);  // a lista de jogos (chave, rótulo) que abre num menu; devolve o índice escolhido ou -1
  void game_icon(ImDrawList *dl, const std::string &key, ImVec2 a, float sz);
  void draw_footer(float w, float h);
  void draw_modals();
  void draw_modal();                       // o diálogo que está aberto
  void draw_toast();
  void handle_keys();
  // o controle
  bool pad_on = false;                     // é ele que está em uso (até o mouse se mexer ou uma tecla ser apertada): os campos de texto saem do caminho e as dicas mudam
  unsigned pad_hit = 0, pad_eat = 0;       // o que foi apertado neste quadro; pad_eat: botões que só trouxeram o contorno de volta e não valem até serem soltos
  float pad_dy = 0, pad_mouse = 0;         // quanto rolar neste quadro; quanto o mouse já andou desde que o controle está em uso
  enum class PadGo { None, Home, Main } pad_go = PadGo::None;  // para onde levar o foco: o começo da tela ou o botão principal do jogo escolhido
  int pad_tries = 0, pad_lost = 0, dlg_lost = 0;  // há quantos quadros o item com o contorno sumiu: na tela, no diálogo aberto
  bool pad_content = false;                // o primeiro item do painel recebe o foco (o jogo ainda não tem o que fazer no botão principal)
  unsigned pad_side = 0, pad_side_id = 0;  // para cima acabou de ser apertado no Sobre, e de que item
  float pad_x = 0, pad_held = 0;           // a coluna em que o contorno sobe e desce; há quanto tempo a direção está apertada
  unsigned pad_x_id = 0;                   // o item para o qual pad_x vale
  int pad_edge = 0;                        // o contorno chegou à primeira (-1) ou à última (1) linha da área: ela rola até o fim, para o título ou o texto em volta aparecer
  int pad_side_n = 0;
  bool nav_tab = false;                    // o foco está numa das abas de cima: é onde a ImGui o deixa ao abrir, sem ninguém ter pedido
  bool nav_list = false;                   // o foco está na lista de jogos
  int nav_card = -1;                       // e em qual deles
  int nav_k = -1, nav_pos = -1;            // a vaga com o foco na aba Transferir
  void handle_pad();
  void pad_goto(PadGo g) { pad_go = g; pad_tries = 0; }
  bool pad_resolve();
  void pad_step(unsigned dir);             // um passo do direcional na aba Jogos
  void pad_scroll(bool here);              // dentro de uma área que rola: o analógico direito move esta
  std::string main_button(const Game &g) const;
};
