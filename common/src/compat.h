#pragma once
/* Portabilidade: o código usa nomes POSIX (flock, mmap, fsync, rename, gmtime_r...). No Linux isto só inclui os cabeçalhos de sempre; no Windows
 * (MinGW-w64) define os mesmos nomes sobre a API do Windows, para o motor compilar sem #ifdef nas linhas que gravam o save e abrem a ROM. */
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <time.h>

#ifdef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define O_CLOEXEC 0
#define LOCK_EX 2
#define LOCK_NB 4
int pn_flock(int fd, int op);                 /* LockFileEx; ocupado = -1 com errno EWOULDBLOCK */
#define flock pn_flock
#define fsync(fd) _commit(fd)
int pn_rename(const char *from, const char *to); /* como o rename() do POSIX: troca o destino se ele existir */
#define rename pn_rename

#define PROT_READ 1
#define MAP_PRIVATE 2
#define MAP_FAILED ((void *)-1)
void *pn_mmap(void *addr, size_t len, int prot, int flags, int fd, long long off); /* off tem de ser múltiplo de 64 KiB (a granularidade de alocação do Windows) */
int pn_munmap(void *addr, size_t len);
#define mmap pn_mmap
#define munmap pn_munmap

#define gmtime_r(t, tm) (gmtime_s((tm), (t)) ? NULL : (tm))
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

/* Deslocamento do fuso (segundos a leste de UTC) na hora t, com horário de verão; false se a hora local não existe. */
bool pn_gmtoff(time_t t, long *off);
