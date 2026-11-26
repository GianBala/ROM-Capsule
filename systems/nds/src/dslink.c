#define _GNU_SOURCE
#include "dslink.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

_Static_assert(sizeof(DsLinkMsg) == 64, "o cabeçalho do fio tem de ter 64 bytes");

#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
/* só em build de ensaio (-DPOKE_LINKSTAT, sem os ganchos pesados do POKE_TRACE): quantas chamadas de sistema o sincronismo faz (envios, leituras brutas, leituras que voltam vazias, esperas); impresso na saída do processo */
static unsigned long long g_ds_nsend, g_ds_nraw, g_ds_nraw_vazia, g_ds_nwait;
static void ds_stats(void) { fprintf(stderr, "dslink(depuração): envios=%llu leituras=%llu (vazias %llu) esperas=%llu\n", g_ds_nsend, g_ds_nraw, g_ds_nraw_vazia, g_ds_nwait); }
#define DS_CONTA(x) (x)++
#else
#define DS_CONTA(x) ((void)0)
#endif

#ifdef _WIN32
/* No Windows o ponto de encontro é um socket Unix (AF_UNIX, Windows 10 1803 ou mais novo) numa pasta do perfil do usuário. Ele só tem SOCK_STREAM, que não
 * preserva as fronteiras das mensagens: pn_recv junta os bytes do cabeçalho (64) e depois os `len` bytes de carga que ele anuncia, como o SOCK_SEQPACKET entrega
 * um registro só no Linux. */
#include <io.h>
#include <winsock2.h>
#include <afunix.h>
#include <windows.h>

#undef SOCK_SEQPACKET
#define SOCK_SEQPACKET SOCK_STREAM
enum { SOCK_NONBLOCK = 0, SOCK_CLOEXEC = 0, MSG_NOSIGNAL = 0, MSG_DONTWAIT = 0 };
typedef struct { int fd; size_t n; unsigned char buf[sizeof(DsLinkMsg) + DSLINK_MAX_PAYLOAD]; } RxBuf;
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
  DS_CONTA(g_ds_nsend);
  int r = send((SOCKET)fd, (const char *)p, (int)n, 0);
  if (r < 0) errno = WSAGetLastError() == WSAEWOULDBLOCK ? EAGAIN : EIO;
  return r;
}

/* Devolve uma mensagem inteira (cabeçalho mais `len` bytes de carga), 0 se o par fechou, ou -1 (errno EAGAIN: ainda não chegou inteira; outro: erro, inclusive um `len`
 * fora da faixa). Lê só o que falta para completar a mensagem em curso, então o que vem depois dela fica para a próxima chamada. */
static int pn_recv(int fd, void *p, size_t n, int flags) {
  (void)flags;
  RxBuf *r = rx_get(fd, true);
  if (!r) { errno = EIO; return -1; }
  for (;;) {
    size_t need = sizeof(DsLinkMsg);
    if (r->n >= sizeof(DsLinkMsg)) {
      uint32_t len = ((const DsLinkMsg *)r->buf)->len;
      if (len > DSLINK_MAX_PAYLOAD) { /* devolve só o cabeçalho: quem chama vê o len fora da faixa e derruba a conexão como "Mensagem inválida", igual ao Linux */
        memcpy(p, r->buf, n < sizeof(DsLinkMsg) ? n : sizeof(DsLinkMsg));
        r->n = 0;
        return (int)sizeof(DsLinkMsg);
      }
      need += len;
    }
    if (r->n >= need) {
      memcpy(p, r->buf, n < need ? n : need);
      r->n = 0;
      return (int)need;
    }
    DS_CONTA(g_ds_nraw);
    int got = recv((SOCKET)fd, (char *)r->buf + r->n, (int)(need - r->n), 0);
    if (got == 0) { r->n = 0; return 0; }
    if (got < 0) {
      DS_CONTA(g_ds_nraw_vazia);
      int e = WSAGetLastError();
      errno = e == WSAEWOULDBLOCK ? EAGAIN : EIO;
      return -1;
    }
    r->n += (size_t)got;
  }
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

static void note(DsLink *l, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(l->notice, sizeof l->notice, fmt, ap);
  va_end(ap);
  l->notice_new = true;
}

void dslink_init(DsLink *l, const char *gen, const char *game_name, int profile, uint64_t window) {
  memset(l, 0, sizeof *l);
#ifdef _WIN32
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) l->no_net = true;
#endif
  l->fd = l->lfd = -1;
  snprintf(l->gen, sizeof l->gen, "%s", gen);
  snprintf(l->name, sizeof l->name, "%s", game_name);
  l->profile = profile;
  l->window = window ? window : 2048;
#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
  atexit(ds_stats);
  if (getenv("POKE_LINK_W")) l->window = strtoull(getenv("POKE_LINK_W"), NULL, 10);   /* só em build de ensaio: janela W do ensaio de desempenho (os dois lados com o mesmo valor) */
#endif
}

void dslink_set_path(DsLink *l, const char *path) {
  l->path_bad = strlen(path) >= sizeof l->path; /* o sun_path também tem 108 bytes, com o zero: truncar faria caminhos diferentes, com o mesmo começo, virarem o mesmo socket */
  if (l->path_bad) l->path[0] = 0;
  else snprintf(l->path, sizeof l->path, "%s", path);
}

/* A pasta do ponto de encontro é só do usuário (0700); com /tmp no lugar do XDG_RUNTIME_DIR, confere o dono para ninguém plantar uma. */
#ifdef _WIN32
/* %LOCALAPPDATA% é só do usuário (a ACL do perfil), o que no Linux é o 0700 da pasta. */
static bool make_path(DsLink *l) {
  if (l->path[0]) return true;
  const char *base = getenv("LOCALAPPDATA");
  char dir[100];
  if (!base || !*base || strlen(base) > 60) return false;
  snprintf(dir, sizeof dir, "%s\\rom-capsule", base);
  if (!CreateDirectoryA(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
  return snprintf(l->path, sizeof l->path, "%s\\dslink-%s.sock", dir, l->gen) < (int)sizeof l->path;
}
#else
static bool make_path(DsLink *l) {
  if (l->path[0]) return true;
  char dir[100];
  const char *x = getenv("XDG_RUNTIME_DIR");
  if (x && *x && strlen(x) < 60) snprintf(dir, sizeof dir, "%s/rom-capsule", x);
  else snprintf(dir, sizeof dir, "/tmp/rom-capsule-%u", (unsigned)getuid());
  if (mkdir(dir, 0700) != 0 && errno != EEXIST) return false;
  struct stat st;
  if (lstat(dir, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid() || (st.st_mode & 077)) return false;
  return snprintf(l->path, sizeof l->path, "%s/dslink-%s.sock", dir, l->gen) < (int)sizeof l->path;
}
#endif

bool dslink_send_payload(DsLink *l, int type, uint64_t t, uint32_t a, uint32_t b, uint32_t c, const void *data, uint32_t n) {
  if (l->fd < 0) return false;
  if (n > DSLINK_MAX_PAYLOAD || (n && !data) || (n && type < DSLINK_DATA)) return false; /* carga só nos tipos do aparelho, e dentro da faixa: erro de quem chama, nada vai ao fio */
  static unsigned char buf[sizeof(DsLinkMsg) + DSLINK_MAX_PAYLOAD]; /* o processo tem um link só; a mensagem sai inteira numa chamada */
  DsLinkMsg m;
  memset(&m, 0, sizeof m);
  m.magic = DSLINK_MAGIC; m.type = (uint8_t)type; m.version = DSLINK_VERSION; m.t = t; m.a = a; m.b = b; m.c = c; m.len = n;
  if (type == DSLINK_HELLO) snprintf(m.text, sizeof m.text, "%s", l->name);
  if (type == DSLINK_BUSY) snprintf(m.text, sizeof m.text, "%s", l->peer_name);
  memcpy(buf, &m, sizeof m);
  if (n) memcpy(buf + sizeof m, data, n);
  size_t total = sizeof m + n;
  if (send(l->fd, buf, total, MSG_NOSIGNAL | MSG_DONTWAIT) == (ssize_t)total) return true;
  if (type >= DSLINK_DATA || type == DSLINK_HELLO) dslink_close(l, "Conexão perdida"); /* um evento do aparelho não pode se perder */
  return false;
}

bool dslink_send(DsLink *l, int type, uint64_t t, uint32_t a, uint32_t b, uint32_t c) { return dslink_send_payload(l, type, t, a, b, c, NULL, 0); }

static void send_hello(DsLink *l) {
  if (l->hello_sent) return;
  l->hello_sent = true;
  dslink_send(l, DSLINK_HELLO, 0, (uint32_t)l->profile, 0, 0);
}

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
static void start(DsLink *l) {
  if (l->path_bad) { note(l, "Conexão indisponível: caminho do ponto de encontro longo demais"); l->retry_ms = now_ms() + 30000; return; }
  if (l->no_net || !make_path(l)) { note(l, "Conexão indisponível: pasta do ponto de encontro insegura"); l->retry_ms = now_ms() + 30000; return; }
  HANDLE mx = CreateMutexA(NULL, FALSE, "Local\\rom-capsule-dslink");
  if (mx && WaitForSingleObject(mx, 1000) == WAIT_TIMEOUT) { CloseHandle(mx); return; }
  struct sockaddr_un a;
  memset(&a, 0, sizeof a);
  a.sun_family = AF_UNIX;
  snprintf(a.sun_path, sizeof a.sun_path, "%s", l->path);
  int s = win_socket();
  if (s < 0) { note(l, "Conexão indisponível: este Windows não tem sockets locais (precisa do Windows 10 1803 ou mais novo)"); l->retry_ms = now_ms() + 30000; goto done; }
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
    l->state = DSLINK_LISTENING;
    note(l, "Aguardando outro jogo da mesma geração...");
  } else if (s >= 0) closesocket((SOCKET)s);
done:
  if (mx) { ReleaseMutex(mx); CloseHandle(mx); }
}
#else
static void start(DsLink *l) {
  if (l->path_bad) { note(l, "Conexão indisponível: caminho do ponto de encontro longo demais"); l->retry_ms = now_ms() + 30000; return; }
  if (!make_path(l)) { note(l, "Conexão indisponível: pasta do ponto de encontro insegura"); l->retry_ms = now_ms() + 30000; return; }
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
      l->state = DSLINK_LISTENING;
      note(l, "Aguardando outro jogo da mesma geração...");
      return;
    }
  }
  close(s); /* corrida entre duas janelas abrindo juntas, ou erro: tenta de novo daqui a pouco */
}
#endif

void dslink_enable(DsLink *l, bool on) {
  if (!on) {
    if (l->fd >= 0) dslink_close(l, NULL);
    if (l->lfd >= 0) { close(l->lfd); l->lfd = -1; unlink(l->path); }
    l->state = DSLINK_OFF;
    l->enabled = false;
    return;
  }
  l->enabled = true;
  l->retry_ms = 0;
}

bool dslink_attach(DsLink *l, int fd, uint64_t local_now, bool host) {
  (void)local_now;
  l->enabled = true;
  l->host = host;
  l->fd = fd;
  l->peer_hello = l->hello_sent = false;
  send_hello(l);
  return true;
}

void dslink_close(DsLink *l, const char *why) {
  if (l->fd >= 0) {
    if (l->state == DSLINK_CONNECTED && why == NULL) dslink_send(l, DSLINK_BYE, 0, 0, 0, 0);
    static unsigned char lixo[sizeof(DsLinkMsg) + DSLINK_MAX_PAYLOAD];
    while (recv(l->fd, lixo, sizeof lixo, MSG_DONTWAIT) > 0) {} /* o que o par ainda mandou: sem ler, o fechamento vira um reset e o BYE se perde */
    close(l->fd);
    l->fd = -1;
  }
  bool was = l->state == DSLINK_CONNECTED;
  l->state = l->lfd >= 0 ? DSLINK_LISTENING : DSLINK_OFF;
  l->hello_sent = l->peer_hello = false;
  l->peer_paused = l->paused = false;
  l->peer_t = l->sent_t = 0;
  l->qh = l->qn = 0;
  l->retry_ms = now_ms() + 500;
  if (why) note(l, "%s", why);
  else if (was) note(l, "Desconectado");
}

static void queue_push(DsLink *l, const DsLinkMsg *m, const uint8_t *data) {
  if (l->qn == DSLINK_QUEUE) { dslink_close(l, "Conexão perdida (fila cheia)"); return; }
  int i = (l->qh + l->qn++) % DSLINK_QUEUE;
  l->q[i].m = *m;
  if (m->len) memcpy(l->q[i].data, data, m->len);
}

bool dslink_pop(DsLink *l, DsLinkMsg *m, uint8_t *data) {
  if (!l->qn) return false;
  *m = l->q[l->qh].m;
  if (data && m->len) memcpy(data, l->q[l->qh].data, m->len);
  l->qh = (l->qh + 1) % DSLINK_QUEUE;
  l->qn--;
  return true;
}

static void handle(DsLink *l, const DsLinkMsg *m, const uint8_t *data, uint64_t local_now) {
  if (m->len && m->type < DSLINK_DATA) { dslink_close(l, "Mensagem inválida do outro jogo"); return; } /* só os eventos do aparelho têm carga */
  switch (m->type) {
  case DSLINK_HELLO:
    if (l->peer_hello) { dslink_close(l, "Mensagem inválida do outro jogo"); return; }
    l->peer_hello = true;
    snprintf(l->peer_name, sizeof l->peer_name, "%s", m->text);
    l->peer_profile = (int)m->a;
    send_hello(l);
    if (l->fd < 0) return;
    l->state = DSLINK_CONNECTED;
    l->base = local_now;
    l->peer_t = l->sent_t = 0;
    l->peer_paused = l->paused = false;
    note(l, "Conectado com %s", l->peer_name);
    return;
  case DSLINK_TIME: if (m->t > l->peer_t) l->peer_t = m->t; return;
  case DSLINK_PAUSE: l->peer_paused = true; return;
  case DSLINK_RESUME: l->peer_paused = false; return;
  case DSLINK_BYE: dslink_close(l, "O outro jogo foi fechado"); return;
  case DSLINK_BUSY: dslink_close(l, NULL); note(l, "Conexão ocupada: %s já está conectado a outro jogo", m->text); l->retry_ms = now_ms() + 3000; return;
  default:
    if (m->type < DSLINK_DATA || l->state != DSLINK_CONNECTED) { if (m->type < DSLINK_DATA) dslink_close(l, "Mensagem inválida do outro jogo"); return; }
    if (m->t > l->peer_t) l->peer_t = m->t;
    queue_push(l, m, data);
  }
}

void dslink_poll(DsLink *l, uint64_t local_now) {
  if (!l->enabled) return;
  int64_t now = now_ms();
  if (l->fd < 0 && l->lfd < 0 && now >= l->retry_ms) { start(l); l->retry_ms = now + 2000; }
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
    if (getsockopt(c, SOL_SOCKET, SO_PEERCRED, &cr, &len) != 0 || cr.uid != getuid()) { close(c); continue; } /* só o mesmo usuário */
#endif
    if (l->fd >= 0) { /* já há um par: avisa quem chegou e fecha */
      int keep = l->fd;
      l->fd = c;
      dslink_send(l, DSLINK_BUSY, 0, 0, 0, 0);
      l->fd = keep;
      DsLinkMsg lixo;
      while (recv(c, &lixo, sizeof lixo, MSG_DONTWAIT) > 0) {} /* o HELLO que ela mandou: sem ler antes de fechar, o fechamento vira um reset e o BUSY se perde */
      close(c);
      continue;
    }
    l->fd = c;
    l->host = true;
    l->hello_sent = l->peer_hello = false;
    l->last_rx_ms = now;
    send_hello(l);
  }
  while (l->fd >= 0) {
    static unsigned char buf[sizeof(DsLinkMsg) + DSLINK_MAX_PAYLOAD];
    DsLinkMsg m;
    ssize_t r = recv(l->fd, buf, sizeof buf, MSG_DONTWAIT);
    if (r < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) break;
      if (errno == EINTR) continue;
      dslink_close(l, "Conexão perdida");
      break;
    }
    if (r == 0) { dslink_close(l, l->state == DSLINK_CONNECTED ? "Conexão encerrada pelo outro jogo" : NULL); break; }
    if (r < (ssize_t)sizeof m) { dslink_close(l, "Mensagem inválida do outro jogo"); break; }
    memcpy(&m, buf, sizeof m);
    if (m.magic != DSLINK_MAGIC || m.version != DSLINK_VERSION || m.len > DSLINK_MAX_PAYLOAD || r != (ssize_t)(sizeof m + m.len)) { dslink_close(l, "Mensagem inválida do outro jogo"); break; }
    m.text[sizeof m.text - 1] = 0;
    l->last_rx_ms = now;
    handle(l, &m, buf + sizeof m, local_now);
  }
  if (l->fd >= 0 && l->state == DSLINK_CONNECTED && !l->peer_paused && now - l->last_rx_ms > DSLINK_TIMEOUT_MS) {
#ifdef POKE_TRACE
    fprintf(stderr, "link(depuração): sem resposta: parado há %lld ms; local=%llu peer_t=%llu sent_t=%llu base=%llu paused=%d peer_paused=%d qn=%d" "\n", (long long)(now - l->last_rx_ms), (unsigned long long)local_now, (unsigned long long)l->peer_t, (unsigned long long)l->sent_t, (unsigned long long)l->base, l->paused, l->peer_paused, l->qn);
#endif
    dslink_close(l, "Sem resposta do outro jogo");
  }
}

void dslink_wait(DsLink *l, int ms) {
  DS_CONTA(g_ds_nwait);
#ifdef _WIN32
  WSAPOLLFD p[2];
  int n = 0;
  if (l->fd >= 0) p[n++] = (WSAPOLLFD){(SOCKET)l->fd, POLLIN, 0};
  if (l->lfd >= 0) p[n++] = (WSAPOLLFD){(SOCKET)l->lfd, POLLIN, 0};
  if (n) WSAPoll(p, (ULONG)n, ms);
  else if (ms > 0) Sleep((DWORD)ms);
#else
  struct pollfd p[2];
  int n = 0;
  if (l->fd >= 0) p[n++] = (struct pollfd){l->fd, POLLIN, 0};
  if (l->lfd >= 0) p[n++] = (struct pollfd){l->lfd, POLLIN, 0};
  if (n) poll(p, (nfds_t)n, ms);
  else if (ms > 0) usleep((useconds_t)ms * 1000);
#endif
}

uint64_t dslink_time(const DsLink *l, uint64_t local_now) { return local_now >= l->base ? local_now - l->base : 0; }

uint64_t dslink_limit(const DsLink *l) { return l->base + l->peer_t + l->window; }

bool dslink_blocked(const DsLink *l, uint64_t local_now) {
  return l->state == DSLINK_CONNECTED && dslink_time(l, local_now) >= l->peer_t + l->window;
}

void dslink_publish(DsLink *l, uint64_t local_now, bool force) {
  if (l->state != DSLINK_CONNECTED || l->paused) return;
  uint64_t t = dslink_time(l, local_now);
  if (force ? t != l->sent_t || t == 0 : t - l->sent_t >= l->window / 2) {
    if (dslink_send(l, DSLINK_TIME, t, 0, 0, 0)) l->sent_t = t;
  }
}

void dslink_set_paused(DsLink *l, bool paused, uint64_t local_now) {
  if (l->state != DSLINK_CONNECTED || l->paused == paused) return;
  l->paused = paused;
  if (paused) dslink_send(l, DSLINK_PAUSE, dslink_time(l, local_now), 0, 0, 0);
  else {
    dslink_send(l, DSLINK_RESUME, dslink_time(l, local_now), 0, 0, 0);
    dslink_publish(l, local_now, true);
  }
}

const char *dslink_status(const DsLink *l, char *buf, size_t n) {
  if (l->state == DSLINK_CONNECTED) snprintf(buf, n, "conectado com %s%s", l->peer_name, l->peer_paused ? " (menu aberto)" : "");
  else if (l->state == DSLINK_LISTENING) snprintf(buf, n, "aguardando outro jogo");
  else if (l->enabled) snprintf(buf, n, "procurando outro jogo");
  else snprintf(buf, n, "conexão desligada");
  return buf;
}
