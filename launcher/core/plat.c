#include "plat.h"

#include <stdlib.h>
#include <string.h>

int pkn_read_at(FILE *f, uint64_t off, void *out, size_t n) {
#ifdef _WIN32
  if (_fseeki64(f, (long long)off, SEEK_SET)) return -1;
#else
  if (fseeko(f, (off_t)off, SEEK_SET)) return -1;
#endif
  return fread(out, 1, n, f) == n ? 0 : -1;
}

#ifdef _WIN32
#include <io.h>
#include <windows.h>

static wchar_t *widen(const char *s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
  if (n <= 0) return NULL;
  wchar_t *w = malloc((size_t)n * sizeof *w);
  if (w) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
  return w;
}

FILE *pkn_fopen(const char *p, const char *mode) {
  wchar_t *w = widen(p), *m = widen(mode);
  FILE *f = (w && m) ? _wfopen(w, m) : NULL;
  free(w);
  free(m);
  return f;
}

int pkn_file_size(const char *p, uint64_t *size) {
  wchar_t *w = widen(p);
  if (!w) return -1;
  WIN32_FILE_ATTRIBUTE_DATA d;
  BOOL ok = GetFileAttributesExW(w, GetFileExInfoStandard, &d);
  free(w);
  if (!ok || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return -1;
  *size = ((uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow;
  return 0;
}

int pkn_remove(const char *p) {
  wchar_t *w = widen(p);
  if (!w) return -1;
  BOOL ok = DeleteFileW(w);
  free(w);
  return ok ? 0 : -1;
}

int pkn_replace(const char *tmp, const char *dst) {
  wchar_t *a = widen(tmp), *b = widen(dst);
  BOOL ok = (a && b) && MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
  free(a);
  free(b);
  return ok ? 0 : -1;
}

int pkn_make_executable(const char *p) { (void)p; return 0; } /* no Windows o que torna executável é a extensão .exe */

int pkn_rmdir(const char *p) {
  wchar_t *w = widen(p);
  BOOL ok = w ? RemoveDirectoryW(w) : FALSE;
  free(w);
  return ok ? 0 : -1;
}

int pkn_is_dir(const char *p) {
  wchar_t *w = widen(p);
  DWORD a = w ? GetFileAttributesW(w) : INVALID_FILE_ATTRIBUTES;
  free(w);
  return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
}

int pkn_file_mtime(const char *p, int64_t *t) {
  wchar_t *w = widen(p);
  WIN32_FILE_ATTRIBUTE_DATA d;
  BOOL ok = w && GetFileAttributesExW(w, GetFileExInfoStandard, &d);
  free(w);
  if (!ok) return -1;
  uint64_t ft = ((uint64_t)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime; /* 100 ns desde 1601 */
  *t = (int64_t)(ft / 10000000ull) - 11644473600ll;
  return 0;
}

int pkn_mkdir_p(const char *dir) {
  wchar_t *w = widen(dir);
  if (!w) return -1;
  size_t n = wcslen(w);
  for (size_t i = 1; i <= n; i++) {
    if (w[i] != L'\\' && w[i] != L'/' && w[i] != 0) continue;
    wchar_t c = w[i];
    w[i] = 0;
    if (!(i == 2 && w[1] == L':')) { /* "C:" sozinho não é uma pasta que se cria */
      if (!CreateDirectoryW(w, NULL) && GetLastError() != ERROR_ALREADY_EXISTS && GetLastError() != ERROR_ACCESS_DENIED) { free(w); return -1; }
    }
    w[i] = c;
    if (c == 0) break;
  }
  DWORD a = GetFileAttributesW(w);
  free(w);
  return (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) ? 0 : -1;
}

#else /* POSIX */
#define _FILE_OFFSET_BITS 64
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

FILE *pkn_fopen(const char *p, const char *mode) { return fopen(p, mode); }

int pkn_file_size(const char *p, uint64_t *size) {
  struct stat st;
  if (stat(p, &st) != 0 || !S_ISREG(st.st_mode)) return -1;
  *size = (uint64_t)st.st_size;
  return 0;
}

int pkn_remove(const char *p) { return remove(p) == 0 ? 0 : -1; }
int pkn_make_executable(const char *p) { return chmod(p, 0755) == 0 ? 0 : -1; }
int pkn_rmdir(const char *p) { return rmdir(p) == 0 ? 0 : -1; }
int pkn_is_dir(const char *p) { struct stat st; return stat(p, &st) == 0 && S_ISDIR(st.st_mode) ? 1 : 0; }
int pkn_file_mtime(const char *p, int64_t *t) {
  struct stat st;
  if (stat(p, &st) != 0) return -1;
  *t = (int64_t)st.st_mtime;
  return 0;
}
int pkn_replace(const char *tmp, const char *dst) { return rename(tmp, dst) == 0 ? 0 : -1; }

int pkn_mkdir_p(const char *dir) {
  char *t = strdup(dir);
  if (!t) return -1;
  for (char *p = t + 1; ; p++) {
    if (*p != '/' && *p != 0) continue;
    char c = *p;
    *p = 0;
    if (mkdir(t, 0777) != 0 && errno != EEXIST) { free(t); return -1; }
    *p = c;
    if (c == 0) break;
  }
  free(t);
  struct stat st;
  return (stat(dir, &st) == 0 && S_ISDIR(st.st_mode)) ? 0 : -1;
}
#endif

int pkn_write_file_sync(const char *path, const void *data, size_t n) {
  char tmp[2048];
  if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return -1;
  FILE *f = pkn_fopen(tmp, "wb");
  if (!f) return -1;
  int ok = fwrite(data, 1, n, f) == n && fflush(f) == 0;
#ifdef _WIN32
  ok = ok && _commit(_fileno(f)) == 0;
#else
  ok = ok && fsync(fileno(f)) == 0;
#endif
  if (fclose(f) != 0) ok = 0;
  if (ok) ok = pkn_replace(tmp, path) == 0;
  if (!ok) { pkn_remove(tmp); return -1; }
#ifndef _WIN32
  char *b = strrchr(tmp, '/'); /* a troca do nome também precisa chegar ao disco: sincroniza a pasta (no Windows o MoveFileEx já espera) */
  if (b) *b = 0;
  int d = open(b ? (b == tmp ? "/" : tmp) : ".", O_RDONLY);
  if (d >= 0) { fsync(d); close(d); }
#endif
  return 0;
}

int pkn_copy_file(const char *src, const char *dst) {
  char tmp[2048];
  if (snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= (int)sizeof tmp) return -1;
  FILE *in = pkn_fopen(src, "rb"), *out = in ? pkn_fopen(tmp, "wb") : NULL;
  unsigned char *buf = (in && out) ? malloc(1u << 20) : NULL;
  int ok = buf != NULL;
  size_t n;
  while (ok && (n = fread(buf, 1, 1u << 20, in)) > 0) ok = fwrite(buf, 1, n, out) == n;
  if (in && ferror(in)) ok = 0;
  free(buf);
  if (in) fclose(in);
  if (out && fclose(out) != 0) ok = 0;
  if (ok) ok = pkn_replace(tmp, dst) == 0;
  if (!ok) pkn_remove(tmp);
  return ok ? 0 : -1;
}
