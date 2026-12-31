#include "lang.hpp"
#include "view.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

#include "embed.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "layout.hpp"
#include "openfolder.hpp"
#include "widgets.hpp"

#include "version.h"  // gerado pelo Makefile (versão e identificação da compilação)

void Gap(float px) { ImGui::Dummy(ImVec2(0, S(px))); }

// texto corrido com quebra de linha, que avança o cursor
void Para(const char *text, float px, ImU32 col, ImFont *f) {
  float W = ImGui::GetContentRegionAvail().x;
  if (!f) f = g_font;
  float h = text_h(f, px, text, W);
  ImVec2 p = ImGui::GetCursorScreenPos();
  ImGui::Dummy(ImVec2(W, h));
  text_draw(ImGui::GetWindowDrawList(), f, px, p, col, text, W);
}

namespace {

// o texto das licenças (embutido) quebrado em linhas que cabem em W; as linhas em branco e o recuo ficam como estão
void wrap_text(const std::string &src, float W, std::vector<std::string> &out) {
  out.clear();
  size_t i = 0;
  while (i <= src.size()) {
    size_t e = src.find('\n', i);
    if (e == std::string::npos) e = src.size();
    std::string line = src.substr(i, e - i);
    i = e + 1;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty()) { out.push_back(line); continue; }
    std::string cur;
    size_t p = 0;
    while (p < line.size()) {
      size_t s = p;
      while (s < line.size() && line[s] == ' ') s++;
      size_t q = line.find(' ', s);
      if (q == std::string::npos) q = line.size();
      std::string word = line.substr(p, q - p);
      if (!cur.empty() && text_w(g_font, 13, (cur + word).c_str()) > W) {
        out.push_back(cur);
        cur = line.substr(s, q - s);
      } else cur += word;
      p = q;
    }
    out.push_back(cur);
  }
}

// "Geração" -> "GERAÇÃO" (ASCII e o bloco Latin-1)
std::string upper(const std::string &s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    unsigned char c = (unsigned char)s[i];
    if (c >= 'a' && c <= 'z') o += (char)(c - 32);
    else if (c == 0xC3 && i + 1 < s.size()) {
      unsigned char d = (unsigned char)s[i + 1];
      o += (char)c;
      o += (char)((d >= 0xA0 && d <= 0xBE && d != 0xB7) ? d - 0x20 : d);
      i++;
    } else o += (char)c;
  }
  return o;
}

// minúsculas e sem acento: a busca por "pokemon" acha "Pokémon"
std::string fold(const std::string &s) {
  static const char U[] = "aaaaaaaceeeeiiiidnooooooxouuuuyts";  // U+00C0..U+00DF
  static const char L[] = "aaaaaaaceeeeiiiidnooooo/ouuuuytty";   // U+00E0..U+00FF (o índice 31 é o ÿ)
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    unsigned char c = (unsigned char)s[i];
    if (c == 0xC3 && i + 1 < s.size()) {
      unsigned char d = (unsigned char)s[++i];
      o += d >= 0xA0 ? L[d - 0xA0] : d >= 0x80 ? U[d - 0x80] : '?';
    } else o += (char)tolower(c);
  }
  return o;
}

const char *sys_name(const char *s) {
  if (!strcmp(s, "gb")) return "Game Boy";
  if (!strcmp(s, "gbc")) return "Game Boy Color";
  if (!strcmp(s, "gba")) return "Game Boy Advance";
  if (!strcmp(s, "nds")) return "Nintendo DS";
  return "Nintendo 3DS";
}
int sys_idx(const char *s) { return !strcmp(s, "gb") ? 0 : !strcmp(s, "gbc") ? 1 : !strcmp(s, "gba") ? 2 : !strcmp(s, "nds") ? 3 : 4; }

// o rótulo de cada geração (o do protótipo; uma geração que não está aqui usa o nome do sistema)
const char *gen_sys(int gen, const char *sys) {
  static const char *T[] = {nullptr, "Game Boy", "Game Boy Color", "Game Boy Advance", "Nintendo DS", "Nintendo DS", "Nintendo 3DS", "Nintendo 3DS"};
  return gen >= 1 && gen <= 7 ? T[gen] : sys_name(sys);
}

void dashed_rect(ImDrawList *dl, ImVec2 a, ImVec2 b, ImU32 col, float th) {
  float dash = S(6), gap = S(4);
  for (float x = a.x; x < b.x; x += dash + gap) {
    float e = std::min(x + dash, b.x);
    dl->AddLine(ImVec2(x, a.y), ImVec2(e, a.y), col, th);
    dl->AddLine(ImVec2(x, b.y), ImVec2(e, b.y), col, th);
  }
  for (float y = a.y; y < b.y; y += dash + gap) {
    float e = std::min(y + dash, b.y);
    dl->AddLine(ImVec2(a.x, y), ImVec2(a.x, e), col, th);
    dl->AddLine(ImVec2(b.x, y), ImVec2(b.x, e), col, th);
  }
}

void sec_line() {
  ImVec2 p = ImGui::GetCursorScreenPos();
  float W = ImGui::GetContentRegionAvail().x;
  hline(ImGui::GetWindowDrawList(), p.x, p.x + W, p.y, theme().line);
  Gap(13);
}

bool is_gbfam(const PknGame *g) { return !strcmp(g->system, "gb") || !strcmp(g->system, "gbc"); }

}  // namespace

// ---------------------------------------------------------------- construção

View::View(App &a, SDL_Window *w, SDL_Renderer *r) : tr(a), app(a), win(w), ren(r), tex(r), fronts(r) {
  sec_state.assign(app.games.size(), std::array<signed char, SecCount>{});
  for (int i = 0; i < (int)app.games.size(); i++) {
    int gen = app.games[(size_t)i].gen;
    if (groups.empty() || groups.back().gen != gen) groups.push_back({gen, {}});
    groups.back().games.push_back(i);
  }
  int s = app.find(app.last_game.c_str());
  if (s < 0) for (int i = 0; i < (int)app.games.size(); i++) if (!app.games[(size_t)i].g->soon) { s = i; break; }
  if (s >= 0) select(s);
}

SDL_Surface *View::window_icon() {
  size_t n;
  const uint8_t *d = app.icon_png("_launcher", &n);
  return d ? tex.surface(d, n) : nullptr;
}

void View::open_section(int gi, int sec, bool open) {
  if (gi >= 0 && gi < (int)sec_state.size() && sec >= 0 && sec < SecCount) sec_state[(size_t)gi][(size_t)sec] = open ? 1 : 0;
}
bool View::section_open(int gi, int sec) const { return gi >= 0 && gi < (int)sec_state.size() && sec >= 0 && sec < SecCount && sec_state[(size_t)gi][(size_t)sec] > 0; }

void View::select(int gi) {
  app.selected = gi;
  scroll_top = true;
  if (gi >= 0) { app.last_game = app.games[(size_t)gi].g->key; app.refresh_pathcheck(app.games[(size_t)gi], app.now, true); }
}

bool View::animating() {
  if (app.opening()) return true;
  if (tab == 1 && (tr.busy() || tr.loading() || drag_k >= 0 || fronts.busy())) return true;
  if (!app.toast_text.empty() || br.open || dragging) return true;
  for (auto &g : app.games) if (g.val || g.job || g.proc || !g.extras.empty()) return true;
  return false;
}

bool View::want_dark() const {
  if (app.theme_pref == 1) return false;
  if (app.theme_pref == 2) return true;
  return SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK;
}

// ---------------------------------------------------------------- diálogos nativos

void SDLCALL View::on_native(void *ud, const char *const *list, int) {
  View *v = static_cast<View *>(ud);
  std::lock_guard<std::mutex> l(v->mu);
  v->native_busy = false;
  v->pend.ready = true;
  v->pend.ok = false;
  v->pend.error = false;
  if (!list) v->pend.error = true;  // o sistema não tem diálogo: cai no navegador do launcher
  else if (*list) { v->pend.ok = true; v->pend.path = *list; }
}

void View::native_done(DlgResult r, const std::string &path) {
  std::lock_guard<std::mutex> l(mu);
  native_busy = false;
  pend.ready = true;
  pend.ok = r == DlgResult::Chosen;
  pend.error = r == DlgResult::Failed;  // sem o seletor do sistema: cai no navegador do launcher
  pend.path = path;
}

void View::consume_pending() {
  Pending p;
  int kind, game;
  {
    std::lock_guard<std::mutex> l(mu);
    if (!pend.ready) return;
    p = pend;
    pend = Pending();
    kind = native_kind;
    game = native_game;
  }
  if (game < 0 || game >= (int)app.games.size()) return;
  if (p.error) { open_builtin(kind, game); return; }
  if (!p.ok) return;
  if (kind == 0) app.pick_rom(game, p.path);
  else { app.set_custom(game, true); app.set_folder(game, p.path); app.commit_folder(game); }
}

void View::open_builtin(int kind, int gi) {
  br_kind = kind;
  br_game = gi;
  const Game &g = app.games[(size_t)gi];
  if (kind == 0) browser_open(br, false, T("Abrir arquivo · ROM de ", "Open file · ROM for ") + std::string(g.g->name), app.last_rom_dir, g.g->rom_ext);
  else browser_open(br, true, T("Escolher pasta dos arquivos de ", "Choose the files folder for ") + std::string(g.g->name), g.folder, "");
}

void View::ask_rom() {
  int gi = app.selected;
  if (gi < 0) return;
  Game &g = app.games[(size_t)gi];
  if (g.g->soon || g.build == Build::Building || g.val) return;
  if (force_builtin) { open_builtin(0, gi); return; }
  if (winnative_available()) {
    {
      std::lock_guard<std::mutex> l(mu);
      if (native_busy) return;
      native_busy = true;
      native_kind = 0;
      native_game = gi;
    }
    void *hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    winnative_open(hwnd, false, std::string(T("Abrir arquivo · ROM de ", "Open file · ROM for ")) + g.g->name, std::string(T("ROM de ", "ROM for ")) + g.g->name, g.g->rom_ext, T("Todos os arquivos", "All files"), app.last_rom_dir,
                   [this](DlgResult r, std::string p) { native_done(r, p); });
    return;
  }
  {
    std::lock_guard<std::mutex> l(mu);
    if (native_busy) return;
    native_busy = true;
    native_kind = 0;
    native_game = gi;
  }
  filter_label = std::string(T("ROM de ", "ROM for ")) + g.g->name;
  filter_pat = g.g->rom_ext;
  static SDL_DialogFileFilter filters[2];
  filters[0] = {filter_label.c_str(), filter_pat.c_str()};
  filters[1] = {T("Todos os arquivos", "All files"), "*"};
  SDL_ShowOpenFileDialog(on_native, this, win, filters, 2, app.last_rom_dir.empty() ? nullptr : app.last_rom_dir.c_str(), false);
}

void View::ask_folder() {
  int gi = app.selected;
  if (gi < 0) return;
  Game &g = app.games[(size_t)gi];
  if (g.g->soon || g.build == Build::Building) return;
  if (force_builtin) { open_builtin(1, gi); return; }
  if (winnative_available()) {
    {
      std::lock_guard<std::mutex> l(mu);
      if (native_busy) return;
      native_busy = true;
      native_kind = 1;
      native_game = gi;
    }
    void *hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    winnative_open(hwnd, true, std::string(T("Escolher pasta dos arquivos de ", "Choose the files folder for ")) + g.g->name, "", "", "", g.folder, [this](DlgResult r, std::string p) { native_done(r, p); });
    return;
  }
  {
    std::lock_guard<std::mutex> l(mu);
    if (native_busy) return;
    native_busy = true;
    native_kind = 1;
    native_game = gi;
  }
  SDL_ShowOpenFolderDialog(on_native, this, win, g.folder.empty() ? nullptr : g.folder.c_str(), false);
}

void View::on_drop(const std::string &path) {
  dragging = false;
  int gi = app.selected;
  if (tab != 0 || gi < 0 || dlg != Dlg::None || br.open) return;
  Game &g = app.games[(size_t)gi];
  if (g.g->soon || g.build == Build::Building) return;
  app.pick_rom(gi, path);
}

// ---------------------------------------------------------------- quadro

void View::frame() {
  ImGuiIO &io = ImGui::GetIO();
  now = app.now;
  bool dark = want_dark();
  if (dark != theme().dark || fabsf(scale() - ImGui::GetStyle().FontScaleDpi) > 0.001f) theme_apply(dark, ImGui::GetStyle().FontScaleDpi);
  consume_pending();
  track_clear();
  const Theme &t = theme();
  float W = io.DisplaySize.x, H = io.DisplaySize.y;
  float bar = S(60), foot = S(42), main_h = H - bar - foot;
  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(io.DisplaySize);
  ImGui::PushStyleColor(ImGuiCol_WindowBg, col4(t.win));
  ImGui::Begin("##raiz", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  draw_appbar(W, bar);
  ImGui::SetCursorPos(ImVec2(0, bar));
  if (tab == 1) draw_transfer(W, H - bar);
  else {
    float lw = std::min(std::max(W * 0.42f, S(548)), S(600));  // largura de sobra para 5 jogos por linha (a maior geração), com o texto de agora
    draw_list(lw, main_h);
    ImGui::SameLine(0, 0);
    draw_pane(W - lw, main_h);
    ImGui::SetCursorPos(ImVec2(0, bar + main_h));
    draw_footer(W, foot);
  }
  ImGui::End();
  ImGui::PopStyleColor();
  draw_modals();
  draw_toast();
  handle_keys();
  handle_pad();
}

void View::draw_search(float x, float w) {
  const Theme &t = theme();
  ImGui::SetCursorPos(ImVec2(x, S(10)));
  ImGui::SetNextItemWidth(w);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, input_pad(34));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, S(1));
  ImGui::PushStyleColor(ImGuiCol_Border, col4(t.line_strong));
  ImGui::PushStyleColor(ImGuiCol_FrameBg, col4(t.panel));
  if (focus_search) { ImGui::SetKeyboardFocusHere(); focus_search = false; }
  ImVec2 ip = ImGui::GetCursorScreenPos();
  ImGui::PushItemFlag(ImGuiItemFlags_NoNav, pad_on);  // digitar é com o teclado: o controle passa por cima
  ImGui::InputTextWithHint("##busca", T("Buscar jogo…", "Search games…"), query, sizeof query);
  ImGui::PopItemFlag();
  track("busca");
  ImGui::PopStyleColor(2);
  ImGui::PopStyleVar(2);
  draw_icon(ImGui::GetWindowDrawList(), Icon::Search, ImVec2(ip.x + S(18), ip.y + S(18)), S(16), t.faint);
}

void View::draw_appbar(float W, float h) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  ImVec2 wp = ImGui::GetWindowPos();
  hline(dl, wp.x, wp.x + W, wp.y + h - S(1), t.line);
  float tx = draw_tabs(S(14), S(10));
  if (tab == 1) {
    const char *sub = T("De um jogo para outro, com os dois fechados", "From one game to another, with both closed");
    dl->AddText(g_font, F(13), ImVec2(wp.x + W - S(14) - S(38) * 2 - S(24) - text_w(g_font, 13, sub), wp.y + S(30) - F(13) * 0.57f), t.faint, sub);
  } else draw_search(tx + S(14), std::min(S(420), W - tx - S(14) * 2 - S(36) * 2 - S(10) * 3));
  ImGui::SetCursorPos(ImVec2(W - S(14) - S(36) * 2 - S(10), S(10)));
  bool dark = theme().dark;
  if (IconBtn("##tema", dark ? Icon::Sun : Icon::Moon, T("Alternar tema claro e escuro", "Switch between light and dark theme"))) {
    app.theme_pref = dark ? 1 : 2;
    app.save_state();
  }
  ImGui::SameLine(0, S(10));
  if (IconBtn("##menu", Icon::Menu, "Menu")) menu_open_now = true;
  if (menu_open_now) { ImGui::OpenPopup("##menu_pop"); menu_open_now = false; }
  ImGui::SetNextWindowPos(ImVec2(wp.x + W - S(14), wp.y + S(52)), ImGuiCond_Appearing, ImVec2(1, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(14), S(12)));
  ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(10));
  ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, S(1));
  ImGui::SetNextWindowSizeConstraints(ImVec2(S(380), 0), ImVec2(S(380), FLT_MAX));
  if (ImGui::BeginPopup("##menu_pop")) {
    bool m = app.minimize_on_play;
    if (Check(T("Minimizar o launcher ao jogar", "Minimize the launcher while playing"), &m)) { app.minimize_on_play = m; app.save_state(); }
    Gap(8);
    if (LinkBtn(T("Abrir a pasta dos arquivos do launcher", "Open the launcher files folder"))) {
      char d[2048];
      if (pkn_path_launcher_config_dir(d, sizeof d) == 0) {
        pkn_mkdir_p(d);
        open_folder(d);
      }
      ImGui::CloseCurrentPopup();
    }
    Gap(10);
    Para(T("Idioma", "Language"), 13, t.muted, g_bold);
    Gap(2);
    bool en = g_lang == Lang::En, pt = g_lang == Lang::Pt;
    if (Check("English", &en)) { set_lang(Lang::En); app.refresh_texts(); app.save_state(); }
    if (Check("Português (Brasil)", &pt)) { set_lang(Lang::Pt); app.refresh_texts(); app.save_state(); }
    Gap(10);
    if (LinkBtn(T("Sobre e ajuda", "About and help"))) { open_dialog(Dlg::About); ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
  }
  ImGui::PopStyleVar(3);
}

// ---------------------------------------------------------------- lista de jogos

void View::draw_card(int gi, float cw, float ch) {
  const Theme &t = theme();
  Game &g = app.games[(size_t)gi];
  ImDrawList *dl = ImGui::GetWindowDrawList();
  ImGuiIO &io = ImGui::GetIO();
  ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + cw, p.y + ch);
  ImGui::PushID(gi);
  bool clicked = Hit("##card", ImVec2(cw, ch));
  track(std::string("card:") + g.g->key);
  ImGui::PopID();
  bool hov = ImGui::IsItemHovered(), sel = app.selected == gi;
  if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  if (sel) {
    dl->AddRectFilled(p, q, t.panel, S(10));
    dl->AddRect(p, q, t.accent, S(10), 0, S(2));
  } else if (hov) dl->AddRectFilled(p, q, t.inset, S(10));
  float isz = S(56);
  ImVec2 ia(p.x + (cw - isz) * 0.5f, p.y + S(8)), ib(ia.x + isz, ia.y + isz);
  size_t pn;
  const uint8_t *png = app.icon_png(g.g->key, &pn);
  ImTextureID id = tex.get(g.g->key, png, pn, isz * io.DisplayFramebufferScale.x, g.g->soon);
  if (id) dl->AddImageRounded(ImTextureRef(id), ia, ib, ImVec2(0, 0), ImVec2(1, 1), g.g->soon ? IM_COL32(255, 255, 255, 128) : IM_COL32_WHITE, S(12));
  else dl->AddRectFilled(ia, ib, t.line, S(12));
  // o nome, em até duas linhas centralizadas
  float wrap = cw - S(6);
  float nominal = 14;  // a palavra mais comprida tem de caber na largura do cartão: se não couber, o nome encolhe só o necessário
  {
    const char *q = g.short_name.c_str();
    while (*q) {
      const char *e = q;
      while (*e && *e != ' ') e++;
      std::string word(q, e);
      float ww = text_w(g_font, nominal, word.c_str());
      if (ww > wrap) nominal = std::max(10.0f, nominal * wrap / ww);
      q = *e ? e + 1 : e;
    }
  }
  float fs = floorf(nominal * kText * scale()), lh = fs * 1.2f;
  const char *s = g.short_name.c_str(), *end = s + strlen(s);
  float ty = ia.y + isz + S(6);
  for (int line = 0; line < 2 && s < end; line++) {
    const char *w = g_font->CalcWordWrapPosition(fs, s, end, wrap);
    if (w <= s) w = s + 1;
    const char *te = w;
    while (te > s && te[-1] == ' ') te--;
    float tw = g_font->CalcTextSizeA(fs, FLT_MAX, 0, s, te).x;
    dl->AddText(g_font, fs, ImVec2(p.x + (cw - tw) * 0.5f, ty + (lh - fs) * 0.5f - fs * 0.05f), g.g->soon ? t.faint : t.fg, s, te);
    ty += lh;
    s = w;
    while (s < end && *s == ' ') s++;
  }
  if (g.g->soon) {
    const char *pill = T("Em breve", "Coming soon");
    // "Coming soon" é bem mais largo que "Em breve" e, no tamanho normal, quase enche o cartão: o selo encostava nos vizinhos e passava da borda do cartão
    // selecionado. Como o nome acima, a fonte encolhe só o necessário para o selo deixar uma folga nas laterais (em português, que já cabe, nada muda).
    float padx = S(7), pfs = F(11), phh = pfs * 1.5f + S(2);  // a altura do selo não muda com a fonte: o resto do cartão fica alinhado
    float tw = g_bold->CalcTextSizeA(pfs, FLT_MAX, 0, pill).x, maxw = cw - S(16);
    if (tw + padx * 2 > maxw) {
      pfs = std::max(floorf(S(9) * kText), floorf(pfs * (maxw - padx * 2) / tw));
      tw = g_bold->CalcTextSizeA(pfs, FLT_MAX, 0, pill).x;
    }
    float pw = tw + padx * 2;
    ImVec2 a(p.x + (cw - pw) * 0.5f, ia.y + isz + S(6) + lh * 2 + S(6)), b(a.x + pw, a.y + phh);
    dl->AddRectFilled(a, b, t.inset, phh * 0.5f);
    dl->AddRect(a, b, t.line, phh * 0.5f, 0, S(1));
    dl->AddText(g_bold, pfs, ImVec2(a.x + padx, a.y + (phh - pfs) * 0.5f - S(0.5f)), t.muted, pill);
  } else {
    ImU32 col;
    switch (g.build) {
      case Build::Ready: col = t.ok; break;
      case Build::Outdated: col = t.warn; break;
      case Build::Building: col = with_alpha(t.accent, 0.35f + 0.65f * (0.5f + 0.5f * cosf((float)now * 6.2832f))); break;
      case Build::Error: col = t.bad; break;
      default: col = t.idle;
    }
    ImVec2 c(q.x - S(11) - S(6), p.y + S(5) + S(6));
    dl->AddCircleFilled(c, S(6), sel ? t.panel : t.win, 20);
    dl->AddCircleFilled(c, S(4), col, 20);
  }
  if (Focused()) { focus_ring(dl, p, q, S(10)); nav_card = gi; }
  if (clicked) {
    select(gi);
    if (pad_on) pad_goto(PadGo::Main);
  }
}

void View::draw_list(float w, float h) {
  const Theme &t = theme();
  ImGui::PushStyleColor(ImGuiCol_ChildBg, col4(t.win));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(14), S(14)));
  ImGui::BeginChild("##lista", ImVec2(w, h), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_None);
  nav_list = ImGui::IsWindowFocused();
  nav_card = -1;
  pad_scroll(nav_list);
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float W = ImGui::GetContentRegionAvail().x, gap = S(6);
  int cols = std::max(1, (int)floorf((W + gap) / (S(96) + gap)));
  float cw = (W - gap * (cols - 1)) / cols;
  std::string q = fold(trim(query));
  bool any = false;
  for (auto &gr : groups) {
    std::vector<int> ks;
    for (int gi : gr.games) {
      const Game &g = app.games[(size_t)gi];
      if (q.empty() || fold(g.g->name).find(q) != std::string::npos || fold(g.short_name).find(q) != std::string::npos) ks.push_back(gi);
    }
    if (ks.empty()) continue;
    any = true;
    const Game &first = app.games[(size_t)gr.games[0]];
    ImVec2 p = ImGui::GetCursorScreenPos();
    float hh = line_h(12);
    ImGui::Dummy(ImVec2(W, hh));
    dl->AddRectFilled(ImVec2(p.x, p.y + hh * 0.5f - S(4.5f)), ImVec2(p.x + S(9), p.y + hh * 0.5f + S(4.5f)), t.sys[sys_idx(first.g->system)], S(2));
    std::string title = gr.gen >= 1 && gr.gen <= 7 ? T("Geração ", "Generation ") + std::to_string(gr.gen) : T("Jogos novos", "New games");
    std::string up = upper(title);
    float x = p.x + S(17), ty = p.y + (hh - F(12)) * 0.5f - S(0.6f);
    dl->AddText(g_bold, F(12), ImVec2(x, ty), t.muted, up.c_str());
    dl->AddText(g_font, F(12), ImVec2(x + text_w(g_bold, 12, up.c_str()) + S(8), ty), t.faint, gen_sys(gr.gen, first.g->system));
    Gap(8);
    bool soon = first.g->soon;
    float lhn = F(14) * 1.2f;
    float ch = S(8) + S(56) + S(6) + lhn * 2 + S(10) + (soon ? S(6) + F(11) * 1.5f + S(2) + S(4) : 0);
    for (size_t i = 0; i < ks.size(); i++) {
      if (i % (size_t)cols) ImGui::SameLine(0, gap);
      draw_card(ks[i], cw, ch);
      if ((i + 1) % (size_t)cols == 0 && i + 1 < ks.size()) Gap(6);
    }
    Gap(6 + 18);
  }
  if (!any) {
    std::string m = T("Nenhum jogo encontrado para “", "No game found for “") + trim(query) + "”.";
    Para(m.c_str(), 14, t.muted);
  }
  if (pad_edge && nav_list) { ImGui::SetScrollY(pad_edge < 0 ? 0 : ImGui::GetScrollMaxY()); pad_edge = 0; }
  ImGui::EndChild();
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
  ImVec2 wp = ImGui::GetWindowPos();
  vline(ImGui::GetWindowDrawList(), wp.x + w - S(1), wp.y + S(60), wp.y + S(60) + h, t.line);
}

// ---------------------------------------------------------------- painel do jogo

void View::draw_pane(float w, float h) {
  const Theme &t = theme();
  ImGui::PushStyleColor(ImGuiCol_ChildBg, col4(t.panel));
  ImGui::BeginChild("##painel", ImVec2(w, h), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  if (app.selected < 0) {
    const char *a = T("Escolha um jogo à esquerda", "Pick a game on the left"), *b = T("Depois é só escolher a ROM, decidir onde guardar os saves e criar a build.", "Then just choose the ROM, decide where to keep the saves and create the build.");
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    float aw = text_w(g_bold, 20, a), bw = std::min(S(34 * 7), w - S(40));
    float bh = text_h(g_font, 14, b, bw);
    float y = p.y + (h - line_h(20) - S(8) - bh) * 0.5f;
    dl->AddText(g_bold, F(20), ImVec2(p.x + (w - aw) * 0.5f, y), t.fg, a);
    text_draw(dl, g_font, 14, ImVec2(p.x + (w - bw) * 0.5f, y + line_h(20) + S(8)), t.muted, b, bw);
    ImGui::EndChild();
    ImGui::PopStyleColor();
    return;
  }
  Game &g = app.games[(size_t)app.selected];
  float ah = std::min(actions_h, h * 0.6f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(26), S(18)));
  ImGui::BeginChild("##conteudo", ImVec2(0, h - ah), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_None);
  pad_scroll(!nav_list);
  if (pad_content) focus_on("*");
  if (scroll_top) { ImGui::SetScrollY(0); scroll_top = false; }
  if (scroll_bottom) ImGui::SetScrollY(ImGui::GetScrollMaxY());
  draw_content(g);
  if (pad_content) { focus_on(""); pad_content = false; }
  Gap(4);
  if (pad_edge && ImGui::IsWindowFocused()) { ImGui::SetScrollY(pad_edge < 0 ? 0 : ImGui::GetScrollMaxY()); pad_edge = 0; }
  content_scrolls = ImGui::GetScrollMaxY() > 0.5f;
  ImGui::EndChild();
  ImGui::PopStyleVar();
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(26), S(16)));
  ImGui::BeginChild("##acoes", ImVec2(w - (content_scrolls ? ImGui::GetStyle().ScrollbarSize : 0.0f), ah), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  hline(ImGui::GetWindowDrawList(), ImGui::GetWindowPos().x, ImGui::GetWindowPos().x + ImGui::GetWindowWidth(), ImGui::GetWindowPos().y, t.line);
  draw_actions(g);
  float used = ImGui::GetCursorPosY() + S(16);
  ImGui::EndChild();
  ImGui::PopStyleVar();
  if (fabsf(used - actions_h) > 0.5f) actions_h = used;
  ImGui::EndChild();
  ImGui::PopStyleColor();
}

void View::draw_content(Game &g) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float W = ImGui::GetContentRegionAvail().x;
  // cabeçalho do jogo
  {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float isz = S(76);
    float chip_h = line_h(12) + S(8);
    float col_h = F(26) * 1.15f + S(2) + line_h(14) + S(8) + chip_h;
    float hh = std::max(isz, col_h);
    ImGui::Dummy(ImVec2(W, hh));
    ImVec2 ia(p.x, p.y + (hh - isz) * 0.5f), ib(ia.x + isz, ia.y + isz);
    dl->AddRectFilled(ImVec2(ia.x, ia.y + S(5)), ImVec2(ib.x, ib.y + S(5)), IM_COL32(0, 0, 0, t.dark ? 90 : 45), S(16));
    size_t pn;
    const uint8_t *png = app.icon_png(g.g->key, &pn);
    ImTextureID id = tex.get(g.g->key, png, pn, isz * ImGui::GetIO().DisplayFramebufferScale.x, g.g->soon);
    if (id) dl->AddImageRounded(ImTextureRef(id), ia, ib, ImVec2(0, 0), ImVec2(1, 1), g.g->soon ? IM_COL32(255, 255, 255, 140) : IM_COL32_WHITE, S(16));
    else dl->AddRectFilled(ia, ib, t.line, S(16));
    float x = p.x + isz + S(18), y = p.y + (hh - col_h) * 0.5f;
    dl->AddText(g_bold, F(26), ImVec2(x, y), t.fg, g.g->name);
    y += F(26) * 1.15f + S(2);
    char sub[160];
    snprintf(sub, sizeof sub, T("%s · Geração %d", "%s · Generation %d"), sys_name(g.g->system), g.gen);
    text_draw(dl, g_font, 14, ImVec2(x, y), t.muted, sub);
    y += line_h(14) + S(8);
    ImGui::SetCursorScreenPos(ImVec2(x, y));
    int kind;
    const char *txt = app.status_chip(g, &kind);
    Chip(txt, kind);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + hh));
    Gap(14);
  }
  if (g.g->soon) {
    Callout(4, T("Em breve", "Coming soon"), T("Este jogo ainda não dá para jogar. O andamento está na documentação do projeto.", "This game is not playable yet. See the project documentation for progress."));
    Gap(6);
  }
  bool veil = g.g->soon || g.build == Build::Building;
  ImVec2 a = ImGui::GetCursorScreenPos();
  if (veil) ImGui::BeginDisabled();
  if (g.build == Build::Ready && !g.g->soon) {
    // jogo pronto: o que importa fica à vista (a ROM e os saves) e o resto abre e fecha, cada um com o resumo do que tem dentro
    sec_summary(g);
    if (app.supports_group(g)) sec_group(g);
    if (app.supports_group(g)) sec_lan(g);
    if (app.supports_capsule(g)) sec_capsule(g);
    if (app.supports_gba_slot(g)) sec_connect(g);
    sec_config(g);
  } else {
    sec_rom(g);
    sec_path(g, true);
    sec_shortcuts(g, true);
    if (app.supports_group(g) && !g.g->soon) {
      sec_line();
      Hint((std::string(app.by_cable(g) ? T("Depois da build: jogar em grupo (2 janelas, pelo cabo link)", "After the build: play in a group (2 windows, over the link cable)") : T("Depois da build: jogar em grupo (2 a 4 janelas)", "After the build: play in a group (2 to 4 windows)")) + (app.supports_gba_slot(g) ? T(", Pal Park e Poké Transfer.", ", Pal Park and Poké Transfer.") : app.supports_capsule(g) ? T(" e Time Capsule.", " and the Time Capsule.") : ".")).c_str());
    }
  }
  if (veil) ImGui::EndDisabled();
  ImVec2 b(a.x + W, ImGui::GetCursorScreenPos().y);
  if (veil) dl->AddRectFilled(a, b, with_alpha(t.panel, g.g->soon ? 0.45f : 0.40f));
}

void View::sec_rom(Game &g) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float W = ImGui::GetContentRegionAvail().x;
  sec_line();
  SectionTitle(1, T("ROM", "ROM"));
  Gap(12);
  bool block = g.g->soon || g.build == Build::Building;
  if (!g.has_rom) {
    char ext[80], msg[200];
    snprintf(ext, sizeof ext, ".%s", g.g->rom_ext);
    snprintf(msg, sizeof msg, T("ou arraste o arquivo. Aceita %s", "or drop the file. Accepts %s"), ext);
    BtnOpt bo;
    bo.has_icon = true;
    bo.icon = Icon::File;
    float bw = btn_width(T("Escolher ROM…", "Choose ROM…"), bo), pad = S(16), gap = S(14);
    float tw = W - pad * 2 - bw - gap;
    bool stack = tw < S(180);
    float th = text_h(g_font, 13, msg, stack ? W - pad * 2 : tw);
    float bh = line_h(14) + S(8) * 2 + S(2);
    float hh = pad * 2 + (stack ? bh + S(10) + th : std::max(bh, th));
    ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + W, p.y + hh);
    ImGui::Dummy(ImVec2(W, hh));
    dl->AddRectFilled(p, q, dragging ? mix(t.inset, t.accent, 0.08f) : t.inset, S(10));
    dashed_rect(dl, p, q, dragging ? t.accent : t.line_strong, S(1.5f));
    ImGui::SetCursorScreenPos(ImVec2(p.x + pad, p.y + pad + (stack ? 0 : (hh - pad * 2 - bh) * 0.5f)));
    if (Btn(T("Escolher ROM…", "Choose ROM…"), bo) && !block) ask_rom();
    if (stack) text_draw(dl, g_font, 13, ImVec2(p.x + pad, p.y + pad + bh + S(10)), t.muted, msg, W - pad * 2);
    else text_draw(dl, g_font, 13, ImVec2(p.x + pad + bw + gap, p.y + pad + (hh - pad * 2 - th) * 0.5f), t.muted, msg, tw);
    ImGui::SetCursorScreenPos(ImVec2(p.x, q.y));
  } else {
    std::string fname = g.rom_path;
    size_t k = fname.find_last_of("/\\");
    std::string dir = k == std::string::npos ? "" : fname.substr(0, k + 1);
    if (k != std::string::npos) fname = fname.substr(k + 1);
    char sz[40];
    uint64_t size = g.rom.size;
    if (!size) pkn_file_size(g.rom_path.c_str(), &size);
    pkn_fmt_bytes(size, sz, sizeof sz);
    std::string sub = dir + " · " + sz;
    BtnOpt bo;
    bo.small = true;
    float bw = btn_width(T("Trocar ROM…", "Change ROM…"), bo), px = S(12), icon = S(22);
    float tw = W - px * 2 - icon - S(12) - bw - S(12);
    float h1 = text_h(g_font, 14, fname.c_str(), tw), h2 = text_h(g_font, 13, sub.c_str(), tw);
    float hh = std::max(h1 + h2, line_h(13) + S(12)) + S(20);
    ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + W, p.y + hh);
    ImGui::Dummy(ImVec2(W, hh));
    dl->AddRectFilled(p, q, t.inset, S(10));
    dl->AddRect(p, q, t.line, S(10), 0, S(1));
    draw_icon(dl, Icon::File, ImVec2(p.x + px + icon * 0.5f, p.y + hh * 0.5f), icon, t.muted);
    float x = p.x + px + icon + S(12), y = p.y + (hh - h1 - h2) * 0.5f;
    text_draw(dl, g_font, 14, ImVec2(x, y), t.fg, fname.c_str(), tw);
    text_draw(dl, g_font, 13, ImVec2(x, y + h1), t.faint, sub.c_str(), tw);
    float bh = line_h(13) + S(5) * 2 + S(2);
    ImGui::SetCursorScreenPos(ImVec2(q.x - px - bw, p.y + (hh - bh) * 0.5f));
    if (Btn(T("Trocar ROM…", "Change ROM…"), bo) && !block) ask_rom();
    ImGui::SetCursorScreenPos(ImVec2(p.x, q.y));
    Gap(10);
    if (g.val) {
      char m[96];
      snprintf(m, sizeof m, T("Conferindo a ROM… %d%%", "Checking the ROM… %d%%"), (int)(g.val->prog * 100));
      ProgressBar(g.val->prog);
      Gap(8);
      Para(m, 13, t.muted);
    } else {
      rom_verdict(g);
    }
  }
  Gap(13);
}

void View::rom_verdict(Game &g) {
  const Theme &t = theme();
  (void)t;
  const PknRomId &r = g.rom;
  const char *title;
  int kind = 3;
  switch (r.verdict) {
    case PKN_ROM_VERIFIED: title = T("ROM verificada", "Verified ROM"); kind = 1; break;
    case PKN_ROM_RECOGNIZED: title = T("ROM reconhecida, com aviso", "Recognized ROM, with a warning"); kind = 2; break;
    case PKN_ROM_OTHER_GAME: title = T("Esta ROM é de outro jogo", "This ROM is for a different game"); break;
    case PKN_ROM_DAMAGED: title = T("ROM incompleta ou danificada", "Incomplete or damaged ROM"); break;
    case PKN_ROM_ARCHIVE: title = T("Arquivo compactado", "Compressed file"); break;
    case PKN_ROM_ENCRYPTED: title = T("Imagem criptografada", "Encrypted image"); break;
    case PKN_ROM_UNREADABLE: title = T("Não foi possível ler o arquivo", "Could not read the file"); break;
    default: title = T("ROM não reconhecida", "Unrecognized ROM");
  }
  char mono[160] = "";
  if (kind != 3 && r.code[0]) snprintf(mono, sizeof mono, "%s %s · SHA-1 %s", is_gbfam(g.g) ? T("Título do cartucho", "Cartridge title") : T("Código", "Code"), r.code, kind == 1 ? T("conferido", "checked") : T("desconhecido", "unknown"));
  const char *go = nullptr;
  char gobuf[120];
  if (r.verdict == PKN_ROM_OTHER_GAME && r.game >= 0 && r.game < (int)app.games.size()) {
    snprintf(gobuf, sizeof gobuf, T("Ir para %s", "Go to %s"), app.games[(size_t)r.game].short_name.c_str());
    go = gobuf;
  }
  if (Callout(kind, title, r.detail, mono, go)) select(r.game);
}

void View::sec_path(Game &g, bool step) {
  const Theme &t = theme();
  if (step) {
    sec_line();
    SectionTitle(2, T("Pasta dos saves", "Saves folder"));
    Gap(12);
  } else {
    Para(T("Pasta dos saves", "Saves folder"), 14, t.fg, g_bold);
    Gap(8);
  }
  bool block = g.g->soon || g.build == Build::Building;
  bool def = !g.custom;
  if (Check(T("Caminho padrão", "Default location"), &def, block)) app.set_custom(g.idx, !def);
  Gap(6);
  bool bad = g.custom && g.pc.blocks;
  float W = ImGui::GetContentRegionAvail().x, gap = S(8);
  BtnOpt b1, b2;
  b1.has_icon = true; b1.icon = Icon::Folder;
  b2.has_icon = true; b2.icon = Icon::Explore;
  bool can_explore = g.built && !bad;
  float w1 = btn_width(T("Procurar…", "Browse…"), b1), w2 = btn_width(T("Explorar arquivos", "Explore files"), b2);
  if (!step) w2 = 0;  // na configuração do jogo pronto o "Explorar arquivos" é o do resumo (o mesmo botão duas vezes seria um ID repetido)
  bool narrow = W < S(480) + w1 + w2;
  float iw = narrow ? W : W - w1 - (step ? w2 + gap : 0) - gap;
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, input_pad(10));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, S(1));
  ImGui::PushStyleColor(ImGuiCol_Border, col4(bad ? t.bad : t.line_strong));
  ImGui::PushStyleColor(ImGuiCol_FrameBg, col4(g.custom ? t.panel : t.inset));
  ImGui::PushStyleColor(ImGuiCol_Text, col4(g.custom ? t.fg : t.muted));
  char buf[1100];
  snprintf(buf, sizeof buf, "%s", (g.custom ? g.folder : g.data_dir).c_str());
  ImGui::SetNextItemWidth(iw);
  if (block) ImGui::BeginDisabled();
  // no caminho padrão o campo só mostra a pasta (somente leitura, sem apagar o texto como num controle desligado)
  ImGui::PushItemFlag(ImGuiItemFlags_NoNav, pad_on);
  if (ImGui::InputTextWithHint("##pasta", T("Escolha uma pasta…", "Choose a folder…"), buf, sizeof buf, g.custom ? 0 : ImGuiInputTextFlags_ReadOnly) && g.custom) app.set_folder(g.idx, buf);
  if (ImGui::IsItemDeactivatedAfterEdit() && g.custom) app.commit_folder(g.idx);  // ao confirmar (Enter ou sair do campo), não a cada tecla
  ImGui::PopItemFlag();
  if (block) ImGui::EndDisabled();
  ImGui::PopStyleColor(3);
  ImGui::PopStyleVar(2);
  if (!narrow) ImGui::SameLine(0, gap);
  else Gap(8);
  b1.disabled = !g.custom || block;
  if (Btn(T("Procurar…", "Browse…"), b1)) ask_folder();
  if (step) {
    ImGui::SameLine(0, gap);
    b2.disabled = !can_explore || block;
    if (Btn(T("Explorar arquivos", "Explore files"), b2)) app.explore(g.idx);
  }
  Gap(8);
  char msg[600];
  int kind = 0;
  char need[40];
  pkn_fmt_bytes(app.need_bytes(g), need, sizeof need);
  if (!g.custom) snprintf(msg, sizeof msg, T("Configurações e saves ficam aqui. O executável ocupa cerca de %s.", "Settings and saves live here. The executable takes about %s."), need);
  else if (g.pc.kind == PKN_PC_OK) {
    char fr[40];
    pkn_fmt_bytes(g.pc.free_bytes, fr, sizeof fr);
    snprintf(msg, sizeof msg, T("Pasta pronta. Espaço livre: %s. Cria “%s” aqui dentro.", "Folder ready. Free space: %s. Creates “%s” inside it."), fr, g.g->name);
  } else {
    snprintf(msg, sizeof msg, "%s", g.pc.msg);
    kind = g.pc.blocks ? 3 : 2;
  }
  if (step || kind != 0) {  // pronto, só o que precisa de atenção (pasta com problema); o resto está no resumo
    Para(msg, 13, kind == 3 ? t.bad : kind == 2 ? t.warn : t.muted);
    Gap(8);
  }
  std::string hint = T("Executável: ", "Executable: ") + app.exe_label(g);
  if (g.custom) hint += T(" · pasta portátil", " · portable folder");
  if (!can_explore && !bad) hint += T(" · Explorar arquivos: depois da build.", " · Explore files: after the build.");
  if (step) Hint(hint.c_str());
  // no caminho padrão o executável fica numa pasta e os saves em outra, então há dois destinos; na pasta escolhida é uma só, e "Explorar arquivos" já a abre
  if (step && g.built && app.game_folder_separate(g.idx)) { Gap(2); if (LinkBtn(T("Abrir a pasta do executável", "Open the executable folder"))) app.open_game_folder(g.idx); }
  Gap(13);
}

void View::sec_shortcuts(Game &g, bool step) {
  if (step) {
    sec_line();
    SectionTitle(3, T("Atalhos", "Shortcuts"));
    Gap(12);
  } else {
    Para(T("Atalhos", "Shortcuts"), 14, theme().fg, g_bold);
    Gap(8);
  }
  bool block = g.g->soon || g.build == Build::Building;
#ifdef _WIN32
  const char *menu_label = T("Atalho no menu Iniciar", "Start menu shortcut");
#else
  const char *menu_label = T("Atalho no menu de aplicativos", "Applications menu shortcut");
#endif
  bool d = g.desk, m = g.menu;
  float W = ImGui::GetContentRegionAvail().x;
  float w1 = S(17 + 9 + 2) + text_w(g_font, 14, T("Atalho na área de trabalho", "Desktop shortcut")), w2 = S(17 + 9 + 2) + text_w(g_font, 14, menu_label);
  if (Check(T("Atalho na área de trabalho", "Desktop shortcut"), &d, block)) app.set_shortcut(g.idx, false, d);
  if (w1 + S(22) + w2 <= W) ImGui::SameLine(0, S(22));
  else Gap(6);
  if (Check(menu_label, &m, block)) app.set_shortcut(g.idx, true, m);
  if (step) {
    Gap(8);
    Hint(T("Abrem no primeiro perfil livre.", "They open in the first free profile."));
  }
  Gap(13);
}

// o ícone de um jogo (o mesmo PNG da lista), arredondado, em `sz` px do layout
void View::game_icon(ImDrawList *dl, const std::string &key, ImVec2 a, float sz) {
  const Theme &t = theme();
  ImVec2 b(a.x + sz, a.y + sz);
  size_t pn = 0;
  const uint8_t *png = app.icon_png(key.c_str(), &pn);
  ImTextureID id = png ? tex.get(key, png, pn, sz * ImGui::GetIO().DisplayFramebufferScale.x, false) : 0;
  if (id) dl->AddImageRounded(ImTextureRef(id), a, b, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, sz * 0.22f);
  else dl->AddRectFilled(a, b, t.line, sz * 0.22f);
}

// um campo que mostra o jogo escolhido (com o ícone) e abre, ao clicar, a lista de opções num menu; opts[0] costuma ser "Nenhum" (chave vazia). Sem icons, as opções não são jogos: só o texto
int View::GameField(const char *id, const std::string &cur, const std::vector<std::pair<std::string, std::string>> &opts, float w, bool icons) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float h = S(38);
  ImGui::PushID(id);
  bool off = opts.size() <= 1 && cur.empty();  // só "Nenhum" para escolher: o campo fica apagado e não abre
  bool clicked = Hit("##campo", ImVec2(w, h)) && !off;
  track(id);
  bool hov = ImGui::IsItemHovered() && !off, foc = Focused();
  float al = off ? 0.55f : 1.0f;
  if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
  std::string label;
  for (const auto &o : opts) if (o.first == cur) label = o.second;
  if (label.empty() && !opts.empty()) label = opts[0].second;
  dl->AddRectFilled(a, b, with_alpha(hov ? t.inset : t.panel, al), S(8));
  dl->AddRect(a, b, with_alpha(t.line_strong, al), S(8), 0, S(1));
  float x = a.x + S(10), cy = (a.y + b.y) * 0.5f;
  if (icons && !cur.empty()) {
    game_icon(dl, cur, ImVec2(x, cy - S(12)), S(24));
    x += S(24) + S(9);
  } else x += S(2);
  std::string shown = ellipsize(cur.empty() ? g_font : g_font, 14, label, b.x - S(36) - x);
  dl->AddText(g_font, F(14), ImVec2(x, cy - F(14) * 0.5f - F(14) * 0.07f), with_alpha(cur.empty() ? t.muted : t.fg, al), shown.c_str());
  draw_icon(dl, Icon::ChevronDown, ImVec2(b.x - S(18), cy), S(14), with_alpha(t.muted, al));
  if (foc) focus_ring(dl, a, b, S(8));
  char pid[160];
  snprintf(pid, sizeof pid, "##lista_%s", id);
  if (clicked) ImGui::OpenPopup(pid);
  int chosen = -1;
  float pw = std::max(w, S(240));
  // a lista cabe sempre na janela: abre para o lado com mais espaço quando embaixo não dá, e rola quando são muitos jogos (a última linha à vista fica pela metade, para mostrar que há mais)
  float need = S(12) + (float)opts.size() * (S(40) + ImGui::GetStyle().ItemSpacing.y), below = ImGui::GetIO().DisplaySize.y - b.y - S(12), above = a.y - S(12);
  bool up = below < std::min(need, S(220)) && above > below;
  float room = up ? above : below, step = S(40) + ImGui::GetStyle().ItemSpacing.y;
  if (need > room) room = std::max(S(100), S(6) + (floorf((room - S(6)) / step - 0.5f) + 0.5f) * step);
  ImGui::SetNextWindowPos(ImVec2(a.x, up ? a.y - S(4) : b.y + S(4)), 0, ImVec2(0, up ? 1.0f : 0.0f));
  ImGui::SetNextWindowSizeConstraints(ImVec2(pw, 0), ImVec2(pw, room));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(6), S(6)));
  ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(10));
  ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, S(1));
  ImGui::PushStyleColor(ImGuiCol_PopupBg, col4(t.panel));
  ImGui::PushStyleColor(ImGuiCol_Border, col4(t.line_strong));
  if (ImGui::BeginPopup(pid)) {
    ImDrawList *pd = ImGui::GetWindowDrawList();
    for (size_t i = 0; i < opts.size(); i++) {
      ImGui::PushID((int)i);
      float rh = S(40), rw = ImGui::GetContentRegionAvail().x;
      bool pick = ImGui::InvisibleButton("##op", ImVec2(rw, rh), ImGuiButtonFlags_EnableNav);
      track(std::string(id) + ":" + (opts[i].first.empty() ? std::string("nenhum") : opts[i].first));
      bool oh = ImGui::IsItemHovered(), is = opts[i].first == cur, of = Focused();
      if (is && ImGui::IsWindowAppearing()) ImGui::SetScrollHereY(0.5f);
      if (oh) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
      ImVec2 ra = ImGui::GetItemRectMin(), rb = ImGui::GetItemRectMax();
      if (oh || is || of) pd->AddRectFilled(ra, rb, is ? mix(t.panel, t.accent, 0.07f) : t.inset, S(7));
      float ox = ra.x + S(8), oy = (ra.y + rb.y) * 0.5f;
      if (icons && !opts[i].first.empty()) {
        game_icon(pd, opts[i].first, ImVec2(ox, oy - S(13)), S(26));
        ox += S(26) + S(10);
      } else ox += S(2);
      pd->AddText(g_font, F(14), ImVec2(ox, oy - F(14) * 0.5f - F(14) * 0.07f), opts[i].first.empty() ? t.muted : t.fg, opts[i].second.c_str());
      if (is) draw_icon(pd, Icon::Check, ImVec2(rb.x - S(18), oy), S(15), t.accent_text);
      if (pick) { chosen = (int)i; ImGui::CloseCurrentPopup(); }
      ImGui::PopID();
    }
    ImGui::EndPopup();
  }
  ImGui::PopStyleColor(2);
  ImGui::PopStyleVar(3);
  ImGui::PopID();
  return chosen;
}

// ---------------------------------------------------------------- o painel de um jogo pronto

// a ROM e a pasta dos saves: o que se confere de relance (o resto da configuração fica na seção "Configuração do jogo")
void View::sec_summary(Game &g) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float W = ImGui::GetContentRegionAvail().x;
  int gi = g.idx;
  std::string fname;
  if (g.has_rom) {
    fname = g.rom_path;
    size_t k = fname.find_last_of("/\\");
    if (k != std::string::npos) fname = fname.substr(k + 1);
  } else fname = T("ROM dentro do executável", "ROM inside the executable");
  std::string saves = g.built && !g.built_saves_dir.empty() ? g.built_saves_dir : g.saves_dir;
  BtnOpt rb, eb;
  rb.small = eb.small = true;
  eb.has_icon = true;
  eb.icon = Icon::Explore;
  const char *rl = T("Trocar ROM…", "Change ROM…"), *el = T("Explorar arquivos", "Explore files");
  float rw = btn_width(rl, rb), ew = btn_width(el, eb);
  float bh = line_h(13) + S(5) * 2 + S(2), rowh = bh + S(18), px = S(12), icon = S(22), labw = S(58);
  ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + W, p.y + rowh * 2);
  ImGui::Dummy(ImVec2(W, rowh * 2));
  dl->AddRectFilled(p, q, t.inset, S(10));
  dl->AddRect(p, q, t.line, S(10), 0, S(1));
  hline(dl, p.x + px, q.x - px, p.y + rowh, t.line);
  for (int r = 0; r < 2; r++) {
    float y0 = p.y + (float)r * rowh, cy = y0 + rowh * 0.5f;
    draw_icon(dl, r == 0 ? Icon::File : Icon::Folder, ImVec2(p.x + px + icon * 0.5f, cy), icon, t.muted);
    float lx = p.x + px + icon + S(10);
    dl->AddText(g_bold, F(13), ImVec2(lx, cy - F(13) * 0.5f - F(13) * 0.07f), t.muted, r == 0 ? "ROM" : "Saves");
    float bw = r == 0 ? rw : ew, bx = q.x - px - bw;
    float vx = lx + labw, avail = bx - S(12) - vx;
    bool aviso = r == 0 && g.has_rom && !g.val && g.rom.verdict != PKN_ROM_VERIFIED;  // ROM aceita com aviso: uma etiqueta, e o texto inteiro ao passar o mouse
    const char *al = T("Com aviso", "Warning");
    float cw = aviso ? S(9 + 7 + 6 + 11) + text_w(g_bold, 13, al) : 0;
    std::string v = ellipsize(g_font, 14, r == 0 ? fname : saves, std::max(S(40), avail - (aviso ? cw + S(10) : 0)));
    dl->AddText(g_font, F(14), ImVec2(vx, cy - F(14) * 0.5f - F(14) * 0.07f), t.fg, v.c_str());
    if (aviso) {
      ImGui::SetCursorScreenPos(ImVec2(vx + text_w(g_font, 14, v.c_str()) + S(10), cy - (line_h(13) + S(8)) * 0.5f));
      Chip(al, 2);
      ImVec2 ca = ImGui::GetItemRectMin(), cb = ImGui::GetItemRectMax();
      ImGui::SetCursorScreenPos(ca);
      Hit("##aviso_rom", ImVec2(cb.x - ca.x, cb.y - ca.y));
      track("aviso:rom");
      if (Focused()) focus_ring(dl, ca, cb, S(12));
      if (ImGui::IsItemHovered()) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetItemTooltip("%s", g.rom.detail); }
    }
    ImGui::SetCursorScreenPos(ImVec2(bx, cy - bh * 0.5f));
    if (r == 0) { if (Btn(rl, rb)) ask_rom(); }
    else if (Btn(el, eb)) app.explore(gi);
  }
  ImGui::SetCursorScreenPos(ImVec2(p.x, q.y));
  ImGui::Dummy(ImVec2(W, 0));
  Gap(10);
}

// o resumo do grupo: "Platinum 2 · HeartGold 1 · Platinum 3" (jogo e perfil de cada janela)
static std::string group_summary(App &app, const Game &g) {
  if (app.group_count(g) == 1) return T("Nenhuma janela extra", "No extra windows");
  std::string s = g.short_name + " " + std::to_string(g.profile);
  for (int k = 0; k < app.group_slots(g); k++) {
    int bi = g.grupo[k].key.empty() ? -1 : app.find(g.grupo[k].key.c_str());
    if (bi < 0 || !app.games[(size_t)bi].built) continue;
    s += " · " + app.games[(size_t)bi].short_name + " " + std::to_string(app.group_profile(g, k));
  }
  return s;
}

// as medidas de uma linha "Janela N | jogo | perfis"
View::RowDims View::row_dims() const {
  RowDims d;
  d.W = ImGui::GetContentRegionAvail().x;
  d.labw = std::max(S(70), text_w(g_bold, 14, T("Janela 4", "Window 4")) + S(12));  // o rótulo "Window 4" é mais largo que "Janela 4": a largura segue o texto do idioma
  d.gapx = S(10);
  d.chipw = S(4 * 46 + 3 * 6);
  d.wide = d.W >= d.labw + S(180) + d.gapx + d.chipw + d.gapx;
  d.fh = S(38);
  d.fw = d.wide ? d.W - d.labw - d.gapx - d.chipw - d.gapx : d.W - d.labw;
  return d;
}

static void row_label(ImVec2 p, float fh, int num, ImU32 col) {
  char lab[40];
  snprintf(lab, sizeof lab, T("Janela %d", "Window %d"), num);
  ImGui::GetWindowDrawList()->AddText(g_bold, F(14), ImVec2(p.x, p.y + (fh - F(14)) * 0.5f - F(14) * 0.07f), col, lab);
}

// a janela 1: este jogo, no perfil que se escolhe nas abas de baixo
void View::row_self(const Game &g, const RowDims &d) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  ImVec2 p = ImGui::GetCursorScreenPos();
  row_label(p, d.fh, 1, t.muted);
  ImGui::SetCursorScreenPos(ImVec2(p.x + d.labw, p.y));
  ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + d.fw, a.y + d.fh);
  ImGui::Dummy(ImVec2(d.fw, d.fh));
  dl->AddRectFilled(a, b, t.inset, S(8));
  dl->AddRect(a, b, t.line, S(8), 0, S(1));
  game_icon(dl, g.g->key, ImVec2(a.x + S(10), a.y + (d.fh - S(24)) * 0.5f), S(24));
  std::string nm = ellipsize(g_font, 14, g.short_name, d.fw - S(10 + 24 + 9 + 10));
  dl->AddText(g_font, F(14), ImVec2(a.x + S(10 + 24 + 9), a.y + (d.fh - F(14)) * 0.5f - F(14) * 0.07f), t.fg, nm.c_str());
  char pr[80];
  snprintf(pr, sizeof pr, T("Perfil %d", "Profile %d"), g.profile);
  float cx = d.wide ? b.x + d.gapx : a.x;
  float cy = d.wide ? a.y : b.y + S(6);
  if (!d.wide) { ImGui::SetCursorScreenPos(ImVec2(a.x, cy)); ImGui::Dummy(ImVec2(d.W - d.labw, line_h(13))); }
  dl->AddText(g_font, F(13), ImVec2(cx, cy + (d.wide ? (d.fh - F(13)) * 0.5f : 0)), t.muted, pr);
  ImGui::SetCursorScreenPos(ImVec2(p.x, d.wide ? p.y + d.fh : cy + line_h(13)));
  ImGui::Dummy(ImVec2(0, 0));
  Gap(10);
}

// uma das outras janelas: a lista de jogos e, com um escolhido, as abas de perfil dele. pick recebe o índice escolhido agora na lista (-1 = nenhum) e o retorno é a aba clicada (0 = nenhuma)
int View::row_other(const char *fid, int num, const std::string &key, const std::vector<std::pair<std::string, std::string>> &opts, int profile, const std::function<bool(int)> &taken, const RowDims &d, int *pick) {
  ImVec2 p = ImGui::GetCursorScreenPos();
  row_label(p, d.fh, num, theme().fg);
  ImGui::SetCursorScreenPos(ImVec2(p.x + d.labw, p.y));
  *pick = GameField(fid, key, opts, d.fw);
  int bi = key.empty() ? -1 : app.find(key.c_str()), hit = 0;
  if (bi >= 0) {
    Game &b = app.games[(size_t)bi];
    bool off[4], saved[4];
    static char tipb[4][96];
    const char *tip[4];
    for (int n = 1; n <= 4; n++) {
      bool tk = taken(n), opn = b.prof[n - 1].open;
      off[n - 1] = tk || opn;
      saved[n - 1] = b.prof[n - 1].exists;
      snprintf(tipb[n - 1], sizeof tipb[0], "%s", tk ? T("Já está em outra janela do grupo", "Already in another window of the group") : opn ? T("Aberto agora em outra janela", "Open now in another window") : b.prof[n - 1].exists ? T("Perfil com save", "Profile with a save") : T("Perfil vazio: começa um jogo novo", "Empty profile: starts a new game"));
      tip[n - 1] = tipb[n - 1];
    }
    float cy;
    if (d.wide) { ImGui::SetCursorScreenPos(ImVec2(p.x + d.W - d.chipw, p.y + (d.fh - S(36)) * 0.5f)); cy = p.y + d.fh; }
    else { ImGui::SetCursorScreenPos(ImVec2(p.x + d.labw, p.y + d.fh + S(6))); cy = p.y + d.fh + S(6) + S(36); }
    hit = ProfileChips(fid, profile, off, saved, tip);
    ImGui::SetCursorScreenPos(ImVec2(p.x, cy));
  } else ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + d.fh));
  ImGui::Dummy(ImVec2(0, 0));
  Gap(10);
  return hit;
}

std::vector<std::pair<std::string, std::string>> View::game_options(const std::vector<int> &ch) const {
  std::vector<std::pair<std::string, std::string>> opts{{std::string(), T("Nenhum", "None")}};
  for (int c : ch) opts.push_back({app.games[(size_t)c].g->key, app.games[(size_t)c].short_name});
  return opts;
}

// um par pelo cabo com uma build de antes de as janelas abrirem lado a lado
void View::grid_hint(int gi, const std::string &outro) {
  std::string s = app.cable_grid_note(gi, outro);
  if (s.empty()) return;
  Gap(4);
  Hint(s.c_str(), theme().warn);
}

// o título de uma seção que abre e fecha, com a linha acima; true = aberta (desenhar o que tem dentro)
bool View::section_head(Game &g, int sec, const char *id, const char *title, const char *summary) {
  float x = ImGui::GetCursorScreenPos().x;
  hline(ImGui::GetWindowDrawList(), x, x + ImGui::GetContentRegionAvail().x, ImGui::GetCursorScreenPos().y, theme().line);
  Gap(6);
  bool open = section_open(g.idx, sec);
  float y0 = ImGui::GetCursorPosY();
  if (SectionToggle(id, title, summary, open)) { open_section(g.idx, sec, !open); open = !open; if (open) scroll_to_sec = sec; }
  if (scroll_to_sec == sec) { ImGui::SetScrollY(std::max(0.0f, y0 - S(12))); scroll_to_sec = -1; }
  if (open) Gap(8);
  return open;
}

// o grupo de 2 a 4 janelas (2 nos jogos de cabo link): a janela 1 é este jogo no perfil escolhido embaixo; cada uma das outras (até 3) é um jogo da mesma geração (pode ser este mesmo) e o perfil dele
void View::sec_group(Game &g) {
  int gi = g.idx;
  std::string sum = group_summary(app, g);
  if (!section_head(g, SecGroup, "sec:grupo", T("Jogar em grupo", "Play in a group"), sum.c_str())) return;
  const RowDims d = row_dims();
  const auto opts = game_options(app.group_choices(g));
  row_self(g, d);
  for (int k = 0; k < app.group_slots(g); k++) {
    char fid[40];
    snprintf(fid, sizeof fid, "grupo:janela%d", k + 2);
    int pick = -1;
    const std::string key = g.grupo[k].key;
    int hit = row_other(fid, k + 2, key, opts, app.group_profile(g, k), [&](int n) { return app.group_profile_taken(g, k, key, n); }, d, &pick);
    if (hit) app.set_group_profile(gi, k, hit);
    if (pick >= 0) app.set_group_game(gi, k, opts[(size_t)pick].first);
  }
  int kind = 0;
  std::string note = app.group_note(g, &kind);
  Hint(note.c_str(), kind ? kind_color(kind) : 0);
  if (app.by_cable(g)) grid_hint(gi, g.grupo[0].key);
  Gap(8);
  BtnOpt pb;
  pb.small = true;
  pb.has_icon = true;
  pb.icon = Icon::Group;
  pb.disabled = g.build != Build::Ready || app.group_count(g) < 2 || app.group_conflict(g) || app.opening();
  if (Btn(T("Jogar em grupo", "Play in a group"), pb)) app.play_group(gi, g.profile);
  Gap(10);
}

// jogar em rede: abre só este jogo, que acha sozinho os de outros aparelhos da mesma rede; cada pessoa faz o mesmo no seu, com o próprio jogo
void View::sec_lan(Game &g) {
  const Theme &t = theme();
  int gi = g.idx;
  const bool cabo = app.by_cable(g);
  const char *sum = cabo ? T("2 aparelhos na mesma rede", "2 devices on the same network") : T("até 4 aparelhos na mesma rede", "up to 4 devices on the same network");
  if (!section_head(g, SecLan, "sec:rede", T("Jogar em rede", "Play over the network"), sum)) return;
  Para(cabo ? T("Cada pessoa abre o próprio jogo por aqui, no próprio aparelho. Os dois se acham sozinhos: depois é só falar com a atendente do cabo, como nos portáteis.",
                "Each person opens their own game here, on their own device. The two find each other: then just talk to the cable attendant, as on the handhelds.")
            : T("Cada pessoa abre o próprio jogo por aqui, no próprio aparelho. Eles se acham sozinhos: depois é só usar as conexões do jogo, como nos portáteis.",
                "Each person opens their own game here, on their own device. They find each other: then just use the connections in the game, as on the handhelds."), 13, t.muted);
  Gap(2);
  Para((std::string(T("Conecta com: ", "Connects with: ")) + app.lan_partners(g) + ".").c_str(), 13, t.muted);
  Gap(2);
#ifdef _WIN32
  Para(T("Na primeira vez, o Windows pode perguntar se o jogo pode usar a rede: permita nas redes privadas.", "The first time, Windows may ask whether the game can use the network: allow it on private networks."), 13, t.muted);
#else
  Para(T("Se os jogos não se acharem, veja se o firewall deixa passar a rede local.", "If the games do not find each other, check that the firewall allows the local network."), 13, t.muted);
#endif
  if (!app.knows_lan(g)) {
    Gap(4);
    Hint(T("Recrie a build na Configuração do jogo para jogar em rede (os saves ficam).", "Rebuild it under Game settings to play over the network (your saves are kept)."), kind_color(2));
  }
  Gap(8);
  BtnOpt pb;
  pb.small = true;
  pb.has_icon = true;
  pb.icon = Icon::Group;
  pb.disabled = g.build != Build::Ready || app.opening() || !app.knows_lan(g);
  if (Btn(T("Jogar em rede", "Play over the network"), pb)) app.play_lan(gi, g.profile, App::Lan::Play);
  BtnOpt xb;
  xb.small = true;
  xb.disabled = pb.disabled;
  if (app.supports_capsule(g)) {
    ImGui::SameLine(0, S(10));
    if (Btn(T("Time Capsule em rede", "Time Capsule over the network"), xb)) app.play_lan(gi, g.profile, App::Lan::Capsule);
    ImGui::SetItemTooltip("%s", T("Troca entre a geração 1 e a 2: os dois aparelhos abrem por este botão.", "Trades between generations 1 and 2: both devices open with this button."));
  } else if (app.supports_gba_slot(g)) {
    ImGui::SameLine(0, S(10));
    if (Btn(T("Poké Transfer em rede", "Poké Transfer over the network"), xb)) app.play_lan(gi, g.profile, App::Lan::Send);
    ImGui::SetItemTooltip("%s", T("Envia Pokémon a um jogo da geração 5 aberto em rede em outro aparelho.", "Sends Pokémon to a generation 5 game opened over the network on another device."));
  }
  Gap(10);
}

// Time Capsule: este jogo e um da outra geração (a 1 com a 2), ligados pelo cabo; quem leva até a atendente e troca é o jogador, dentro dos jogos
void View::sec_capsule(Game &g) {
  const Theme &t = theme();
  int gi = g.idx;
  std::string sum = T("Nenhum jogo escolhido", "No game chosen");
  if (app.capsule_ready(g)) sum = g.short_name + " " + std::to_string(g.profile) + " · " + app.games[(size_t)app.find(g.capsula.key.c_str())].short_name + " " + std::to_string(app.capsule_profile(g));
  if (!section_head(g, SecCapsule, "sec:capsula", "Time Capsule", sum.c_str())) return;
  const RowDims d = row_dims();
  const auto opts = game_options(app.capsule_choices(g));
  row_self(g, d);
  int pick = -1;
  int hit = row_other("capsula:janela2", 2, g.capsula.key, opts, app.capsule_profile(g), [](int) { return false; }, d, &pick);
  if (hit) app.set_capsule_profile(gi, hit);
  if (pick >= 0) app.set_capsule_game(gi, opts[(size_t)pick].first);
  int kind = 0;
  std::string note = app.capsule_note(g, &kind);
  Hint(note.c_str(), kind ? kind_color(kind) : 0);
  grid_hint(gi, g.capsula.key);
  Gap(6);
  Para(T("Geração 1: no Centro Pokémon, fale com a atendente do cabo e escolha TRADE CENTER.", "Generation 1: at the Pokémon Center, talk to the cable attendant and choose TRADE CENTER."), 13, t.muted);
  Gap(2);
  Para(T("Geração 2: fale com a atendente da Time Capsule, no andar de cima. A história precisa já tê-la liberado, e o grupo não pode ter Pokémon ou golpe da geração 2, nem carta.",
         "Generation 2: talk to the Time Capsule attendant, upstairs. The story must have unlocked it already, and the party cannot have a generation 2 Pokémon or move, or Mail."), 13, t.muted);
  Gap(8);
  BtnOpt pb;
  pb.small = true;
  pb.has_icon = true;
  pb.icon = Icon::Group;
  pb.disabled = g.build != Build::Ready || !app.capsule_ready(g) || app.opening();
  if (Btn(T("Abrir Time Capsule", "Open Time Capsule"), pb)) app.play_capsule(gi, g.profile);
  ImGui::SameLine(0, S(16));
  if (LinkBtn(T("Levar pela aba Transferir", "Use the Transfer tab instead"))) {  // o mesmo resultado sem jogar: este jogo já vai como origem
    set_tab(1);
    tr.set_game(0, gi);
    if (app.capsule_ready(g)) tr.set_game(1, app.find(g.capsula.key.c_str()));
  }
  Gap(10);
}

// os jogos de DS de geração 4: o cartucho de GBA do slot 2 (Pal Park) e o envio de Pokémon a um jogo de geração 5 pelo Poké Transfer (o jogo de geração 4 ENVIA os Pokémon; só no Download Play é ele quem recebe o programa, daí o nome do argumento --receber-download)
void View::sec_connect(Game &g) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  int gi = g.idx;
  hline(dl, ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x, ImGui::GetCursorScreenPos().y, t.line);
  Gap(6);
  bool open = section_open(gi, SecConnect);
  std::string cart = T("Sem cartucho", "No cartridge");
  if (!g.slot2.empty()) { int bi = app.find(g.slot2.c_str()); if (bi >= 0) cart = std::string(T("Cartucho: ", "Cartridge: ")) + app.games[(size_t)bi].short_name + ", " + T("perfil ", "profile ") + std::to_string(app.slot2_profile_of(g)); }
  float y0 = ImGui::GetCursorPosY();
  if (SectionToggle("sec:conexao", T("Pal Park e Poké Transfer", "Pal Park and Poké Transfer"), cart.c_str(), open)) { open_section(gi, SecConnect, !open); open = !open; if (open) scroll_to_sec = SecConnect; }
  if (scroll_to_sec == SecConnect) { ImGui::SetScrollY(std::max(0.0f, y0 - S(12))); scroll_to_sec = -1; }
  if (!open) return;
  Gap(8);
  Para(T("Pal Park: cartucho de GBA", "Pal Park: GBA cartridge"), 14, t.fg, g_bold);
  Gap(6);
  std::vector<std::pair<std::string, std::string>> opts{{std::string(), T("Nenhum", "None")}};
  for (int c : app.gba_choices()) opts.push_back({app.games[(size_t)c].g->key, app.games[(size_t)c].short_name});
  float W = ImGui::GetContentRegionAvail().x, chipw = S(4 * 46 + 3 * 6), gapx = S(10), fh = S(38);
  bool wide = W >= S(190) + gapx + chipw;
  float fw = wide ? std::min(S(300), W - chipw - gapx) : std::min(W, S(340));
  ImVec2 p0 = ImGui::GetCursorScreenPos();
  int pick = GameField("cartucho", g.slot2, opts, fw);
  if (pick >= 0) app.set_slot2(gi, opts[(size_t)pick].first);
  int cbi = g.slot2.empty() ? -1 : app.find(g.slot2.c_str());
  if (cbi >= 0 && app.games[(size_t)cbi].built) {  // o perfil do jogo de GBA que vai de cartucho: as mesmas abas do grupo
    Game &b = app.games[(size_t)cbi];
    bool off[4], saved[4];
    static char tipc[4][96];
    const char *tip[4];
    for (int n = 1; n <= 4; n++) {
      off[n - 1] = b.prof[n - 1].open || !b.prof[n - 1].exists;  // aberto em outra janela, ou sem save (nada para migrar)
      saved[n - 1] = b.prof[n - 1].exists;
      snprintf(tipc[n - 1], sizeof tipc[0], "%s", b.prof[n - 1].open ? T("Aberto agora em outra janela", "Open now in another window") : b.prof[n - 1].exists ? T("Perfil com save", "Profile with a save") : T("Sem save: nada para migrar", "No save: nothing to migrate"));
      tip[n - 1] = tipc[n - 1];
    }
    ImGui::SetCursorScreenPos(wide ? ImVec2(p0.x + fw + gapx, p0.y + (fh - S(36)) * 0.5f) : ImVec2(p0.x, p0.y + fh + S(6)));
    int hit = ProfileChips("cartucho", app.slot2_profile_of(g), off, saved, tip);
    if (hit) app.set_slot2_profile(gi, hit);
    ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y + fh + (wide ? 0 : S(6) + S(36))));
    ImGui::Dummy(ImVec2(0, 0));
  }
  int kind = 0;
  std::string note = app.slot2_note(g, &kind);
  Gap(6);
  Hint(note.c_str(), kind ? kind_color(kind) : 0);
  Gap(14);
  Para(T("Poké Transfer", "Poké Transfer"), 14, t.fg, g_bold);
  Gap(6);
  BtnOpt rb;
  rb.small = true;
  rb.disabled = g.build != Build::Ready || app.opening();
  if (Btn(T("Enviar pelo Poké Transfer", "Send via Poké Transfer"), rb)) app.play_receive(gi, g.profile);
  ImGui::SameLine(0, S(16));
  bool how = section_open(gi, SecHow);
  if (LinkBtn(how ? T("Ocultar como funciona", "Hide how it works") : T("Como funciona", "How it works"))) open_section(gi, SecHow, !how), how = !how;
  if (how) {
    Gap(6);
    Para(T("1. No jogo de geração 5: Esc, ligue o Sem fio local e fale com o cientista do Laboratório até o Download Play.", "1. In the generation 5 game: Esc, turn on Local wireless and talk to the Lab scientist until Download Play."), 13, t.muted);
    Gap(2);
    Para(T("2. Aqui, clique em Enviar: este jogo abre no perfil escolhido embaixo.", "2. Here, click Send: this game opens in the profile chosen below."), 13, t.muted);
    Gap(2);
    Para(T("3. Escolha até seis Pokémon e jogue o minijogo.", "3. Pick up to six Pokémon and play the minigame."), 13, t.muted);
  }
  Gap(10);
}

// a configuração do jogo pronto: onde guardar, atalhos e a build (recriar, remover)
void View::sec_config(Game &g) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  int gi = g.idx;
  hline(dl, ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x, ImGui::GetCursorScreenPos().y, t.line);
  Gap(6);
  bool open = section_open(gi, SecConfig);
  std::string sum = g.custom ? T("pasta escolhida", "chosen folder") : T("caminho padrão", "default location");
  if (g.desk || g.menu) sum += std::string(" · ") + (g.desk && g.menu ? T("2 atalhos", "2 shortcuts") : g.desk ? T("atalho na área de trabalho", "desktop shortcut") : T("atalho no menu", "menu shortcut"));
  float y0 = ImGui::GetCursorPosY();
  if (SectionToggle("sec:config", T("Configuração do jogo", "Game settings"), sum.c_str(), open)) { open_section(gi, SecConfig, !open); open = !open; if (open) scroll_to_sec = SecConfig; }
  if (scroll_to_sec == SecConfig) { ImGui::SetScrollY(std::max(0.0f, y0 - S(12))); scroll_to_sec = -1; }
  if (!open) return;
  Gap(8);
  Para(T("Tamanho da janela ao abrir", "Window size when opening"), 14, t.fg, g_bold);
  Gap(6);
  auto modes = App::window_modes();
  int wm = GameField("janela", g.window.empty() ? modes[0].first : g.window, modes, std::min(ImGui::GetContentRegionAvail().x, S(300)), false);
  if (wm >= 0) app.set_window(gi, modes[(size_t)wm].first);
  if (!g.window.empty() && !app.knows_window(g)) { Gap(6); Hint(T("Vale depois de atualizar a build deste jogo.", "Takes effect after you update this game's build."), t.warn); }
  Gap(14);
  sec_path(g, false);
  Gap(4);
  sec_shortcuts(g, false);
  Gap(4);
  Para(T("Build", "Build"), 14, t.fg, g_bold);
  Gap(8);
  BtnOpt rb, db;
  rb.small = db.small = true;
  db.danger = true;
  if (Btn(T("Recriar build", "Rebuild"), rb)) { if (app.request_build(gi) == App::Req::NeedsDecision) open_dialog(Dlg::Migrate); }
  if (g.built && app.game_folder_separate(gi)) {  // no caminho padrão o executável fica numa pasta e os saves em outra
    BtnOpt fb;
    fb.small = true;
    fb.has_icon = true;
    fb.icon = Icon::Folder;
    ImGui::SameLine(0, S(10));
    if (Btn(T("Pasta do executável", "Executable folder"), fb)) app.open_game_folder(gi);
  }
  ImGui::SameLine(0, S(10));
  if (Btn(T("Remover…", "Remove…"), db)) { rm_saves = false; rm_text[0] = 0; open_dialog(Dlg::Remove); }
  Gap(10);
}

// ---------------------------------------------------------------- a ação fixa do rodapé

void View::draw_actions(Game &g) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float W = ImGui::GetContentRegionAvail().x;
  int gi = g.idx;
  BtnOpt big;
  big.primary = true;
  big.big = true;
  if (g.g->soon) {
    big.disabled = true;
    Btn(T("Criar build", "Create build"), big);
    ImGui::SameLine(0, S(18));
    ImGui::AlignTextToFramePadding();
    Hint(T("Disponível quando o motor abrir o jogo.", "Available once the engine can open the game."));
    return;
  }
  if (g.build == Build::Building) {
    BuildJob *j = g.job.get();
    bool sc = j && j->with_shortcuts;
    const char *names[] = {T("Preparando o motor", "Preparing the engine"), T("Copiando a ROM", "Copying the ROM"), T("Conferindo o executável", "Checking the executable"), T("Verificação do Windows", "Windows check"), T("Criando atalhos", "Creating shortcuts")};
    int step = j ? (int)j->step : 0;
    float pr = j ? (float)j->prog : 0.f;
    char head[120];
    bool vf = j && j->verify, checking = step == 3;
    if (checking) snprintf(head, sizeof head, "%s", T("O Windows está verificando o jogo", "Windows is checking the game"));  // ele não diz quanto falta
    else snprintf(head, sizeof head, "%s · %d%%", names[step], (int)pr);
    const char *clab = checking ? T("Pular", "Skip") : T("Cancelar", "Cancel");
    BtnOpt cb;
    float cw = btn_width(clab, cb);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float rh = line_h(14) + S(10);
    text_draw(dl, g_bold, 14, ImVec2(p.x, p.y + (rh - line_h(14)) * 0.5f), t.fg, head);
    ImGui::SetCursorScreenPos(ImVec2(p.x + W - cw, p.y - S(4)));
    if (Btn(clab, cb)) app.cancel_build(gi);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + rh + S(2)));
    ProgressBar(pr / 100.f);
    Gap(12);
    // as etapas, com bolinha: concluída, atual, por vir
    ImVec2 sp = ImGui::GetCursorScreenPos();
    float x = sp.x, y = sp.y, rowh = line_h(13);
    int n = sc ? 5 : 4;
    for (int i = 0; i < n; i++) {
      if (i == 3 && !vf) continue;  // só no Windows
      float lw = text_w(i == step ? g_bold : g_font, 13, names[i]) + S(9 + 7);
      if (x + lw > sp.x + W && x > sp.x) { x = sp.x; y += rowh + S(6); }
      ImVec2 c(x + S(4.5f), y + rowh * 0.5f);
      ImU32 col = i < step ? t.ok : i == step ? t.accent : t.line_strong;
      if (i <= step) dl->AddCircleFilled(c, S(4.5f), col, 16);
      else dl->AddCircle(c, S(4), col, 16, S(1.5f));
      dl->AddText(i == step ? g_bold : g_font, F(13), ImVec2(x + S(16), y + (rowh - F(13)) * 0.5f - S(0.8f)), i == step ? t.fg : i < step ? t.muted : t.faint, names[i]);
      x += lw + S(20);
    }
    ImGui::SetCursorScreenPos(ImVec2(sp.x, y + rowh));
    if (checking) { Gap(8); Para(T("O antivírus verifica cada build nova uma vez; num jogo de 3DS leva uns 15 segundos. Se pular, a espera fica para o primeiro Jogar.", "The antivirus checks each new build once; a 3DS game takes about 15 seconds. If you skip it, the wait moves to the first Play."), 13, t.muted); }
    Gap(2);
    return;
  }
  if (g.build == Build::Ready) {
    float gap = S(14), tg = S(6);
    BtnOpt jo = big;
    jo.has_icon = true;
    jo.icon = Icon::Play;
    float bw = btn_width(T("Jogar", "Play"), jo);
    // o texto de cada aba (a do perfil 1 diz também que é a padrão) e a largura que a maior pede: as abas se organizam pelo texto, nunca cortam ou passam da borda
    char l1[4][32], l2[4][64];
    float need = 0;
    for (int n = 1; n <= 4; n++) {
      const PknProfileInfo &pi = g.prof[n - 1];
      snprintf(l1[n - 1], sizeof l1[0], T("Perfil %d", "Profile %d"), n);
      snprintf(l2[n - 1], sizeof l2[0], "%s", pi.open ? T("Aberto agora", "Open now") : pi.exists ? T("Com save", "Saved") : T("Vazio", "Empty"));
      need = std::max(need, std::max(text_w(g_bold, 15, l1[n - 1]), text_w(g_font, 14, l2[n - 1])));
    }
    need += S(26);
    int cols = W >= need * 4 + tg * 3 ? 4 : 2;  // abas lado a lado, ou em duas linhas de duas
    bool compact = cols == 2;                       // em duas linhas de duas cada aba é uma linha só (o nome e, à direita, o estado): sobra altura para o conteúdo
    int rows = 4 / cols;
    float tw = (W - tg * (cols - 1)) / (float)cols;
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    float th = compact ? line_h(15) + S(16) : line_h(15) + line_h(14) + S(16) + S(2);
    for (int n = 1; n <= 4; n++) {
      const PknProfileInfo &pi = g.prof[n - 1];
      int col = (n - 1) % cols, row = (n - 1) / cols;
      ImGui::SetCursorScreenPos(ImVec2(p0.x + col * (tw + tg), p0.y + row * (th + tg)));
      ImGui::PushID(n);
      ImGui::BeginDisabled(pi.open);
      bool clicked = Hit("##tab", ImVec2(tw, th));
      track("tab:" + std::to_string(n));
      ImGui::EndDisabled();
      bool hov = ImGui::IsItemHovered() && !pi.open, sel = g.profile == n;
      if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
      ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
      ImU32 bg = sel ? mix(t.panel, t.accent, 0.07f) : hov ? t.inset : t.panel;
      float al = pi.open ? 0.55f : 1.0f;
      dl->AddRectFilled(a, b, with_alpha(bg, al), S(9));
      dl->AddRect(a, b, with_alpha(sel ? t.accent : t.line_strong, al), S(9), 0, sel ? S(2) : S(1));
      if (compact) {
        float lw = text_w(g_bold, 15, l1[n - 1]);
        dl->AddText(g_bold, F(15), ImVec2(a.x + S(13), a.y + S(8)), with_alpha(t.fg, al), l1[n - 1]);
        std::string st = ellipsize(g_font, 14, l2[n - 1], std::max(S(30), tw - S(13) * 2 - lw - S(10)));
        dl->AddText(g_font, F(14), ImVec2(b.x - S(13) - text_w(g_font, 14, st.c_str()), a.y + S(8) + (line_h(15) - line_h(14)) * 0.5f), with_alpha(t.faint, al), st.c_str());
      } else {
        dl->AddText(g_bold, F(15), ImVec2(a.x + S(13), a.y + S(8)), with_alpha(t.fg, al), l1[n - 1]);
        dl->AddText(g_font, F(14), ImVec2(a.x + S(13), a.y + S(8) + line_h(15)), with_alpha(t.faint, al), l2[n - 1]);
      }
      if (Focused()) focus_ring(dl, a, b, S(9));
      ImGui::PopID();
      if (clicked) app.set_profile(gi, n);
    }
    ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y));
    ImGui::Dummy(ImVec2(W, rows * th + (rows - 1) * tg));
    Gap(12);
    // linha de baixo: o resumo do save, à esquerda, e as ações, à direita (o Jogar e, com um grupo montado, o botão do grupo)
    char ps[200];
    const PknProfileInfo &pf = g.prof[g.profile - 1];
    if (pf.exists) {
      snprintf(ps, sizeof ps, T("Perfil %d · save de %s", "Profile %d · save from %s"), g.profile, fmt_time(pf.mtime).c_str());
    } else snprintf(ps, sizeof ps, T("Perfil %d · jogo novo", "Profile %d · new game"), g.profile);
    BtnOpt play = jo;
    play.disabled = app.opening();
    int ngr = app.supports_group(g) ? app.group_count(g) : 1;
    char glab[80];
    snprintf(glab, sizeof glab, T("Em grupo · %d janelas", "Group · %d windows"), ngr);
    BtnOpt gbo;
    gbo.has_icon = true;
    gbo.icon = Icon::Group;
    gbo.disabled = app.group_conflict(g) || app.opening();
    float gw = ngr > 1 ? btn_width(glab, gbo) : 0;
    float bh = line_h(16) + S(12) * 2 + S(2), gh = line_h(14) + S(8) * 2 + S(2);
    float btns = bw + (ngr > 1 ? gw + gap : 0);
    ImVec2 p = ImGui::GetCursorScreenPos();
    if (W >= btns + gap + std::max(S(190), text_w(g_font, 13, ps))) {  // lado a lado, se o resumo cabe numa linha (senão a data e a hora se partem: o resumo vai em cima e os botões embaixo)
      float th2 = text_h(g_font, 13, ps, W - btns - gap);
      text_draw(dl, g_font, 13, ImVec2(p.x, p.y + (bh - th2) * 0.5f), t.muted, ps, W - btns - gap);
      float x = p.x + W - btns;
      if (ngr > 1) {
        ImGui::SetCursorScreenPos(ImVec2(x, p.y + (bh - gh) * 0.5f));
        if (Btn(glab, gbo)) app.play_group(gi, g.profile);
        x += gw + gap;
      }
      ImGui::SetCursorScreenPos(ImVec2(x, p.y));
      if (Btn(T("Jogar", "Play"), play)) app.play(gi, g.profile);
      ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + bh));
      ImGui::Dummy(ImVec2(W, 0));
    } else {  // janela estreita: o resumo e, embaixo, os botões
      Para(ps, 13, t.muted);
      Gap(10);
      if (Btn(T("Jogar", "Play"), play)) app.play(gi, g.profile);
      if (ngr > 1) {
        if (W >= bw + gw + gap) ImGui::SameLine(0, gap);
        else Gap(8);
        if (Btn(glab, gbo)) app.play_group(gi, g.profile);
      }
    }
    if (g.opening && app.opening_for() > 0.7) { Gap(8); Para(T("Abrindo… O Windows ainda está verificando o jogo.", "Opening… Windows is still checking the game."), 13, t.muted); }
    if (!g.play_msg.empty()) { Gap(8); Para(g.play_msg.c_str(), 13, t.bad); }
    return;
  }
  if (g.build == Build::Outdated) {
    Callout(2, T("Build desatualizada", "Build out of date"), T("Algo mudou desde a última build. Os saves continuam onde estão.", "Something changed since the last build. Your saves stay where they are."));
    Gap(12);
    big.disabled = !app.can_build(g);
    if (Btn(T("Atualizar build", "Update build"), big)) { if (app.request_build(gi) == App::Req::NeedsDecision) open_dialog(Dlg::Migrate); }
    ImGui::SameLine(0, S(18));
    if (LinkBtn(T("Remover…", "Remove…"), true)) { rm_saves = false; rm_text[0] = 0; open_dialog(Dlg::Remove); }
    if (big.disabled) { Gap(6); Para(g.has_rom ? T("Corrija a ROM (passo 1) ou a pasta (passo 2).", "Fix the ROM (step 1) or the folder (step 2).") : T("Escolha a ROM no passo 1.", "Choose the ROM in step 1."), 13, t.faint); }
    return;
  }
  if (g.build == Build::Error) {
    Callout(3, T("Falha ao criar a build", "Build failed"), g.err.c_str());
    Gap(12);
    if (Btn(T("Tentar de novo", "Try again"), big)) { if (app.request_build(gi) == App::Req::NeedsDecision) open_dialog(Dlg::Migrate); }
    ImGui::SameLine(0, S(18));
    if (Btn(T("Alterar pasta…", "Change folder…"))) { app.set_custom(gi, true); ask_folder(); }
    return;
  }
  bool can = app.can_build(g);
  big.disabled = !can;
  char exe[512];
  snprintf(exe, sizeof exe, "%s", App::exe_name(*g.g).c_str());
  std::string hint;
  if (can) hint = T("Cria ", "Creates ") + std::string(exe) + T(" com a ROM dentro.", " with the ROM inside.");
  else if (!g.has_rom) hint = T("Escolha a ROM para continuar.", "Choose the ROM to continue.");
  else if (g.val) hint = T("Conferindo a ROM…", "Checking the ROM…");
  else if (g.custom && g.pc.blocks) hint = T("Corrija a pasta do passo 2.", "Fix the folder in step 2.");
  else hint = T("ROM recusada: escolha outra no passo 1.", "ROM rejected: choose another in step 1.");
  float bw = btn_width(T("Criar build", "Create build"), big), hw = W - bw - S(18);
  float hh = text_h(g_font, 13, hint.c_str(), hw), bh = line_h(16) + S(12) * 2 + S(2);
  ImVec2 p = ImGui::GetCursorScreenPos();
  if (Btn(T("Criar build", "Create build"), big)) { if (app.request_build(gi) == App::Req::NeedsDecision) open_dialog(Dlg::Migrate); }
  text_draw(dl, g_font, 13, ImVec2(p.x + bw + S(18), p.y + (bh - hh) * 0.5f), t.faint, hint.c_str(), hw);
}

// ---------------------------------------------------------------- rodapé, diálogos, aviso, teclado

void View::draw_footer(float W, float h) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  ImVec2 wp = ImGui::GetWindowPos(), p(wp.x, wp.y + ImGui::GetCursorPosY());
  hline(dl, p.x, p.x + W, p.y, t.line);
  int avail = 0, soon = 0;
  for (auto &g : app.games) (g.g->soon ? soon : avail)++;
  char c[160];
  if (!soon) snprintf(c, sizeof c, T("v%s · %d jogos disponíveis", "v%s · %d games available"), PKN_LAUNCHER_VERSION, avail);
  else snprintf(c, sizeof c, T("v%s · %d jogos disponíveis · %d em breve", "v%s · %d games available · %d coming soon"), PKN_LAUNCHER_VERSION, avail, soon);
  dl->AddText(g_font, F(13), ImVec2(p.x + S(14), p.y + (h - F(13)) * 0.5f - S(0.5f)), t.muted, c);
  ImGui::SetCursorScreenPos(ImVec2(p.x + W - S(14) - text_w(g_font, 13, T("Sobre", "About")) - S(4) - S(16) - text_w(g_font, 13, T("Ajuda", "Help")) - S(4), p.y + (h - line_h(13) - S(8)) * 0.5f));
  if (LinkBtn(T("Sobre", "About"))) open_dialog(Dlg::About);
  ImGui::SameLine(0, S(16));
  if (LinkBtn(T("Ajuda", "Help"))) open_dialog(Dlg::About);
}

bool begin_modal(const char *id, float w, bool *open_now) {
  ImGuiIO &io = ImGui::GetIO();
  if (*open_now) { ImGui::OpenPopup(id); *open_now = false; }
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(S(w), io.DisplaySize.x - S(32)), 0), ImVec2(std::min(S(w), io.DisplaySize.x - S(32)), io.DisplaySize.y - S(40)));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(16), S(14)));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(12));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, S(1));
  bool o = ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
  if (!o) ImGui::PopStyleVar(3);
  return o;
}
void end_modal() { ImGui::EndPopup(); ImGui::PopStyleVar(3); }

void modal_head(const char *title) {
  const Theme &t = theme();
  Para(title, 13, t.fg, g_bold);
  Gap(10);
  ImVec2 p = ImGui::GetCursorScreenPos();
  float W = ImGui::GetContentRegionAvail().x;
  hline(ImGui::GetWindowDrawList(), p.x - S(16), p.x + W + S(16), p.y, t.line);
  Gap(12);
}

void View::draw_modals() {
  bool lost = dlg_lost > 2;
  if (lost) focus_on("*");  // o primeiro botão do que o diálogo mostra agora; enquanto não houver nenhum (a transferência em curso), espera
  draw_modal();
  if (lost) focus_on("");
}

void View::draw_modal() {
  const Theme &t = theme();
  ImGuiIO &io = ImGui::GetIO();
  (void)io;
  if (br.open) {
    std::string out;
    BrowseResult r = browser_draw(br, out);
    if (r == BrowseResult::Chosen && br_game >= 0) {
      if (br_kind == 0) app.pick_rom(br_game, out);
      else { app.set_custom(br_game, true); app.set_folder(br_game, out); }
    }
  }
  bool o = dlg != Dlg::None;
  if (dlg == Dlg::Remove && begin_modal("##remover", 600, &dlg_open_now)) {
    Game &g = app.games[(size_t)std::max(app.selected, 0)];
    std::string title = T("Remover a build de ", "Remove the build of ") + std::string(g.g->name) + "?";
    modal_head(title.c_str());
    std::string body = T("Serão apagados o executável ", "These will be deleted: the executable ") + App::exe_name(*g.g) + T(" e os atalhos criados (a ROM está dentro do executável). A sua ROM original não é tocada.", " and the shortcuts (the ROM is inside the executable). Your original ROM is not touched.");
    Para(body.c_str(), 13, t.fg);
    Gap(12);
    int n = 0;
    for (auto &p : g.prof) n += p.exists ? 1 : 0;
    std::string lab = T("Também apagar os saves e as configurações (", "Also delete the saves and settings (") + std::to_string(n) + (n == 1 ? T(" perfil tem", " profile has") : T(" perfis têm", " profiles have")) + T(" save)", " a save)");
    if (Check(lab.c_str(), &rm_saves)) rm_text[0] = 0;
    bool okt = !rm_saves;
    if (rm_saves) {
      Gap(10);
      std::string m = T("Isto não tem volta. Digite ", "This cannot be undone. Type ") + g.short_name + T(" para confirmar.", " to confirm.");
      Para(m.c_str(), 13, t.bad);
      Gap(6);
      ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, input_pad(10));
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, S(1));
      ImGui::PushStyleColor(ImGuiCol_Border, col4(t.line_strong));
      ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
      ImGui::PushItemFlag(ImGuiItemFlags_NoNav, pad_on);
      ImGui::InputText("##confirma", rm_text, sizeof rm_text);
      ImGui::PopItemFlag();
      ImGui::PopStyleColor();
      ImGui::PopStyleVar(2);
      okt = fold(trim(rm_text)) == fold(g.short_name);
    }
    Gap(14);
    BtnOpt cancel, ok;
    ok.primary = true;
    ok.disabled = !okt;
    float bw = btn_width(T("Cancelar", "Cancel"), cancel) + S(10) + btn_width(T("Remover", "Remove"), ok);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - bw);
    bool close = false;
    if (Btn(T("Cancelar", "Cancel"), cancel)) close = true;
    ImGui::SameLine(0, S(10));
    if (Btn(T("Remover", "Remove"), ok)) { app.remove_build(g.idx, rm_saves); close = true; }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) close = true;
    if (close) { dlg = Dlg::None; ImGui::CloseCurrentPopup(); }
    end_modal();
  } else if (dlg == Dlg::Migrate && begin_modal("##migrar", 620, &dlg_open_now)) {
    Game &g = app.games[(size_t)std::max(app.selected, 0)];
    modal_head(T("Já existem saves na pasta nova", "There are already saves in the new folder"));
    std::string body = T("A pasta escolhida já tem saves de ", "The folder you chose already has saves for ") + std::string(g.g->name) + T(" com o mesmo nome dos que estão na pasta antiga. O que fazer com eles?", " with the same names as the ones in the old folder. What should happen to them?");
    Para(body.c_str(), 13, t.fg);
    Gap(8);
    std::string from = T("De: ", "From: ") + g.built_data_dir + T("\nPara: ", "\nTo: ") + g.data_dir;
    Para(from.c_str(), 12, t.faint);
    Gap(14);
    bool close = false;
    BtnOpt keep;
    keep.primary = true;
    if (Btn(T("Manter os da pasta nova", "Keep the ones in the new folder"), keep)) { app.start_build(g.idx, PKN_MIG_SKIP); close = true; }
    Gap(8);
    if (Btn(T("Substituir (guarda cópia .bak-AAAAMMDD)", "Replace (keeps a .bak-YYYYMMDD copy)"))) { app.start_build(g.idx, PKN_MIG_OVERWRITE); close = true; }
    Gap(8);
    if (Btn(T("Cancelar", "Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) close = true;
    if (close) { dlg = Dlg::None; ImGui::CloseCurrentPopup(); }
    end_modal();
  } else if (dlg == Dlg::About && begin_modal("##sobre", about_lic ? 800 : 640, &dlg_open_now)) {
    modal_head(about_lic ? T("Licenças", "Licenses") : T("Sobre o ROM Capsule", "About ROM Capsule"));
    if (about_lic) {
      Para(T("A licença do projeto e os avisos dos componentes de terceiros que o launcher e os jogos levam dentro.", "The project's license and the notices of the third-party components that the launcher and the games carry."), 13, t.muted);
      Gap(8);
      float cw = ImGui::GetContentRegionAvail().x - S(30);
      if (lic_lines.empty() || lic_w != cw) {
        wrap_text(std::string((const char *)pkn_embed_licenses, (size_t)(pkn_embed_licenses_end - pkn_embed_licenses)), cw, lic_lines);
        lic_w = cw;
      }
      float lh = line_h(13);
      ImGui::PushStyleColor(ImGuiCol_ChildBg, col4(t.inset));
      ImGui::PushStyleColor(ImGuiCol_Border, col4(t.line_strong));
      ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(8));
      ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, S(1));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(12), S(10)));
      ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
      if (ImGui::BeginChild("##licencas", ImVec2(0, S(400)), ImGuiChildFlags_Borders | (pad_on ? ImGuiChildFlags_NavFlattened : 0))) {
        pad_scroll(true);
        ImDrawList *cl = ImGui::GetWindowDrawList();
        ImGuiListClipper clip;
        clip.Begin((int)lic_lines.size(), lh);
        while (clip.Step()) {
          for (int li = clip.DisplayStart; li < clip.DisplayEnd; li++) {
            ImVec2 lp = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(cw, lh));
            if (!lic_lines[(size_t)li].empty()) cl->AddText(g_font, F(13), ImVec2(lp.x, lp.y + (lh - F(13)) * 0.5f - S(0.5f)), t.fg, lic_lines[(size_t)li].c_str());
          }
        }
      }
      ImGui::EndChild();
      ImGui::PopStyleVar(4);
      ImGui::PopStyleColor(2);
      Gap(12);
      BtnOpt back;
      back.primary = true;
      float bww = btn_width(T("Voltar", "Back"), back);
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - bww);
      if (Btn(T("Voltar", "Back"), back) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) about_lic = false;
      end_modal();
      return;
    }
    // o corpo rola se a janela for baixa (a altura do quadro anterior dá o tamanho certo; o botão Fechar fica sempre à vista)
    float body_max = ImGui::GetIO().DisplaySize.y - S(170);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    bool body_open = ImGui::BeginChild("##sobre_corpo", ImVec2(0, std::min(about_body_h > 0 ? about_body_h : body_max, body_max)), ImGuiChildFlags_NavFlattened);
    if (body_open) {
      pad_scroll(true);
      Para((std::string(T("Versão ", "Version ")) + PKN_LAUNCHER_VERSION + T(" (compilação ", " (build ") + PKN_LAUNCHER_BUILD + ")").c_str(), 13, t.muted);
      Gap(8);
      Para(T("O launcher monta o executável de cada jogo a partir da sua ROM e abre o jogo com o perfil que você escolher. Nenhuma ROM acompanha este programa: a sua cópia fica só no seu computador.", "The launcher builds each game's executable from your ROM and opens the game with the profile you choose. No ROM comes with this program: your copy stays on your computer only."), 13, t.fg);
      Gap(10);
      Para(T("Atalhos do teclado", "Keyboard shortcuts"), 13, t.fg, g_bold);
      Gap(2);
      Para(T("Ctrl+O escolhe a ROM · Ctrl+B cria a build · 1 a 4 escolhem o perfil · Ctrl+F busca · Ctrl+1 e Ctrl+2 trocam de aba · Tab e setas navegam · Esc fecha.", "Ctrl+O chooses the ROM · Ctrl+B creates the build · 1 to 4 choose the profile · Ctrl+F searches · Ctrl+1 and Ctrl+2 switch tabs · Tab and arrows navigate · Esc closes."), 13, t.muted);
      Gap(10);
      Para(T("Controle (Xbox / PlayStation)", "Controller (Xbox / PlayStation)"), 13, t.fg, g_bold);
      Gap(2);
      Para(T("Direcional ou analógico esquerdo navegam · A / Cruz escolhe · B / Círculo volta · Start / Options joga · LB e RB / L1 e R1 trocam de aba · LT e RT / L2 e R2 trocam o perfil ou a caixa · X / Quadrado leva ou devolve um Pokémon · Analógico direito rola. Digitar e escolher arquivos é com o mouse e o teclado.", "D-pad or left stick navigate · A / Cross chooses · B / Circle goes back · Start / Options plays · LB and RB / L1 and R1 switch tabs · LT and RT / L2 and R2 change the profile or the box · X / Square sends or returns a Pokémon · Right stick scrolls. Typing and choosing files need the mouse and keyboard."), 13, t.muted);
      Gap(10);
      Para(T("Acessibilidade", "Accessibility"), 13, t.fg, g_bold);
      Gap(2);
      Para(T("A interface usa o Dear ImGui, que não conversa com leitores de tela. A documentação em docs/launcher.md descreve cada passo, e o programa de linha de comando pkn-pack faz o mesmo sem janela.", "The interface uses Dear ImGui, which does not work with screen readers. The documentation describes each step, and the pkn-pack command-line tool does the same without a window."), 13, t.muted);
      Gap(10);
      Para(T("Licenças", "Licenses"), 13, t.fg, g_bold);
      Gap(2);
      Para(T("Copyright (C) 2026 GianBala. O ROM Capsule é software livre sob a GPL-3.0 ou posterior e vem SEM NENHUMA GARANTIA: você pode redistribuí-lo nos termos dessa licença. Parte do motor de DS deriva do melonDS (GPL-3.0 ou posterior). Os componentes de terceiros mantêm as próprias licenças, e os textos estão no link abaixo. O texto do launcher usa a fonte do seu sistema.", "Copyright (C) 2026 GianBala. ROM Capsule is free software under the GPL-3.0 or later and comes with ABSOLUTELY NO WARRANTY: you may redistribute it under the terms of that license. Part of the DS engine is derived from melonDS (GPL-3.0 or later). The third-party components keep their own licenses, and their texts are behind the link below. The launcher text uses your system's font."), 13, t.muted);
      Gap(4);
      if (LinkBtn(T("Ver os textos das licenças", "View the license texts"))) { about_lic = true; lic_lines.clear(); }
      Gap(10);
      Para(T("Aviso legal", "Legal notice"), 13, t.fg, g_bold);
      Gap(2);
      Para(T("Projeto independente, sem relação com a Nintendo, a Game Freak, a Creatures nem a The Pokémon Company. Pokémon e os nomes dos jogos são marcas dos seus donos. O executável que o launcher monta leva a sua ROM dentro: é para uso seu, não o compartilhe.", "An independent project, not affiliated with Nintendo, Game Freak, Creatures or The Pokémon Company. Pokémon and the game names are trademarks of their owners. The executable the launcher builds has your ROM inside: it is for your own use, do not share it."), 13, t.muted);
      about_body_h = ImGui::GetCursorPosY() + S(2);
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    Gap(14);
    BtnOpt ok;
    ok.primary = true;
    float bw = btn_width(T("Fechar", "Close"), ok);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - bw);
    bool close = Btn(T("Fechar", "Close"), ok) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    if (close) { dlg = Dlg::None; about_lic = false; ImGui::CloseCurrentPopup(); }
    end_modal();
  } else if (dlg == Dlg::Transfer && (dlg_open_now || ImGui::IsPopupOpen("##transf"))) {
    tr_modal();
  } else if (o && !ImGui::IsPopupOpen("##remover") && !ImGui::IsPopupOpen("##migrar") && !ImGui::IsPopupOpen("##sobre") && !dlg_open_now) {
    dlg = Dlg::None;  // o popup foi fechado por fora
  }
}

void View::draw_toast() {
  if (app.toast_text.empty()) return;
  const Theme &t = theme();
  ImGuiIO &io = ImGui::GetIO();
  ImDrawList *dl = ImGui::GetForegroundDrawList();
  float left = (float)(app.toast_until - app.now);
  float al = left < 0.35f ? std::max(0.f, left / 0.35f) : 1.f;
  float maxw = std::min(S(560), io.DisplaySize.x - S(32)), pad = S(16);
  float th = text_h(g_font, 13, app.toast_text.c_str(), maxw - pad * 2);
  float tw = std::min(maxw - pad * 2, text_w(g_font, 13, app.toast_text.c_str()));
  float w = tw + pad * 2, h = th + S(20);
  ImVec2 p(S(16), io.DisplaySize.y - S(42) - S(12) - h);  // embaixo à esquerda, sobre a lista: nunca em cima do Jogar nem dos botões do painel
  if (tab == 1) {  // na barra de baixo, entre o resumo e os botões; se não couber ali, logo acima dela, no meio
    float x0 = S(300), x1 = io.DisplaySize.x - S(380);
    p = w <= x1 - x0 ? ImVec2((x0 + x1 - w) * 0.5f, io.DisplaySize.y - S(39) - h * 0.5f) : ImVec2((io.DisplaySize.x - w) * 0.5f, io.DisplaySize.y - S(78) - S(12) - h);
  }
  dl->AddRectFilled(ImVec2(p.x + S(2), p.y + S(6)), ImVec2(p.x + w + S(2), p.y + h + S(6)), IM_COL32(0, 0, 0, (int)(70 * al)), S(10));
  dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), with_alpha(t.fg, al), S(9));
  text_draw(dl, g_font, 13, ImVec2(p.x + pad, p.y + S(10)), with_alpha(t.bg, al), app.toast_text.c_str(), maxw - pad * 2);
}

void View::handle_keys() {
  ImGuiIO &io = ImGui::GetIO();
  bool modal = dlg != Dlg::None || br.open;
  if (modal) return;
  if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_1, false)) set_tab(0);
  if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_2, false)) set_tab(1);
  if (tab == 1) return;  // o resto é da aba Jogos
  if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O, false)) ask_rom();
  if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F, false)) focus_search = true;
  int gi = app.selected;
  if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_B, false) && gi >= 0) {
    Game &g = app.games[(size_t)gi];
    if ((g.build == Build::None || g.build == Build::Outdated || g.build == Build::Error) && app.can_build(g))
      if (app.request_build(gi) == App::Req::NeedsDecision) open_dialog(Dlg::Migrate);
  }
  if (!io.WantTextInput && !io.KeyCtrl && !io.KeyAlt && gi >= 0 && app.games[(size_t)gi].build == Build::Ready)
    for (int k = 0; k < 4; k++)
      if (ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_1 + k), false)) app.set_profile(gi, k + 1);
  if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && query[0] && !io.WantTextInput) query[0] = 0;
}

// ---------------------------------------------------------------- controle

// o botão que resolve o jogo escolhido, ou "" se agora não há nada a fazer nele
std::string View::main_button(const Game &g) const {
  if (g.g->soon) return "";
  switch (g.build) {
    case Build::Ready: return T("Jogar", "Play");
    case Build::Outdated: return app.can_build(g) ? T("Atualizar build", "Update build") : "";
    case Build::Error: return T("Tentar de novo", "Try again");
    case Build::Building: return "";
    default: return app.can_build(g) ? T("Criar build", "Create build") : "";
  }
}

// leva o foco para onde pad_go manda, com o que o quadro anterior desenhou; false se o lugar ainda não apareceu
bool View::pad_resolve() {
  if (pad_go == PadGo::Main && app.selected >= 0) {
    std::string b = main_button(app.games[(size_t)app.selected]);
    if (b.empty()) pad_content = true;
    else if (tracked(b, nullptr)) focus_on(b);
    else return false;
    return true;
  }
  if (tab == 1) {
    std::string v = "de:" + std::to_string(tr.side[Transfer::FROM].box * PKN_BOX_SLOTS);
    if (tracked(v, nullptr)) focus_on(v);
    else if (tracked("tr:de", nullptr)) focus_on("tr:de");
    else return false;
    return true;
  }
  if (app.selected >= 0 && tracked(std::string("card:") + app.games[(size_t)app.selected].g->key, nullptr)) {
    focus_on(std::string("card:") + app.games[(size_t)app.selected].g->key);
    return true;
  }
  for (auto &gr : groups)
    for (int gi : gr.games)
      if (tracked(std::string("card:") + app.games[(size_t)gi].g->key, nullptr)) { focus_on(std::string("card:") + app.games[(size_t)gi].g->key); return true; }
  return false;
}

// Um passo do direcional na aba Jogos. A tela tem cinco áreas (a barra de cima, a lista, o conteúdo e as ações do painel, o rodapé), e cada uma é lida em linhas: para cima e para baixo vão à linha
// vizinha, sem pular nenhuma, e só saem da área na ponta dela; para os lados, ao vizinho da mesma linha. Assim, tudo o que se clica é alcançado, com as seções abertas ou fechadas.
void View::pad_step(unsigned dir) {
  enum Zone { Top, List, Body, Act, Foot };
  const std::vector<Live> &all = track_live();  // o quadro anterior
  const float mid = ImGui::GetIO().DisplaySize.y * 0.5f;
  auto zone = [&](const Live &l) {
    if (strstr(l.win->Name, "##lista_")) return List;
    if (strstr(l.win->Name, "##conteudo_")) return Body;
    if (strstr(l.win->Name, "##acoes_")) return Act;
    return l.a.y < mid ? Top : Foot;
  };
  auto same_row = [](const Live &p, const Live &q) { return std::min(p.b.y, q.b.y) - std::max(p.a.y, q.a.y) >= std::min(p.b.y - p.a.y, q.b.y - q.a.y) * 0.5f; };
  const ImGuiID id = ImGui::GetCurrentContext()->NavId;
  const Live *cur = nullptr;
  for (const Live &l : all) if (l.id == id) cur = &l;
  if (!cur) return pad_goto(PadGo::Home);
  const Zone z = zone(*cur);
  if (pad_x_id != id) pad_x = (cur->a.x + cur->b.x) * 0.5f;
  // de uma linha, o item mais perto da coluna
  auto in_row = [&](Zone to, const Live &row) {
    const Live *best = nullptr;
    float bd = 0, bc = 0;
    for (const Live &l : all) {
      if (zone(l) != to || !same_row(l, row)) continue;
      float d = std::max(0.0f, std::max(l.a.x - pad_x, pad_x - l.b.x)), c = fabsf((l.a.x + l.b.x) * 0.5f - pad_x);
      if (!best || d < bd - 0.5f || (d < bd + 0.5f && c < bc)) best = &l, bd = d, bc = c;
    }
    return best;
  };
  // a primeira linha da área (down) ou a última, depois de `from` se ele for desta área
  auto next_row = [&](Zone to, bool down, const Live *from, bool visible) {
    const Live *row = nullptr;
    for (const Live &l : all) {
      if (zone(l) != to || (visible && !l.visible)) continue;
      if (from && (same_row(l, *from) || (down ? l.a.y + l.b.y <= from->a.y + from->b.y : l.a.y + l.b.y >= from->a.y + from->b.y))) continue;
      if (!row || (down ? l.a.y < row->a.y : l.b.y > row->b.y)) row = &l;
    }
    return row ? in_row(to, *row) : nullptr;
  };
  const Live *to = nullptr;
  bool side = false;
  if (dir & (Pad::Up | Pad::Down)) {
    const bool down = (dir & Pad::Down) != 0;
    to = next_row(z, down, cur, false);
    float split = 0;  // onde a lista acaba e o painel começa
    for (const Live &l : all) if (zone(l) == List) split = std::max(split, l.b.x);
    const bool left = pad_x <= split;
    if (!to) switch (z) {
      case Top: if (down) { to = left ? next_row(List, true, nullptr, true) : next_row(Body, true, nullptr, true); if (!to) to = next_row(left ? Body : Act, true, nullptr, true); if (!to) to = next_row(List, true, nullptr, true); } break;
      case List: to = next_row(down ? Foot : Top, down, nullptr, false); break;
      case Body: to = next_row(down ? Act : Top, down, nullptr, false); if (!to && down) to = next_row(Foot, down, nullptr, false); break;
      case Act: to = next_row(down ? Foot : Body, down, nullptr, false); if (!to && !down) to = next_row(Top, down, nullptr, false); break;
      case Foot: if (!down) { to = left ? next_row(List, false, nullptr, true) : next_row(Act, false, nullptr, true); if (!to) to = next_row(Body, false, nullptr, true); if (!to) to = next_row(List, false, nullptr, true); } break;
    }
  } else {
    const bool right = (dir & Pad::Right) != 0;
    for (const Live &l : all)
      if (&l != cur && zone(l) == z && same_row(l, *cur) && (right ? l.a.x >= cur->b.x - 1 : l.b.x <= cur->a.x + 1) && (!to || (right ? l.a.x < to->a.x : l.b.x > to->b.x))) to = &l;
    side = true;
    if (!to && !right && (z == Body || z == Act)) return pad_goto(PadGo::Home);  // de volta ao jogo escolhido
    if (!to && right && z == List) {  // para o que está à vista no painel na mesma altura, a começar pela esquerda
      const float cy = (cur->a.y + cur->b.y) * 0.5f;
      const Live *row = nullptr;
      auto dist = [&](const Live &l) { return fabsf((l.a.y + l.b.y) * 0.5f - cy); };
      for (const Live &l : all) if ((zone(l) == Body || zone(l) == Act) && l.visible && (!row || dist(l) < dist(*row))) row = &l;
      if (row) { pad_x = -1e6f; to = in_row(zone(*row), *row); }
    }
  }
  if (!to) return;
  if (side || (to->b.x - to->a.x > S(300) && zone(*to) == Body)) pad_x = side ? (to->a.x + to->b.x) * 0.5f : to->a.x;  // um título de seção ocupa a linha toda: dali se desce pela esquerda
  pad_x_id = to->id;
  if (dir & (Pad::Up | Pad::Down) && zone(*to) <= Body && zone(*to) != Top) {
    const float h = to->win->InnerRect.GetHeight(), y0 = to->win->DC.CursorStartPos.y, y1 = to->win->DC.CursorMaxPos.y;  // o conteúdo inteiro, rolado como está
    if (!next_row(zone(*to), false, to, false) && to->b.y - y0 < h * 0.9f) pad_edge = -1;
    else if (!next_row(zone(*to), true, to, false) && y1 - to->a.y < h * 0.9f) pad_edge = 1;
  }
  focus_on(to->name);
}

void View::pad_frame() {
  ImGuiIO &io = ImGui::GetIO();
  ImGuiContext &g = *ImGui::GetCurrentContext();
  pad_hit = pad.take();
  pad_dy = 0;
  if (pad.present()) io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
  if (drag_k >= 0) pad_hit = 0;  // há um Pokémon na mão, no mouse
  if (pad_hit || pad.scroll != 0) {
    if (!pad_on && io.WantTextInput) ImGui::ClearActiveID();  // o cursor estava num campo de texto: ele não pode prender as setas
    pad_on = true;
    pad_mouse = 0;
  } else if (pad_on) {  // o mouse voltou: o contorno some
    pad_mouse += fabsf(io.MouseDelta.x) + fabsf(io.MouseDelta.y);
    if (pad_mouse > 6 || io.MouseClicked[0] || io.MouseWheel != 0) { pad_on = false; ImGui::SetNavCursorVisible(false); }
  }
  bool over = dlg != Dlg::None || br.open || g.OpenPopupStack.Size > 0;  // um diálogo ou um menu está por cima
  pad_eat &= pad.down;
  if (pad.scroll != 0) pad_dy = pad.scroll * fabsf(pad.scroll) * S(1500) * std::min(io.DeltaTime, 0.05f);

  if (pad_on) {
    bool alive = g.NavId != 0 && g.NavIdIsAlive;
    if (pad_hit & (Pad::Dirs | Pad::Ok) && pad_go == PadGo::None) {
      // sem contorno na tela, o primeiro toque só o mostra: ninguém escolhe ou anda a partir de algo que não vê
      if (alive && !g.NavCursorVisible && !nav_tab) { ImGui::SetNavCursorVisible(true); pad_eat |= pad_hit & (Pad::Dirs | Pad::Ok); }
      else if ((!alive || (nav_tab && !g.NavCursorVisible)) && !over) { pad_goto(PadGo::Home); pad_eat |= pad_hit & (Pad::Dirs | Pad::Ok); }
    }
    // o item com o foco saiu da tela (a build acabou e o botão mudou, por exemplo): o contorno não pode sumir com ele
    pad_lost = !alive && !over && g.NavCursorVisible ? pad_lost + 1 : 0;
    if (pad_lost > 2 && pad_go == PadGo::None) pad_goto(tab == 0 && !nav_list ? PadGo::Main : PadGo::Home);
    // num diálogo também: a conferência da transferência vira o resultado e o Sobre vira as licenças, sem o botão que se apertou
    dlg_lost = !alive && dlg != Dlg::None && !br.open && g.NavCursorVisible ? dlg_lost + 1 : 0;
  } else dlg_lost = 0;
  if (pad_go != PadGo::None && (over || pad_resolve() || ++pad_tries > 120)) { pad_go = PadGo::None; pad_lost = 0; }

  if (pad_side && ++pad_side_n > 2) {  // no Sobre, o link pode estar abaixo do que se vê, e a ImGui não o acha
    if (g.NavId == pad_side_id) focus_on(T("Ver os textos das licenças", "View the license texts"));
    pad_side = 0;
  }
  if (dlg == Dlg::About && !about_lic && (pad_hit & ~pad_eat & Pad::Up)) { pad_side = Pad::Up; pad_side_n = 0; pad_side_id = g.NavId; }
  if (dlg == Dlg::About && about_lic && pad_dy == 0) pad_dy = (float)((int)((pad.down & Pad::Down) != 0) - (int)((pad.down & Pad::Up) != 0)) * S(900) * std::min(io.DeltaTime, 0.05f);  // só há o Voltar: as setas rolam o texto

  // na aba Jogos quem anda é pad_step, e não a ImGui: ela escolhe o vizinho pela distância e, com as seções do painel fechadas, o vão no meio fazia as setas pularem para a lista
  unsigned off = pad_eat;  // o que a ImGui não recebe
  if (tab == 0 && !over && pad_on) {
    unsigned d = pad.down & ~pad_eat & Pad::Dirs, h = pad_hit & ~pad_eat & Pad::Dirs;
    float t0 = pad_held, delay = io.KeyRepeatDelay, rate = io.KeyRepeatRate;
    pad_held = h || !d ? 0 : pad_held + io.DeltaTime;
    if (h || (d && pad_held >= delay && floorf((pad_held - delay) / rate) != floorf((t0 - delay) / rate))) pad_step(h ? h : d);
    off |= Pad::Dirs;
  } else pad_held = 0;

  auto key = [&](ImGuiKey k, unsigned b) {
    if ((pad_hit | pad.down) & b & ~off) io.AddKeyEvent(k, true);
    if (!(pad.down & b) || (off & b)) io.AddKeyEvent(k, false);
  };
  key(ImGuiKey_GamepadDpadUp, Pad::Up);
  key(ImGuiKey_GamepadDpadDown, Pad::Down);
  key(ImGuiKey_GamepadDpadLeft, Pad::Left);
  key(ImGuiKey_GamepadDpadRight, Pad::Right);
  key(ImGuiKey_GamepadFaceDown, Pad::Ok);
  if (pad_hit & Pad::Back && (over || g.ActiveId != 0)) {  // voltar num diálogo, num menu ou num campo de texto é o Esc, que todos já conhecem
    io.AddKeyEvent(ImGuiKey_Escape, true);
    io.AddKeyEvent(ImGuiKey_Escape, false);
    pad_hit &= ~(unsigned)Pad::Back;
  }
  if (over) pad_hit = 0;  // o resto dos botões é da tela de baixo
}

void View::pad_scroll(bool here) {
  if (here && pad_dy != 0) ImGui::SetScrollY(std::max(0.0f, std::min(ImGui::GetScrollY() + pad_dy, ImGui::GetScrollMaxY())));
}

void View::handle_pad() {
  if (!pad_hit || dlg != Dlg::None || br.open) return;
  auto hit = [&](unsigned b) { return (pad_hit & b) != 0; };
  int was = tab;
  if (hit(Pad::LB)) set_tab(0);
  if (hit(Pad::RB)) set_tab(1);
  if (tab != was) return pad_goto(PadGo::Home);
  int step = (int)hit(Pad::RT) - (int)hit(Pad::LT);
  if (tab == 1) {
    if (tr.busy()) return;
    ImGuiContext &g = *ImGui::GetCurrentContext();
    if (step) {  // a caixa do lado em que está o foco
      ImRect r = g.NavWindow ? ImGui::WindowRectRelToAbs(g.NavWindow, g.NavWindow->NavRectRel[0]) : ImRect();
      int k = r.GetCenter().x > ImGui::GetIO().DisplaySize.x * 0.5f ? Transfer::TO : Transfer::FROM;
      if (tr.ready(k)) tr.set_box(k, tr.side[k].box + step);
    }
    if (hit(Pad::Third)) {  // leva os escolhidos (ou só este), ou devolve quem já está separado
      int back = nav_k == Transfer::TO ? tr.staged_to(nav_pos) : nav_k == Transfer::FROM ? tr.staged_from(nav_pos) : -1;
      if (back >= 0) tr.unstage(back);
      else {
        if (nav_k == Transfer::FROM && !tr.chosen(nav_pos)) tr.click(nav_k, nav_pos, true);
        std::vector<int> v = tr.sel;
        std::sort(v.begin(), v.end());
        if (!v.empty()) tr.stage(v, nav_k == Transfer::TO ? nav_pos : tr.side[Transfer::TO].box * PKN_BOX_SLOTS);
      }
    }
    if (hit(Pad::Back)) {
      if (!tr.sel.empty()) tr.sel.clear();
      else pad_goto(PadGo::Home);
    }
    return;
  }
  int gi = app.selected;
  if (hit(Pad::Start)) {  // joga o que está com o contorno, se ele estiver na lista; senão, o escolhido
    ImGuiContext &g = *ImGui::GetCurrentContext();
    if (nav_card >= 0 && g.NavCursorVisible && nav_card != gi) select(gi = nav_card);
    if (gi >= 0) {
      Game &gm = app.games[(size_t)gi];
      if (gm.build == Build::Ready && !gm.g->soon) { if (!app.opening()) app.play(gi, gm.profile); }
      else if (gm.build != Build::Building) app.toast(gm.build == Build::Outdated ? T("Atualize a build antes de jogar.", "Update the build before playing.") : T("Crie a build deste jogo antes de jogar.", "Create this game's build before playing."));
    }
    return;
  }
  if (step && gi >= 0 && app.games[(size_t)gi].build == Build::Ready) {
    Game &gm = app.games[(size_t)gi];
    int p = gm.profile;
    for (int i = 0; i < 4; i++) {
      p = (p - 1 + step + 4) % 4 + 1;
      if (!gm.prof[p - 1].open) break;
    }
    if (p != gm.profile && !gm.prof[p - 1].open) app.set_profile(gi, p);
  }
  if (hit(Pad::Back)) {
    if (nav_list && query[0]) query[0] = 0;
    pad_goto(PadGo::Home);
  }
}
