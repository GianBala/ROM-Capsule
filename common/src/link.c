#define _GNU_SOURCE
#include "link.h"

#include <errno.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

static int64_t now_ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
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
  l->fd = l->lfd = -1;
  snprintf(l->gen, sizeof l->gen, "%s", gen);
  snprintf(l->name, sizeof l->name, "%s", game_name);
  l->profile = profile;
  l->window = window ? window : 2048;
}

void link_set_path(Link *l, const char *path) { snprintf(l->path, sizeof l->path, "%s", path); }

/* A pasta do ponto de encontro é só do usuário (0700); com /tmp no lugar do XDG_RUNTIME_DIR, confere o dono para ninguém plantar uma. */
static bool make_path(Link *l) {
  if (l->path[0]) return true;
  char dir[100];
  const char *x = getenv("XDG_RUNTIME_DIR");
  if (x && *x && strlen(x) < 60) snprintf(dir, sizeof dir, "%s/pokemon-native", x);
  else snprintf(dir, sizeof dir, "/tmp/pokemon-native-%u", (unsigned)getuid());
  if (mkdir(dir, 0700) != 0 && errno != EEXIST) return false;
  struct stat st;
  if (lstat(dir, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid() || (st.st_mode & 077)) return false;
  return snprintf(l->path, sizeof l->path, "%s/link-%s.sock", dir, l->gen) < (int)sizeof l->path;
}

bool link_send(Link *l, int type, uint64_t t, uint32_t a, uint32_t b, uint32_t c) {
  if (l->fd < 0) return false;
  LinkMsg m;
  memset(&m, 0, sizeof m);
  m.magic = LINK_MAGIC; m.type = (uint8_t)type; m.version = LINK_VERSION; m.t = t; m.a = a; m.b = b; m.c = c;
  if (type == LINK_HELLO) snprintf(m.text, sizeof m.text, "%s", l->name);
  if (type == LINK_BUSY) snprintf(m.text, sizeof m.text, "%s", l->peer_name);
  if (send(l->fd, &m, sizeof m, MSG_NOSIGNAL | MSG_DONTWAIT) == (ssize_t)sizeof m) return true;
  if (type >= LINK_DATA || type == LINK_HELLO) link_close(l, "Conexão perdida"); /* um evento do aparelho não pode se perder */
  return false;
}

static void send_hello(Link *l) {
  if (l->hello_sent) return;
  l->hello_sent = true;
  link_send(l, LINK_HELLO, 0, (uint32_t)l->profile, 0, 0);
}

static void start(Link *l) {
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
      l->state = LINK_LISTENING;
      note(l, "Aguardando outro jogo da mesma geração...");
      return;
    }
  }
  close(s); /* corrida entre duas janelas abrindo juntas, ou erro: tenta de novo daqui a pouco */
}

void link_enable(Link *l, bool on) {
  if (!on) {
    if (l->fd >= 0) link_close(l, NULL);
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
  l->state = l->lfd >= 0 ? LINK_LISTENING : LINK_OFF;
  l->hello_sent = l->peer_hello = false;
  l->peer_paused = l->paused = false;
  l->peer_t = l->sent_t = 0;
  l->qh = l->qn = 0;
  l->retry_ms = now_ms() + 500;
  if (why) note(l, "%s", why);
  else if (was) note(l, "Desconectado");
}

static void queue_push(Link *l, const LinkMsg *m) {
  if (l->qn == LINK_QUEUE) { link_close(l, "Conexão perdida (fila cheia)"); return; }
  l->q[(l->qh + l->qn++) % LINK_QUEUE] = *m;
}

bool link_pop(Link *l, LinkMsg *m) {
  if (!l->qn) return false;
  *m = l->q[l->qh];
  l->qh = (l->qh + 1) % LINK_QUEUE;
  l->qn--;
  return true;
}

static void handle(Link *l, const LinkMsg *m, uint64_t local_now) {
  switch (m->type) {
  case LINK_HELLO:
    if (l->peer_hello) { link_close(l, "Mensagem inválida do outro jogo"); return; }
    l->peer_hello = true;
    snprintf(l->peer_name, sizeof l->peer_name, "%s", m->text);
    l->peer_profile = (int)m->a;
    send_hello(l);
    if (l->fd < 0) return;
    l->state = LINK_CONNECTED;
    l->base = local_now;
    l->peer_t = l->sent_t = 0;
    l->peer_paused = l->paused = false;
    note(l, "Conectado com %s", l->peer_name);
    return;
  case LINK_TIME: if (m->t > l->peer_t) l->peer_t = m->t; return;
  case LINK_PAUSE: l->peer_paused = true; return;
  case LINK_RESUME: l->peer_paused = false; return;
  case LINK_BYE: link_close(l, "O outro jogo foi fechado"); return;
  case LINK_BUSY: link_close(l, NULL); note(l, "Conexão ocupada: %s já está conectado a outro jogo", m->text); l->retry_ms = now_ms() + 3000; return;
  default:
    if (m->type < LINK_DATA || l->state != LINK_CONNECTED) { if (m->type < LINK_DATA) link_close(l, "Mensagem inválida do outro jogo"); return; }
    if (m->t > l->peer_t) l->peer_t = m->t;
    queue_push(l, m);
  }
}

void link_poll(Link *l, uint64_t local_now) {
  if (!l->enabled) return;
  int64_t now = now_ms();
  if (l->fd < 0 && l->lfd < 0 && now >= l->retry_ms) { start(l); l->retry_ms = now + 2000; }
  while (l->lfd >= 0) {
    int c = accept4(l->lfd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (c < 0) break;
    struct ucred cr;
    socklen_t len = sizeof cr;
    if (getsockopt(c, SOL_SOCKET, SO_PEERCRED, &cr, &len) != 0 || cr.uid != getuid()) { close(c); continue; } /* só o mesmo usuário */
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
    send_hello(l);
  }
  while (l->fd >= 0) {
    LinkMsg m;
    ssize_t r = recv(l->fd, &m, sizeof m, MSG_DONTWAIT);
    if (r < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) break;
      if (errno == EINTR) continue;
      link_close(l, "Conexão perdida");
      break;
    }
    if (r == 0) { link_close(l, l->state == LINK_CONNECTED ? "Conexão encerrada pelo outro jogo" : NULL); break; }
    if (r != (ssize_t)sizeof m || m.magic != LINK_MAGIC || m.version != LINK_VERSION) { link_close(l, "Mensagem inválida do outro jogo"); break; }
    m.text[sizeof m.text - 1] = 0;
    l->last_rx_ms = now;
    handle(l, &m, local_now);
  }
  if (l->fd >= 0 && l->state == LINK_CONNECTED && !l->peer_paused && now - l->last_rx_ms > LINK_TIMEOUT_MS) link_close(l, "Sem resposta do outro jogo");
}

void link_wait(Link *l, int ms) {
  struct pollfd p[2];
  int n = 0;
  if (l->fd >= 0) p[n++] = (struct pollfd){l->fd, POLLIN, 0};
  if (l->lfd >= 0) p[n++] = (struct pollfd){l->lfd, POLLIN, 0};
  if (n) poll(p, (nfds_t)n, ms);
  else if (ms > 0) usleep((useconds_t)ms * 1000);
}

uint64_t link_time(const Link *l, uint64_t local_now) { return local_now >= l->base ? local_now - l->base : 0; }

bool link_blocked(const Link *l, uint64_t local_now) {
  return l->state == LINK_CONNECTED && link_time(l, local_now) >= l->peer_t + l->window;
}

void link_publish(Link *l, uint64_t local_now, bool force) {
  if (l->state != LINK_CONNECTED || l->paused) return;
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
  if (l->state == LINK_CONNECTED) snprintf(buf, n, "conectado com %s%s", l->peer_name, l->peer_paused ? " (menu aberto)" : "");
  else if (l->state == LINK_LISTENING) snprintf(buf, n, "aguardando outro jogo");
  else if (l->enabled) snprintf(buf, n, "procurando outro jogo");
  else snprintf(buf, n, "conexão desligada");
  return buf;
}
