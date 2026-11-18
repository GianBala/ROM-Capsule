#include "fonts.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core.hpp"
#include "imgui.h"
#include "theme.hpp"

namespace {

// os dados das fontes precisam viver tanto quanto o atlas da ImGui (o programa inteiro)
std::vector<std::vector<uint8_t>> &store() {
  static std::vector<std::vector<uint8_t>> s;
  return s;
}

bool read_file(const std::string &path, std::vector<uint8_t> &out) {
  uint64_t n;
  if (pkn_file_size(path.c_str(), &n) != 0 || n < 1000 || n > ((uint64_t)64 << 20)) return false;
  FILE *f = pkn_fopen(path.c_str(), "rb");
  if (!f) return false;
  out.resize((size_t)n);
  bool ok = fread(out.data(), 1, out.size(), f) == out.size();
  fclose(f);
  // só TrueType (0x00010000, "true") ou coleção ("ttcf"): o rasterizador da ImGui não lê OpenType com contornos CFF
  if (ok) ok = out.size() > 4 && ((out[0] == 0 && out[1] == 1 && out[2] == 0 && out[3] == 0) || !memcmp(out.data(), "true", 4) || !memcmp(out.data(), "ttcf", 4));
  if (!ok) out.clear();
  return ok;
}

ImFont *add(const std::vector<uint8_t> &d) {
  ImFontConfig cfg;
  cfg.FontDataOwnedByAtlas = false;
  cfg.RasterizerMultiply = 1.35f;  // o texto pequeno sem ajuste fino do ClearType fica fraco: um pouco mais de corpo
  return ImGui::GetIO().Fonts->AddFontFromMemoryTTF((void *)d.data(), (int)d.size(), 0.0f, &cfg);
}

#ifdef _WIN32
std::vector<std::pair<std::string, std::string>> candidates() {
  char w[1024];
  std::string dir = "C:\\Windows";
  if (pkn_getenv("WINDIR", w, sizeof w) == 0 || pkn_getenv("SystemRoot", w, sizeof w) == 0) dir = w;
  dir += "\\Fonts\\";
  return {{dir + "arial.ttf", dir + "arialbd.ttf"}, {dir + "segoeui.ttf", dir + "segoeuib.ttf"}, {dir + "tahoma.ttf", dir + "tahomabd.ttf"}, {dir + "verdana.ttf", dir + "verdanab.ttf"}};
}
#else
// a fonte que o fontconfig escolheria para "sans-serif" (a do tema do usuário), em regular e em negrito
std::string fc_match(const char *pattern) {
  std::string cmd = std::string("fc-match -f '%{file}' '") + pattern + "' 2>/dev/null";
  FILE *p = popen(cmd.c_str(), "r");
  if (!p) return "";
  char b[1024] = "";
  size_t n = fread(b, 1, sizeof b - 1, p);
  pclose(p);
  b[n] = 0;
  return b;
}

std::vector<std::pair<std::string, std::string>> candidates() {
  std::vector<std::pair<std::string, std::string>> c;
  const char *fixed[][2] = {
      {"/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"},
      {"/usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf", "/usr/share/fonts/liberation-sans/LiberationSans-Bold.ttf"},
      {"/usr/share/fonts/liberation/LiberationSans-Regular.ttf", "/usr/share/fonts/liberation/LiberationSans-Bold.ttf"},
      {"/usr/share/fonts/TTF/LiberationSans-Regular.ttf", "/usr/share/fonts/TTF/LiberationSans-Bold.ttf"},
      {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"},
      {"/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf", "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf"},
      {"/usr/share/fonts/TTF/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf"},
      {"/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"},
      {"/usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf", "/usr/share/fonts/liberation-sans/LiberationSans-Bold.ttf"},
      {"/usr/share/fonts/liberation/LiberationSans-Regular.ttf", "/usr/share/fonts/liberation/LiberationSans-Bold.ttf"},
      {"/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"},
      {"/usr/share/fonts/google-noto/NotoSans-Regular.ttf", "/usr/share/fonts/google-noto/NotoSans-Bold.ttf"},
      {"/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf", "/usr/share/fonts/truetype/ubuntu/Ubuntu-B.ttf"},
  };
  for (auto &f : fixed) c.push_back({f[0], f[1]});
  std::string r = fc_match("sans-serif"), b = fc_match("sans-serif:bold");  // depois das de sempre: a fonte "sans-serif" que o fontconfig indica
  if (!r.empty()) c.push_back({r, b.empty() ? r : b});
  return c;
}
#endif

}  // namespace

std::string load_fonts(bool allow_system) {
  ImGuiIO &io = ImGui::GetIO();
  std::string used;
  if (allow_system) {
    for (auto &c : candidates()) {
      std::vector<uint8_t> reg, bold;
      if (!read_file(c.first, reg)) continue;
      if (c.second == c.first || !read_file(c.second, bold)) bold = reg;
      store().push_back(std::move(reg));
      store().push_back(std::move(bold));
      g_font = add(store()[store().size() - 2]);
      g_bold = add(store()[store().size() - 1]);
      if (g_font && g_bold) { used = c.first; break; }
    }
  }
  if (!g_font || !g_bold) {  // nenhuma fonte do sistema: a da própria ImGui
    ImFontConfig cfg;
    g_font = io.Fonts->AddFontDefaultVector(&cfg);
    g_bold = g_font;
    used.clear();
  }
  return used;
}
