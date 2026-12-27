#pragma once
// Os componentes visuais do protótipo aprovado, desenhados com a ImDrawList: ícones, botões, caixas de seleção, selos de estado, avisos, barra de progresso.
// Toda medida em pixels do layout passa por S() (escala do monitor); os tamanhos de fonte também.
#include <string>
#include <vector>

#include "imgui.h"
#include "theme.hpp"

struct ImGuiWindow;

enum class Icon { Check, Warn, X, Info, Folder, File, Play, Explore, Sun, Moon, Search, Menu, ChevronRight, ChevronLeft, ChevronDown, Group, Block, Bag, Star };
void draw_icon(ImDrawList *dl, Icon ic, ImVec2 center, float size, ImU32 col, ImU32 bg = 0);

// texto com fonte e tamanho (px do layout) explícitos
float text_w(ImFont *f, float px, const char *t);
float text_h(ImFont *f, float px, const char *t, float wrap);  // altura com quebra de linha em `wrap` (0 = sem quebra)
float text_draw(ImDrawList *dl, ImFont *f, float px, ImVec2 pos, ImU32 col, const char *t, float wrap = 0, float line_gap = 1.5f);  // devolve a altura usada
void hline(ImDrawList *dl, float x0, float x1, float y, ImU32 col);  // linha fina de 1 px do layout, alinhada ao pixel (sem borrar nem engrossar pela metade)
void vline(ImDrawList *dl, float x, float y0, float y1, ImU32 col);
ImVec2 input_pad(float x);  // o respiro interno de um campo de texto da ImGui para ele ter a altura dos botões (38 px) com a fonte de agora
float line_h(float px);  // altura de uma linha do layout (1,5 x o corpo, como o protótipo)

struct BtnOpt {
  bool primary = false, small = false, big = false, disabled = false;
  bool danger = false;  // ação destrutiva: o mesmo botão pequeno, no tom de perigo (Remover…)
  bool has_icon = false;
  Icon icon = Icon::File;
  float min_w = 0;
};
float btn_width(const char *label, const BtnOpt &o = BtnOpt());                 // a largura que o botão vai ter
bool Btn(const char *label, const BtnOpt &o = BtnOpt());                        // true no clique; o ID é o próprio rótulo (use PushID quando se repetir)
bool LinkBtn(const char *label, bool danger = false);                          // texto sublinhado clicável
bool IconBtn(const char *id, Icon ic, const char *tip);                         // quadrado de 36 px com ícone
bool Check(const char *label, bool *v, bool disabled = false);                  // true quando o valor mudou
void Chip(const char *text, int kind);                                          // kind: 0 neutro, 1 ok, 2 aviso, 3 ruim, 4 info
// aviso colorido (kind 1 ok, 2 aviso, 3 ruim, 4 info). `mono` é a linha secundária; `btn` um botão pequeno opcional (devolve true no clique)
bool Callout(int kind, const char *title, const char *body, const char *mono = nullptr, const char *btn = nullptr);
void ProgressBar(float frac, float h = 10);
void SectionTitle(int n, const char *title);
// o título de uma seção que abre e fecha: o mesmo círculo dos passos, com a seta no lugar do número; o `summary` (à direita, cortado com … se não couber) diz o que há dentro
// sem abrir. Devolve true no clique (quem chama inverte o estado). `id` é o nome com que o teste clica.
bool SectionToggle(const char *id, const char *title, const char *summary, bool open);
std::string ellipsize(ImFont *f, float px, const std::string &s, float maxw);  // `s` cortado no fim, com …, para caber em maxw
// as quatro abas pequenas de perfil (1 a 4) de uma janela do grupo: `sel` o escolhido; `off[n-1]` o que não dá (a aba apaga); `saved[n-1]` mostra o ponto de "tem save";
// `tip[n-1]` explica a aba ao passar o mouse. Devolve o perfil clicado (1 a 4) ou 0. Cada aba se chama "<id>:perfil<n>" para o teste.
int ProfileChips(const char *id, int sel, const bool off[4], const bool saved[4], const char *const tip[4]);
void Hint(const char *text, ImU32 col = 0);                                     // texto pequeno e discreto, com quebra de linha
void track(const std::string &name);                                          // registra o retângulo do item anterior (os testes clicam pelo nome)
void track_clear();
std::string focused_name();                                                    // o item com o contorno da navegação ("" se nenhum): só os testes usam
void focus_on(const std::string &name);                                       // o próximo item com este nome recebe o foco da navegação ("*": o primeiro que puder; "": desiste)
bool tracked(const std::string &name, ImVec2 *center);
std::string track_dups();                                                       // os nomes registrados mais de uma vez no quadro (a ImGui reclama de itens com o mesmo ID): vazio se não há
// O que se clica neste quadro, na ordem em que foi desenhado: é a isto que o controle tem de chegar.
struct Live { std::string name; ImGuiID id; ImVec2 a, b; const ImGuiWindow *win; bool visible; };  // visible: o meio dele está na parte à vista da área que rola
const std::vector<Live> &track_live();
std::string track_orphans();                                                   // clicáveis sem nome: o controle e os testes não os veriam
bool Hit(const char *id, ImVec2 size);                                           // o botão invisível dos itens que desenham o próprio contorno (Focused e focus_ring): sem o da ImGui, que sairia como uma segunda linha
void focus_ring(ImDrawList *dl, ImVec2 a, ImVec2 b, float rounding);                 // o contorno de quem tem o foco: na cor do texto, com uma folga, para não se confundir com o vermelho do que está escolhido nem sumir em volta do Jogar
bool Focused();                                                                 // o item anterior tem o foco do teclado e o cursor de navegação está visível
ImU32 kind_color(int kind);                                                     // a cor do texto de cada tipo
ImU32 kind_bg(int kind);
