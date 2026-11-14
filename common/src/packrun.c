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

#define CHUNK (1u << 20)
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
static int replace_u8(const char *tmp, const char *dst) {
  wchar_t *a = widen(tmp), *b = widen(dst);
  BOOL ok = a && b && MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
  free(a);
  free(b);
  return ok ? 0 : -1;
}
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
static unsigned long pid_(void) { return (unsigned long)GetCurrentProcessId(); }
static void cleanup_roms(const char *dir, const char *keep) { /* apaga rom-* e rom-*.tmp* que não sejam `keep` (só o nome, sem pasta) */
  char pat[PATH_MAX_ + 8];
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
    if (!strcmp(name, keep) || (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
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
static int replace_u8(const char *tmp, const char *dst) { return rename(tmp, dst) == 0 ? 0 : -1; }
static int mkdir1(const char *p) { return (mkdir(p, 0777) == 0 || errno == EEXIST) ? 0 : -1; }
static int is_dir(const char *p) { struct stat st; return stat(p, &st) == 0 && S_ISDIR(st.st_mode); }
static unsigned long pid_(void) { return (unsigned long)getpid(); }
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

static int seek64(FILE *f, uint64_t pos) {
#ifdef _WIN32
  return _fseeki64(f, (long long)pos, SEEK_SET);
#else
  return fseeko(f, (off_t)pos, SEEK_SET);
#endif
}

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

/* a ROM sai do executável uma vez para dest; nas próximas execuções só se confere o tamanho */
static int extract_rom(const char *exe, const PknPackInfo *info, const char *dest, char *err, size_t errn) {
  uint64_t have;
  if (size_u8(dest, &have) == 0 && have == info->rom_size) return 0;
  char tmp[PATH_MAX_ + 128];
  snprintf(tmp, sizeof tmp, "%s.tmp%lu", dest, pid_()); /* com o pid: duas janelas abrindo juntas pela primeira vez não pisam no arquivo uma da outra */
  FILE *in = fopen_u8(exe, "rb"), *out = in ? fopen_u8(tmp, "wb") : NULL;
  uint8_t *buf = (in && out) ? malloc(CHUNK) : NULL;
  int ok = buf && seek64(in, info->rom_offset) == 0;
  uint64_t left = info->rom_size;
  while (ok && left) {
    size_t want = left < CHUNK ? (size_t)left : CHUNK;
    ok = fread(buf, 1, want, in) == want && fwrite(buf, 1, want, out) == want;
    left -= want;
  }
  free(buf);
  if (in) fclose(in);
  if (out && fclose(out) != 0) ok = 0;
  if (ok && replace_u8(tmp, dest) != 0) ok = (size_u8(dest, &have) == 0 && have == info->rom_size); /* a outra janela terminou primeiro: serve */
  if (!ok) { remove_u8(tmp); seterr(err, errn, "Não foi possível extrair a ROM para %s.\n\nConfira o espaço em disco e a permissão de escrita.", dest); return -1; }
  remove_u8(tmp);
  return 0;
}

int pack_run(const PackEnv *env, int *argc, char ***argv, PknPackInfo *info, char *err, size_t errn) {
  PknPackInfo i;
  int pk = pack_peek(env->exe, &i, err, errn);
  if (pk != PKN_TRAILER_OK) { if (pk == PKN_TRAILER_NONE) seterr(err, errn, "o executável não tem ROM embutida"); return -1; }
  if (info) *info = i;

  const int custom = i.data_dir[0] != 0;
  char data[PATH_MAX_], romd[PATH_MAX_];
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
  snprintf(romd, sizeof romd, "%s", custom ? data : env->rom_dir);
  strip_trailing_sep(romd);

  if (mkdir_p(data) != 0) { seterr(err, errn, "Não foi possível criar a pasta dos dados do jogo:\n%s", data); return -1; }
  char sav[PATH_MAX_ + 200], cfg[PATH_MAX_ + 200], savn[128];
  snprintf(savn, sizeof savn, "%s.sav", env->game_id);
  join(sav, sizeof sav, data, savn);
  join(cfg, sizeof cfg, data, "settings.cfg");

  /* o novo argv é UM bloco de memória: o vetor de ponteiros e, logo depois, as strings injetadas. O motor o deixa viver até o fim do processo; quem quiser, libera com um free */
  const size_t nptr = (size_t)*argc + 12, pool_bytes = strlen(env->exe) + 128 + 4 * (PATH_MAX_ + 300);
  char **nv = malloc(nptr * sizeof(char *) + pool_bytes);
  if (!nv) { seterr(err, errn, "Memória insuficiente."); return -1; }
  char *pool = (char *)(nv + nptr);
  int k = 0;
  nv[k++] = (*argv)[0];
  if (!strcmp(i.ext, "3ds")) {
    /* ROM de 3DS (2 a 4 GiB): nada se extrai; o motor lê a imagem direto de dentro do executável, a partir de onde ela começa */
    char o[32], s[32];
    snprintf(o, sizeof o, "%llu", (unsigned long long)i.rom_offset);
    snprintf(s, sizeof s, "%llu", (unsigned long long)i.rom_size);
    nv[k++] = put(&pool, env->exe);
    nv[k++] = "--rom-offset"; nv[k++] = put(&pool, o);
    nv[k++] = "--rom-size"; nv[k++] = put(&pool, s);
  } else {
    if (mkdir_p(romd) != 0) { seterr(err, errn, "Não foi possível criar a pasta da ROM:\n%s", romd); free(nv); return -1; }
    char romn[64 + 24], rom[PATH_MAX_ + 100];
    snprintf(romn, sizeof romn, "rom-%s.%s", i.id, i.ext);
    join(rom, sizeof rom, romd, romn);
    if (extract_rom(env->exe, &i, rom, err, errn) != 0) { free(nv); return -1; }
    cleanup_roms(romd, romn); /* ROMs de versões anteriores */
    nv[k++] = put(&pool, rom);
  }
  nv[k++] = "--save"; nv[k++] = put(&pool, sav);
  if (custom) { nv[k++] = "--config"; nv[k++] = put(&pool, cfg); } /* fora do caminho padrão o settings.cfg fica ao lado do save */
  for (int a = 1; a < *argc; a++) nv[k++] = (*argv)[a];
  nv[k] = NULL;
  *argv = nv;
  *argc = k;
  return 0;
}
