#include "saves.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "paths.h"
#include "plat.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

void pkn_profile_save_path(const char *data_dir, const char *game_id, int profile, char *out, size_t n) {
  char name[200];
  if (profile <= 1) snprintf(name, sizeof name, "%s.sav", game_id);
  else snprintf(name, sizeof name, "%s-perfil%d.sav", game_id, profile);
  pkn_join(out, n, data_dir, name);
}

#ifdef _WIN32
int pkn_save_lock_busy(const char *lock_path) {
  int cp = CP_UTF8;
  wchar_t w[2048];
  if (!MultiByteToWideChar(cp, 0, lock_path, -1, w, 2048)) return -1;
  /* abre sem criar e com todos os compartilhamentos: a trava é do motor, nós só espiamos */
  HANDLE h = CreateFileW(w, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND ? 0 : -1;
  OVERLAPPED ov;
  memset(&ov, 0, sizeof ov);
  int r;
  if (LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &ov)) { /* a mesma trava do pn_flock em common/src/compat.c: um byte, em 0 */
    UnlockFileEx(h, 0, 1, 0, &ov);
    r = 0;
  } else r = GetLastError() == ERROR_LOCK_VIOLATION ? 1 : -1;
  CloseHandle(h);
  return r;
}
void *pkn_save_lock_take(const char *lock_path) {
  wchar_t w[2048];
  if (!MultiByteToWideChar(CP_UTF8, 0, lock_path, -1, w, 2048)) return NULL;
  HANDLE h = CreateFileW(w, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return NULL;
  OVERLAPPED ov;
  memset(&ov, 0, sizeof ov);
  if (LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &ov)) return h;
  CloseHandle(h);
  return NULL;
}
void pkn_save_lock_release(void *lock) {
  if (!lock) return;
  OVERLAPPED ov;
  memset(&ov, 0, sizeof ov);
  UnlockFileEx((HANDLE)lock, 0, 1, 0, &ov);
  CloseHandle((HANDLE)lock);
}
#else
void *pkn_save_lock_take(const char *lock_path) {
  int fd = open(lock_path, O_RDWR | O_CREAT, 0644);
  if (fd < 0) return NULL;
  if (flock(fd, LOCK_EX | LOCK_NB) == 0) return (void *)(intptr_t)(fd + 1); /* + 1: o descritor 0 não pode virar NULL */
  close(fd);
  return NULL;
}
void pkn_save_lock_release(void *lock) {
  if (!lock) return;
  int fd = (int)(intptr_t)lock - 1;
  flock(fd, LOCK_UN);
  close(fd);
}
int pkn_save_lock_busy(const char *lock_path) {
  int fd = open(lock_path, O_RDWR);
  if (fd < 0) return errno == ENOENT ? 0 : -1;
  int r;
  if (flock(fd, LOCK_EX | LOCK_NB) == 0) { flock(fd, LOCK_UN); r = 0; }
  else r = errno == EWOULDBLOCK ? 1 : -1;
  close(fd);
  return r;
}
#endif

void pkn_profile_info(const char *data_dir, const char *game_id, int profile, PknProfileInfo *o) {
  memset(o, 0, sizeof *o);
  char sav[2048], lock[2100];
  pkn_profile_save_path(data_dir, game_id, profile, sav, sizeof sav);
  snprintf(lock, sizeof lock, "%s.lock", sav);
  uint64_t size;
  if (pkn_file_size(sav, &size) == 0) { o->exists = 1; o->size = size; pkn_file_mtime(sav, &o->mtime); }
  o->open = pkn_save_lock_busy(lock) == 1;
}

int pkn_migrate_data(const char *from_dir, const char *to_dir, const char *game_id, PknMigratePolicy policy, PknMigrateResult *r) {
  return pkn_migrate_layout(from_dir, from_dir, to_dir, to_dir, game_id, policy, r);
}

int pkn_migrate_layout(const char *from_saves, const char *from_cfg, const char *to_saves, const char *to_cfg, const char *game_id, PknMigratePolicy policy, PknMigrateResult *r) {
  memset(r, 0, sizeof *r);
  if (pkn_mkdir_p(to_saves) != 0 || pkn_mkdir_p(to_cfg) != 0) { r->failed++; return -1; }
  char names[5][200];
  for (int p = 1; p <= 4; p++) {
    char full[2048];
    pkn_profile_save_path("", game_id, p, full, sizeof full); /* só o nome: "<sep><nome>" */
    snprintf(names[p - 1], sizeof names[p - 1], "%.199s", full + 1);
  }
  snprintf(names[4], sizeof names[4], "settings.cfg");
  char stamp[16];
  time_t now = time(NULL);
  struct tm *tm = localtime(&now);
  strftime(stamp, sizeof stamp, "%Y%m%d", tm);
  for (int i = 0; i < 5; i++) {
    char src[2300], dst[2300], bak[2400];
    pkn_join(src, sizeof src, i < 4 ? from_saves : from_cfg, names[i]); /* os quatro perfis na pasta dos saves; o settings.cfg na das configurações */
    pkn_join(dst, sizeof dst, i < 4 ? to_saves : to_cfg, names[i]);
    uint64_t sz;
    if (pkn_file_size(src, &sz) != 0) continue; /* o jogo não tem esse perfil */
    if (pkn_file_size(dst, &sz) == 0) {
      if (r->conflicts < 8) snprintf(r->conflict_names[r->conflicts], sizeof r->conflict_names[0], "%.95s", names[i]);
      r->conflicts++;
      if (policy == PKN_MIG_SKIP) continue;
      snprintf(bak, sizeof bak, "%s.bak-%s", dst, stamp);
      if (pkn_replace(dst, bak) != 0) { r->failed++; continue; } /* guarda o do destino antes de substituir */
    }
    if (pkn_copy_file(src, dst) == 0) r->copied++; else r->failed++;
  }
  return r->failed ? -1 : 0;
}
