#pragma once
// O navegador de arquivos e pastas do próprio launcher: a reserva para quando o sistema não tem diálogo nativo (Linux sem portal nem zenity). Também serve às capturas de tela.
#include <cstdint>
#include <string>
#include <vector>

struct Browser {
  bool open = false;
  bool want_folder = false;
  bool all_files = false;
  bool opened_now = false;
  std::string title, dir, input, ext, note;
  struct Ent { std::string name; bool is_dir; uint64_t size; };
  std::vector<Ent> ents;
  bool dirty = true;
  std::string error;
};

enum class BrowseResult { None, Chosen, Canceled };

void browser_open(Browser &b, bool folder, const std::string &title, const std::string &start_dir, const std::string &ext);
BrowseResult browser_draw(Browser &b, std::string &out);  // chame todo quadro enquanto b.open
