#define _FILE_OFFSET_BITS 64
#include "packrun.h"

#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define SEP '\\'
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#define SEP '/'
#endif

#define PATH_MAX_ 1500

static void seterr(char *err, size_t n, const char *fmt, ...) {
  if (!err || !n) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, n, fmt, ap);
  va_end(ap);
}

/* copia s para o bloco `*pool` (já dimensionado) e avança */
static char *put(char **pool, const char *s) {
  size_t n = strlen(s) + 1;
  char *r = *pool;
  memcpy(r, s, n);
  *pool += n;
  return r;
}

static int is_sep(char c) { return c == '/' || (SEP == '\\' && c == '\\'); }

/* ---------- a API de arquivos do sistema (caminhos em UTF-8) ---------- */
#ifdef _WIN32
static wchar_t *widen(const char *s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
  if (n <= 0) return NULL;
  wchar_t *w = malloc((size_t)n * sizeof *w);
  if (w) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
  return w;
}
static FILE *fopen_u8(const char *p, const char *mode) {
  wchar_t *w = widen(p), *m = widen(mode);
  FILE *f = (w && m) ? _wfopen(w, m) : NULL;
  free(w);
  free(m);
  return f;
}
static int size_u8(const char *p, uint64_t *size) {
  wchar_t *w = widen(p);
  WIN32_FILE_ATTRIBUTE_DATA d;
  BOOL ok = w && GetFileAttributesExW(w, GetFileExInfoStandard, &d) && !(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
  free(w);
  if (!ok) return -1;
  *size = ((uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow;
  return 0;
}
static int remove_u8(const char *p) { wchar_t *w = widen(p); BOOL ok = w && DeleteFileW(w); free(w); return ok ? 0 : -1; }
static int rmdir_u8(const char *p) { wchar_t *w = widen(p); BOOL ok = w && RemoveDirectoryW(w); free(w); return ok ? 0 : -1; } /* só apaga pasta vazia */
static int mkdir1(const char *p) { /* 0 se a pasta existe depois da chamada */
  wchar_t *w = widen(p);
  BOOL ok = w && (CreateDirectoryW(w, NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
  free(w);
  return ok ? 0 : -1;
}
static int is_dir(const char *p) {
  wchar_t *w = widen(p);
  DWORD a = w ? GetFileAttributesW(w) : INVALID_FILE_ATTRIBUTES;
  free(w);
  return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static void cleanup_roms(const char *dir, const char *keep) { /* apaga rom-* e rom-*.tmp* que não sejam `keep` (só o nome, sem pasta) */
  char pat[PATH_MAX_ + 32];
  snprintf(pat, sizeof pat, "%s\\rom-*", dir);
  wchar_t *w = widen(pat);
  if (!w) return;
  WIN32_FIND_DATAW fd;
  HANDLE h = FindFirstFileW(w, &fd);
  free(w);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    char name[1200];
    if (!WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, name, sizeof name, NULL, NULL)) continue;
    if (!strcmp(name, keep) || name[0] == '.' || strncmp(name, "rom-", 4) != 0 || (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue; /* o FindFirstFile também casa o nome curto 8.3: o .rom-id apareceria aqui */
    char full[PATH_MAX_ + 1300];
    snprintf(full, sizeof full, "%s\\%s", dir, name);
    remove_u8(full); /* uma ROM aberta por outra janela não apaga: deixa */
  } while (FindNextFileW(h, &fd));
  FindClose(h);
}
#else
static FILE *fopen_u8(const char *p, const char *mode) { return fopen(p, mode); }
static int size_u8(const char *p, uint64_t *size) {
  struct stat st;
  if (stat(p, &st) != 0 || !S_ISREG(st.st_mode)) return -1;
  *size = (uint64_t)st.st_size;
  return 0;
}
static int remove_u8(const char *p) { return remove(p) == 0 ? 0 : -1; }
static int rmdir_u8(const char *p) { return rmdir(p) == 0 ? 0 : -1; } /* só apaga pasta vazia */
static int mkdir1(const char *p) { return (mkdir(p, 0777) == 0 || errno == EEXIST) ? 0 : -1; }
static int is_dir(const char *p) { struct stat st; return stat(p, &st) == 0 && S_ISDIR(st.st_mode); }
static void cleanup_roms(const char *dir, const char *keep) {
  DIR *d = opendir(dir);
  if (!d) return;
  struct dirent *e;
  while ((e = readdir(d))) {
    if (strncmp(e->d_name, "rom-", 4) != 0 || !strcmp(e->d_name, keep)) continue;
    char full[PATH_MAX_ + 300];
    snprintf(full, sizeof full, "%s/%s", dir, e->d_name);
    struct stat st;
    if (stat(full, &st) == 0 && S_ISREG(st.st_mode)) remove(full);
  }
  closedir(d);
}
#endif

/* cria a pasta e as que faltam acima dela */
static int mkdir_p(const char *dir) {
  char t[PATH_MAX_];
  if (snprintf(t, sizeof t, "%s", dir) >= (int)sizeof t) return -1;
  size_t n = strlen(t), start = 1;
#ifdef _WIN32
  if (n >= 3 && t[1] == ':' && is_sep(t[2])) start = 3; /* "C:\" não se cria */
#endif
  for (size_t i = start; i <= n; i++) {
    if (t[i] && !is_sep(t[i])) continue;
    char c = t[i];
    t[i] = 0;
    mkdir1(t); /* os erros dos degraus de cima não importam: vale o do último */
    t[i] = c;
    if (!c) break;
  }
  return is_dir(dir) ? 0 : -1;
}

static void join(char *out, size_t n, const char *dir, const char *name) { snprintf(out, n, "%s%c%s", dir, SEP, name); }

static void strip_trailing_sep(char *s) {
  size_t n = strlen(s);
  while (n > 1 && is_sep(s[n - 1]) && !(n == 3 && s[1] == ':')) s[--n] = 0;
}

int pack_peek(const char *exe, PknPackInfo *info, char *err, size_t errn) {
  uint64_t size;
  FILE *f = size_u8(exe, &size) == 0 ? fopen_u8(exe, "rb") : NULL;
  if (!f) { seterr(err, errn, "não foi possível ler o próprio executável (%s)", exe); return PKN_TRAILER_BAD; }
  int rc = pkn_trailer_read(f, size, info, err, errn);
  fclose(f);
  return rc;
}

/* Versões anteriores extraíam a ROM para a pasta dos dados (rom-<id>.<ext>, ou <Nome>.<ext> com o marcador oculto .rom-id ao lado). Agora o motor lê a ROM de dentro do
 * executável, então o que ficou lá seria uma cópia a mais no disco: apaga. Só toca no que o próprio empacotamento criava: os rom-*, e o <Nome>.<ext> do jogo quando o marcador
 * .rom-id está na mesma pasta; a pasta rom/ do modo organizado sai se ficou vazia. Uma ROM aberta por outra janela (de um executável antigo) não apaga no Windows: fica. */
static void cleanup_extracted(const char *romd, const char *game_name, const char *ext, int drop_dir) {
  cleanup_roms(romd, "");
  char marker[PATH_MAX_ + 40];
  uint64_t sz;
  join(marker, sizeof marker, romd, ".rom-id");
  if (size_u8(marker, &sz) == 0) {
    if (game_name && *game_name) { /* "Pokémon Red.gb": o nome do jogo, sem os caracteres que um nome de arquivo não aceita */
      char clean[128], romn[200], rom[PATH_MAX_ + 260];
      size_t c = 0;
      for (const char *s = game_name; *s && c + 1 < sizeof clean; s++) clean[c++] = strchr("<>:\"/\\|?*", *s) ? '-' : *s;
      clean[c] = 0;
      snprintf(romn, sizeof romn, "%s.%s", clean, ext);
      join(rom, sizeof rom, romd, romn);
      remove_u8(rom);
    }
    remove_u8(marker);
  }
  if (drop_dir) rmdir_u8(romd);
}

int pack_run(const PackEnv *env, int *argc, char ***argv, PknPackInfo *info, char *err, size_t errn) {
  PknPackInfo i;
  int pk = pack_peek(env->exe, &i, err, errn);
  if (pk != PKN_TRAILER_OK) { if (pk == PKN_TRAILER_NONE) seterr(err, errn, "o executável não tem ROM embutida"); return -1; }
  if (info) *info = i;

  const int custom = i.data_dir[0] != 0;
  char data[PATH_MAX_], romd[PATH_MAX_ + 16];
  if (custom && !strcmp(i.data_dir, ".")) { /* modo portátil: a pasta do próprio executável */
    snprintf(data, sizeof data, "%s", env->exe);
    char *cut = NULL;
    for (char *p = data; *p; p++) if (is_sep(*p)) cut = p;
    if (cut) *cut = 0; else snprintf(data, sizeof data, ".");
    if (cut == data) snprintf(data, sizeof data, "%c", SEP); /* o executável na raiz */
  } else {
    if (snprintf(data, sizeof data, "%s", custom ? i.data_dir : env->data_dir) >= (int)sizeof data) { seterr(err, errn, "O caminho da pasta dos dados é longo demais."); return -1; }
  }
  strip_trailing_sep(data);
  if (!data[0]) { seterr(err, errn, "Não foi possível achar a pasta dos dados do jogo."); return -1; }
  /* com a flag SUBFOLDERS (fora do caminho padrão) a pasta do jogo se organiza: saves/ ao lado do settings.cfg; sem ela, tudo direto na pasta (o que as versões anteriores faziam).
   * A ROM não se extrai mais; rom/ (e a pasta de dados padrão) só entram aqui para apagar o que as versões anteriores extraíram. */
  const int sub = custom && (i.flags & PKN_FLAG_SUBFOLDERS) != 0;
  char savd[PATH_MAX_ + 16];
  snprintf(savd, sizeof savd, "%s", data);
  if (sub) { join(savd, sizeof savd, data, "saves"); join(romd, sizeof romd, data, "rom"); }
  else snprintf(romd, sizeof romd, "%s", custom ? data : env->rom_dir);
  strip_trailing_sep(romd);

  if (mkdir_p(data) != 0) { seterr(err, errn, "Não foi possível criar a pasta dos dados do jogo:\n%s", data); return -1; }
  if (sub && mkdir_p(savd) != 0) { seterr(err, errn, "Não foi possível criar a pasta dos saves:\n%s", savd); return -1; }
  char sav[PATH_MAX_ + 200], cfg[PATH_MAX_ + 200], savn[128];
  snprintf(savn, sizeof savn, "%s.sav", env->game_id);
  join(sav, sizeof sav, savd, savn);
  join(cfg, sizeof cfg, data, "settings.cfg");

  /* o novo argv é UM bloco de memória: o vetor de ponteiros e, logo depois, as strings injetadas. O motor o deixa viver até o fim do processo; quem quiser, libera com um free */
  const size_t nptr = (size_t)*argc + 12, pool_bytes = strlen(env->exe) + 128 + 4 * (PATH_MAX_ + 300);
  char **nv = malloc(nptr * sizeof(char *) + pool_bytes);
  if (!nv) { seterr(err, errn, "Memória insuficiente."); return -1; }
  char *pool = (char *)(nv + nptr);
  int k = 0;
  nv[k++] = (*argv)[0];
  {
    /* nada se extrai, em nenhum sistema: o motor lê a ROM direto de dentro do executável, a partir de onde ela começa (a ROM não ganha uma segunda cópia no disco) */
    char o[32], s[32];
    snprintf(o, sizeof o, "%llu", (unsigned long long)i.rom_offset);
    snprintf(s, sizeof s, "%llu", (unsigned long long)i.rom_size);
    nv[k++] = put(&pool, env->exe);
    nv[k++] = "--rom-offset"; nv[k++] = put(&pool, o);
    nv[k++] = "--rom-size"; nv[k++] = put(&pool, s);
    cleanup_extracted(romd, env->game_name, i.ext, sub); /* o que as versões anteriores extraíram */
  }
  nv[k++] = "--save"; nv[k++] = put(&pool, sav);
  if (custom) { nv[k++] = "--config"; nv[k++] = put(&pool, cfg); } /* fora do caminho padrão o settings.cfg fica ao lado do save */
  for (int a = 1; a < *argc; a++) nv[k++] = (*argv)[a];
  nv[k] = NULL;
  *argv = nv;
  *argc = k;
  return 0;
}
