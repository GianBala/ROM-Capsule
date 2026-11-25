#include "link_ensaio.h"

/* Ver link_ensaio.h. Sem DS_LINK_ENSAIO este arquivo não gera código. */
typedef int link_ensaio_vazio;

#ifdef DS_LINK_ENSAIO
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

#ifdef ENSAIO_DSLINK
#define L_init dslink_init
#define L_set_path dslink_set_path
#define L_enable dslink_enable
#define L_poll dslink_poll
#define L_wait dslink_wait
#define L_connected dslink_connected
#define L_time dslink_time
#define L_blocked dslink_blocked
#define L_publish dslink_publish
#define L_limit dslink_limit
static void L_drain(EnsLink *l) { DsLinkMsg m; while (dslink_pop(l, &m, NULL)) {} }   /* nenhuma mensagem do aparelho neste ensaio */
enum { L_STATE_CONNECTED = DSLINK_CONNECTED };
#else
#define L_init link_init
#define L_set_path link_set_path
#define L_enable link_enable
#define L_poll link_poll
#define L_wait link_wait
#define L_connected link_connected
#define L_time link_time
#define L_blocked link_blocked
#define L_publish link_publish
static uint64_t L_limit(const EnsLink *l) { return l->base + l->peer_t + l->window; }
static void L_drain(EnsLink *l) { LinkMsg m; while (link_pop(l, &m)) {} }
#endif

double ensaio_now_ms(void) {
#ifdef _WIN32
  LARGE_INTEGER f, c;
  QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&c);
  return 1000.0 * (double)c.QuadPart / (double)f.QuadPart;
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return 1000.0 * (double)t.tv_sec + (double)t.tv_nsec / 1e6;
#endif
}

bool ensaio_init(NDS *n, Ensaio *e, uint64_t window, const char *sock, int profile) {
  memset(e, 0, sizeof *e);
  L_init(&e->l, "nds-ensaio", "ensaio", profile, window);
  if (sock && *sock) L_set_path(&e->l, sock);
  const char *z = getenv("POKE_ENSAIO_LAZY");
  e->lazy = z && *z == '1';
  L_enable(&e->l, true);
  n->ensaio = e;
  n->link_waiting = false;
  return true;
}

bool ensaio_wait_peer(NDS *n, unsigned max_ms) {
  Ensaio *e = n->ensaio;
  double t0 = ensaio_now_ms();
  while (ensaio_now_ms() - t0 < (double)max_ms) {
    L_poll(&e->l, (uint64_t)n->now);
    if (L_connected(&e->l)) return true;
    L_wait(&e->l, 1);
  }
  return false;
}

int64_t ensaio_limit(NDS *n, int64_t target) {
  Ensaio *e = n->ensaio;
  EnsLink *l = &e->l;
  uint64_t now = (uint64_t)n->now;
  if (!L_connected(l)) return target;             /* sem par (ainda ou já): anda sozinho */
  uint64_t before = l->sent_t;
  L_publish(l, now, false);
  if (l->sent_t != before) e->nsent++;
  if (e->lazy) {
    if ((uint64_t)target > L_limit(l)) {          /* o alvo passaria do limite que se conhece: só agora vale ler o socket */
      L_poll(l, now); e->npoll++;
      L_drain(l);
      if (!L_connected(l)) return target;
    }
  } else {
    uint64_t lt = L_time(l, now);
    if (lt - e->polled >= l->window / 4 || L_blocked(l, now)) { e->polled = lt; L_poll(l, now); e->npoll++; }
    L_drain(l);
    if (!L_connected(l)) return target;           /* o par saiu */
  }
  uint64_t lim = L_limit(l);                      /* até onde o par permite */
  if ((uint64_t)target > lim) target = (int64_t)lim;
  if (target <= n->now) {                         /* no limite: avisa o tempo na hora e pede ao laço que espere */
    uint64_t b = l->sent_t;
    L_publish(l, now, true);
    if (l->sent_t != b) e->nsent++;
    e->nblocked++;
    n->link_waiting = true;
  }
  return target;
}

void ensaio_wait(NDS *n) {
  Ensaio *e = n->ensaio;
  uint64_t now = (uint64_t)n->now;
  L_wait(&e->l, 2);
  L_poll(&e->l, now);
  L_drain(&e->l);
  e->nwait++;
}

void ensaio_report(NDS *n, int frames, double wall_ms) {
  Ensaio *e = n->ensaio;
  double secs = (double)frames / 59.8261;          /* quadros por segundo do DS */
  fprintf(stderr, "ensaio: %s %s W=%llu frames=%d wall_ms=%.1f x_real=%.2f enviadas=%llu leituras=%llu esperas=%llu bloqueios=%llu peer_t=%llu estado=%s\n",
#ifdef ENSAIO_DSLINK
          "dslink",
#else
          "link.c",
#endif
          e->lazy ? "preguicoso" : "a-cada-W/4", (unsigned long long)e->l.window, frames, wall_ms, secs / (wall_ms / 1000.0), (unsigned long long)e->nsent,
          (unsigned long long)e->npoll, (unsigned long long)e->nwait, (unsigned long long)e->nblocked, (unsigned long long)e->l.peer_t, L_connected(&e->l) ? "conectado" : "sem par");
}
#endif
