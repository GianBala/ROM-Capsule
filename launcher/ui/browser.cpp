#include "lang.hpp"
#include "browser.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>

#include "app.hpp"
#include "widgets.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

static fs::path to_path(const std::string &s) { return fs::u8path(s); }

static std::string lower(std::string s) {
  for (auto &c : s) c = (char)tolower((unsigned char)c);
  return s;
}

static bool is_root_list(const std::string &d) { return d.empty(); }

static void list_dir(Browser &b) {
  b.ents.clear();
  b.error.clear();
  if (is_root_list(b.dir)) {
#ifdef _WIN32
    DWORD m = GetLogicalDrives();
    for (int i = 0; i < 26; i++)
      if (m & (1u << i)) b.ents.push_back({std::string(1, (char)('A' + i)) + ":\\", true, 0});
    return;
#else
    b.dir = "/";
#endif
  }
  std::error_code ec;
  fs::directory_iterator it(to_path(b.dir), fs::directory_options::skip_permission_denied, ec), end;
  if (ec) { b.error = T("Não foi possível abrir esta pasta.", "Could not open this folder."); return; }
  std::string want = lower(b.ext);
  for (; it != end; it.increment(ec)) {
    if (ec) break;
    std::error_code e2;
    bool d = it->is_directory(e2);
    std::string n = it->path().filename().u8string();
    if (n.empty() || n[0] == '.') continue;
    if (!d && !b.want_folder && !b.all_files && !want.empty()) {
      std::string x = lower(it->path().extension().u8string());
      if (x != "." + want) continue;
    }
    if (!d && b.want_folder) continue;
    uint64_t sz = 0;
    if (!d) sz = (uint64_t)it->file_size(e2);
    b.ents.push_back({n, d, sz});
  }
  std::sort(b.ents.begin(), b.ents.end(), [](const Browser::Ent &a, const Browser::Ent &c) {
    if (a.is_dir != c.is_dir) return a.is_dir;
    return lower(a.name) < lower(c.name);
  });
}

void browser_open(Browser &b, bool folder, const std::string &title, const std::string &start_dir, const std::string &ext) {
  b.open = true;
  b.opened_now = true;
  b.want_folder = folder;
  b.title = title;
  b.ext = ext;
  b.all_files = false;
  std::string d = start_dir;
  std::error_code ec;
  if (d.empty() || !fs::is_directory(to_path(d), ec)) {
    char h[2048];  // pkn_getenv devolve UTF-8 (o getenv do Windows devolve a página de código ANSI e quebra com um usuário "João")
    d = (pkn_getenv("USERPROFILE", h, sizeof h) == 0 || pkn_getenv("HOME", h, sizeof h) == 0) ? h : "";
  }
  b.dir = d;
  b.input = d;
  b.dirty = true;
}

static std::string parent_of(const std::string &d) {
  if (d.empty()) return d;
#ifdef _WIN32
  if (d.size() <= 3 && d.size() >= 2 && d[1] == ':') return "";  // raiz do disco: volta à lista de discos
#endif
  if (d == "/") return d;
  std::string t = d;
  while (t.size() > 1 && (t.back() == '/' || t.back() == '\\')) t.pop_back();
  size_t k = t.find_last_of("/\\");
  if (k == std::string::npos) return "";
  if (k == 0) return "/";
#ifdef _WIN32
  if (k == 2 && t[1] == ':') return t.substr(0, 3);
#endif
  return t.substr(0, k);
}

static void go(Browser &b, const std::string &d) {
  b.dir = d;
  b.input = d;
  b.dirty = true;
}

BrowseResult browser_draw(Browser &b, std::string &out) {
  const Theme &t = theme();
  BrowseResult res = BrowseResult::None;
  ImGuiIO &io = ImGui::GetIO();
  if (b.opened_now) { ImGui::OpenPopup("##browser"); b.opened_now = false; }
  if (b.dirty) { list_dir(b); b.dirty = false; }
  float W = std::min(S(660), io.DisplaySize.x - S(32)), H = std::min(S(560), io.DisplaySize.y - S(40));
  ImGui::SetNextWindowSize(ImVec2(W, H));
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(12));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, S(1));
  if (ImGui::BeginPopupModal("##browser", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar)) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    float pad = S(16);
    // cabeçalho
    ImGui::SetCursorPos(ImVec2(pad, S(12)));
    ImGui::Dummy(ImVec2(W - pad * 2, line_h(13)));
    text_draw(dl, g_bold, 13, ImVec2(wp.x + pad, wp.y + S(12)), t.fg, b.title.c_str(), W - pad * 2);
    float hy = S(12) + line_h(13) + S(12);
    hline(dl, wp.x, wp.x + W, wp.y + hy, t.line);
    // caminho
    ImGui::SetCursorPos(ImVec2(pad, hy + S(10)));
    BtnOpt up;
    if (Btn(T("Subir", "Up"), up)) go(b, parent_of(b.dir));
    ImGui::SameLine(0, S(8));
    ImGui::SetNextItemWidth(W - pad * 2 - ImGui::GetCursorPosX() + pad);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, input_pad(10));
    char buf[1024];
    snprintf(buf, sizeof buf, "%s", b.input.c_str());
    ImGui::PushStyleColor(ImGuiCol_Border, col4(t.line_strong));
    bool entrou = ImGui::InputText("##dir", buf, sizeof buf, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    track("browser:caminho");
    if (entrou) {
      std::error_code ec;
      if (fs::is_directory(to_path(buf), ec)) go(b, buf);
      else b.input = buf;
    } else b.input = buf;
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    // lista
    float top = ImGui::GetCursorPosY() + S(8), foot = S(54);
    ImGui::SetCursorPos(ImVec2(S(8), top));
    ImGui::BeginChild("##lista", ImVec2(W - S(16), H - top - foot), ImGuiChildFlags_None, ImGuiWindowFlags_None);
    ImDrawList *cl = ImGui::GetWindowDrawList();
    if (!b.error.empty()) Hint(b.error.c_str(), t.bad);
    if (b.ents.empty() && b.error.empty()) Hint(b.want_folder ? T("Nenhuma subpasta aqui. Use “Escolher esta pasta” para usar a pasta aberta.", "No subfolders here. Use “Choose this folder” to use the open folder.") : T("Nenhum arquivo deste tipo aqui. Marque “Todos os arquivos” para ver os outros.", "No files of this type here. Tick “All files” to see the others."), t.muted);
    float rowh = S(34);
    for (size_t i = 0; i < b.ents.size(); i++) {
      const Browser::Ent &e = b.ents[i];
      ImVec2 p = ImGui::GetCursorScreenPos();
      float w = ImGui::GetContentRegionAvail().x;
      ImGui::PushID((int)i);
      bool click = ImGui::InvisibleButton("##e", ImVec2(w, rowh), ImGuiButtonFlags_EnableNav);
      track("linha:" + std::to_string(i));
      ImGui::PopID();
      bool hov = ImGui::IsItemHovered();
      if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
      if (hov || ImGui::IsItemFocused()) {
        cl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowh), t.inset, S(8));
        cl->AddRect(p, ImVec2(p.x + w, p.y + rowh), t.line, S(8), 0, S(1));
      }
      draw_icon(cl, e.is_dir ? Icon::Folder : Icon::File, ImVec2(p.x + S(20), p.y + rowh * 0.5f), S(20), t.muted);
      cl->PushClipRect(ImVec2(p.x + S(38), p.y), ImVec2(p.x + w - S(90), p.y + rowh), true);
      cl->AddText(g_font, F(13), ImVec2(p.x + S(38), p.y + rowh * 0.5f - S(13) * 0.57f), t.fg, e.name.c_str());
      cl->PopClipRect();
      if (!e.is_dir) {
        char sz[40];
        pkn_fmt_bytes(e.size, sz, sizeof sz);
        float sw = text_w(g_font, 13, sz);
        cl->AddText(g_font, F(13), ImVec2(p.x + w - S(12) - sw, p.y + rowh * 0.5f - S(12) * 0.57f), t.faint, sz);
      }
      if (click) {
        if (e.is_dir) {
          std::string nd = is_root_list(b.dir) ? e.name : (b.dir.back() == '/' || b.dir.back() == '\\') ? b.dir + e.name : b.dir + PKN_SEP + e.name;
          go(b, nd);
          break;
        }
        out = (b.dir.back() == '/' || b.dir.back() == '\\') ? b.dir + e.name : b.dir + PKN_SEP + e.name;
        res = BrowseResult::Chosen;
      }
    }
    ImGui::EndChild();
    // rodapé
    hline(dl, wp.x, wp.x + W, wp.y + H - foot, t.line);
    ImGui::SetCursorPos(ImVec2(pad, H - foot + S(10)));
    if (!b.want_folder) {
      if (Check(T("Todos os arquivos", "All files"), &b.all_files)) b.dirty = true;
    }
    BtnOpt ok;
    ok.primary = true;
    ok.disabled = is_root_list(b.dir);
    float bw = btn_width(T("Cancelar", "Cancel")) + (b.want_folder ? S(10) + btn_width(T("Escolher esta pasta", "Choose this folder"), ok) : 0);
    ImGui::SetCursorPos(ImVec2(W - pad - bw, H - foot + S(8)));
    if (Btn(T("Cancelar", "Cancel"))) res = BrowseResult::Canceled;
    if (b.want_folder) {
      ImGui::SameLine(0, S(10));
      if (Btn(T("Escolher esta pasta", "Choose this folder"), ok)) { out = b.dir; res = BrowseResult::Chosen; }
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsAnyItemActive()) res = BrowseResult::Canceled;
    if (res != BrowseResult::None) { ImGui::CloseCurrentPopup(); b.open = false; }
    ImGui::EndPopup();
  }
  ImGui::PopStyleVar(3);
  return res;
}
