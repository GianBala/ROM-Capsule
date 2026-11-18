/* Os nomes POSIX que o Windows não tem (compat.h). */
#include "compat.h"

#ifdef _WIN32

#undef flock
#undef rename
#undef mmap
#undef munmap

#include <windows.h>

/* Trava exclusiva e sem espera num byte do arquivo; o Windows solta a trava quando o arquivo fecha ou o processo termina, como o flock(). */
int pn_flock(int fd, int op) {
  HANDLE h = (HANDLE)_get_osfhandle(fd);
  if (h == INVALID_HANDLE_VALUE) { errno = EBADF; return -1; }
  OVERLAPPED ov = {0};
  DWORD flags = LOCKFILE_EXCLUSIVE_LOCK | ((op & LOCK_NB) ? LOCKFILE_FAIL_IMMEDIATELY : 0);
  if (LockFileEx(h, flags, 0, 1, 0, &ov)) return 0;
  errno = GetLastError() == ERROR_LOCK_VIOLATION ? EWOULDBLOCK : EACCES;
  return -1;
}

int pn_rename(const char *from, const char *to) {
  if (MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 0;
  DWORD e = GetLastError();
  errno = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? ENOENT : EACCES;
  return -1;
}

void *pn_mmap(void *addr, size_t len, int prot, int flags, int fd, long long off) {
  (void)addr; (void)prot; (void)flags;
  HANDLE f = (HANDLE)_get_osfhandle(fd);
  if (f == INVALID_HANDLE_VALUE || off < 0 || (off & 0xFFFF)) { errno = EBADF; return MAP_FAILED; }
  HANDLE m = CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL);
  if (!m) { errno = ENOMEM; return MAP_FAILED; }
  void *p = MapViewOfFile(m, FILE_MAP_READ, (DWORD)((unsigned long long)off >> 32), (DWORD)((unsigned long long)off & 0xFFFFFFFFu), len);
  CloseHandle(m); /* a visão mantém o mapeamento vivo */
  if (!p) { errno = ENOMEM; return MAP_FAILED; }
  return p;
}

int pn_munmap(void *addr, size_t len) {
  (void)len;
  return UnmapViewOfFile(addr) ? 0 : -1;
}

bool pn_gmtoff(time_t t, long *off) {
  struct tm tm;
  if (localtime_s(&tm, &t) != 0) return false;
  *off = (long)(_mkgmtime(&tm) - t);
  return true;
}
#else
bool pn_gmtoff(time_t t, long *off) {
  struct tm tm;
  if (!localtime_r(&t, &tm)) return false;
  *off = tm.tm_gmtoff;
  return true;
}
#endif
