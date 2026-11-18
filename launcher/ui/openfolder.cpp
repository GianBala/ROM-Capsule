#include "openfolder.hpp"

#include <SDL3/SDL.h>

#include "core.hpp"

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>

bool open_folder(const std::string &utf8_dir) {
  if (utf8_dir.empty()) return false;
  std::string d = utf8_dir;
  for (auto &c : d) if (c == '/') c = '\\';  // o Explorador espera barras invertidas
  int n = MultiByteToWideChar(CP_UTF8, 0, d.c_str(), -1, nullptr, 0);
  if (n <= 0) return false;
  std::wstring w((size_t)n - 1, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, d.c_str(), -1, &w[0], n);
  HINSTANCE r = ShellExecuteW(nullptr, L"explore", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  if ((INT_PTR)r > 32) return true;
  r = ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);  // sem o verbo "explore" (ambientes sem shell completo)
  return (INT_PTR)r > 32;
}

#else
#include <fcntl.h>
#include <unistd.h>

static bool spawn_detached(const char *prog, const char *a1, const char *a2) {
  pid_t pid = fork();
  if (pid < 0) return false;
  if (pid == 0) {
    setsid();
    int nul = open("/dev/null", O_RDWR);
    if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); }
    if (a2) execlp(prog, prog, a1, a2, (char *)nullptr);
    else execlp(prog, prog, a1, (char *)nullptr);
    _exit(127);
  }
  return true;  // o gerenciador de arquivos abre sozinho; quem o pediu não espera por ele
}

bool open_folder(const std::string &utf8_dir) {
  if (utf8_dir.empty()) return false;
  char url[4096];
  if (pkn_file_url(utf8_dir.c_str(), url, sizeof url) == 0 && SDL_OpenURL(url)) return true;
  if (spawn_detached("xdg-open", utf8_dir.c_str(), nullptr)) return true;
  return spawn_detached("gio", "open", utf8_dir.c_str());
}
#endif
