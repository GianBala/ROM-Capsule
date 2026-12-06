#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dsgroup.h"
#include "lang.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>
#endif

/* Ver dsgroup.h. */

static int64_t ms_now(void) {
#ifdef _WIN32
  return (int64_t)GetTickCount64();
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
#endif
}

#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
/* só em build de ensaio (-DPOKE_LINKSTAT): uma linha por decisão do grupo (quem conectou, quem caiu e por quê, HELLO, formação, entrada), com o relógio em ms e o lugar */
#define GTR(g, ...) do { fprintf(stderr, "[%7lld] S%d ", (long long)(ms_now() % 10000000), (g)->seat); fprintf(stderr, __VA_ARGS__); fputc(10, stderr); } while (0)
#else
#define GTR(g, ...) ((void)0)
#endif

static void gnote(DsGroup *g, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(g->notice, sizeof g->notice, fmt, ap);
  va_end(ap);
  g->notice_new = true;
}

/* O identificador do grupo: diferente de zero e dificilmente igual entre dois grupos formados ao mesmo tempo (relógio fino, processo, endereço e um contador). */
static uint32_t make_gid(const DsGroup *g) {
  static uint32_t ctr;
  uint64_t x;
#ifdef _WIN32
  LARGE_INTEGER q;
  QueryPerformanceCounter(&q);
  x = (uint64_t)q.QuadPart * 0x9E3779B97F4A7C15ull ^ ((uint64_t)GetCurrentProcessId() << 32);
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  x = ((uint64_t)t.tv_sec * 1000000007ull + (uint64_t)t.tv_nsec) * 0x9E3779B97F4A7C15ull ^ ((uint64_t)getpid() << 32);
#endif
  x ^= (uint64_t)(uintptr_t)g * 0xC2B2AE3D27D4EB4Full;
  x ^= (uint64_t)(++ctr) << 17;
  x ^= x >> 29; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 32;
  uint32_t r = (uint32_t)x;
  return r ? r : 1;
}

/* ---------------- o lugar ---------------- */

static bool seat_try(DsGroup *g, int k) {
#ifdef _WIN32
  unsigned h = 2166136261u;
  for (const char *p = g->prefix; *p; p++) { h ^= (unsigned char)*p; h *= 16777619u; }
  char name[96];
  snprintf(name, sizeof name, "Local\\rom-capsule-dsseat-%08x-%d", h, k);
  HANDLE m = CreateMutexA(NULL, FALSE, name);
  if (!m) return false;
  if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(m); return false; }
  g->lock = m;
  return true;
#else
  char p[128];
  snprintf(p, sizeof p, "%s-seat%d.lock", g->prefix, k);
  int fd = open(p, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
  if (fd < 0) return false;
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) { close(fd); return false; }
  g->lock_fd = fd;
  return true;
#endif
}

static void seat_release(DsGroup *g) {
#ifdef _WIN32
  if (g->lock) { CloseHandle((HANDLE)g->lock); g->lock = NULL; }
#else
  if (g->lock_fd >= 0) { close(g->lock_fd); g->lock_fd = -1; }
#endif
}

static void pair_path(const DsGroup *g, int j, char *out, size_t n) {
  int a = g->seat < j ? g->seat : j, b = g->seat < j ? j : g->seat;
  snprintf(out, n, "%s-%d%d.sock", g->prefix, a, b);
}

static void init_links(DsGroup *g) {
  for (int j = 0; j < DSGROUP_SEATS; j++) {
    if (j == g->seat) continue;
    char p[128];
    pair_path(g, j, p, sizeof p);
    dslink_init(&g->peer[j], g->gen, g->name, g->profile, g->window);
    dslink_set_path(&g->peer[j], p);
    g->peer[j].lang = g->lang;
    g->st[j] = GS_DOWN;
    dslink_enable(&g->peer[j], true);
  }
}

void dsgroup_init(DsGroup *g, const char *gen, const char *game_name, int profile, uint64_t window, uint64_t frame, const char *sock) {
  memset(g, 0, sizeof *g);
  g->seat = -1;
  g->join_seat = -1;
  g->lock_fd = -1;
  snprintf(g->gen, sizeof g->gen, "%s", gen);
  snprintf(g->name, sizeof g->name, "%s", game_name);
  g->profile = profile;
  g->window = window ? window : 2048;
  g->frame = frame ? frame : 4260ull * 263ull;
  char p[160];
  if (sock && *sock) snprintf(p, sizeof p, "%s", sock);
  else if (!dslink_default_path(gen, p, sizeof p)) p[0] = 0;
  size_t len = strlen(p);
  if (len > 5 && !strcmp(p + len - 5, ".sock")) p[len - 5] = 0;
  if (p[0] && strlen(p) + 12 < sizeof g->prefix) memcpy(g->prefix, p, strlen(p) + 1);
  else g->prefix[0] = 0; /* pasta insegura ou caminho longo demais: sem conexão (nunca truncar: dois grupos diferentes acabariam no mesmo ponto de encontro) */
}

void dsgroup_set_seat(DsGroup *g, int seat) {
  g->seat = seat;
  init_links(g);
}

bool dsgroup_attach(DsGroup *g, int j, int fd, bool host) {
  g->enabled = true;
  g->st[j] = GS_DOWN;
  return dslink_attach(&g->peer[j], fd, g->now, host);
}

/* ---------------- avisos ---------------- */

static bool eh_aguardando(const char *s) {
  return strstr(s, "Waiting for another game") != NULL || strstr(s, "Aguardando outro jogo") != NULL;
}

static void fwd_notice(DsGroup *g, DsLink *l) {
  if (!l->notice_new) return;
  l->notice_new = false;
  GTR(g, "aviso da ligação: \"%s\"", l->notice);
  if (eh_aguardando(l->notice)) return; /* são três ligações esperando, o que é normal: não vira aviso */
  snprintf(g->notice, sizeof g->notice, "%s", l->notice);
  g->notice_new = true;
}

/* ---------------- o grupo ---------------- */

int dsgroup_nup(const DsGroup *g) {
  int n = 0;
  for (int j = 0; j < DSGROUP_SEATS; j++) n += j != g->seat && g->st[j] == GS_UP;
  return n;
}

bool dsgroup_any(const DsGroup *g) {
  if (!g->enabled || g->seat < 0) return false;
  for (int j = 0; j < DSGROUP_SEATS; j++) if (j != g->seat && dslink_connected(&g->peer[j])) return true;
  return false;
}

static uint64_t t_me(const DsGroup *g) { return g->gid ? g->now - g->base : 0; }

static void send_hello(DsGroup *g, int j) {
  dslink_send(&g->peer[j], DSGROUP_MSG_HELLO, t_me(g), g->gid, (uint32_t)dsgroup_nup(g), 0);
}

/* o estado do grupo mudou: quem ainda está esperando ou entrando recebe o HELLO de novo (o primeiro pode ter saído antes da mudança) */
static void refresh_hellos(DsGroup *g, int except) {
  for (int j = 0; j < DSGROUP_SEATS; j++)
    if (j != g->seat && j != except && (g->st[j] == GS_WAIT || g->st[j] == GS_JOINING) && dslink_connected(&g->peer[j])) send_hello(g, j);
}

static void dissolve(DsGroup *g, const char *why) {
  GTR(g, "DESFAZ o grupo %08x: %s", g->gid, why ? why : "-");
  for (int j = 0; j < DSGROUP_SEATS; j++) {
    if (j == g->seat) continue;
    if (g->st[j] != GS_DOWN) dslink_close(&g->peer[j], NULL);
    g->st[j] = GS_DOWN;
  }
  g->gid = 0;
  g->join_seat = -1;
  if (why) gnote(g, "%s", why);
}

static void link_lost(DsGroup *g, int j) {
  GTR(g, "ligação %d CAIU (estava em %d, nup=%d, gid=%08x): %s", j, g->st[j], dsgroup_nup(g), g->gid, g->peer[j].notice);
  if (g->join_seat == j) g->join_seat = -1;
  g->conflito_ms[j] = 0;
  g->st[j] = GS_DOWN;
  g->mac24[j] = 0;
  g->mac_sent[j] = false;
  if (dsgroup_nup(g) == 0) g->gid = 0; /* sem ninguém no grupo, a próxima ligação começa de novo no tempo 0 (como o par de sempre) */
}

static void form(DsGroup *g, int j) { /* os dois estavam sozinhos e eu abri o ponto de encontro: eu dou o identificador, o tempo 0 é o da ligação */
  DsLink *l = &g->peer[j];
  g->gid = make_gid(g);
  GTR(g, "FORMA o grupo %08x com %d (eu abri o ponto de encontro)", g->gid, j);
  g->base = l->base;
  g->st[j] = GS_UP;
  dslink_send(l, DSGROUP_MSG_FORM, 0, g->gid, 0, 0);
  refresh_hellos(g, j);
}

static void join(DsGroup *g, int j, uint32_t pg, uint64_t pt) { /* o outro já é de um grupo: começo a entrar, rodando sozinha até a fase do meu quadro bater com a do tempo dele */
  uint64_t fr = g->frame ? g->frame : 1;
  uint64_t espera = (pt % fr + fr - g->align % fr) % fr;
  GTR(g, "ENTRA no grupo %08x por %d (t=%llu, espera %llu ciclos)", pg, j, (unsigned long long)pt, (unsigned long long)espera);
  g->join_seat = j;
  g->join_gid = pg;
  g->join_t = pt;
  g->join_until = g->now + espera;
  g->st[j] = GS_ALIGN;
}

static void finish_join(DsGroup *g, int j) { /* a fase bateu (a menos de uma fatia): entro, no tempo do membro */
  DsLink *l = &g->peer[j];
  uint64_t fr = g->frame ? g->frame : 1, pt = g->join_t;
  int64_t d = (int64_t)(g->align % fr) - (int64_t)(pt % fr);
  if (d > (int64_t)(fr / 2)) d -= (int64_t)fr; else if (d < -(int64_t)(fr / 2)) d += (int64_t)fr;
  uint64_t ts = pt + (uint64_t)d;  /* igual ao do membro, ou a poucas centenas de ciclos (a conta é módulo 2^64) */
  uint32_t pg = g->join_gid;
  GTR(g, "ENTROU no grupo %08x por %d", pg, j);
  g->join_seat = -1;
  g->gid = pg;
  g->base = g->now - ts;
  l->base = g->base;
  if (pt > l->peer_t) l->peer_t = pt;
  l->sent_t = 0;
  g->st[j] = GS_UP;
  dslink_send(l, DSGROUP_MSG_JOINED, ts, pg, 0, 0);
  refresh_hellos(g, j);
}

static void check_align(DsGroup *g) {
  int j = g->join_seat;
  if (j < 0) return;
  if (g->st[j] != GS_ALIGN || !dslink_connected(&g->peer[j])) { g->join_seat = -1; return; }
  if (g->now + 256 >= g->join_until) finish_join(g, j);
}

static void add_member(DsGroup *g, int j, uint64_t pt) { /* os dois já são do mesmo grupo (o tempo é o mesmo): é só mais uma ligação */
  DsLink *l = &g->peer[j];
  l->base = g->base;
  if (pt > l->peer_t) l->peer_t = pt;
  g->st[j] = GS_UP;
  dslink_send(l, DSGROUP_MSG_JOINED, g->now - g->base, g->gid, 0, 0); /* quem ainda me via sozinha (HELLO antigo) passa a me ver no grupo */
}

static void conflict(DsGroup *g, int j, uint32_t pg) { /* dois grupos formados: o de identificador maior se desfaz e entra no outro */
  GTR(g, "CONFLITO com %d: o meu grupo %08x, o dele %08x (%s)", j, g->gid, pg, g->gid < pg ? "eu ganho" : "eu me desfaço");
  if (g->gid < pg) { /* eu ganho: não fecho já (o outro lado, ao ler o meu HELLO, se desfaz e fecha a ligação; se eu fechasse antes, ele nunca saberia e os dois grupos ficariam separados). Segura a ligação parada por 3 s */
    g->st[j] = GS_JOINING;
    g->conflito_ms[j] = ms_now() + 3000;
    gnote(g, "%s", TR(g->lang, "The other game is in another group: it will join this one", "O outro jogo está em outro grupo: ele vai entrar neste"));
  } else dissolve(g, TR(g->lang, "Joining the other group...", "Entrando no outro grupo..."));
}

static void on_hello(DsGroup *g, int j, const DsLinkMsg *m) {
  GTR(g, "HELLO de %d: grupo dele %08x, o meu %08x, estado %d, join_seat %d", j, m->a, g->gid, g->st[j], g->join_seat);
  if (g->st[j] == GS_UP || g->st[j] == GS_ALIGN) return;
  uint32_t pg = m->a;
  bool peer_member = pg != 0;
  if (!g->gid && !peer_member) {
    if (g->join_seat >= 0) g->st[j] = GS_WAIT; /* estou entrando num grupo por outra ligação: não formo outro (o HELLO de novo vem quando eu entrar) */
    else if (g->peer[j].host) form(g, j);
    else g->st[j] = GS_WAIT;
  } else if (!g->gid) { if (g->join_seat >= 0) g->st[j] = GS_WAIT; else join(g, j, pg, m->t); } /* já estou entrando por outra ligação: esta espera (o HELLO de novo vem quando eu entrar) */
  else if (!peer_member) g->st[j] = GS_JOINING;
  else if (pg == g->gid) add_member(g, j, m->t);
  else conflict(g, j, pg);
}

static void on_form(DsGroup *g, int j, const DsLinkMsg *m) {
  DsLink *l = &g->peer[j];
  if (g->st[j] == GS_UP) return;
  if (m->a == 0) { dslink_close(l, TR(g->lang, "Invalid message from the other game", "Mensagem inválida do outro jogo")); return; } /* um grupo sem identificador não existe */
  if (!g->gid) { g->gid = m->a; g->base = l->base; g->st[j] = GS_UP; refresh_hellos(g, j); }
  else if (m->a == g->gid) add_member(g, j, m->t);
  else conflict(g, j, m->a);
}

static void on_joined(DsGroup *g, int j, const DsLinkMsg *m) {
  DsLink *l = &g->peer[j];
  if (g->st[j] == GS_UP) return;
  if (g->gid && m->a == g->gid && (g->st[j] == GS_JOINING || g->st[j] == GS_WAIT)) {
    l->base = g->base;
    if (m->t > l->peer_t) l->peer_t = m->t;
    g->st[j] = GS_UP;
  } else dslink_close(l, NULL); /* entrou num grupo que já não existe: recomeça */
}

bool dsgroup_pop(DsGroup *g, uint64_t local_now, uint64_t align, int *seat, bool *up, DsLinkMsg *m, uint8_t *data) {
  g->now = local_now;
  g->align = align;
  check_align(g);
  for (int j = 0; j < DSGROUP_SEATS; j++) {
    if (j == g->seat || g->st[j] == GS_DOWN) continue;
    DsLink *l = &g->peer[j];
    while (dslink_pop(l, m, data)) {
      if (m->type == DSGROUP_MSG_HELLO) { on_hello(g, j, m); continue; }
      if (m->type == DSGROUP_MSG_FORM) { on_form(g, j, m); continue; }
      if (m->type == DSGROUP_MSG_JOINED) { on_joined(g, j, m); continue; }
      *seat = j;
      *up = g->st[j] == GS_UP;
      return true;
    }
  }
  return false;
}

void dsgroup_poll(DsGroup *g, uint64_t local_now, uint64_t align) {
  g->now = local_now;
  g->align = align;
  if (!g->enabled) return;
  if (g->seat < 0) {
    int64_t t = ms_now();
    if (t < g->retry_ms) return;
    g->retry_ms = t + 2000;
    if (!g->prefix[0]) { gnote(g, "%s", TR(g->lang, "Connection unavailable: unsafe meeting-point folder", "Conexão indisponível: pasta do ponto de encontro insegura")); return; }
    bool got = false;
    for (int k = 0; k < DSGROUP_SEATS && !got; k++) got = seat_try(g, k) && (g->seat = k, true);
    if (!got) {
      if (!g->full_noted) gnote(g, "%s", TR(g->lang, "Group full (4 windows)", "Grupo cheio (4 janelas)"));
      g->full_noted = true;
      return;
    }
    g->full_noted = false;
    init_links(g);
  }
#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
  { /* uma linha por segundo: o tempo local avançou? e cada ligação, o estado e há quantos ms não chega nada */
    static int64_t ult;
    static uint64_t ult_now;
    int64_t t = ms_now();
    if (t - ult >= 1000) {
      char buf[400];
      int w = snprintf(buf, sizeof buf, "RELOGIO local=%llu (+%llu em %lld ms) T=%llu gid=%08x", (unsigned long long)local_now, (unsigned long long)(local_now - ult_now), (long long)(t - ult), (unsigned long long)t_me(g), g->gid);
      for (int j = 0; j < DSGROUP_SEATS && w > 0 && (size_t)w < sizeof buf; j++)
        if (j != g->seat && dslink_connected(&g->peer[j])) w += snprintf(buf + w, sizeof buf - (size_t)w, " | %d:st%d mudo%lld folga%lld peer_t%llu base%llu", j, g->st[j], (long long)(t - g->peer[j].last_rx_ms), (long long)(dslink_limit(&g->peer[j]) - local_now), (unsigned long long)g->peer[j].peer_t, (unsigned long long)g->peer[j].base);
      GTR(g, "%s", buf);
      ult = t;
      ult_now = local_now;
    }
  }
#endif
  for (int j = 0; j < DSGROUP_SEATS; j++) {
    if (j == g->seat) continue;
    DsLink *l = &g->peer[j];
    l->align = align;
    l->lang = g->lang;
    dslink_poll(l, local_now);
    fwd_notice(g, l);
    if (g->conflito_ms[j] && ms_now() > g->conflito_ms[j]) { g->conflito_ms[j] = 0; dslink_close(l, NULL); } /* o outro lado não se desfez: a ligação fecha */
    bool c = dslink_connected(l);
    if (c && g->st[j] == GS_DOWN) { GTR(g, "ligação %d CONECTOU (host=%d)", j, g->peer[j].host); g->st[j] = GS_WAIT; g->mac_sent[j] = false; send_hello(g, j); }
    else if (!c && g->st[j] != GS_DOWN) link_lost(g, j);
  }
  check_align(g);
}

uint64_t dsgroup_limit(const DsGroup *g, uint64_t local_now) {
  uint64_t lim = UINT64_MAX;
  for (int j = 0; j < DSGROUP_SEATS; j++) {
    if (j == g->seat || !dslink_connected(&g->peer[j])) continue;
    uint64_t x;
    if (g->st[j] == GS_ALIGN) x = g->join_until;                      /* entrando: roda sozinha até a fase do quadro bater */
    else if (g->st[j] == GS_WAIT) { if (g->join_seat >= 0) continue; x = local_now; } /* WAIT: o outro ainda não disse em que grupo está: segura no presente (menos enquanto eu entro por outra ligação) */
    else x = dslink_limit(&g->peer[j]);
    if (x < lim) lim = x;
  }
  return lim;
}

void dsgroup_publish(DsGroup *g, uint64_t local_now, bool force) {
  for (int j = 0; j < DSGROUP_SEATS; j++)
    if (j != g->seat && g->st[j] == GS_UP) dslink_publish(&g->peer[j], local_now, force);
}

void dsgroup_set_paused(DsGroup *g, bool paused, uint64_t local_now) {
  g->paused = paused;
  for (int j = 0; j < DSGROUP_SEATS; j++)
    if (j != g->seat) dslink_set_paused(&g->peer[j], paused, local_now);
}

void dsgroup_wait(DsGroup *g, int ms) {
  int best = -1;
  uint64_t bl = UINT64_MAX;
  for (int j = 0; j < DSGROUP_SEATS; j++) {
    if (j == g->seat || !dslink_connected(&g->peer[j])) continue;
    uint64_t x = dslink_limit(&g->peer[j]);
    if (best < 0 || x < bl) { best = j; bl = x; }
  }
  if (best >= 0) dslink_wait(&g->peer[best], ms);
}

void dsgroup_enable(DsGroup *g, bool on) {
  if (on) { g->enabled = true; g->retry_ms = 0; return; }
  dsgroup_close(g, NULL);
}

void dsgroup_close(DsGroup *g, const char *why) {
  for (int j = 0; j < DSGROUP_SEATS; j++) {
    if (g->seat >= 0 && j != g->seat) dslink_enable(&g->peer[j], false); /* só as ligações já iniciadas (um DsLink zerado tem fd 0, não -1) */
    g->st[j] = GS_DOWN;
    g->mac24[j] = 0;
    g->mac_sent[j] = false;
  }
  seat_release(g);
  g->seat = -1;
  g->gid = 0;
  g->join_seat = -1;
  g->enabled = false;
  g->paused = false;
  g->full_noted = false;
  if (why) gnote(g, "%s", why);
}

void dsgroup_mirror(DsGroup *g, DsLink *m) {
  m->enabled = g->enabled;
  int nup = dsgroup_nup(g);
  bool listening = false;
  if (g->seat >= 0) for (int j = 0; j < DSGROUP_SEATS; j++) listening |= j != g->seat && g->peer[j].state == DSLINK_LISTENING;
  m->state = nup > 0 ? DSLINK_CONNECTED : listening ? DSLINK_LISTENING : DSLINK_OFF;
  m->paused = g->paused;
  m->peer_paused = false;
  char names[sizeof m->peer_name] = "";
  size_t used = 0;
  int paused_seat = -1;
  for (int j = 0; j < DSGROUP_SEATS; j++) {
    if (j == g->seat || g->st[j] != GS_UP) continue;
    if (g->peer[j].peer_paused && paused_seat < 0) paused_seat = j;
    int w = snprintf(names + used, sizeof names - used, "%s%s", used ? ", " : "", g->peer[j].peer_name);
    if (w < 0 || (size_t)w >= sizeof names - used) { used = sizeof names - 1; break; }
    used += (size_t)w;
  }
  if (paused_seat >= 0) { /* quem pausou, com o jogo e o perfil: "conectado com HeartGold P1 (menu aberto)" */
    m->peer_paused = true;
    snprintf(m->peer_name, sizeof m->peer_name, "%s P%d", g->peer[paused_seat].peer_name, g->peer[paused_seat].peer_profile);
  } else snprintf(m->peer_name, sizeof m->peer_name, "%s", names);
  if (g->notice_new) { snprintf(m->notice, sizeof m->notice, "%s", g->notice); m->notice_new = true; g->notice_new = false; }
}
