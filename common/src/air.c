/* O "ar" entre as janelas do 3DS (air.h). */
#ifndef _WIN32
#define _GNU_SOURCE
#endif
#include "air.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#define AIR_HZ_MS 268112 /* ciclos do ARM11 por milésimo */
enum { RING = 1 << 16, DEAD_MS = 1500, RETRY_MS = 1000 };
#define AIR_LAYOUT 5 /* muda quando a memória compartilhada muda de formato: versões diferentes não se veem */

typedef struct { uint32_t len, type, from, to; } MsgHead; /* from, to: as sessões de quem manda e de quem recebe */
typedef struct { _Atomic uint32_t head, tail; uint8_t pad[56]; uint8_t buf[RING]; } Ring; /* contam bytes sem dar a volta; a posição é o resto por RING */
typedef struct { _Atomic uint32_t seq, len; uint8_t data[AIR_BOARD_MAX]; } Board;          /* seq ímpar = sendo escrito */
typedef struct {
  _Atomic uint32_t session, paused, beat;
  _Atomic uint64_t walk;
  char name[32];
  int32_t profile;
  Board board[AIR_BOARDS];
  Ring from[AIR_SEATS]; /* o que o lugar k mandou para este */
} Seat;
typedef struct { Seat seat[AIR_SEATS]; uint64_t common[AIR_COMMON / 8]; } Shm;

struct Air {
  Shm *shm;
  char base[200], name[32];
  int profile, seat;
  uint32_t session;
  int64_t retry_ms;
  uint32_t beat[AIR_SEATS]; int64_t beat_ms[AIR_SEATS]; /* o último sinal de vida de cada um e quando ele mudou */
  bool live[AIR_SEATS];
  bool paused;
  struct AirNet *net; /* pela rede local (air_lan.inc); NULL = entre janelas deste computador */
  uint64_t now, shift; /* o tempo desta janela, e o que se tira dele para dar o avanço (air_align) */
#ifdef _WIN32
  HANDLE map, lock, gate; /* gate: a trava da área comum, tomada por instantes */
#else
  int lock, gate;
#endif
};

static int64_t ms_now(void) {
#ifdef _WIN32
  return (int64_t)GetTickCount64();
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
#endif
}

#ifdef _WIN32
/* a trava é a existência do objeto, e não a posse: ele some quando o último processo que o abriu termina */
static bool lock_take(Air *a, int k) {
  char nm[240];
  snprintf(nm, sizeof nm, "%s-seat%d", a->base, k);
  HANDLE m = CreateMutexA(NULL, FALSE, nm);
  if (!m) return false;
  if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(m); return false; }
  a->lock = m;
  return true;
}
static void lock_drop(Air *a) { if (a->lock) CloseHandle(a->lock); a->lock = NULL; }
static bool lock_dead(Air *a, int k) {
  char nm[240];
  snprintf(nm, sizeof nm, "%s-seat%d", a->base, k);
  HANDLE m = OpenMutexA(SYNCHRONIZE, FALSE, nm);
  if (!m) return GetLastError() == ERROR_FILE_NOT_FOUND;
  CloseHandle(m);
  return false;
}
static bool shm_open_(Air *a, const char *id) {
  if (snprintf(a->base, sizeof a->base, "Local\\rom-capsule-air%d-%s", AIR_LAYOUT, id) >= (int)sizeof a->base) return false;
  a->map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, (DWORD)sizeof(Shm), a->base);
  if (!a->map) return false;
  a->shm = MapViewOfFile(a->map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shm));
  if (!a->shm) { CloseHandle(a->map); a->map = NULL; return false; }
  return true;
}
static void shm_close_(Air *a) { if (a->shm) UnmapViewOfFile(a->shm); if (a->map) CloseHandle(a->map); a->shm = NULL; a->map = NULL; }
static bool gate_open(Air *a) { char nm[240]; snprintf(nm, sizeof nm, "%s-gate", a->base); a->gate = CreateMutexA(NULL, FALSE, nm); return a->gate != NULL; }
static bool gate_take(Air *a) { DWORD r = WaitForSingleObject(a->gate, 250); return r == WAIT_OBJECT_0 || r == WAIT_ABANDONED; } /* abandonada: quem a segurava morreu, e ela passa para cá */
static void gate_drop(Air *a) { ReleaseMutex(a->gate); }
static void gate_close(Air *a) { if (a->gate) CloseHandle(a->gate); a->gate = NULL; }
#else
static int seat_file(const Air *a, int k) {
  char nm[240];
  snprintf(nm, sizeof nm, "%s.seat%d", a->base, k);
  return open(nm, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
}
static bool lock_take(Air *a, int k) {
  int fd = seat_file(a, k);
  if (fd < 0) return false;
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) { close(fd); return false; }
  a->lock = fd;
  return true;
}
static void lock_drop(Air *a) { if (a->lock >= 0) close(a->lock); a->lock = -1; }
static bool lock_dead(Air *a, int k) {
  int fd = seat_file(a, k);
  if (fd < 0) return false;
  bool dead = flock(fd, LOCK_SH | LOCK_NB) == 0; /* compartilhada: duas janelas conferindo ao mesmo tempo não se atrapalham */
  close(fd);
  return dead;
}
/* a pasta é só do usuário (0700); em /tmp, sem o XDG_RUNTIME_DIR, o dono é conferido para ninguém plantar uma */
static bool shm_open_(Air *a, const char *id) {
  char dir[120];
  const char *x = getenv("XDG_RUNTIME_DIR");
  if (x && *x && strlen(x) < 90) snprintf(dir, sizeof dir, "%s/rom-capsule", x);
  else snprintf(dir, sizeof dir, "/tmp/rom-capsule-%u", (unsigned)getuid());
  if (mkdir(dir, 0700) != 0 && errno != EEXIST) return false;
  struct stat st;
  if (lstat(dir, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid() || (st.st_mode & 077)) return false;
  if (snprintf(a->base, sizeof a->base, "%s/air%d-%s", dir, AIR_LAYOUT, id) >= (int)sizeof a->base) return false;
  int fd = open(a->base, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
  if (fd < 0) return false;
  void *p = ftruncate(fd, (off_t)sizeof(Shm)) == 0 ? mmap(NULL, sizeof(Shm), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0) : MAP_FAILED;
  close(fd);
  if (p == MAP_FAILED) return false;
  a->shm = p;
  return true;
}
static void shm_close_(Air *a) { if (a->shm) munmap(a->shm, sizeof(Shm)); a->shm = NULL; }
static bool gate_open(Air *a) { char nm[240]; snprintf(nm, sizeof nm, "%s.gate", a->base); a->gate = open(nm, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600); return a->gate >= 0; }
static bool gate_take(Air *a) { /* o sistema solta a trava sozinho se quem a segura morrer */
  for (int i = 0; i < 2500; i++) { if (flock(a->gate, LOCK_EX | LOCK_NB) == 0) return true; nanosleep(&(struct timespec){0, 100000}, NULL); }
  return false;
}
static void gate_drop(Air *a) { flock(a->gate, LOCK_UN); }
static void gate_close(Air *a) { if (a->gate >= 0) close(a->gate); a->gate = -1; }
#endif

static uint32_t new_session(const Air *a) {
  static uint32_t serial;
  uint64_t x = (uint64_t)time(NULL) * 0x9E3779B97F4A7C15ull ^ (uint64_t)ms_now() << 20 ^ (uint64_t)(uintptr_t)a ^ (uint64_t)++serial << 48;
#ifdef _WIN32
  x ^= (uint64_t)GetCurrentProcessId() * 0xD6E8FEB86659FD93ull;
#else
  x ^= (uint64_t)getpid() * 0xD6E8FEB86659FD93ull;
#endif
  x ^= x >> 32; x *= 0xD6E8FEB86659FD93ull; x ^= x >> 32;
  return (uint32_t)x ? (uint32_t)x : 1;
}

static void board_put(Board *d, const void *data, uint32_t n) {
  uint32_t s = atomic_load_explicit(&d->seq, memory_order_relaxed);
  atomic_store_explicit(&d->seq, s + 1, memory_order_relaxed);
  atomic_thread_fence(memory_order_release);
  if (n) memcpy(d->data, data, n);
  atomic_store_explicit(&d->len, n, memory_order_relaxed);
  atomic_store_explicit(&d->seq, s + 2, memory_order_release);
}
static uint32_t rec_size(uint32_t n) { return (uint32_t)sizeof(MsgHead) + ((n + 7) & ~7u); }
static void ring_put(Ring *r, uint32_t at, const void *d, uint32_t n) {
  uint32_t p = at % RING, k = RING - p < n ? RING - p : n;
  memcpy(r->buf + p, d, k);
  memcpy(r->buf, (const uint8_t *)d + k, n - k);
}
static bool ring_push(Ring *r, const MsgHead *m, const void *data) {
  uint32_t h = atomic_load_explicit(&r->head, memory_order_relaxed);
  if (RING - (h - atomic_load_explicit(&r->tail, memory_order_acquire)) < rec_size(m->len)) return false;
  ring_put(r, h, m, sizeof *m);
  if (m->len) ring_put(r, h + (uint32_t)sizeof *m, data, m->len);
  atomic_store_explicit(&r->head, h + rec_size(m->len), memory_order_release);
  return true;
}
#include "air_lan.inc"

static void take_seat(Air *a) {
  a->retry_ms = ms_now() + RETRY_MS;
  for (int k = 0; k < AIR_SEATS; k++) {
    if (!lock_take(a, k)) continue;
    Seat *s = &a->shm->seat[k];
    atomic_store(&s->session, 0); /* o que uma janela morta deixou aqui não vale mais */
    for (int j = 0; j < AIR_SEATS; j++) atomic_store(&s->from[j].tail, atomic_load(&s->from[j].head));
    for (int b = 0; b < AIR_BOARDS; b++) { atomic_store(&s->board[b].len, 0); atomic_store(&s->board[b].seq, (atomic_load(&s->board[b].seq) + 2) & ~1u); }
    memcpy(s->name, a->name, sizeof s->name);
    s->profile = a->profile;
    atomic_store(&s->paused, a->paused);
    atomic_fetch_add(&s->beat, 1);
    a->seat = k;
    a->session = new_session(a);
    if (gate_take(a)) { /* a primeira janela a chegar limpa a área comum: o que há nela é de um grupo que já fechou */
      bool alone = true;
      for (int j = 0; j < AIR_SEATS; j++) if (j != k && atomic_load(&a->shm->seat[j].session) && !lock_dead(a, j)) alone = false;
      if (alone) memset(a->shm->common, 0, sizeof a->shm->common);
      gate_drop(a);
    }
    atomic_store(&s->session, a->session);
    return;
  }
}

Air *air_open(const char *gen, const char *tag, const char *name, int profile) {
  Air *a = calloc(1, sizeof *a);
  if (!a) return NULL;
  a->seat = -1;
#ifndef _WIN32
  a->lock = a->gate = -1;
#endif
  a->profile = profile;
  snprintf(a->name, sizeof a->name, "%s", name ? name : "");
  if (g_lan) { if (net_open(a, gen, tag)) return a; net_close(a); free(a); return NULL; }
  char id[80];
  uint32_t h = 2166136261u; /* a marca pode ser um caminho: vai só o resumo dela */
  for (const char *p = tag ? tag : ""; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
  if (tag && *tag) snprintf(id, sizeof id, "%.20s-%08x", gen, h); else snprintf(id, sizeof id, "%.20s", gen);
  if (!shm_open_(a, id)) { free(a); return NULL; }
  if (!gate_open(a)) { shm_close_(a); free(a); return NULL; }
  take_seat(a);
  return a;
}

void air_close(Air *a) {
  if (!a) return;
  if (a->net) { net_close(a); free(a); return; }
  if (a->seat >= 0) { atomic_store(&a->shm->seat[a->seat].session, 0); lock_drop(a); }
  gate_close(a);
  shm_close_(a);
  free(a);
}

int air_seat(const Air *a) { return a ? a->seat : -1; }

void air_poll(Air *a, uint64_t now) {
  if (!a) return;
  int64_t t = ms_now();
  a->now = now;
  if (a->net) { if (a->seat >= 0) atomic_store(&a->shm->seat[a->seat].walk, now - a->shift); net_step(a, true); return; }
  if (a->seat < 0) { if (t >= a->retry_ms) take_seat(a); if (a->seat < 0) return; }
  Seat *me = &a->shm->seat[a->seat];
  atomic_store_explicit(&me->walk, now - a->shift, memory_order_release);
  atomic_fetch_add_explicit(&me->beat, 1, memory_order_relaxed);
  for (int k = 0; k < AIR_SEATS; k++) {
    if (k == a->seat) continue;
    Seat *s = &a->shm->seat[k];
    if (!atomic_load_explicit(&s->session, memory_order_acquire)) { a->live[k] = false; continue; }
    uint32_t b = atomic_load_explicit(&s->beat, memory_order_relaxed);
    if (b != a->beat[k] || !a->beat_ms[k]) { a->beat[k] = b; a->beat_ms[k] = t; a->live[k] = true; }
    else if (t - a->beat_ms[k] > DEAD_MS) { /* parada há muito tempo: só a trava diz se ela morreu (a janela pode estar no menu) */
      a->beat_ms[k] = t;
      a->live[k] = !lock_dead(a, k);
    }
  }
}

void air_idle(Air *a) { if (a && a->net) net_step(a, false); }

void air_set_paused(Air *a, bool paused) {
  if (!a) return;
  bool change = a->paused != paused;
  a->paused = paused;
  if (a->seat >= 0) atomic_store(&a->shm->seat[a->seat].paused, paused);
  if (a->net && change) for (int i = 0; i < NET_PEERS; i++) if (a->net->peer[i].used) net_say_seat(a, &a->net->peer[i]);
}

bool air_present(const Air *a, int k) { return a && a->seat >= 0 && k >= 0 && k < AIR_SEATS && k != a->seat && a->live[k]; }
int air_count(const Air *a) { int c = 0; for (int k = 0; k < AIR_SEATS; k++) c += air_present(a, k); return c; }
uint32_t air_session(const Air *a, int k) { return air_present(a, k) ? atomic_load_explicit(&a->shm->seat[k].session, memory_order_acquire) : 0; }
bool air_paused(const Air *a, int k) { return air_present(a, k) && atomic_load(&a->shm->seat[k].paused); }
static uint64_t walk(const Air *a, int k) { return atomic_load_explicit(&a->shm->seat[k].walk, memory_order_acquire); }
int64_t air_lead(const Air *a, int k) {
  if (!air_present(a, k)) return 0;
  int64_t d = (int64_t)(a->now - a->shift - walk(a, k));
  if (!a->net || d <= 0 || atomic_load(&a->shm->seat[k].paused)) return d;
  /* pela rede o horário dele chega atrasado e às vezes aos trancos; ele continuou andando nesse meio-tempo, então conta como se tivesse andado (até um quarto de segundo) */
  int64_t ms = ms_now() - a->beat_ms[k], go = (ms > a->net->coast ? a->net->coast : ms) * AIR_HZ_MS;
  return d > go ? d - go : 0;
}
uint64_t air_walk(const Air *a, int k) { return air_present(a, k) ? walk(a, k) : 0; }
void air_align(Air *a, int k) {
  if (!air_present(a, k)) return;
  a->shift = a->now - walk(a, k);
  atomic_store_explicit(&a->shm->seat[a->seat].walk, a->now - a->shift, memory_order_release);
}

const char *air_name(const Air *a, int k, int *profile) {
  static char nm[32];
  if (!air_present(a, k)) return "";
  memcpy(nm, a->shm->seat[k].name, sizeof nm);
  nm[sizeof nm - 1] = 0;
  if (profile) *profile = a->shm->seat[k].profile;
  return nm;
}

bool air_room(const Air *a, int k, uint32_t n) {
  if (!air_present(a, k) || n > AIR_MSG_MAX) return false;
  if (a->net) return net_room((Air *)a, k, n);
  const Ring *r = &a->shm->seat[k].from[a->seat];
  return RING - (atomic_load_explicit(&r->head, memory_order_relaxed) - atomic_load_explicit(&r->tail, memory_order_acquire)) >= rec_size(n);
}

bool air_idle_to(Air *a, int k) { return a && a->net && air_present(a, k) && net_calm(a, k); }

static void ring_get(const Ring *r, uint32_t at, void *d, uint32_t n) {
  uint32_t p = at % RING, k = RING - p < n ? RING - p : n;
  memcpy(d, r->buf + p, k);
  memcpy((uint8_t *)d + k, r->buf, n - k);
}

bool air_send(Air *a, int k, uint32_t type, const void *data, uint32_t n) {
  uint32_t to = air_session(a, k);
  if (!to || !air_room(a, k, n)) return false;
  if (a->net) return net_send(a, k, type, data, n);
  return ring_push(&a->shm->seat[k].from[a->seat], &(MsgHead){n, type, a->session, to}, data);
}

bool air_recv(Air *a, int *seat, uint32_t *type, uint8_t *data, uint32_t *n) {
  if (!a || a->seat < 0) return false;
  if (a->net) net_peek(a);
  if (a->seat < 0) return false;
  for (int k = 0; k < AIR_SEATS; k++) {
    if (k == a->seat) continue;
    Ring *r = &a->shm->seat[a->seat].from[k];
    for (;;) {
      uint32_t h = atomic_load_explicit(&r->head, memory_order_acquire), t = atomic_load_explicit(&r->tail, memory_order_relaxed), have = h - t;
      if (!have) break;
      MsgHead m = {0};
      if (have >= sizeof m) ring_get(r, t, &m, sizeof m);
      if (have > RING || have < sizeof m || m.len > AIR_MSG_MAX || rec_size(m.len) > have) { atomic_store(&r->tail, h); break; } /* fila estragada: recomeça vazia */
      bool ok = m.to == a->session && m.from == atomic_load_explicit(&a->shm->seat[k].session, memory_order_acquire); /* sobra de outra janela que ocupou um dos dois lugares não vale */
      if (ok) ring_get(r, t + (uint32_t)sizeof m, data, m.len);
      atomic_store_explicit(&r->tail, t + rec_size(m.len), memory_order_release);
      if (!ok) continue;
      *seat = k; *type = m.type; *n = m.len;
      return true;
    }
  }
  return false;
}

void air_publish(Air *a, int b, const void *data, uint32_t n) {
  if (!a || n > AIR_BOARD_MAX) return;
  if (a->net) { /* só vai pela rede o que mudou */
    if (a->net->mine_n[b] == n && (!n || !memcmp(a->net->mine[b], data, n))) return;
    a->net->mine_n[b] = n;
    if (n) memcpy(a->net->mine[b], data, n);
    for (int i = 0; i < NET_PEERS; i++) if (a->net->peer[i].used) net_say_board(a, &a->net->peer[i], (uint32_t)b);
  }
  if (a->seat >= 0) board_put(&a->shm->seat[a->seat].board[b], data, n);
}

bool air_area(Air *a) { return !a || !a->net || net_area(a); }
const void *air_look(Air *a) { if (!a || !a->net) return NULL; net_peek(a); return a->seat >= 0 ? a->shm->common : NULL; }
bool air_is_lan(const Air *a) { return a && a->net; }
void *air_lock(Air *a) { if (a && a->net) return net_area(a) ? (a->net->inside = true, a->shm->common) : NULL; return a && a->seat >= 0 && gate_take(a) ? a->shm->common : NULL; }
void air_unlock(Air *a) { if (a->net) net_area_done(a); else gate_drop(a); }
uint32_t air_my_session(const Air *a) { return a && a->seat >= 0 ? a->session : 0; }

uint32_t air_read(const Air *a, int k, int b, uint8_t *data) {
  if (!air_present(a, k)) return 0;
  const Board *d = &a->shm->seat[k].board[b];
  for (int i = 0; i < 100; i++) {
    uint32_t s = atomic_load_explicit(&d->seq, memory_order_acquire);
    if (s & 1) continue;
    uint32_t n = atomic_load_explicit(&d->len, memory_order_relaxed);
    if (n > AIR_BOARD_MAX) return 0;
    memcpy(data, d->data, n);
    atomic_thread_fence(memory_order_acquire);
    if (atomic_load_explicit(&d->seq, memory_order_relaxed) == s) return n;
  }
  return 0;
}
