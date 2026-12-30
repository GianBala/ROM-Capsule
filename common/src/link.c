#define _GNU_SOURCE
#include "link.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#ifdef _WIN32
/* No Windows o ponto de encontro é um socket Unix (AF_UNIX, Windows 10 1803 ou mais novo) numa pasta do perfil do usuário. Ele só tem SOCK_STREAM, que não
 * preserva as fronteiras das mensagens: pn_recv junta os bytes até completar uma LinkMsg (tamanho fixo), como o SOCK_SEQPACKET entrega no Linux. */
#include <io.h>
#include <winsock2.h>
#include <afunix.h>
#include <windows.h>

#undef SOCK_SEQPACKET
#define SOCK_SEQPACKET SOCK_STREAM
enum { SOCK_NONBLOCK = 0, SOCK_CLOEXEC = 0, MSG_NOSIGNAL = 0, MSG_DONTWAIT = 0 };
typedef struct { int fd; size_t n; unsigned char buf[sizeof(LinkMsg)]; } RxBuf;
static RxBuf rx_tab[4]; /* o par e, por instantes, uma janela recusada (BUSY) */

static RxBuf *rx_get(int fd, bool create) {
  RxBuf *free_slot = NULL;
  for (int i = 0; i < 4; i++) {
    if (rx_tab[i].fd == fd && rx_tab[i].n) return &rx_tab[i];
    if (!rx_tab[i].n && !free_slot) free_slot = &rx_tab[i];
  }
  if (create && free_slot) { free_slot->fd = fd; return free_slot; }
  return NULL;
}

static int pn_close(int fd) {
  RxBuf *r = rx_get(fd, false);
  if (r) r->n = 0;
  return closesocket((SOCKET)fd);
}

static int pn_send(int fd, const void *p, size_t n, int flags) {
  (void)flags;
  int r = send((SOCKET)fd, (const char *)p, (int)n, 0);
  if (r < 0) errno = WSAGetLastError() == WSAEWOULDBLOCK ? EAGAIN : EIO;
  return r;
}

/* Devolve uma mensagem inteira (sizeof LinkMsg), 0 se o par fechou, ou -1 (errno EAGAIN: ainda não chegou inteira; outro: erro). */
static int pn_recv(int fd, void *p, size_t n, int flags) {
  (void)flags;
  RxBuf *r = rx_get(fd, true);
  if (!r) { errno = EIO; return -1; }
  int got = recv((SOCKET)fd, (char *)r->buf + r->n, (int)(sizeof r->buf - r->n), 0);
  if (got == 0) { r->n = 0; return 0; }
  if (got < 0) {
    int e = WSAGetLastError();
    errno = e == WSAEWOULDBLOCK ? EAGAIN : e == WSAECONNRESET ? ECONNRESET : EIO;
    return -1;
  }
  r->n += (size_t)got;
  if (r->n < sizeof r->buf) { errno = EAGAIN; return -1; }
  memcpy(p, r->buf, n < sizeof r->buf ? n : sizeof r->buf);
  r->n = 0;
  return (int)sizeof r->buf;
}
#define send pn_send
#define recv pn_recv
#define close pn_close
#else
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

static int64_t now_ms(void) {
#ifdef _WIN32
  return (int64_t)GetTickCount64();
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
#endif
}

uint64_t link_us(void) {
#ifdef _WIN32
  static LARGE_INTEGER f;
  LARGE_INTEGER q;
  if (!f.QuadPart) QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&q);
  return (uint64_t)q.QuadPart / (uint64_t)f.QuadPart * 1000000ull + (uint64_t)q.QuadPart % (uint64_t)f.QuadPart * 1000000ull / (uint64_t)f.QuadPart;
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000000ull + (uint64_t)t.tv_nsec / 1000;
#endif
}

static void note(Link *l, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(l->notice, sizeof l->notice, fmt, ap);
  va_end(ap);
  l->notice_new = true;
}

void link_init(Link *l, const char *gen, const char *game_name, int profile, uint64_t window) {
  memset(l, 0, sizeof *l);
#ifdef _WIN32
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) l->no_net = true;
#endif
  l->fd = l->lfd = l->ufd = l->cfd = l->pfd = -1;
  snprintf(l->gen, sizeof l->gen, "%s", gen);
  snprintf(l->name, sizeof l->name, "%s", game_name);
  l->profile = profile;
  l->window = window ? window : 2048;
}

void link_set_path(Link *l, const char *path) { snprintf(l->path, sizeof l->path, "%s", path); }

/* A pasta do ponto de encontro é só do usuário (0700); com /tmp no lugar do XDG_RUNTIME_DIR, confere o dono para ninguém plantar uma. */
#ifdef _WIN32
/* %LOCALAPPDATA% é só do usuário (a ACL do perfil), o que no Linux é o 0700 da pasta. */
static bool make_path(Link *l) {
  if (l->path[0]) return true;
  const char *base = getenv("LOCALAPPDATA");
  char dir[100];
  if (!base || !*base || strlen(base) > 60) return false;
  snprintf(dir, sizeof dir, "%s\\rom-capsule", base);
  if (!CreateDirectoryA(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
  return snprintf(l->path, sizeof l->path, "%s\\link-%s.sock", dir, l->gen) < (int)sizeof l->path;
}
#else
static bool make_path(Link *l) {
  if (l->path[0]) return true;
  char dir[100];
  const char *x = getenv("XDG_RUNTIME_DIR");
  if (x && *x && strlen(x) < 60) snprintf(dir, sizeof dir, "%s/rom-capsule", x);
  else snprintf(dir, sizeof dir, "/tmp/rom-capsule-%u", (unsigned)getuid());
  if (mkdir(dir, 0700) != 0 && errno != EEXIST) return false;
  struct stat st;
  if (lstat(dir, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid() || (st.st_mode & 077)) return false;
  return snprintf(l->path, sizeof l->path, "%s/link-%s.sock", dir, l->gen) < (int)sizeof l->path;
}
#endif

static bool lan_queue(Link *l, const LinkMsg *m);
static void lan_pump(Link *l);
static void lan_suspend(Link *l, bool gone);
static void lan_session(Link *l);
static void lan_check(Link *l, int64_t now);
static bool lan_back(Link *l, const LinkMsg *m, int64_t now);

bool link_send(Link *l, int type, uint64_t t, uint32_t a, uint32_t b, uint32_t c) {
  bool ses = l->lan && l->state == LINK_CONNECTED;
  if (l->fd < 0 && !ses) return false;
  LinkMsg m;
  memset(&m, 0, sizeof m);
  m.magic = LINK_MAGIC; m.type = (uint8_t)type; m.version = l->lan ? LAN_VERSION : LINK_VERSION; m.t = t; m.a = a; m.b = b; m.c = c;
  if (type == LINK_HELLO) snprintf(m.text, sizeof m.text, "%s", l->name);
  if (type == LINK_BUSY) snprintf(m.text, sizeof m.text, "%s", l->peer_name);
  if (ses && type != LINK_BYE) return lan_queue(l, &m);
  if (ses) lan_pump(l);
  if (l->fd < 0) return false;
  if (send(l->fd, &m, sizeof m, MSG_NOSIGNAL | MSG_DONTWAIT) == (ssize_t)sizeof m) return true;
  if (type >= LINK_DATA || type == LINK_HELLO) link_close(l, TR(l->lang, "Connection lost", "Conexão perdida")); /* um evento do aparelho não pode se perder */
  return false;
}

void link_flush(Link *l) { if (l->lan && l->state == LINK_CONNECTED) lan_pump(l); }

static void send_hello(Link *l) {
  if (l->hello_sent) return;
  l->hello_sent = true;
  link_send(l, LINK_HELLO, 0, (uint32_t)l->profile, l->lan ? l->ses_mine : 0, 0);
}

#include "link_lan.inc"

#ifdef _WIN32
static int win_socket(void) {
  SOCKET s = socket(AF_UNIX, SOCK_STREAM, 0);
  return s == INVALID_SOCKET ? -1 : (int)s;
}

static void win_nonblock(int s) {
  u_long on = 1;
  ioctlsocket((SOCKET)s, FIONBIO, &on);
}

/* Procura o ponto de encontro: conecta se já tem uma janela com ele aberto; senão abre. Um mutex do sistema deixa uma janela por vez nesta
 * sequência (no Linux o ECONNREFUSED/EADDRINUSE do próprio socket faz esse papel). */
static void start(Link *l) {
  if (l->no_net || !make_path(l)) { note(l, TR(l->lang, "Connection unavailable: unsafe meeting-point folder", "Conexão indisponível: pasta do ponto de encontro insegura")); l->retry_ms = now_ms() + 30000; return; }
  HANDLE mx = CreateMutexA(NULL, FALSE, "Local\\rom-capsule-link");
  if (mx && WaitForSingleObject(mx, 1000) == WAIT_TIMEOUT) { CloseHandle(mx); return; }
  struct sockaddr_un a;
  memset(&a, 0, sizeof a);
  a.sun_family = AF_UNIX;
  snprintf(a.sun_path, sizeof a.sun_path, "%s", l->path);
  int s = win_socket();
  if (s < 0) { note(l, TR(l->lang, "Connection unavailable: this Windows has no local sockets (needs Windows 10 1803 or newer)", "Conexão indisponível: este Windows não tem sockets locais (precisa do Windows 10 1803 ou mais novo)")); l->retry_ms = now_ms() + 30000; goto done; }
  if (connect((SOCKET)s, (struct sockaddr *)&a, sizeof a) == 0) { /* já tem outra janela com o ponto de encontro aberto */
    win_nonblock(s);
    l->fd = s;
    l->host = false;
    l->peer_hello = l->hello_sent = false;
    send_hello(l);
    goto done;
  }
  closesocket((SOCKET)s); /* sem janela esperando (ou uma sobra de janela que fechou sem limpar): este processo abre o ponto de encontro */
  DeleteFileA(l->path);
  s = win_socket();
  if (s >= 0 && bind((SOCKET)s, (struct sockaddr *)&a, sizeof a) == 0 && listen((SOCKET)s, 1) == 0) {
    win_nonblock(s);
    l->lfd = s;
    l->state = LINK_LISTENING;
    note(l, TR(l->lang, "Waiting for another game of the same generation...", "Aguardando outro jogo da mesma geração..."));
  } else if (s >= 0) closesocket((SOCKET)s);
done:
  if (mx) { ReleaseMutex(mx); CloseHandle(mx); }
}
#else
static void start(Link *l) {
  if (!make_path(l)) { note(l, TR(l->lang, "Connection unavailable: unsafe meeting-point folder", "Conexão indisponível: pasta do ponto de encontro insegura")); l->retry_ms = now_ms() + 30000; return; }
  struct sockaddr_un a;
  memset(&a, 0, sizeof a);
  a.sun_family = AF_UNIX;
  snprintf(a.sun_path, sizeof a.sun_path, "%s", l->path);
  int s = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if (s < 0) return;
  if (connect(s, (struct sockaddr *)&a, sizeof a) == 0) { /* já tem outra janela com o ponto de encontro aberto */
    l->fd = s;
    l->host = false;
    l->peer_hello = l->hello_sent = false;
    send_hello(l);
    return;
  }
  int err = errno;
  if (err == ECONNREFUSED) unlink(l->path); /* sobra de uma janela que fechou sem limpar */
  if (err == ECONNREFUSED || err == ENOENT) {
    if (bind(s, (struct sockaddr *)&a, sizeof a) == 0 && listen(s, 1) == 0) {
      l->lfd = s;
      l->state = LINK_LISTENING;
      note(l, TR(l->lang, "Waiting for another game of the same generation...", "Aguardando outro jogo da mesma geração..."));
      return;
    }
  }
  close(s); /* corrida entre duas janelas abrindo juntas, ou erro: tenta de novo daqui a pouco */
}
#endif

void link_enable(Link *l, bool on) {
  if (!on) {
    if (l->fd >= 0) link_close(l, NULL);
    if (l->lan) lan_stop(l);
    if (l->lfd >= 0) { close(l->lfd); l->lfd = -1; unlink(l->path); }
    l->state = LINK_OFF;
    l->enabled = false;
    return;
  }
  l->enabled = true;
  l->retry_ms = 0;
}

bool link_attach(Link *l, int fd, uint64_t local_now, bool host) {
  (void)local_now;
  l->enabled = true;
  l->host = host;
  l->fd = fd;
  l->peer_hello = l->hello_sent = false;
  send_hello(l);
  return true;
}

void link_close(Link *l, const char *why) {
  if (l->fd >= 0) {
    if (l->state == LINK_CONNECTED && why == NULL) link_send(l, LINK_BYE, 0, 0, 0, 0);
    LinkMsg lixo;
    while (recv(l->fd, &lixo, sizeof lixo, MSG_DONTWAIT) > 0) {} /* o que o par ainda mandou: sem ler, o fechamento vira um reset e o BYE se perde */
    close(l->fd);
    l->fd = -1;
  }
  bool was = l->state == LINK_CONNECTED;
  if (l->late) l->late->n = 0;
  if (l->pfd >= 0) { close(l->pfd); l->pfd = -1; }
  if (l->lan && was && l->cfd >= 0) { close(l->cfd); l->cfd = -1; }
  l->rx_n = 0;
  l->resuming = false;
  l->susp_ms = 0;
  l->cork = false;
  l->lan_held = false;
  l->state = l->lfd >= 0 ? LINK_LISTENING : LINK_OFF;
  l->hello_sent = l->peer_hello = false;
  l->peer_paused = l->paused = false;
  l->peer_t = l->sent_t = 0;
  l->qh = l->qn = 0;
  l->retry_ms = now_ms() + 500;
  if (why) note(l, "%s", why);
  else if (was) note(l, TR(l->lang, "Disconnected", "Desconectado"));
}

static void queue_push(Link *l, const LinkMsg *m) {
  if (l->qn == (l->lan ? LAN_QUEUE : LINK_QUEUE)) { link_close(l, TR(l->lang, "Connection lost (queue full)", "Conexão perdida (fila cheia)")); return; }
  l->q[(l->qh + l->qn++) % LAN_QUEUE] = *m;
}

bool link_pop(Link *l, LinkMsg *m) {
  if (!l->qn) return false;
  *m = l->q[l->qh];
  l->qh = (l->qh + 1) % LAN_QUEUE;
  l->qn--;
  return true;
}

static void handle(Link *l, const LinkMsg *m, uint64_t local_now) {
  switch (m->type) {
  case LINK_HELLO:
    if (l->peer_hello) { link_close(l, TR(l->lang, "Invalid message from the other game", "Mensagem inválida do outro jogo")); return; }
    l->peer_hello = true;
    snprintf(l->peer_name, sizeof l->peer_name, "%s", m->text);
    l->peer_profile = (int)m->a;
    l->ses = l->ses_mine ^ m->b;
    send_hello(l);
    if (l->fd < 0) return;
    l->state = LINK_CONNECTED;
    l->base = local_now;
    l->peer_t = l->sent_t = 0;
    l->peer_paused = l->paused = false;
    note(l, TR(l->lang, "Connected to %s", "Conectado com %s"), l->peer_name);
    return;
  case LINK_TIME: if (m->t > l->peer_t) l->peer_t = m->t; return;
  case LINK_PAUSE: l->peer_paused = true; return;
  case LINK_RESUME: l->peer_paused = false; return;
  case LINK_BYE: link_close(l, TR(l->lang, "The other game was closed", "O outro jogo foi fechado")); return;
  case LINK_BEAT: return;
  case LINK_BACK: link_close(l, NULL); return; /* o outro lado quer retomar uma sessão que esta janela já encerrou */
  case LINK_BUSY: link_close(l, NULL); note(l, TR(l->lang, "Connection busy: %s is already connected to another game", "Conexão ocupada: %s já está conectado a outro jogo"), m->text); l->retry_ms = now_ms() + 3000; return;
  default:
    if (m->type < LINK_DATA || l->state != LINK_CONNECTED) { if (m->type < LINK_DATA) link_close(l, TR(l->lang, "Invalid message from the other game", "Mensagem inválida do outro jogo")); return; }
    if (m->t > l->peer_t) l->peer_t = m->t;
    queue_push(l, m);
  }
}

void link_poll(Link *l, uint64_t local_now) {
  if (!l->enabled) return;
  int64_t now = now_ms();
  if (l->lan) lan_poll(l, now);
  else if (l->fd < 0 && l->lfd < 0 && now >= l->retry_ms) { start(l); l->retry_ms = now + 2000; }
  while (l->lfd >= 0) {
#ifdef _WIN32
    SOCKET ws = accept((SOCKET)l->lfd, NULL, NULL);
    if (ws == INVALID_SOCKET) break;
    int c = (int)ws;
    win_nonblock(c);
#else
    int c = accept4(l->lfd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (c < 0) break;
    struct ucred cr;
    socklen_t len = sizeof cr;
    if (!l->lan && (getsockopt(c, SOL_SOCKET, SO_PEERCRED, &cr, &len) != 0 || cr.uid != getuid())) { close(c); continue; } /* só o mesmo usuário */
#endif
    if (l->lan && !lan_peer_ok(c)) { close(c); continue; } /* só endereços de rede local */
    if (l->lan && l->state == LINK_CONNECTED) { /* pode ser o outro lado voltando de uma falha da rede: a primeira mensagem dirá */
      if (l->pfd >= 0) close(l->pfd);
      l->pfd = c;
      l->pfd_ms = now;
      l->prx_n = 0;
      continue;
    }
    if (l->fd >= 0) { /* já há um par: avisa quem chegou e fecha */
      int keep = l->fd;
      l->fd = c;
      link_send(l, LINK_BUSY, 0, 0, 0, 0);
      l->fd = keep;
      LinkMsg lixo;
      while (recv(c, &lixo, sizeof lixo, MSG_DONTWAIT) > 0) {} /* o HELLO que ela mandou: sem ler antes de fechar, o fechamento vira um reset e o BUSY se perde */
      close(c);
      continue;
    }
    l->fd = c;
    l->host = true;
    l->hello_sent = l->peer_hello = false;
    l->last_rx_ms = now;
    if (l->lan) {
      struct sockaddr_in a;
      socklen_t n = sizeof a;
      l->peer_ip = getpeername((LanSock)c, (struct sockaddr *)&a, &n) == 0 ? a.sin_addr.s_addr : 0;
      lan_session(l);
    }
    send_hello(l);
  }
  if (l->lan) lan_check(l, now);
  while (l->fd >= 0) {
    LinkMsg m;
    ssize_t r = l->lan ? lan_recv(l->fd, &m, &l->rx, &l->rx_n) : recv(l->fd, &m, sizeof m, MSG_DONTWAIT);
    if (r < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) break;
      if (errno == EINTR) continue;
      if (l->lan && l->state == LINK_CONNECTED) { lan_suspend(l, errno == ECONNRESET); break; } /* ECONNRESET: o computador dele respondeu, então a rede está de pé */
      link_close(l, TR(l->lang, "Connection lost", "Conexão perdida"));
      break;
    }
    if (r == 0 && l->lan && l->state == LINK_CONNECTED) { lan_suspend(l, true); break; }
    if (r == 0) { link_close(l, l->state == LINK_CONNECTED ? TR(l->lang, "Connection closed by the other game", "Conexão encerrada pelo outro jogo") : NULL); break; }
    if (r != (ssize_t)sizeof m || m.magic != LINK_MAGIC || m.version != (l->lan ? LAN_VERSION : LINK_VERSION)) { link_close(l, TR(l->lang, "Invalid message from the other game", "Mensagem inválida do outro jogo")); break; }
    m.text[sizeof m.text - 1] = 0;
    l->last_rx_ms = now;
    if (l->resuming) { if (!lan_back(l, &m, now)) break; continue; }
    if (l->lan && m.type != LINK_HELLO && m.type != LINK_BACK && m.type != LINK_BYE && m.type != LINK_BUSY) l->rx_seq++;
    if (l->lan_lat_us) { late_push(l, &m); continue; }
    handle(l, &m, local_now);
  }
  if (l->lan_lat_us) { LinkMsg m; while ((l->fd >= 0 || l->state == LINK_CONNECTED) && late_pop(l, &m)) handle(l, &m, local_now); }
  if (l->lan) { if (l->fd >= 0 && l->state == LINK_CONNECTED && (l->resuming || !l->peer_paused) && now - l->last_rx_ms > LAN_QUIET_MS) lan_suspend(l, false); }
  else if (l->fd >= 0 && l->state == LINK_CONNECTED && !l->peer_paused && now - l->last_rx_ms > LINK_TIMEOUT_MS) link_close(l, TR(l->lang, "No response from the other game", "Sem resposta do outro jogo"));
}

void link_wait(Link *l, int ms) {
  if (l->lan_lat_us && l->late && late_wait(l, ms)) return;
#ifdef _WIN32
  WSAPOLLFD p[3];
  int n = 0;
  if (l->fd >= 0) p[n++] = (WSAPOLLFD){(SOCKET)l->fd, POLLIN, 0};
  if (l->lfd >= 0) p[n++] = (WSAPOLLFD){(SOCKET)l->lfd, POLLIN, 0};
  if (l->pfd >= 0) p[n++] = (WSAPOLLFD){(SOCKET)l->pfd, POLLIN, 0};
  if (n) WSAPoll(p, (ULONG)n, ms);
  else if (ms > 0) Sleep((DWORD)ms);
#else
  struct pollfd p[3];
  int n = 0;
  if (l->fd >= 0) p[n++] = (struct pollfd){l->fd, POLLIN, 0};
  if (l->lfd >= 0) p[n++] = (struct pollfd){l->lfd, POLLIN, 0};
  if (l->pfd >= 0) p[n++] = (struct pollfd){l->pfd, POLLIN, 0};
  if (n) poll(p, (nfds_t)n, ms);
  else if (ms > 0) usleep((useconds_t)ms * 1000);
#endif
}

uint64_t link_time(const Link *l, uint64_t local_now) { return local_now >= l->base ? local_now - l->base : 0; }

bool link_blocked(const Link *l, uint64_t local_now) {
  return l->state == LINK_CONNECTED && !l->lan && link_time(l, local_now) >= l->peer_t + l->window;
}

void link_publish(Link *l, uint64_t local_now, bool force) {
  if (l->state != LINK_CONNECTED || l->paused || l->lan) return; /* na rede local quem informa o tempo é o aparelho */
  uint64_t t = link_time(l, local_now);
  if (force ? t != l->sent_t || t == 0 : t - l->sent_t >= l->window / 2) {
    if (link_send(l, LINK_TIME, t, 0, 0, 0)) l->sent_t = t;
  }
}

void link_set_paused(Link *l, bool paused, uint64_t local_now) {
  if (l->state != LINK_CONNECTED || l->paused == paused) return;
  l->paused = paused;
  if (paused) link_send(l, LINK_PAUSE, link_time(l, local_now), 0, 0, 0);
  else {
    link_send(l, LINK_RESUME, link_time(l, local_now), 0, 0, 0);
    link_publish(l, local_now, true);
  }
}

const char *link_status(const Link *l, char *buf, size_t n) {
  if (l->lan && l->state != LINK_CONNECTED && l->enabled) snprintf(buf, n, "%s", TR(l->lang, "looking for another game on the local network", "procurando outro jogo na rede local"));
  else if (l->state == LINK_CONNECTED) snprintf(buf, n, TR(l->lang, "connected to %s%s", "conectado com %s%s"), l->peer_name, l->peer_paused ? TR(l->lang, " (menu open)", " (menu aberto)") : "");
  else if (l->state == LINK_LISTENING) snprintf(buf, n, "%s", TR(l->lang, "waiting for another game", "aguardando outro jogo"));
  else if (l->enabled) snprintf(buf, n, "%s", TR(l->lang, "looking for another game", "procurando outro jogo"));
  else snprintf(buf, n, "%s", TR(l->lang, "connection off", "conexão desligada"));
  return buf;
}
