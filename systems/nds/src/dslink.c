#define _GNU_SOURCE
#include "dslink.h"

#include <errno.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

_Static_assert(sizeof(DsLinkMsg) == 64, "o cabeçalho do fio tem de ter 64 bytes");

/* Espera ativa curta antes de bloquear: os dois jogos se alternam a cada W/2 ciclos (centenas de vezes por quadro) e o par costuma responder em poucos µs, mas acordar de um poll
 * bloqueado custa ~25 µs no Windows. Medido com duas janelas de verdade (Black x White, 3.000 quadros, vsync, som mudo): sem espera ativa 57,5 a 59,8 quadros/s e 39 a 476 falhas de
 * som; com 50 µs, 59,7 a 59,9 quadros/s e 1 a 28 falhas. Só muda QUANDO o jogo espera, nunca o corte das fatias, então o resultado das cenas continua o mesmo. Desligada com uma CPU só
 * (o par precisaria dela). */
enum { DS_SPIN_US = 50 };
static unsigned g_spin_us = DS_SPIN_US;

#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
/* só em build de ensaio (-DPOKE_LINKSTAT, sem os ganchos pesados do POKE_TRACE): quantas chamadas de sistema o sincronismo faz (envios, leituras brutas, leituras que voltam vazias, esperas); impresso na saída do processo */
static unsigned long long g_ds_nsend, g_ds_nraw, g_ds_nraw_vazia, g_ds_nwait, g_ds_nsleep, g_ds_nbell, g_ds_ntimeout, g_ds_sleep_us, g_ds_nlost, g_ds_nready, g_ds_base;
static void ds_stats(void) { fprintf(stderr, "dslink(depuração): envios=%llu leituras=%llu (vazias %llu) esperas=%llu (dormiu %llu, campainhas %llu, estouros do poll %llu, %.1f ms dormindo, campainhas perdidas %llu, acordou por dado %llu)\n", g_ds_nsend, g_ds_nraw, g_ds_nraw_vazia, g_ds_nwait, g_ds_nsleep, g_ds_nbell, g_ds_ntimeout, (double)g_ds_sleep_us / 1000.0, g_ds_nlost, g_ds_nready); fprintf(stderr, "dslink(depuração): base=%llu base_no_quadro=%llu\n", g_ds_base, g_ds_base % 1120380ull); }
#define DS_CONTA(x) (x)++
#define DS_BASE(t) (g_ds_base = (t))
unsigned long long dslink_stat_base(void) { return g_ds_base; }       /* o tempo local do ARM9 em que a ligação começou (a fase do quadro do LCD no tempo comum vem dele) */
unsigned long long dslink_stat_lost(void) { return g_ds_nlost; }       /* polls que estouraram o tempo com o par já tendo publicado: a campainha se perdeu */
unsigned long long dslink_stat_timeouts(void) { return g_ds_ntimeout; } /* polls que acabaram por tempo (a campainha não veio) */
unsigned long long dslink_stat_sleep_us(void) { return g_ds_sleep_us; }  /* µs gastos dentro do poll */
unsigned long long dslink_stat_sleeps(void) { return g_ds_nsleep; } /* para o traço por quadro da janela (main.c): quantas esperas passaram da espera ativa e foram dormir no poll */
#else
#define DS_CONTA(x) ((void)0)
#define DS_BASE(t) ((void)0)
#endif

#ifdef _WIN32
/* No Windows o ponto de encontro é um socket Unix (AF_UNIX, Windows 10 1803 ou mais novo) numa pasta do perfil do usuário. Ele só tem SOCK_STREAM, que não
 * preserva as fronteiras das mensagens: pn_recv junta os bytes do cabeçalho (64) e depois os `len` bytes de carga que ele anuncia, como o SOCK_SEQPACKET entrega
 * um registro só no Linux. */
#include <io.h>
#include <winsock2.h>
#include <afunix.h>
#include <windows.h>
static int ds_cpus(void) { SYSTEM_INFO si; GetSystemInfo(&si); return (int)si.dwNumberOfProcessors; }
/* Lê sem bloquear por até `us` µs; true = há o que ler (ou erro: quem chamou descobre ao ler). */
static bool ds_spin(const WSAPOLLFD *p, int n, unsigned us) {
  LARGE_INTEGER f, t0, t;
  QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&t0);
  for (unsigned it = 0;; it++) {
    WSAPOLLFD q[2];
    for (int i = 0; i < n; i++) q[i] = p[i];
    if (WSAPoll(q, (ULONG)n, 0) != 0) return true;
    QueryPerformanceCounter(&t);
    if ((unsigned long long)(t.QuadPart - t0.QuadPart) * 1000000ull / (unsigned long long)f.QuadPart >= us) return false;
    if (it >= 8) SwitchToThread(); else YieldProcessor(); /* depois de uns giros cede a CPU: com o par no MESMO núcleo lógico, girar sem ceder só o atrasa */
  }
}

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
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <sched.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
static int ds_cpus(void) { long c = sysconf(_SC_NPROCESSORS_ONLN); return c > 0 ? (int)c : 1; }
/* Lê sem bloquear por até `us` µs; true = há o que ler (ou erro: quem chamou descobre ao ler). */
static bool ds_spin(const struct pollfd *p, int n, unsigned us) {
  struct timespec t0, t;
  clock_gettime(CLOCK_MONOTONIC, &t0);
  for (unsigned it = 0;; it++) {
    struct pollfd q[2];
    for (int i = 0; i < n; i++) q[i] = p[i];
    if (poll(q, (nfds_t)n, 0) != 0) return true;
    clock_gettime(CLOCK_MONOTONIC, &t);
    if (((long long)(t.tv_sec - t0.tv_sec) * 1000000000LL + (t.tv_nsec - t0.tv_nsec)) / 1000 >= (long long)us) return false;
    if (it >= 8) sched_yield(); /* cede a CPU: com o par no mesmo núcleo, girar sem ceder só o atrasa */
  }
}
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

/* ---------------- canal do tempo por memória compartilhada ----------------
 * O tempo dos dois lados troca de mãos centenas de vezes por quadro (a cada W/4 ciclos): por socket são ~1.000 envios e ~2.000 leituras por quadro (cerca de 3,4 ms) mais a
 * latência de acordar de cada espera. Numa página compartilhada cada lado só escreve o próprio tempo e lê o do outro: nenhuma chamada de sistema. O socket continua levando o que
 * não pode se perder (eventos do aparelho, pausa, adeus). Ordem: quem manda um desses incrementa `nev` (depois do send); quem lê o tempo `t` olha `nev` em seguida e, se há
 * mensagens que ainda não leu, lê o socket antes de adotar o tempo (senão avançaria além do instante em que o evento precisa valer). Quem espera sem achar nada marca `want`
 * e dorme no poll do socket; quem publica depois de ver `want` manda um TIME (a campainha). */
enum { DS_SHM_MAGIC = 0x4D485344 /* "DSHM" */, DS_SHM_VERSION = 1, DS_SHM_DIV = 4, DS_SOCK_CHECK_MS = 20, DS_SPIN_PURE = 64, DS_SHM_STALE_S = 30 };
#define DS_SHM_DIR "/dev/shm"
#define DS_SHM_PREFIX "rom-capsule-dslink-"
static unsigned g_shm_div = DS_SHM_DIV;
typedef struct { _Atomic uint64_t t, nev; _Atomic uint32_t want; char pad[44]; } ShmSlot;
typedef struct { uint32_t magic, version; uint64_t nonce; char pad[48]; ShmSlot s[2]; } DsShm;
_Static_assert(sizeof(ShmSlot) == 64 && sizeof(DsShm) == 192, "a página do tempo: um slot por linha de cache");
_Static_assert(ATOMIC_LLONG_LOCK_FREE == 2, "o tempo na página precisa de atômico de 64 bits sem trava");

static ShmSlot *shm_me(const DsLink *l) { return &((DsShm *)l->shm)->s[l->host ? 0 : 1]; }
static ShmSlot *shm_peer(const DsLink *l) { return &((DsShm *)l->shm)->s[l->host ? 1 : 0]; }
static bool ds_counted(int type) { return type == DSLINK_PAUSE || type == DSLINK_RESUME || type == DSLINK_BYE || type >= DSLINK_DATA; }

static uint64_t ds_us(void) {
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

static inline void ds_yield(void) {
#ifdef _WIN32
  SwitchToThread();
#else
  sched_yield();
#endif
}

static inline void ds_relax(void) {
#if defined(_WIN32)
  YieldProcessor();
#elif defined(__x86_64__) || defined(__i386__)
  __builtin_ia32_pause();
#elif defined(__aarch64__)
  __asm__ __volatile__("yield");
#endif
}

/* só para o nome do mapa não repetir entre ligações: não é segredo (quem confere o dono é o socket) */
static uint64_t shm_nonce(void) {
  static unsigned long long ctr;
  uint64_t x = (uint64_t)now_ms() ^ ((uint64_t)(uintptr_t)&x << 20) ^ (++ctr * 0x9E3779B97F4A7C15ull);
#ifdef _WIN32
  LARGE_INTEGER q;
  QueryPerformanceCounter(&q);
  x ^= (uint64_t)q.QuadPart * 0xBF58476D1CE4E5B9ull ^ ((uint64_t)GetCurrentProcessId() << 32);
#else
  struct timespec t;
  clock_gettime(CLOCK_REALTIME, &t);
  x ^= ((uint64_t)t.tv_nsec << 24) ^ (uint64_t)t.tv_sec * 0xBF58476D1CE4E5B9ull ^ ((uint64_t)getpid() << 32);
#endif
  x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 27; x *= 0x94D049BB133111EBull; x ^= x >> 31;
  return x ? x : 1;
}

#ifdef _WIN32
/* Objeto de mapeamento com nome (some sozinho quando os dois fecham); quem cria confere que o nome ainda não existia. */
static bool shm_map(DsLink *l, uint64_t nonce, bool create) {
  char name[96];
  snprintf(name, sizeof name, "Local\\rom-capsule-dslink-%016llx", (unsigned long long)nonce);
  HANDLE h = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(DsShm), name) : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
  if (!h) return false;
  if (create && GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(h); return false; }
  DsShm *s = (DsShm *)MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(DsShm));
  if (!s) { CloseHandle(h); return false; }
  if (create) { s->magic = DS_SHM_MAGIC; s->version = DS_SHM_VERSION; s->nonce = nonce; }
  else if (s->magic != DS_SHM_MAGIC || s->version != DS_SHM_VERSION || s->nonce != nonce) { UnmapViewOfFile(s); CloseHandle(h); return false; }
  l->shm = s;
  l->shm_h = h;
  return true;
}
static void shm_unmap(DsLink *l) {
  if (l->shm) UnmapViewOfFile(l->shm);
  if (l->shm_h) CloseHandle((HANDLE)l->shm_h);
  l->shm = l->shm_h = NULL;
}
static void shm_unlink_name(DsLink *l) { (void)l; }
static void shm_sweep(void) {}
#else
/* Arquivo em /dev/shm (0600, do mesmo usuário, conferido ao abrir); quem criou apaga o nome assim que o outro lado abre. */
static bool shm_map(DsLink *l, uint64_t nonce, bool create) {
  char name[96];
  snprintf(name, sizeof name, DS_SHM_DIR "/" DS_SHM_PREFIX "%u-%016llx", (unsigned)getuid(), (unsigned long long)nonce);
  int fd = open(name, (create ? O_CREAT | O_EXCL : 0) | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
  if (fd < 0) return false;
  struct stat st;
  bool ok = fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_uid == getuid() && !(st.st_mode & 077);
  if (ok && create) ok = ftruncate(fd, sizeof(DsShm)) == 0;
  else if (ok) ok = (size_t)st.st_size >= sizeof(DsShm);
  void *p = ok ? mmap(NULL, sizeof(DsShm), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0) : MAP_FAILED;
  close(fd);
  if (p == MAP_FAILED) { if (create) unlink(name); return false; }
  DsShm *s = (DsShm *)p;
  if (create) {
    s->magic = DS_SHM_MAGIC; s->version = DS_SHM_VERSION; s->nonce = nonce;
    snprintf(l->shm_name, sizeof l->shm_name, "%s", name);
  } else if (s->magic != DS_SHM_MAGIC || s->version != DS_SHM_VERSION || s->nonce != nonce) { munmap(p, sizeof(DsShm)); return false; }
  l->shm = s;
  return true;
}
static void shm_unlink_name(DsLink *l) {
  if (l->shm_name[0]) { unlink(l->shm_name); l->shm_name[0] = 0; }
}
static void shm_unmap(DsLink *l) {
  if (l->shm) munmap(l->shm, sizeof(DsShm));
  shm_unlink_name(l);
  l->shm = NULL;
}
/* Sobra de um anfitrião que levou SIGKILL (ou travou) entre criar a página e receber o aceite do par: o nome só sai nesse aceite e quem morreu não o apaga.
 * Uma página em ligação tem nome por milissegundos, então um arquivo MEU, comum, com o nome exato que este código gera e parado há mais de DS_SHM_STALE_S s é sobra.
 * Se mesmo assim eu apagasse a de uma ligação muito lenta, o par não abriria e responderia recusa: tudo cairia no socket, como sem a página. */
static void shm_sweep(void) {
  DIR *d = opendir(DS_SHM_DIR);
  if (!d) return;
  char pre[40];
  size_t pn = (size_t)snprintf(pre, sizeof pre, DS_SHM_PREFIX "%u-", (unsigned)getuid());
  time_t agora = time(NULL);
  const struct dirent *e;
  while ((e = readdir(d))) {
    const char *n = e->d_name;
    if (strncmp(n, pre, pn) != 0 || strlen(n) != pn + 16 || strspn(n + pn, "0123456789abcdef") != 16) continue; /* só o nome que shm_map gera: prefixo, o meu uid e 16 dígitos hexadecimais */
    char p[128];
    struct stat st;
    if (snprintf(p, sizeof p, DS_SHM_DIR "/%s", n) < (int)sizeof p && lstat(p, &st) == 0 && S_ISREG(st.st_mode) && st.st_uid == getuid() && agora - st.st_mtime > DS_SHM_STALE_S) unlink(p);
  }
  closedir(d);
}
#endif

static void shm_free(DsLink *l) {
  if (l->shm) shm_unmap(l); else shm_unlink_name(l);
  l->shm_on = l->shm_offered = l->force_recv = false;
  l->tx_events = l->rx_events = 0;
}

/* o canal passa a valer deste lado: a página já mostra o que o par precisa saber (o último tempo e as mensagens mandadas) */
static void shm_activate(DsLink *l) {
  ShmSlot *me = shm_me(l);
  atomic_store_explicit(&me->nev, l->tx_events, memory_order_release);
  atomic_store_explicit(&me->t, l->sent_t, memory_order_seq_cst);
  l->shm_on = true;
  l->force_recv = true;
  l->last_sock_ms = now_ms();
  shm_unlink_name(l);
}

/* o par publicou algo que eu ainda não vi? (o tempo, ou mensagens do socket) */
static bool shm_changed(const DsLink *l) {
  const ShmSlot *p = shm_peer(l);
  return atomic_load_explicit(&p->t, memory_order_acquire) > l->peer_t || atomic_load_explicit(&p->nev, memory_order_acquire) != l->rx_events;
}

/* gira até `us` µs olhando a página; true = mudou */
static bool shm_spin(const DsLink *l, unsigned us) {
  if (shm_changed(l)) return true;
  if (!us) return false;
  uint64_t t0 = ds_us();
  for (unsigned i = 1;; i++) {
    if (i <= DS_SPIN_PURE) ds_relax(); else ds_yield(); /* uns giros só olhando a página (o par responde em poucos µs) e depois cede a CPU: com o par no MESMO núcleo lógico, girar sem ceder mediu 2x mais lento que nem girar */
    if (shm_changed(l)) return true;
    if ((i & 15) == 0 && ds_us() - t0 >= us) return false;
  }
}

static void shm_publish(DsLink *l, uint64_t t) {
  ShmSlot *me = shm_me(l), *pe = shm_peer(l);
  atomic_store_explicit(&me->t, t, memory_order_seq_cst);
  if (atomic_load_explicit(&pe->want, memory_order_seq_cst) && atomic_exchange_explicit(&pe->want, 0, memory_order_seq_cst)) {
    DS_CONTA(g_ds_nbell);
    dslink_send(l, DSLINK_TIME, t, 0, 0, 0); /* a campainha: o par dorme no poll do socket */
  }
}

/* oferta do tempo na página: só quem abriu o ponto de encontro, depois do HELLO do par, se o par sabe usar */
static void shm_offer(DsLink *l) {
  if (!l->host || !l->shm_allow || l->shm || l->shm_offered) return;
  shm_sweep(); /* antes de criar a minha: leva embora a de um anfitrião anterior que morreu no meio da oferta */
  uint64_t nonce = shm_nonce();
  if (!shm_map(l, nonce, true)) return;
  l->shm_offered = true;
  dslink_send(l, DSLINK_SHM, nonce, 1, 0, 0);
}

static void shm_negotiate(DsLink *l, const DsLinkMsg *m) {
  if (l->state != DSLINK_CONNECTED) return;
  if (m->a == 1 && !l->host) { /* a oferta: abre a página e responde */
    bool ok = l->shm_allow && !l->shm && shm_map(l, m->t, false);
    dslink_send(l, DSLINK_SHM, m->t, ok ? 2 : 0, 0, 0);
    if (ok) shm_activate(l);
  } else if (m->a == 2 && l->host && l->shm_offered && ((DsShm *)l->shm)->nonce == m->t) { /* o par abriu (a resposta repete o nome da oferta) */
    l->shm_offered = false;
    shm_activate(l);
  } else if (m->a == 0 && l->host && l->shm_offered && ((DsShm *)l->shm)->nonce == m->t) { /* o par não quer: segue pelo socket */
    shm_free(l);
  }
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
  l->shm_allow = true;
  if (ds_cpus() < 2) g_spin_us = 0;
#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
  atexit(ds_stats);
  if (getenv("POKE_LINK_W")) l->window = strtoull(getenv("POKE_LINK_W"), NULL, 10);   /* só em build de ensaio: janela W do ensaio de desempenho (os dois lados com o mesmo valor) */
  if (getenv("POKE_LINK_SPIN")) g_spin_us = (unsigned)strtoul(getenv("POKE_LINK_SPIN"), NULL, 10);
  if (getenv("POKE_LINK_SHM") && !strtoul(getenv("POKE_LINK_SHM"), NULL, 10)) l->shm_allow = false; /* 0: sem o canal por memória compartilhada (comparar com o socket) */
  if (getenv("POKE_LINK_DIV") && strtoul(getenv("POKE_LINK_DIV"), NULL, 10)) g_shm_div = (unsigned)strtoul(getenv("POKE_LINK_DIV"), NULL, 10); /* o tempo na página a cada W/DIV */
#endif
}

void dslink_set_shm(DsLink *l, bool allow) { l->shm_allow = allow; }

void dslink_set_path(DsLink *l, const char *path) {
  l->path_bad = strlen(path) >= sizeof l->path; /* o sun_path também tem 108 bytes, com o zero: truncar faria caminhos diferentes, com o mesmo começo, virarem o mesmo socket */
  if (l->path_bad) l->path[0] = 0;
  else snprintf(l->path, sizeof l->path, "%s", path);
}

/* A pasta do ponto de encontro é só do usuário (0700); com /tmp no lugar do XDG_RUNTIME_DIR, confere o dono para ninguém plantar uma. */
#ifdef _WIN32
/* %LOCALAPPDATA% é só do usuário (a ACL do perfil), o que no Linux é o 0700 da pasta. */
bool dslink_default_path(const char *gen, char *out, size_t n) {
  const char *base = getenv("LOCALAPPDATA");
  char dir[100];
  if (!base || !*base || strlen(base) > 60) return false;
  snprintf(dir, sizeof dir, "%s\\rom-capsule", base);
  if (!CreateDirectoryA(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
  return snprintf(out, n, "%s\\dslink-%s.sock", dir, gen) < (int)n;
}
static bool make_path(DsLink *l) {
  if (l->path[0]) return true;
  return dslink_default_path(l->gen, l->path, sizeof l->path);
}
#else
bool dslink_default_path(const char *gen, char *out, size_t n) {
  char dir[100];
  const char *x = getenv("XDG_RUNTIME_DIR");
  if (x && *x && strlen(x) < 60) snprintf(dir, sizeof dir, "%s/rom-capsule", x);
  else snprintf(dir, sizeof dir, "/tmp/rom-capsule-%u", (unsigned)getuid());
  if (mkdir(dir, 0700) != 0 && errno != EEXIST) return false;
  struct stat st;
  if (lstat(dir, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid() || (st.st_mode & 077)) return false;
  return snprintf(out, n, "%s/dslink-%s.sock", dir, gen) < (int)n;
}
static bool make_path(DsLink *l) {
  if (l->path[0]) return true;
  return dslink_default_path(l->gen, l->path, sizeof l->path);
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
  if (type == DSLINK_BUSY) snprintf(m.text, sizeof m.text, "%.31s", l->peer_name);
  memcpy(buf, &m, sizeof m);
  if (n) memcpy(buf + sizeof m, data, n);
  size_t total = sizeof m + n;
  if (send(l->fd, buf, total, MSG_NOSIGNAL | MSG_DONTWAIT) == (ssize_t)total) {
    if (ds_counted(type)) { /* o par só adota o tempo da página depois de ler as mensagens que ela anuncia */
      l->tx_events++;
      if (l->shm_on) atomic_store_explicit(&shm_me(l)->nev, l->tx_events, memory_order_release);
    }
    return true;
  }
  if (type >= DSLINK_DATA || type == DSLINK_HELLO) dslink_close(l, TR(l->lang, "Connection lost", "Conexão perdida")); /* um evento do aparelho não pode se perder */
  return false;
}

bool dslink_send(DsLink *l, int type, uint64_t t, uint32_t a, uint32_t b, uint32_t c) { return dslink_send_payload(l, type, t, a, b, c, NULL, 0); }

static void send_hello(DsLink *l) {
  if (l->hello_sent) return;
  l->hello_sent = true;
  dslink_send(l, DSLINK_HELLO, 0, (uint32_t)l->profile, l->shm_allow ? 1u : 0u, 0); /* b, bit 0: sei usar o tempo na página */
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
  if (l->path_bad) { note(l, TR(l->lang, "Connection unavailable: meeting-point path too long", "Conexão indisponível: caminho do ponto de encontro longo demais")); l->retry_ms = now_ms() + 30000; return; }
  if (l->no_net || !make_path(l)) { note(l, TR(l->lang, "Connection unavailable: unsafe meeting-point folder", "Conexão indisponível: pasta do ponto de encontro insegura")); l->retry_ms = now_ms() + 30000; return; }
  HANDLE mx = CreateMutexA(NULL, FALSE, "Local\\rom-capsule-dslink");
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
    l->state = DSLINK_LISTENING;
    note(l, TR(l->lang, "Waiting for another game of the same generation...", "Aguardando outro jogo da mesma geração..."));
  } else if (s >= 0) closesocket((SOCKET)s);
done:
  if (mx) { ReleaseMutex(mx); CloseHandle(mx); }
}
#else
static void start(DsLink *l) {
  if (l->path_bad) { note(l, TR(l->lang, "Connection unavailable: meeting-point path too long", "Conexão indisponível: caminho do ponto de encontro longo demais")); l->retry_ms = now_ms() + 30000; return; }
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
      l->state = DSLINK_LISTENING;
      note(l, TR(l->lang, "Waiting for another game of the same generation...", "Aguardando outro jogo da mesma geração..."));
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
  shm_free(l);
  bool was = l->state == DSLINK_CONNECTED;
  l->state = l->lfd >= 0 ? DSLINK_LISTENING : DSLINK_OFF;
  l->hello_sent = l->peer_hello = false;
  l->peer_paused = l->paused = false;
  l->peer_t = l->sent_t = 0;
  l->qh = l->qn = 0;
  l->retry_ms = now_ms() + 500;
  if (why) note(l, "%s", why);
  else if (was) note(l, TR(l->lang, "Disconnected", "Desconectado"));
}

static void queue_push(DsLink *l, const DsLinkMsg *m, const uint8_t *data) {
  if (l->qn == DSLINK_QUEUE) { dslink_close(l, TR(l->lang, "Connection lost (queue full)", "Conexão perdida (fila cheia)")); return; }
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
  if (m->len && m->type < DSLINK_DATA) { dslink_close(l, TR(l->lang, "Invalid message from the other game", "Mensagem inválida do outro jogo")); return; } /* só os eventos do aparelho têm carga */
  switch (m->type) {
  case DSLINK_HELLO:
    if (l->peer_hello) { dslink_close(l, TR(l->lang, "Invalid message from the other game", "Mensagem inválida do outro jogo")); return; }
    l->peer_hello = true;
    snprintf(l->peer_name, sizeof l->peer_name, "%s", m->text);
    l->peer_profile = (int)m->a;
    send_hello(l);
    if (l->fd < 0) return;
    l->state = DSLINK_CONNECTED;
    l->base = local_now >= l->align ? local_now - l->align : 0; /* no começo do quadro de vídeo do chamador: com os dois lados assim, o VCOUNT 0 cai no mesmo instante da ligação nos dois e o trabalho de fim de quadro (desenhar, esperar o som) de um acontece junto com o do outro, em vez de travar o par em série */
    DS_BASE(l->base);
    l->peer_t = l->sent_t = 0;
    l->tx_events = l->rx_events = 0;
    l->peer_paused = l->paused = false;
    note(l, TR(l->lang, "Connected to %s", "Conectado com %s"), l->peer_name);
    if (m->b & 1) shm_offer(l);
    return;
  case DSLINK_TIME: if (m->t > l->peer_t) l->peer_t = m->t; return;
  case DSLINK_SHM: shm_negotiate(l, m); return;
  case DSLINK_PAUSE: l->peer_paused = true; return;
  case DSLINK_RESUME: l->peer_paused = false; return;
  case DSLINK_BYE: dslink_close(l, TR(l->lang, "The other game was closed", "O outro jogo foi fechado")); return;
  case DSLINK_BUSY: dslink_close(l, NULL); note(l, TR(l->lang, "Connection busy: %s is already connected to another game", "Conexão ocupada: %s já está conectado a outro jogo"), m->text); l->retry_ms = now_ms() + 3000; return;
  default:
    if (m->type < DSLINK_DATA || l->state != DSLINK_CONNECTED) { if (m->type < DSLINK_DATA) dslink_close(l, TR(l->lang, "Invalid message from the other game", "Mensagem inválida do outro jogo")); return; }
    if (m->t > l->peer_t) l->peer_t = m->t;
    queue_push(l, m, data);
  }
}

static void check_timeout(DsLink *l, int64_t now, uint64_t local_now) {
  (void)local_now;
  if (l->fd >= 0 && l->state == DSLINK_CONNECTED && !l->peer_paused && now - l->last_rx_ms > DSLINK_TIMEOUT_MS) {
#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
    fprintf(stderr, "link(depuração): sem resposta: parado há %lld ms; local=%llu peer_t=%llu sent_t=%llu base=%llu paused=%d peer_paused=%d qn=%d" "\n", (long long)(now - l->last_rx_ms), (unsigned long long)local_now, (unsigned long long)l->peer_t, (unsigned long long)l->sent_t, (unsigned long long)l->base, l->paused, l->peer_paused, l->qn);
#endif
    dslink_close(l, TR(l->lang, "No response from the other game", "Sem resposta do outro jogo"));
  }
}

void dslink_poll(DsLink *l, uint64_t local_now) {
  if (!l->enabled) return;
  int64_t now = now_ms();
  uint64_t st = 0, sn = 0;
  bool via_shm = l->shm_on && l->shm && l->fd >= 0 && l->state == DSLINK_CONNECTED;
  if (via_shm) {
    const ShmSlot *p = shm_peer(l);
    st = atomic_load_explicit(&p->t, memory_order_acquire);
    sn = atomic_load_explicit(&p->nev, memory_order_acquire);
    if (!l->force_recv && sn == l->rx_events && now - l->last_sock_ms < DS_SOCK_CHECK_MS) { /* nada novo pelo socket: só o tempo da página, sem chamada de sistema */
      if (st > l->peer_t) { l->peer_t = st; l->last_rx_ms = now; }
      check_timeout(l, now, local_now);
      return;
    }
    l->force_recv = false;
    l->last_sock_ms = now;
  }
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
      dslink_close(l, TR(l->lang, "Connection lost", "Conexão perdida"));
      break;
    }
    if (r == 0) { dslink_close(l, l->state == DSLINK_CONNECTED ? TR(l->lang, "Connection closed by the other game", "Conexão encerrada pelo outro jogo") : NULL); break; }
    if (r < (ssize_t)sizeof m) { dslink_close(l, TR(l->lang, "Invalid message from the other game", "Mensagem inválida do outro jogo")); break; }
    memcpy(&m, buf, sizeof m);
    if (m.magic != DSLINK_MAGIC || m.version != DSLINK_VERSION || m.len > DSLINK_MAX_PAYLOAD || r != (ssize_t)(sizeof m + m.len)) { dslink_close(l, TR(l->lang, "Invalid message from the other game", "Mensagem inválida do outro jogo")); break; }
    m.text[sizeof m.text - 1] = 0;
    l->last_rx_ms = now;
    if (ds_counted(m.type)) l->rx_events++;
    handle(l, &m, buf + sizeof m, local_now);
  }
  if (via_shm && l->shm_on && l->fd >= 0 && l->state == DSLINK_CONNECTED) {
    if (l->rx_events >= sn) { if (st > l->peer_t) { l->peer_t = st; l->last_rx_ms = now; } } /* leu tudo o que o tempo da página anunciava: pode adotar */
    else l->force_recv = true;                                                                 /* anunciado mas ainda não no socket: tenta de novo, sem adotar o tempo */
  }
  check_timeout(l, now, local_now);
}

void dslink_wait(DsLink *l, int ms) {
  DS_CONTA(g_ds_nwait);
  ShmSlot *me = NULL;
  if (l->shm_on && l->shm && l->fd >= 0 && ms > 0) { /* o tempo vem da página: gira olhando a página e, sem achar nada, dorme no socket com a campainha armada */
    if (shm_spin(l, g_spin_us)) return;
    me = shm_me(l);
    atomic_store_explicit(&me->want, 1, memory_order_seq_cst);
    if (shm_changed(l)) { atomic_store_explicit(&me->want, 0, memory_order_seq_cst); return; }
    DS_CONTA(g_ds_nsleep);
  }
#ifdef _WIN32
  WSAPOLLFD p[2];
  int n = 0;
  if (l->fd >= 0) p[n++] = (WSAPOLLFD){(SOCKET)l->fd, POLLIN, 0};
  if (l->lfd >= 0) p[n++] = (WSAPOLLFD){(SOCKET)l->lfd, POLLIN, 0};
  if (!me && n && ms > 0 && g_spin_us && ds_spin(p, n, g_spin_us)) return; /* o par respondeu enquanto girava: sem bloquear */
  if (n) {
#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
    uint64_t t0 = ds_us();
    int r = WSAPoll(p, (ULONG)n, ms);
    g_ds_sleep_us += ds_us() - t0;
    if (r == 0) { g_ds_ntimeout++; if (me && shm_changed(l)) g_ds_nlost++; } else g_ds_nready++;
#else
    WSAPoll(p, (ULONG)n, ms);
#endif
  } else if (ms > 0) Sleep((DWORD)ms);
#else
  struct pollfd p[2];
  int n = 0;
  if (l->fd >= 0) p[n++] = (struct pollfd){l->fd, POLLIN, 0};
  if (l->lfd >= 0) p[n++] = (struct pollfd){l->lfd, POLLIN, 0};
  if (!me && n && ms > 0 && g_spin_us && ds_spin(p, n, g_spin_us)) return;
  if (n) {
#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
    uint64_t t0 = ds_us();
    int r = poll(p, (nfds_t)n, ms);
    g_ds_sleep_us += ds_us() - t0;
    if (r == 0) { g_ds_ntimeout++; if (me && shm_changed(l)) g_ds_nlost++; } else g_ds_nready++;
#else
    poll(p, (nfds_t)n, ms);
#endif
  } else if (ms > 0) usleep((useconds_t)ms * 1000);
#endif
  if (me) { atomic_store_explicit(&me->want, 0, memory_order_seq_cst); l->force_recv = true; } /* acordou (campainha, evento ou tempo): lê o socket na próxima */
}

uint64_t dslink_time(const DsLink *l, uint64_t local_now) {
  /* a conta é módulo 2^64: a base de quem entra num grupo que já roda é "negativa" (o relógio local dela está atrás do tempo do grupo; dsgroup.h), e comparar sem sinal dava 0, então a janela nova
   * publicava o tempo 0 para sempre e os vizinhos esperavam por ela até o limite de 10 s desfazer a ligação. A diferença é lida com sinal: um pouco atrás (o par, no começo) continua valendo 0. */
  int64_t d = (int64_t)(local_now - l->base);
  return d < 0 ? 0 : (uint64_t)d;
}

uint64_t dslink_limit(const DsLink *l) { return l->base + l->peer_t + l->window; }

bool dslink_blocked(const DsLink *l, uint64_t local_now) {
  return l->state == DSLINK_CONNECTED && dslink_time(l, local_now) >= l->peer_t + l->window;
}

void dslink_publish(DsLink *l, uint64_t local_now, bool force) {
  if (l->state != DSLINK_CONNECTED || l->paused) return;
  uint64_t t = dslink_time(l, local_now);
  bool pg = l->shm_on && l->shm;
  uint64_t period = pg ? l->window / g_shm_div : l->window / 2; /* na página publicar é uma escrita: pode ser mais seguido, e o par quase nunca espera */
  if (force ? t != l->sent_t || t == 0 : t - l->sent_t >= (period ? period : 1)) {
    if (pg) { shm_publish(l, t); l->sent_t = t; }
    else if (dslink_send(l, DSLINK_TIME, t, 0, 0, 0)) l->sent_t = t;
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
  if (l->state == DSLINK_CONNECTED) snprintf(buf, n, TR(l->lang, "connected to %s%s", "conectado com %s%s"), l->peer_name, l->peer_paused ? TR(l->lang, " (menu open)", " (menu aberto)") : "");
  else if (l->state == DSLINK_LISTENING) snprintf(buf, n, "%s", TR(l->lang, "waiting for another game", "aguardando outro jogo"));
  else if (l->enabled) snprintf(buf, n, "%s", TR(l->lang, "looking for another game", "procurando outro jogo"));
  else snprintf(buf, n, "%s", TR(l->lang, "connection off", "conexão desligada"));
  return buf;
}
