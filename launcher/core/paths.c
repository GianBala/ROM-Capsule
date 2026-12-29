#include "paths.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#else
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "plat.h"

#define SOCK_MAX 107 /* sun_path tem 108 bytes, com o zero */

void pkn_join(char *out, size_t n, const char *dir, const char *name) { snprintf(out, n, "%s%c%s", dir, PKN_SEP, name); }

static int put(char *out, size_t n, const char *fmt, const char *a, const char *b) {
  int r = snprintf(out, n, fmt, a, b);
  return (r < 0 || (size_t)r >= n) ? -1 : 0;
}

#ifdef _WIN32
int pkn_getenv(const char *name, char *out, size_t n) {
  wchar_t wn[128], w[2048];
  if (!MultiByteToWideChar(CP_UTF8, 0, name, -1, wn, 128)) return -1;
  DWORD len = GetEnvironmentVariableW(wn, w, 2048);
  if (len == 0 || len >= 2048) return -1;
  return WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)n, NULL, NULL) ? 0 : -1;
}

static int known_folder(const KNOWNFOLDERID *id, char *out, size_t n) {
  PWSTR w = NULL;
  if (FAILED(SHGetKnownFolderPath(id, KF_FLAG_CREATE, NULL, &w)) || !w) return -1;
  int ok = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)n, NULL, NULL);
  CoTaskMemFree(w);
  return ok ? 0 : -1;
}

int pkn_path_launcher_config_dir(char *out, size_t n) {
  char a[1500];
  return pkn_getenv("APPDATA", a, sizeof a) == 0 ? put(out, n, "%s\\%s", a, "rom-capsule-launcher") : -1;
}
int pkn_path_default_exe_dir(char *out, size_t n) {
  char a[1500];
  return pkn_getenv("LOCALAPPDATA", a, sizeof a) == 0 ? put(out, n, "%s\\%s", a, "ROM-Capsule\\games") : -1;
}
int pkn_path_default_data_dir(const char *game_dir, char *out, size_t n) {
  char a[1500];
  return pkn_getenv("APPDATA", a, sizeof a) == 0 ? put(out, n, "%s\\%s", a, game_dir) : -1;
}
int pkn_path_default_rom_dir(const char *game_dir, char *out, size_t n) {
  char a[1500];
  return pkn_getenv("LOCALAPPDATA", a, sizeof a) == 0 ? put(out, n, "%s\\%s", a, game_dir) : -1;
}
int pkn_path_link_sock(const char *name, char *out, size_t n) {
  char a[1500], d[1600];
  if (pkn_getenv("LOCALAPPDATA", a, sizeof a) != 0) return -1;
  snprintf(d, sizeof d, "%s\\rom-capsule", a);
  if (strlen(d) + strlen(name) + 11 > SOCK_MAX || pkn_mkdir_p(d) != 0) return -1; /* 11 = "\link-" e ".sock" */
  return put(out, n, "%s\\link-%s.sock", d, name);
}
int pkn_path_desktop_dir(char *out, size_t n) {
  if (pkn_getenv("PKN_DESKTOP_DIR", out, n) == 0) return 0;
  return known_folder(&FOLDERID_Desktop, out, n); /* respeita a Área de Trabalho redirecionada pelo OneDrive */
}
int pkn_path_menu_dir(char *out, size_t n) {
  if (pkn_getenv("PKN_MENU_DIR", out, n) == 0) return 0;
  char p[1500];
  return known_folder(&FOLDERID_Programs, p, sizeof p) == 0 ? put(out, n, "%s\\%s", p, "ROM Capsule") : -1; /* uma subpasta: o winpack.c só apaga atalhos da raiz do menu */
}

#else /* Linux */
int pkn_getenv(const char *name, char *out, size_t n) {
  const char *v = getenv(name);
  if (!v || !*v || strlen(v) >= n) return -1;
  snprintf(out, n, "%s", v);
  return 0;
}

int pkn_path_link_sock(const char *name, char *out, size_t n) {
  char x[1500], d[1600];
  struct stat st;
  if (pkn_getenv("XDG_RUNTIME_DIR", x, sizeof x) == 0 && strlen(x) < 60) snprintf(d, sizeof d, "%s/rom-capsule", x);
  else snprintf(d, sizeof d, "/tmp/rom-capsule-%u", (unsigned)getuid());
  if (strlen(d) + strlen(name) + 11 > SOCK_MAX) return -1;
  if (mkdir(d, 0700) != 0 && errno != EEXIST) return -1;
  if (lstat(d, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid() || (st.st_mode & 077)) return -1; /* em /tmp outra pessoa poderia ter plantado a pasta */
  return put(out, n, "%s/link-%s.sock", d, name);
}

static int xdg(const char *var, const char *fallback_under_home, char *out, size_t n) {
  char v[1500];
  if (pkn_getenv(var, v, sizeof v) == 0) return put(out, n, "%s%s", v, "");
  char h[1500];
  if (pkn_getenv("HOME", h, sizeof h) != 0) return -1;
  return put(out, n, "%s/%s", h, fallback_under_home);
}

int pkn_path_launcher_config_dir(char *out, size_t n) {
  char b[1500];
  if (xdg("XDG_CONFIG_HOME", ".config", b, sizeof b) != 0) return -1;
  return put(out, n, "%s/%s", b, "rom-capsule-launcher");
}
int pkn_path_default_exe_dir(char *out, size_t n) {
  char b[1500];
  if (xdg("XDG_DATA_HOME", ".local/share", b, sizeof b) != 0) return -1;
  return put(out, n, "%s/%s", b, "rom-capsule/games");
}
int pkn_path_default_data_dir(const char *game_dir, char *out, size_t n) {
  char b[1500];
  if (xdg("XDG_DATA_HOME", ".local/share", b, sizeof b) != 0) return -1;
  return put(out, n, "%s/%s", b, game_dir);
}
int pkn_path_default_rom_dir(const char *game_dir, char *out, size_t n) { return pkn_path_default_data_dir(game_dir, out, n); }

/* a área de trabalho: XDG_DESKTOP_DIR de ~/.config/user-dirs.dirs (o que o xdg-user-dir lê) ou ~/Desktop */
int pkn_path_desktop_dir(char *out, size_t n) {
  if (pkn_getenv("PKN_DESKTOP_DIR", out, n) == 0) return 0;
  char h[1500], cfg[1500], f[3100];
  if (pkn_getenv("HOME", h, sizeof h) != 0) return -1;
  if (xdg("XDG_CONFIG_HOME", ".config", cfg, sizeof cfg) == 0) {
    snprintf(f, sizeof f, "%s/user-dirs.dirs", cfg);
    FILE *fp = fopen(f, "r");
    if (fp) {
      char line[3100];
      while (fgets(line, sizeof line, fp)) {
        char *p = strstr(line, "XDG_DESKTOP_DIR=\"");
        if (!p || p != line) continue;
        p += strlen("XDG_DESKTOP_DIR=\"");
        char *q = strrchr(p, '"');
        if (!q) continue;
        *q = 0;
        if (strncmp(p, "$HOME", 5) == 0) put(out, n, "%s%s", h, p + 5);
        else put(out, n, "%s%s", p, "");
        fclose(fp);
        return out[0] ? 0 : -1;
      }
      fclose(fp);
    }
  }
  return put(out, n, "%s/%s", h, "Desktop");
}
int pkn_path_menu_dir(char *out, size_t n) {
  if (pkn_getenv("PKN_MENU_DIR", out, n) == 0) return 0;
  char b[1500];
  if (xdg("XDG_DATA_HOME", ".local/share", b, sizeof b) != 0) return -1;
  return put(out, n, "%s/%s", b, "applications");
}
#endif
