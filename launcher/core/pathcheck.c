#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lang.h"
#include "paths.h"
#include "plat.h"

#ifdef _WIN32
#include <windows.h>
#define STRICMP _stricmp
#define STRNICMP _strnicmp
#define IS_SEP(c) ((c) == '\\' || (c) == '/')
#else
#include <strings.h>
#include <sys/statvfs.h>
#include <unistd.h>
#define STRICMP strcasecmp
#define STRNICMP strncasecmp
#define IS_SEP(c) ((c) == '/')
#endif

void pkn_fmt_bytes(uint64_t n, char *out, size_t cap) {
  char tmp[40];
  if (n >= ((uint64_t)1 << 30)) snprintf(tmp, sizeof tmp, "%.2f GiB", (double)n / (double)((uint64_t)1 << 30));
  else if (n >= (1u << 20)) {
    if (n % (1u << 20) == 0) snprintf(tmp, sizeof tmp, "%llu MiB", (unsigned long long)(n >> 20));
    else snprintf(tmp, sizeof tmp, "%.1f MiB", (double)n / (1 << 20));
  } else if (n >= 1024) snprintf(tmp, sizeof tmp, "%llu KiB", (unsigned long long)((n + 512) >> 10));
  else snprintf(tmp, sizeof tmp, "%llu B", (unsigned long long)n);
  for (char *p = tmp; *p; p++) if (*p == '.') *p = ',';
  snprintf(out, cap, "%s", tmp);
}

int pkn_file_url(const char *path, char *out, size_t n) {
  size_t k = 0;
  const char *p = path;
#define PUT(c) do { if (k + 1 >= n) return -1; out[k++] = (char)(c); } while (0)
  const char *prefix = "file://";
#ifdef _WIN32
  if (p[0] == '\\' && p[1] == '\\') p += 2;  /* compartilhamento de rede: file://servidor/compartilhamento/... */
  else prefix = "file:///";                  /* C:\x -> file:///C:/x */
#endif
  for (const char *q = prefix; *q; q++) PUT(*q);
  for (; *p; p++) {
    unsigned char c = (unsigned char)*p;
#ifdef _WIN32
    if (c == '\\') c = '/';
#endif
    if (isalnum(c) && c < 128) PUT(c);
    else if (c == '-' || c == '.' || c == '_' || c == '~' || c == '/' || c == ':') PUT(c);
    else {
      static const char hex[] = "0123456789ABCDEF";
      PUT('%'); PUT(hex[c >> 4]); PUT(hex[c & 15]);
    }
  }
  out[k] = 0;
  return 0;
#undef PUT
}

/* a pasta existente mais próxima de `dir` (ela mesma, ou o primeiro ancestral que existe) */
static int nearest_existing(const char *dir, char *out, size_t n) {
  if (snprintf(out, n, "%s", dir) >= (int)n) return -1;
  size_t len = strlen(out);
  while (len > 0 && IS_SEP(out[len - 1])) out[--len] = 0;
  while (len > 0 && !pkn_is_dir(out)) {
    uint64_t sz;
    if (pkn_file_size(out, &sz) == 0) return -1; /* uma parte do caminho é um arquivo: a pasta nunca poderia ser criada */
    while (len > 0 && !IS_SEP(out[len - 1])) len--;
    while (len > 0 && IS_SEP(out[len - 1])) out[--len] = 0;
    if (len == 0) break;
#ifdef _WIN32
    if (len == 2 && out[1] == ':') { out[len++] = '\\'; out[len] = 0; break; } /* "C:" -> "C:\" */
#endif
  }
  if (len == 0) { out[0] = IS_SEP('/') ? '/' : '.'; out[1] = 0; }
  return pkn_is_dir(out) ? 0 : -1;
}

int pkn_disk_free(const char *path, uint64_t *free_bytes) {
  char d[2048];
  if (nearest_existing(path, d, sizeof d) != 0) return -1;
#ifdef _WIN32
  wchar_t w[2048];
  if (!MultiByteToWideChar(CP_UTF8, 0, d, -1, w, 2048)) return -1;
  ULARGE_INTEGER avail;
  if (!GetDiskFreeSpaceExW(w, &avail, NULL, NULL)) return -1;
  *free_bytes = avail.QuadPart;
  return 0;
#else
  struct statvfs sv;
  if (statvfs(d, &sv) != 0) return -1;
  *free_bytes = (uint64_t)sv.f_bavail * (uint64_t)sv.f_frsize;
  return 0;
#endif
}

/* `dir` começa com `prefixo` terminando num limite de componente? */
static int under(const char *dir, const char *prefixo) {
  size_t n = strlen(prefixo);
  while (n > 1 && IS_SEP(prefixo[n - 1])) n--;
  if (n == 0) return 0;
#ifdef _WIN32
  if (_strnicmp(dir, prefixo, n) != 0) return 0;
#else
  if (strncmp(dir, prefixo, n) != 0) return 0;
#endif
  return dir[n] == 0 || IS_SEP(dir[n]);
}

static int needs_admin(const char *dir) {
#ifdef _WIN32
  static const char *vars[] = {"ProgramFiles", "ProgramFiles(x86)", "ProgramW6432", "SystemRoot", "windir"};
  char v[1500];
  for (size_t i = 0; i < sizeof vars / sizeof *vars; i++) if (pkn_getenv(vars[i], v, sizeof v) == 0 && under(dir, v)) return 1;
  return under(dir, "C:\\Program Files") || under(dir, "C:\\Program Files (x86)") || under(dir, "C:\\Windows");
#else
  static const char *raizes[] = {"/usr", "/opt", "/etc", "/bin", "/sbin", "/lib", "/lib64", "/boot", "/sys", "/proc", "/dev", "/var/lib"};
  for (size_t i = 0; i < sizeof raizes / sizeof *raizes; i++) if (under(dir, raizes[i])) return 1;
  return 0;
#endif
}

static int in_cloud(const char *dir) {
  static const char *nomes[] = {"OneDrive", "Dropbox", "Google Drive", "GoogleDrive", "iCloudDrive", "Nextcloud", "pCloudDrive", "MEGA"};
  char comp[300];
  for (const char *p = dir; *p;) {
    while (*p && IS_SEP(*p)) p++;
    size_t n = 0;
    while (p[n] && !IS_SEP(p[n])) n++;
    if (n == 0) break;
    snprintf(comp, sizeof comp, "%.*s", (int)(n < sizeof comp - 1 ? n : sizeof comp - 1), p);
    for (size_t i = 0; i < sizeof nomes / sizeof *nomes; i++) if (STRICMP(comp, nomes[i]) == 0) return 1;
    if (strlen(comp) > 8 && STRNICMP(comp, "OneDrive", 8) == 0 && (comp[8] == ' ' || comp[8] == '-')) return 1; /* "OneDrive - Empresa", das contas de trabalho */
    p += n;
  }
  return 0;
}

void pkn_path_check(const char *dir, uint64_t need, PknPathCheck *o) {
  memset(o, 0, sizeof *o);
  if (!dir || !*dir) { o->kind = PKN_PC_EMPTY; o->blocks = 1; snprintf(o->msg, sizeof o->msg, PKN_T("Escolha uma pasta para continuar.", "Choose a folder to continue.")); return; }
  if (strlen(dir) > 200) { o->kind = PKN_PC_TOO_LONG; o->blocks = 1; snprintf(o->msg, sizeof o->msg, PKN_T("Caminho longo demais (mais de 200 caracteres). Escolha uma pasta mais curta.", "Path too long (over 200 characters). Choose a shorter folder.")); return; }
  if (needs_admin(dir)) { o->kind = PKN_PC_NEEDS_ADMIN; o->blocks = 1; snprintf(o->msg, sizeof o->msg, PKN_T("Esta pasta exige permissão de administrador. Escolha uma pasta sua, como Documentos.", "This folder needs administrator permission. Choose a folder of your own, such as Documents.")); return; }
  char base[2048], teste[2200];
  if (nearest_existing(dir, base, sizeof base) != 0) { o->kind = PKN_PC_NOT_WRITABLE; o->blocks = 1; snprintf(o->msg, sizeof o->msg, PKN_T("Não foi possível usar esta pasta (uma parte do caminho é um arquivo ou não dá para acessá-la).", "Could not use this folder (part of the path is a file or cannot be accessed).")); return; }
  pkn_join(teste, sizeof teste, base, ".pkn-teste");
  FILE *f = pkn_fopen(teste, "wb");
  if (!f) { o->kind = PKN_PC_NOT_WRITABLE; o->blocks = 1; snprintf(o->msg, sizeof o->msg, PKN_T("Não é possível gravar nesta pasta. Escolha outra, como Documentos.", "Cannot write to this folder. Choose another one, such as Documents.")); return; }
  fclose(f);
  pkn_remove(teste);
  uint64_t livre = 0;
  if (pkn_disk_free(base, &livre) == 0) {
    o->free_bytes = livre;
    if (need && livre < need) {
      char a[40], b[40];
      pkn_fmt_bytes(livre, a, sizeof a);
      pkn_fmt_bytes(need, b, sizeof b);
      o->kind = PKN_PC_LOW_SPACE; o->blocks = 1;
      snprintf(o->msg, sizeof o->msg, PKN_T("Espaço livre insuficiente: sobram %s e esta build precisa de cerca de %s.", "Not enough free space: %s left and this build needs about %s."), a, b);
      return;
    }
  }
  if (in_cloud(dir)) {
    o->kind = PKN_PC_CLOUD;
    snprintf(o->msg, sizeof o->msg, PKN_T("Pasta sincronizada na nuvem. Os saves e o arquivo de trava podem ser enviados no meio do jogo.", "Cloud-synced folder. Saves and the lock file may be uploaded mid-game."));
  }
}
