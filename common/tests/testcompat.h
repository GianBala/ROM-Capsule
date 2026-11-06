#pragma once
/* Portabilidade dos TESTES (não do jogo: o jogo usa common/src/compat.h). No Linux isto só inclui os cabeçalhos POSIX de sempre e define PN_TMP como /tmp/.
 * No Windows (MinGW-w64) dá aos testes os nomes POSIX que eles usam, sem mudar o que cada teste confere:
 *   - PN_TMP: pasta dos arquivos temporários dos testes ("build/tmp/", relativa à raiz do projeto, que é onde `make test` roda os testes; o Makefile a cria);
 *   - setenv/unsetenv, mkdir de dois argumentos, geteuid, mkdtemp;
 *   - socketpair: um par de sockets Unix conectados (AF_UNIX, SOCK_STREAM, não bloqueantes), do mesmo jeito que common/src/link.c abre a conexão no Windows;
 *   - pn_dir_lock/pn_dir_unlock: uma pasta que não aceita arquivos novos (chmod no Linux, ACL de negação com icacls no Windows);
 *   - PN_DIR_PERMS: 0 no Windows, 1 no Linux; só o teste da pasta XDG_RUNTIME_DIR com modo 0700 (link_test) depende dele. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <winsock2.h>
#include <afunix.h>
#include <windows.h>
#include <direct.h>
#include <io.h>
#include <process.h>
#include <sys/stat.h>
#include <unistd.h>

#define PN_TMP "build/tmp/"
#define PN_DIR_PERMS 0 /* só a pasta do ponto de encontro (XDG_RUNTIME_DIR, modo 0700) do link_test; "pasta sem escrita" funciona nos dois (pn_dir_lock) */
#undef SOCK_SEQPACKET
#define SOCK_SEQPACKET SOCK_STREAM
#define SOCK_NONBLOCK 0 /* o pn_socketpair já devolve os dois lados não bloqueantes */

#undef far  /* windows.h os define vazios e quebram nomes de variáveis comuns */
#undef near
#define MSG_NOSIGNAL 0
#define MSG_DONTWAIT 0
#define S_ISSOCK(m) 1 /* o stat do Windows não distingue o arquivo do socket Unix de um arquivo comum: existir (stat == 0) é o que dá para conferir */
static inline int pn_send(int fd, const void *p, size_t n, int flags) { return send((SOCKET)fd, (const char *)p, (int)n, flags); }
#define send(fd, p, n, f) pn_send(fd, p, n, f)
#define PN_SOCK_CLOSE(fd) closesocket((SOCKET)(fd))
#define mkdir(p, m) _mkdir(p)
#define localtime_r(t, tm) (localtime_s((tm), (t)) ? NULL : (tm)) /* gmtime_r está em common/src/compat.h */
static inline int setenv(const char *k, const char *v, int overwrite) {
  if (!overwrite && getenv(k)) return 0;
  return _putenv_s(k, v);
}
static inline int unsetenv(const char *k) { return _putenv_s(k, ""); } /* valor vazio remove a variável do ambiente do processo */
static inline int geteuid(void) { return 1000; }
static inline void *memmem(const void *h, size_t hl, const void *n, size_t nl) { /* extensão GNU, ausente no MinGW */
  if (!nl) return (void *)h;
  for (size_t i = 0; i + nl <= hl; i++)
    if (!memcmp((const char *)h + i, n, nl)) return (char *)h + i;
  return NULL;
}
static inline char *mkdtemp(char *tmpl) {
  if (_mktemp_s(tmpl, strlen(tmpl) + 1) != 0 || _mkdir(tmpl) != 0) return NULL;
  return tmpl;
}

/* Par conectado: abre um ponto de encontro AF_UNIX temporário, conecta, aceita e o apaga. Os dois lados ficam não bloqueantes (como SOCK_NONBLOCK). */
static inline int pn_socketpair(int domain, int type, int proto, int sv[2]) {
  (void)domain; (void)type; (void)proto;
  static int seq;
  WSADATA w;
  if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return -1;
  char path[260];
  snprintf(path, sizeof path, PN_TMP "sp_%d_%d.sock", (int)getpid(), seq++);
  remove(path);
  struct sockaddr_un a;
  memset(&a, 0, sizeof a);
  a.sun_family = AF_UNIX;
  if (strlen(path) >= sizeof a.sun_path) return -1;
  strcpy(a.sun_path, path);
  SOCKET l = socket(AF_UNIX, SOCK_STREAM, 0), c = socket(AF_UNIX, SOCK_STREAM, 0), s = INVALID_SOCKET;
  if (l != INVALID_SOCKET && c != INVALID_SOCKET && bind(l, (struct sockaddr *)&a, sizeof a) == 0 && listen(l, 1) == 0 &&
      connect(c, (struct sockaddr *)&a, sizeof a) == 0)
    s = accept(l, NULL, NULL);
  if (l != INVALID_SOCKET) closesocket(l);
  remove(path);
  if (s == INVALID_SOCKET || c == INVALID_SOCKET) {
    if (s != INVALID_SOCKET) closesocket(s);
    if (c != INVALID_SOCKET) closesocket(c);
    return -1;
  }
  u_long on = 1;
  ioctlsocket(s, FIONBIO, &on);
  ioctlsocket(c, FIONBIO, &on);
  sv[0] = (int)s;
  sv[1] = (int)c;
  return 0;
}
#define socketpair pn_socketpair

/* Pasta que não aceita arquivos novos (e volta ao normal): no Windows, uma ACE de negação de "gravar dados" e "acrescentar" para Todos (icacls);
 * o dono ainda pode refazer a ACL, então a pasta pode ser apagada depois. No Linux, chmod. */
static inline int pn_dir_acl(const char *dir, const char *fmt) {
  char w[300], c[700];
  size_t i = 0;
  for (; dir[i] && i + 1 < sizeof w; i++) w[i] = dir[i] == '/' ? '\\' : dir[i];
  w[i] = 0;
  snprintf(c, sizeof c, fmt, w);
  return system(c);
}
static inline int pn_dir_lock(const char *dir) { return pn_dir_acl(dir, "icacls \"%s\" /deny *S-1-1-0:(WD,AD) >nul 2>&1"); }
static inline int pn_dir_unlock(const char *dir) { return pn_dir_acl(dir, "icacls \"%s\" /remove:d *S-1-1-0 >nul 2>&1"); }
#else
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#define PN_TMP "/tmp/"
#define PN_DIR_PERMS 1
#define PN_SOCK_CLOSE(fd) close(fd)
static inline int pn_dir_lock(const char *dir) { return chmod(dir, 0500); }
static inline int pn_dir_unlock(const char *dir) { return chmod(dir, 0700); }
#endif
