/* O meio do 3DS pela rede local (incluído por air.c).
 *
 * Cada computador tem a sua cópia da região que as janelas do mesmo PC dividem, e este arquivo mantém as cópias iguais: quem usa o meio (uds.c, ir.c, cecd.c...) não sabe a diferença.
 * Os aparelhos se acham por anúncios UDP e formam uma malha: uma conexão TCP por par, até 4 lugares. O lugar é escolhido por quem chega (o menor livre) e, se dois escolheram o mesmo, um deles escolhe de novo.
 * Tudo que não pode se perder é numerado e guardado até o outro confirmar; se a rede falha, a conexão é refeita e continua de onde parou, sem que o jogo note mais que uma espera (o mesmo do cabo, em
 * common/src/link_lan.inc). Só endereços de rede local são aceitos, e tudo que chega é conferido antes de valer. */
#ifdef _WIN32
typedef SOCKET Sock;
#define NO_SOCK INVALID_SOCKET
#define sock_close closesocket
static bool sock_later(void) { int e = WSAGetLastError(); return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS || e == WSAEINTR; }
#define SEND_FLAGS 0
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
typedef int Sock;
#define NO_SOCK (-1)
#define sock_close close
static bool sock_later(void) { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR; }
#define SEND_FLAGS MSG_NOSIGNAL
#endif

enum { NET_PORT = 47813, NET_VERSION = 2, NET_PEERS = 8, NET_KNOWN = 24, NET_CONNS = 12, NET_PORTS = 8 };
enum { NET_QUIET_MS = 2500, NET_LOST_MS = 60000, NET_GONE_MS = 10000, NET_HELLO_MS = 3000, NET_LOOK_MS = 1000, NET_COAST_MS = 250 };
enum { NET_RX = 256 << 10, NET_OUT = 512 << 10, NET_KEEP = 384 << 10, NET_ROOM = 64 << 10, NET_CALM = 12 << 10, NET_FRAME = 150 << 10, NET_CELL = 64, NET_CELLS = AIR_COMMON / NET_CELL, NET_LATE = 512 };
enum { N_HELLO = 1, N_SEAT, N_BOARD, N_WALK, N_KNOWN, N_BYE, N_ASK, N_NOT, N_CONV, N_MSG = 16, N_AREA }; /* a partir de N_MSG: numeradas, guardadas até a confirmação */

static const char NET_MAGIC[8] = {'R', 'C', 'A', 'P', 'A', 'I', 'R', '1'};
typedef struct { char magic[8]; uint64_t id; uint32_t tag; uint16_t port, version; char gen[24]; uint8_t pad[16]; } NetCall; /* o anúncio */
_Static_assert(sizeof(NetCall) == 64, "o anúncio tem 64 bytes");
typedef struct { uint32_t len, type, seq; } NetHead;
typedef struct { NetCall who; } NetHello;
typedef struct { uint32_t mine, his, got; } NetConv; /* o começo de cada conexão: o número da minha conversa, o da sua que eu acompanho (0 = nenhuma) e quantas numeradas dela recebi */
typedef struct { int32_t seat, profile; uint32_t session, met, paused, owner; int64_t claim; char name[32]; uint32_t area, pad; } NetSeat; /* owner: tem a área comum; area: a versão dela */
typedef struct { uint64_t walk; uint32_t got, pad; } NetWalk;
typedef struct { uint64_t id; uint32_t ip; uint16_t port, pad; } NetKnown;
typedef struct { uint32_t type, from, to; } NetMsg;

typedef struct { uint32_t n; uint64_t due; } NetLate; /* ensaio: tantos bytes só valem a partir de então */
typedef struct {
  bool used, dialed;           /* used: há uma conversa com este aparelho, com ou sem conexão agora */
  Sock s;                      /* NO_SOCK = a rede caiu; espera até lim_ms */
  uint64_t id;
  uint32_t ip;
  uint16_t port;
  NetSeat seat;
  int hold;                    /* conversa nova: só aparece depois de um passo, para o jogo notar que a anterior acabou */
  int64_t rx_ms, lim_ms, seat_ms, walk_ms, up_ms;
  uint64_t walk;
  uint32_t mine, his;          /* o número da conversa de cada lado: se um recomeçou do zero, o outro também recomeça */
  bool fit;                    /* nesta conexão os dois já falam da mesma conversa: só então as numeradas valem */
  uint32_t got, sent, kept;    /* numeradas: recebidas; mandadas; a última que ele confirmou */
  bool denied;                 /* disse que não tem a área que eu procuro */
  uint32_t gave;               /* a numerada em que lhe entreguei a área */
  uint32_t fence;              /* a última numerada que ele tem de confirmar antes de a área mudar de dono */
  uint32_t owe;                /* bytes de numeradas recebidos desde a última confirmação */
  uint32_t rx_n, out_at, out_n, keep_n, rx_ok;
  uint8_t *rx, *out, *keep;
  uint32_t board_n[AIR_BOARDS];
  uint8_t board[AIR_BOARDS][AIR_BOARD_MAX];
  NetLate late[NET_LATE]; unsigned late_h, late_n; uint64_t late_due;
} NetPeer;
typedef struct { Sock s; bool used, dialed, open; uint64_t id; uint32_t ip; uint16_t port; int64_t ms; uint32_t n; uint8_t b[sizeof(NetHead) + sizeof(NetHello)]; } NetConn; /* ainda sem HELLO */
typedef struct { uint64_t id; uint32_t ip; uint16_t port; int64_t first_ms, seen_ms, dial_ms; } NetAddr;

struct AirNet {
  Sock tcp, udp;
  uint64_t id;
  uint32_t tag, ip;            /* ip: o endereço digitado, ou 0 */
  uint16_t port, base;         /* base: ensaio, sem anúncios, os aparelhos estão nas portas base a base + 7 */
  char gen[24];
  int64_t claim, claim_ms, call_ms, poll_ms, open_ms, port_ms;
  uint32_t own[32]; int own_n;
  NetPeer peer[NET_PEERS];
  NetConn conn[NET_CONNS];
  NetAddr addr[NET_KNOWN];
  int at[AIR_SEATS];           /* o aparelho de cada lugar, ou -1 */
  /* a área comum: só o dono mexe; cada mudança sobe a versão e vai inteira (só o que não é zero) para todos, então quem ficar pode assumir */
  bool owner, fresh, want, wait; /* fresh: acabou de chegar e ainda não foi usada; want: este aparelho precisa dela; wait: alguém pediu e só falta todos confirmarem o que mandei */
  uint32_t area;
  uint64_t asker, holder;      /* quem pediu; quem a tem, até onde se sabe */
  int64_t want_ms, ask_ms, own_ms;
  bool inside;                 /* entre air_lock e air_unlock: o que se manda aos outros espera a área sair primeiro, porque o aviso fala do que mudou nela */
  uint32_t after_n;
  uint8_t *after;
  uint8_t *copy, *cells;       /* como ela estava na última versão; espaço para montar a mensagem */
  uint32_t mine_n[AIR_BOARDS];
  uint8_t mine[AIR_BOARDS][AIR_BOARD_MAX];
  uint64_t lat_us, jit_us, peek_us;
  int coast;                   /* por quantos milésimos o vizinho conta como andando sem notícia dele */
  uint32_t rnd;
  unsigned drops, backs;       /* quedas e voltas, para o relatório */
  int64_t odd_ms;              /* quando se ouviu por último um jogo do mesmo grupo feito para outra versão da conexão */
};

static bool g_lan;
static char g_lan_ip[48];
void air_use_lan(bool on, const char *ip) { g_lan = on; snprintf(g_lan_ip, sizeof g_lan_ip, "%s", ip ? ip : ""); }
static int64_t g_lan_cut; /* ensaios: até esta hora, o cabo de rede deste computador está fora: nada entra nem sai */
void air_lan_cut(int ms) { g_lan_cut = ms_now() + ms; }
static bool net_cut(void) { return g_lan_cut && ms_now() < g_lan_cut; }
static Sock g_cut_s[16];
static int g_cut_n;
static void net_shut(Sock s) { if (net_cut() && g_cut_n < 16) g_cut_s[g_cut_n++] = s; else sock_close(s); } /* com o cabo fora, o outro não fica sabendo que fechei */

static uint64_t us_now(void) {
#ifdef _WIN32
  static LARGE_INTEGER f;
  LARGE_INTEGER t;
  if (!f.QuadPart) QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&t);
  return (uint64_t)(t.QuadPart / f.QuadPart) * 1000000u + (uint64_t)(t.QuadPart % f.QuadPart) * 1000000u / (uint64_t)f.QuadPart;
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
#endif
}
static uint32_t net_rnd(struct AirNet *w) { w->rnd ^= w->rnd << 13; w->rnd ^= w->rnd >> 17; return w->rnd ^= w->rnd << 5; }

static bool net_private(uint32_t ip) { return ip >> 24 == 10 || ip >> 24 == 127 || ip >> 20 == 0xAC1 || ip >> 16 == 0xC0A8 || ip >> 16 == 0xA9FE; } /* na ordem do computador */

static void net_flags(Sock s) {
#ifdef _WIN32
  u_long on = 1;
  ioctlsocket(s, (long)FIONBIO, &on);
#else
  fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK);
  fcntl(s, F_SETFD, FD_CLOEXEC);
#endif
}
static void net_tune(Sock s) {
  int on = 1, tos = 0xB8; /* cada mensagem sai na hora, e na fila rápida do Wi-Fi (o Windows pode ignorar) */
  setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof on);
  setsockopt(s, IPPROTO_IP, IP_TOS, (const char *)&tos, sizeof tos);
}

/* ---------- mandar ---------- */
static void net_down(struct AirNet *w, NetPeer *p, bool gone);

static void net_flush(struct AirNet *w, NetPeer *p) {
  if (net_cut()) return;
  while (p->s != NO_SOCK && p->out_n) {
    int r = (int)send(p->s, (const char *)p->out + p->out_at, (int)p->out_n, SEND_FLAGS);
    if (r < 0) { if (!sock_later()) net_down(w, p, false); return; }
    p->out_at += (uint32_t)r; p->out_n -= (uint32_t)r;
  }
  if (!p->out_n) p->out_at = 0;
}
static bool net_put(NetPeer *p, const void *d, uint32_t n) {
  if (p->out_at + p->out_n + n > NET_OUT) { memmove(p->out, p->out + p->out_at, p->out_n); p->out_at = 0; }
  if (p->out_n + n > NET_OUT) return false;
  if (n) memcpy(p->out + p->out_at + p->out_n, d, n);
  p->out_n += n;
  return true;
}
/* uma mensagem em até dois pedaços; as numeradas ficam guardadas, com ou sem conexão. false = não cabe */
static bool net_say(struct AirNet *w, NetPeer *p, uint32_t type, const void *a, uint32_t an, const void *b, uint32_t bn) {
  NetHead h = {an + bn, type, 0};
  uint32_t all = (uint32_t)sizeof h + an + bn;
  bool now = p->s != NO_SOCK;
  if (type >= N_MSG) {
    if (p->keep_n + all > NET_KEEP) return false;
    h.seq = ++p->sent;
    uint8_t *k = p->keep + p->keep_n;
    memcpy(k, &h, sizeof h);
    if (an) memcpy(k + sizeof h, a, an);
    if (bn) memcpy(k + sizeof h + an, b, bn);
    p->keep_n += all;
  }
  if (!now) return type >= N_MSG;
  if (p->out_n + all > NET_OUT) { if (type >= N_MSG) net_down(w, p, false); return type >= N_MSG; } /* ele não lê há muito tempo: refaz, e o que falta vai de novo */
  net_put(p, &h, sizeof h); net_put(p, a, an); net_put(p, b, bn);
  net_flush(w, p);
  return true;
}
static void net_ack(NetPeer *p, uint32_t got) { /* o que ele confirmou não precisa mais ficar guardado */
  uint32_t at = 0;
  if ((int32_t)(got - p->kept) <= 0 || (int32_t)(got - p->sent) > 0) return;
  while (at < p->keep_n) {
    NetHead h;
    memcpy(&h, p->keep + at, sizeof h);
    if ((int32_t)(h.seq - got) > 0) break;
    at += (uint32_t)sizeof h + h.len;
  }
  memmove(p->keep, p->keep + at, p->keep_n - at);
  p->keep_n -= at;
  p->kept = got;
}

static void net_say_seat(Air *a, NetPeer *p) {
  struct AirNet *w = a->net;
  NetSeat s = {a->seat, a->profile, a->seat >= 0 ? a->session : 0, 0, a->paused, w->owner, w->claim, {0}, w->area, 0};
  for (int i = 0; i < NET_PEERS; i++) s.met |= w->peer[i].used && &w->peer[i] != p && w->peer[i].seat.seat >= 0;
  memcpy(s.name, a->name, sizeof s.name);
  p->seat_ms = ms_now();
  net_say(w, p, N_SEAT, &s, sizeof s, NULL, 0);
}
static void net_say_board(Air *a, NetPeer *p, uint32_t b) { net_say(a->net, p, N_BOARD, &b, 4, a->net->mine[b], a->net->mine_n[b]); }
static void net_say_conv(Air *a, NetPeer *p) { NetConv c = {p->mine, p->his, p->got}; net_say(a->net, p, N_CONV, &c, sizeof c, NULL, 0); }
static void net_say_walk(Air *a, NetPeer *p, int64_t t) {
  NetWalk m = {a->now - a->shift, p->got, 0};
  p->walk_ms = t;
  p->owe = 0;
  net_say(a->net, p, N_WALK, &m, sizeof m, NULL, 0);
}

/* ---------- a conexão com cada um ---------- */
static void net_down(struct AirNet *w, NetPeer *p, bool gone) { /* a rede falhou: a conversa espera */
  int64_t t = ms_now();
  if (p->s != NO_SOCK) { net_shut(p->s); p->s = NO_SOCK; p->lim_ms = t + NET_LOST_MS; w->drops++; }
  if (gone && p->lim_ms > t + NET_GONE_MS) p->lim_ms = t + NET_GONE_MS; /* a rede está de pé e foi ele quem fechou: ou volta logo, ou saiu */
  p->rx_n = p->rx_ok = p->out_n = p->out_at = 0;
  p->late_n = p->late_h = 0;
}
static void net_forget(struct AirNet *w, NetPeer *p) {
  for (int i = 0; i < NET_CONNS; i++) if (w->conn[i].used && w->conn[i].id == p->id) { sock_close(w->conn[i].s); w->conn[i].used = false; } /* uma conexão que já prometeu continuar esta conversa não vale mais */
  if (p->s != NO_SOCK) sock_close(p->s);
  free(p->rx); free(p->out); free(p->keep);
  for (int k = 0; k < AIR_SEATS; k++) if (w->at[k] == (int)(p - w->peer)) w->at[k] = -1;
  memset(p, 0, sizeof *p);
  p->s = NO_SOCK;
}
static NetPeer *net_find(struct AirNet *w, uint64_t id) { for (int i = 0; i < NET_PEERS; i++) if (w->peer[i].used && w->peer[i].id == id) return &w->peer[i]; return NULL; }
static NetPeer *net_new(struct AirNet *w, uint64_t id) {
  for (int i = 0; i < NET_PEERS; i++) {
    NetPeer *p = &w->peer[i];
    if (p->used) continue;
    memset(p, 0, sizeof *p);
    p->s = NO_SOCK;
    p->rx = malloc(NET_RX); p->out = malloc(NET_OUT); p->keep = malloc(NET_KEEP);
    if (!p->rx || !p->out || !p->keep) { net_forget(w, p); return NULL; }
    p->used = true; p->id = id; p->seat.seat = -1; p->hold = 2; p->mine = net_rnd(w);
    return p;
  }
  return NULL;
}

/* a conversa recomeça do zero na mesma conexão; para o jogo, ele saiu e voltou */
static void net_renew(Air *a, NetPeer *p, uint32_t his) {
  struct AirNet *w = a->net;
  for (int k = 0; k < AIR_SEATS; k++) if (w->at[k] == (int)(p - w->peer)) w->at[k] = -1;
  memset(&p->seat, 0, sizeof p->seat);
  memset(p->board_n, 0, sizeof p->board_n);
  p->seat.seat = -1; p->hold = 2; p->walk = 0;
  p->mine = net_rnd(w); p->his = his;
  p->got = p->sent = p->kept = p->gave = p->fence = p->owe = p->keep_n = 0;
  p->denied = false;
  net_say_conv(a, p);
  net_say_seat(a, p);
  for (uint32_t b = 0; b < AIR_BOARDS; b++) net_say_board(a, p, b);
}
static void net_conv(Air *a, NetPeer *p, const NetConv *c) {
  bool knows = c->his == p->mine;
  if (c->his && !knows) { /* ele fala de uma conversa que já esqueci: ao ouvir a minha, recomeça e avisa */
    p->fit = false;
    if (p->his && p->his != c->mine) net_renew(a, p, 0);
    return;
  }
  if (p->his != c->mine) {
    if (p->his && !knows) net_renew(a, p, c->mine);
    else { p->his = c->mine; p->got = 0; }
  }
  p->fit = true;
  if (knows) net_ack(p, c->got);
}

static void net_hello(const Air *a, NetHello *h) {
  const struct AirNet *w = a->net;
  memset(h, 0, sizeof *h);
  memcpy(h->who.magic, NET_MAGIC, 8);
  h->who.id = w->id; h->who.tag = w->tag; h->who.port = w->port; h->who.version = NET_VERSION;
  memcpy(h->who.gen, w->gen, sizeof h->who.gen);
}
static bool net_mine(struct AirNet *w, const NetCall *c) { /* do mesmo grupo de jogos, e não eu mesmo */
  if (!memcmp(c->magic, NET_MAGIC, 8) && c->version != NET_VERSION && c->tag == w->tag && !memcmp(c->gen, w->gen, sizeof c->gen)) w->odd_ms = ms_now();
  return !memcmp(c->magic, NET_MAGIC, 8) && c->version == NET_VERSION && c->id && c->id != w->id && c->tag == w->tag && c->port && !memcmp(c->gen, w->gen, sizeof c->gen);
}

static void net_know(struct AirNet *w, uint64_t id, uint32_t ip, uint16_t port, int64_t t) {
  NetAddr *e = NULL, *old = &w->addr[0];
  if (!id || id == w->id || !port || !net_private(ip)) return;
  for (int i = 0; i < NET_KNOWN; i++) { NetAddr *q = &w->addr[i]; if (q->id == id) e = q; if (q->seen_ms < old->seen_ms) old = q; }
  if (!e) { e = old; memset(e, 0, sizeof *e); e->id = id; e->first_ms = t; }
  else if (t - e->seen_ms > 5000) e->first_ms = t;
  e->ip = ip; e->port = port; e->seen_ms = t;
}

static void net_dial(struct AirNet *w, uint64_t id, uint32_t ip, uint16_t port, int64_t t) {
  NetConn *c = NULL;
  for (int i = 0; i < NET_CONNS; i++) {
    NetConn *q = &w->conn[i];
    if (q->used && q->dialed && q->ip == ip && q->port == port) return;
    if (!q->used && !c) c = q;
  }
  if (!c) return;
  Sock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s == NO_SOCK) return;
  net_flags(s); net_tune(s);
  struct sockaddr_in to;
  memset(&to, 0, sizeof to);
  to.sin_family = AF_INET; to.sin_port = htons(port); to.sin_addr.s_addr = htonl(ip);
  if (connect(s, (struct sockaddr *)&to, sizeof to) != 0 && !sock_later()) { sock_close(s); return; }
  *c = (NetConn){.s = s, .used = true, .dialed = true, .id = id, .ip = ip, .port = port, .ms = t};
}
static void net_conn_end(NetConn *c, bool shut) { if (shut) sock_close(c->s); c->used = false; }

static bool net_greet(Air *a, NetConn *c) { /* a primeira mensagem de cada conexão: só diz quem é, porque até ela valer a conversa pode mudar */
  NetHello h;
  NetHead k = {sizeof h, N_HELLO, 0};
  uint8_t b[sizeof k + sizeof h];
  net_hello(a, &h);
  memcpy(b, &k, sizeof k); memcpy(b + sizeof k, &h, sizeof h);
  return send(c->s, (const char *)b, sizeof b, SEND_FLAGS) == (int)sizeof b;
}

/* a conexão disse de quem é: passa a ser a dele */
static void net_join(Air *a, NetConn *slot, const NetHello *h, int64_t t) {
  struct AirNet *w = a->net;
  NetConn v = *slot, *c = &v;
  slot->used = false;
  NetPeer *p = net_find(w, h->who.id);
  if (p && p->s != NO_SOCK) { /* os dois discaram ao mesmo tempo: fica a de quem tem o número menor; se a de agora está muda, fica a nova */
    bool low_new = c->dialed == (w->id < h->who.id), low_old = p->dialed == (w->id < h->who.id);
    if (!low_new && low_old && t - p->rx_ms < 1000) { net_conn_end(c, true); return; }
    sock_close(p->s); p->s = NO_SOCK;
    p->rx_n = p->rx_ok = p->out_n = p->out_at = 0; p->late_n = p->late_h = 0;
  }
  bool had = p != NULL;
  if (!p && !(p = net_new(w, h->who.id))) { net_conn_end(c, true); return; }
  p->s = c->s; p->dialed = c->dialed; p->ip = c->ip; p->port = h->who.port;
  p->rx_ms = p->up_ms = t;
  net_conn_end(c, false);
  net_know(w, p->id, p->ip, p->port, t);
  if (had) w->backs++;
  p->fit = false;
  net_say_conv(a, p);
  net_say_seat(a, p);
  for (uint32_t b = 0; b < AIR_BOARDS; b++) net_say_board(a, p, b);
  if (p->keep_n) { net_put(p, p->keep, p->keep_n); net_flush(w, p); } /* o que ele não chegou a receber */
}

/* ---------- receber ---------- */
static void net_rival(Air *a, NetPeer *p);
static bool net_given(const struct AirNet *w) { for (int i = 0; i < NET_PEERS; i++) if (w->peer[i].used && (int32_t)(w->peer[i].gave - w->peer[i].kept) > 0) return false; return true; } /* a área que entreguei já chegou: posso dizer que não a tenho */
static void net_area_take(Air *a, NetPeer *p, const uint8_t *d, uint32_t n);
static bool net_msg(Air *a, NetPeer *p, const NetHead *h, const uint8_t *d); /* false = não cabe agora: fica para o próximo passo */

static bool net_take(Air *a, NetPeer *p, const NetHead *h, const uint8_t *d, int64_t t) {
  struct AirNet *w = a->net;
  if (h->type >= N_MSG) {
    if (!p->fit) return true; /* da conversa que ele está para recomeçar */
    if ((int32_t)(h->seq - p->got) <= 0) return true; /* já tinha chegado antes da queda */
    if (h->seq != p->got + 1) { net_down(w, p, false); return false; }
    if (!net_msg(a, p, h, d)) return false;
    p->got = h->seq;
    p->owe += h->len;
    return true;
  }
  switch (h->type) {
  case N_SEAT: {
    NetSeat s;
    if (h->len != sizeof s) break;
    memcpy(&s, d, sizeof s);
    s.name[sizeof s.name - 1] = 0;
    if (s.seat < 0 || s.seat >= AIR_SEATS || !s.session) { s.seat = -1; s.session = 0; }
    p->seat = s;
    if (s.owner) { if (w->owner) net_rival(a, p); else w->holder = p->id; }
    break;
  }
  case N_BOARD: {
    uint32_t b;
    if (h->len < 4 || h->len - 4 > AIR_BOARD_MAX) break;
    memcpy(&b, d, 4);
    if (b >= AIR_BOARDS) break;
    p->board_n[b] = h->len - 4;
    memcpy(p->board[b], d + 4, h->len - 4);
    for (int k = 0; k < AIR_SEATS; k++) if (w->at[k] == (int)(p - w->peer)) board_put(&a->shm->seat[k].board[b], p->board[b], p->board_n[b]);
    break;
  }
  case N_WALK: {
    NetWalk m;
    if (h->len != sizeof m) break;
    memcpy(&m, d, sizeof m);
    p->walk = m.walk;
    if (p->fit) net_ack(p, m.got);
    for (int k = 0; k < AIR_SEATS; k++) if (w->at[k] == (int)(p - w->peer)) { atomic_store_explicit(&a->shm->seat[k].walk, m.walk, memory_order_release); a->beat_ms[k] = t; }
    break;
  }
  case N_CONV: {
    NetConv c;
    if (h->len != sizeof c) break;
    memcpy(&c, d, sizeof c);
    net_conv(a, p, &c);
    break;
  }
  case N_KNOWN:
    for (uint32_t i = 0; i + sizeof(NetKnown) <= h->len; i += sizeof(NetKnown)) { NetKnown k; memcpy(&k, d + i, sizeof k); net_know(w, k.id, k.ip, k.port, t); }
    break;
  case N_ASK:
    if (!w->owner) { if (net_given(w)) net_say(w, p, N_NOT, NULL, 0, NULL, 0); break; }
    if (w->wait) break;
    for (int i = 0; i < NET_PEERS; i++) w->peer[i].fence = w->peer[i].sent;
    w->wait = true; w->asker = p->id;
    break;
  case N_NOT: p->denied = true; break;
  case N_BYE: net_forget(w, p); return false;
  default: break;
  }
  return true;
}

static void net_read(Air *a, NetPeer *p, int64_t t) {
  if (net_cut()) return;
  struct AirNet *w = a->net;
  bool end = false, gone = false;
  while (p->rx_n < NET_RX) {
    int r = (int)recv(p->s, (char *)p->rx + p->rx_n, (int)(NET_RX - p->rx_n), 0);
    if (r <= 0) { if (r == 0) end = gone = true; else if (!sock_later()) { end = true;
#ifdef _WIN32
        gone = WSAGetLastError() == WSAECONNRESET;
#else
        gone = errno == ECONNRESET;
#endif
      } break; }
    p->rx_n += (uint32_t)r;
    p->rx_ms = t;
    if (!w->lat_us) p->rx_ok = p->rx_n;
    else {
      uint64_t due = us_now() + w->lat_us;
      if (w->jit_us && net_rnd(w) % 20 == 0) due += net_rnd(w) % w->jit_us; /* uma em 20 oscila */
      if (due < p->late_due) due = p->late_due;
      p->late_due = due;
      if (p->late_n == NET_LATE) p->late[(p->late_h + p->late_n - 1) % NET_LATE].n += (uint32_t)r;
      else p->late[(p->late_h + p->late_n++) % NET_LATE] = (NetLate){(uint32_t)r, due};
    }
  }
  while (p->late_n && p->late[p->late_h].due <= us_now()) { p->rx_ok += p->late[p->late_h].n; p->late_h = (p->late_h + 1) % NET_LATE; p->late_n--; }
  uint32_t at = 0;
  while (p->rx_ok - at >= sizeof(NetHead)) {
    NetHead h;
    memcpy(&h, p->rx + at, sizeof h);
    if (h.len > NET_FRAME || h.type <= N_HELLO) { net_down(w, p, false); return; }
    if (p->rx_ok - at < sizeof h + h.len) break;
    if (!net_take(a, p, &h, p->rx + at + sizeof h, t)) { if (!p->used || p->s == NO_SOCK) return; break; }
    if (p->s == NO_SOCK) return; /* a resposta não coube, e a conexão caiu */
    at += (uint32_t)sizeof h + h.len;
  }
  memmove(p->rx, p->rx + at, p->rx_n - at);
  p->rx_n -= at; p->rx_ok -= at;
  if (p->owe > 8192) net_say_walk(a, p, t); /* quem manda muito espera por isto para mandar mais */
  if (p->s == NO_SOCK) return;
  if (end && !p->late_n) net_down(w, p, gone);
}

static void net_conns(Air *a, int64_t t) {
  if (net_cut()) return;
  struct AirNet *w = a->net;
  for (;;) {
    struct sockaddr_in from;
    socklen_t n = sizeof from;
    Sock s = accept(w->tcp, (struct sockaddr *)&from, &n);
    if (s == NO_SOCK) break;
    NetConn *c = NULL;
    for (int i = 0; i < NET_CONNS && !c; i++) if (!w->conn[i].used) c = &w->conn[i];
    if (!c || from.sin_family != AF_INET || !net_private(ntohl(from.sin_addr.s_addr))) { sock_close(s); continue; }
    net_flags(s); net_tune(s);
    *c = (NetConn){.s = s, .used = true, .open = true, .ip = ntohl(from.sin_addr.s_addr), .ms = t};
  }
  for (int i = 0; i < NET_CONNS; i++) {
    NetConn *c = &w->conn[i];
    if (!c->used) continue;
    if (!c->open) {
      fd_set wr, ex;
      struct timeval tv = {0, 0};
      int err = 0;
      socklen_t n = sizeof err;
#ifndef _WIN32
      if (c->s >= FD_SETSIZE) { net_conn_end(c, true); continue; }
#endif
      FD_ZERO(&wr); FD_ZERO(&ex); FD_SET(c->s, &wr); FD_SET(c->s, &ex);
      int r = select((int)c->s + 1, NULL, &wr, &ex, &tv);
      if (r > 0) getsockopt(c->s, SOL_SOCKET, SO_ERROR, (char *)&err, &n);
      if (r > 0 && !err && FD_ISSET(c->s, &wr)) { c->open = true; c->ms = t; if (!net_greet(a, c)) { net_conn_end(c, true); continue; } }
      else { if (r > 0 || t - c->ms > NET_HELLO_MS) net_conn_end(c, true); continue; }
    }
    int r = (int)recv(c->s, (char *)c->b + c->n, (int)(sizeof c->b - c->n), 0);
    if (r == 0 || (r < 0 && !sock_later()) || t - c->ms > NET_HELLO_MS) { net_conn_end(c, true); continue; }
    if (r > 0) c->n += (uint32_t)r;
    if (c->n < sizeof c->b) continue;
    NetHead k;
    NetHello h;
    memcpy(&k, c->b, sizeof k); memcpy(&h, c->b + sizeof k, sizeof h);
    if (k.type != N_HELLO || k.len != sizeof h || !net_mine(w, &h.who)) { net_conn_end(c, true); continue; }
    if (!c->dialed) { c->id = h.who.id; if (!net_greet(a, c)) { net_conn_end(c, true); continue; } }
    c->id = h.who.id;
    net_join(a, c, &h, t);
  }
}

/* ---------- achar os outros ---------- */
static void net_shout(struct AirNet *w, uint32_t ip, const NetCall *c) {
  struct sockaddr_in to;
  memset(&to, 0, sizeof to);
  to.sin_family = AF_INET; to.sin_port = htons(NET_PORT); to.sin_addr.s_addr = htonl(ip);
  sendto(w->udp, (const char *)c, sizeof *c, 0, (struct sockaddr *)&to, sizeof to);
}
static void net_card(struct AirNet *w, uint32_t ip, uint32_t mask, const NetCall *c) { /* a difusão geral sai por uma placa só, que pode ser uma virtual: o anúncio vai à de cada placa */
  bool seen = false;
  for (int i = 0; i < w->own_n; i++) seen |= w->own[i] == ip;
  if (!seen && w->own_n < 32) w->own[w->own_n++] = ip;
  if (net_private(ip)) net_shout(w, ip | ~mask, c);
}
static void net_call(Air *a) {
  struct AirNet *w = a->net;
  NetHello h;
  net_hello(a, &h);
#ifdef _WIN32
  INTERFACE_INFO ii[32];
  DWORD got = 0;
  if (WSAIoctl(w->udp, SIO_GET_INTERFACE_LIST, NULL, 0, ii, sizeof ii, &got, NULL, NULL) == 0)
    for (DWORD i = 0; i < got / sizeof ii[0]; i++)
      if ((ii[i].iiFlags & IFF_UP) && !(ii[i].iiFlags & IFF_LOOPBACK)) net_card(w, ntohl(ii[i].iiAddress.AddressIn.sin_addr.s_addr), ntohl(ii[i].iiNetmask.AddressIn.sin_addr.s_addr), &h.who);
#else
  struct ifaddrs *ia, *p;
  if (getifaddrs(&ia) == 0) {
    for (p = ia; p; p = p->ifa_next)
      if (p->ifa_addr && p->ifa_addr->sa_family == AF_INET && p->ifa_netmask && (p->ifa_flags & IFF_UP) && !(p->ifa_flags & IFF_LOOPBACK))
        net_card(w, ntohl(((struct sockaddr_in *)p->ifa_addr)->sin_addr.s_addr), ntohl(((struct sockaddr_in *)p->ifa_netmask)->sin_addr.s_addr), &h.who);
    freeifaddrs(ia);
  }
#endif
  if (w->ip) net_shout(w, w->ip, &h.who);
}
static void net_seek(Air *a, int64_t t) {
  if (net_cut()) return;
  struct AirNet *w = a->net;
  int up = 0;
  for (int i = 0; i < NET_PEERS; i++) up += w->peer[i].used && w->peer[i].s != NO_SOCK;
  if (w->base) { /* ensaio: bate em cada porta da faixa */
    if (t - w->port_ms >= 200) {
      w->port_ms = t;
      for (int i = 0; i < NET_PORTS; i++) for (int away = 0; away <= (w->ip != 0); away++) {
        uint32_t ip = away ? w->ip : 0x7F000001;
        uint16_t port = (uint16_t)(w->base + i);
        bool has = !away && port == w->port;
        for (int k = 0; k < NET_PEERS; k++) has |= w->peer[k].used && w->peer[k].ip == ip && w->peer[k].port == port;
        if (!has) net_dial(w, 0, ip, port, t);
      }
    }
  } else {
    if (t - w->call_ms >= (up ? 2000 : 500)) { w->call_ms = t; net_call(a); }
    for (int k = 0; k < 64; k++) {
      NetCall c;
      struct sockaddr_in from;
      socklen_t n = sizeof from;
      int r = (int)recvfrom(w->udp, (char *)&c, sizeof c, 0, (struct sockaddr *)&from, &n);
      if (r < 0) { if (sock_later()) break; continue; } /* o Windows devolve aqui a recusa de um envio anterior */
      if (r == (int)sizeof c && net_mine(w, &c)) net_know(w, c.id, ntohl(from.sin_addr.s_addr), c.port, t);
    }
  }
  for (int i = 0; i < NET_KNOWN; i++) { /* disca quem tem o número menor; se em 2 s nada chegou (um firewall do lado dele), o outro também tenta */
    NetAddr *e = &w->addr[i];
    NetPeer *p = e->id ? net_find(w, e->id) : NULL;
    if (!e->id || (p && p->s != NO_SOCK) || (!p && t - e->seen_ms > 6000) || t - e->dial_ms < 500) continue;
    int64_t since = p ? p->lim_ms - NET_LOST_MS : e->first_ms;
    if (w->id > e->id && t - since < 2000) continue;
    e->dial_ms = t;
    net_dial(w, e->id, e->ip, e->port, t);
  }
}

/* ---------- os lugares ---------- */
static bool net_beats(const NetSeat *x, uint64_t xi, const NetSeat *y, uint64_t yi) { /* quem fica com o lugar que dois escolheram: o que já está num grupo; depois, o que o pegou antes */
  if (!x->met != !y->met) return x->met;
  return x->claim != y->claim ? x->claim < y->claim : xi < yi;
}
static void net_claim(Air *a, int64_t t) {
  struct AirNet *w = a->net;
  bool taken[AIR_SEATS] = {false};
  for (int i = 0; i < NET_PEERS; i++) if (w->peer[i].used && w->peer[i].seat.seat >= 0) taken[w->peer[i].seat.seat] = true;
  if (a->seat >= 0) {
    if (!taken[a->seat]) return;
    NetSeat me = {.claim = w->claim};
    for (int i = 0; i < NET_PEERS; i++) {
      NetPeer *p = &w->peer[i];
      if (!p->used || p->seat.seat != a->seat) continue;
      me.met = 0;
      for (int k = 0; k < NET_PEERS; k++) me.met |= k != i && w->peer[k].used && w->peer[k].seat.seat >= 0;
      if (net_beats(&me, w->id, &p->seat, p->id)) continue;
      atomic_store(&a->shm->seat[a->seat].session, 0);
      a->seat = -1;
      w->claim_ms = t + (int64_t)(net_rnd(w) % 200);
      for (int k = 0; k < NET_PEERS; k++) if (w->peer[k].used) net_say_seat(a, &w->peer[k]);
      return;
    }
    return;
  }
  if (t < w->claim_ms) return;
  int k = 0;
  while (k < AIR_SEATS && taken[k]) k++;
  if (k == AIR_SEATS) return;
  Seat *s = &a->shm->seat[k];
  a->seat = k;
  a->session = new_session(a);
  w->claim = (int64_t)time(NULL) * 1000 + (int64_t)(net_rnd(w) % 1000);
  w->at[k] = -1;
  memcpy(s->name, a->name, sizeof s->name);
  s->profile = a->profile;
  atomic_store(&s->paused, a->paused);
  atomic_store(&s->walk, a->now - a->shift);
  for (int b = 0; b < AIR_BOARDS; b++) board_put(&s->board[b], w->mine[b], w->mine_n[b]);
  atomic_store(&s->session, a->session);
  for (int i = 0; i < NET_PEERS; i++) if (w->peer[i].used) net_say_seat(a, &w->peer[i]);
}
/* a cópia local de cada lugar segue o aparelho que está nele */
static void net_map(Air *a, bool step) {
  struct AirNet *w = a->net;
  int64_t t = ms_now();
  for (int k = 0; k < AIR_SEATS; k++) {
    int best = -1;
    if (k == a->seat) { w->at[k] = -1; a->live[k] = false; continue; }
    for (int i = 0; i < NET_PEERS; i++) {
      NetPeer *p = &w->peer[i];
      if (!p->used || p->hold || p->seat.seat != k) continue;
      if (best < 0 || net_beats(&p->seat, p->id, &w->peer[best].seat, w->peer[best].id)) best = i;
    }
    Seat *s = &a->shm->seat[k];
    NetPeer *p = best < 0 || a->seat < 0 ? NULL : &w->peer[best];
    if (!p) { atomic_store(&s->session, 0); a->live[k] = false; w->at[k] = -1; continue; }
    if (w->at[k] != best || atomic_load(&s->session) != p->seat.session) {
      Ring *r = &a->shm->seat[a->seat].from[k];
      atomic_store(&r->tail, atomic_load(&r->head));
      for (int b = 0; b < AIR_BOARDS; b++) board_put(&s->board[b], p->board[b], p->board_n[b]);
      atomic_store(&s->walk, p->walk);
      a->beat_ms[k] = t;
      w->at[k] = best;
      atomic_store(&s->session, p->seat.session);
    }
    memcpy(s->name, p->seat.name, sizeof s->name);
    s->profile = p->seat.profile;
    atomic_store(&s->paused, p->seat.paused != 0);
    a->live[k] = true;
  }
  if (step) for (int i = 0; i < NET_PEERS; i++) if (w->peer[i].hold) w->peer[i].hold--;
}

/* ---------- as mensagens do jogo ---------- */
static bool net_msg(Air *a, NetPeer *p, const NetHead *h, const uint8_t *d) {
  struct AirNet *w = a->net;
  NetMsg m;
  if (h->type == N_AREA) { net_area_take(a, p, d, h->len); return true; }
  if (h->type != N_MSG || h->len < sizeof m || h->len - sizeof m > AIR_MSG_MAX) return true;
  memcpy(&m, d, sizeof m);
  if (a->seat < 0 || m.to != a->session || m.from != p->seat.session) return true; /* para quem já não está neste lugar */
  int k = p->seat.seat;
  if (k < 0 || k == a->seat) return true;
  if (w->at[k] != (int)(p - w->peer)) return !p->hold; /* a conversa começou agora: espera ele aparecer */
  return ring_push(&a->shm->seat[a->seat].from[k], &(MsgHead){h->len - (uint32_t)sizeof m, m.type, m.from, m.to}, d + sizeof m);
}
/* o jogo perguntou no meio do quadro: o que já chegou vale agora, sem esperar o próximo passo */
static void net_peek(Air *a) {
  struct AirNet *w = a->net;
  uint64_t u = us_now();
  if (u - w->peek_us < 50) return;
  w->peek_us = u;
  for (int k = 0; k < AIR_SEATS; k++) {
    int i = w->at[k];
    if (i < 0 || w->peer[i].s == NO_SOCK) continue;
    net_read(a, &w->peer[i], ms_now());
    if (!w->peer[i].used) net_map(a, false);
  }
}
static bool net_room(Air *a, int k, uint32_t n) {
  for (int r = 0; r < 2 && a->net->at[k] >= 0; r++) {
    if (a->net->peer[a->net->at[k]].keep_n + n + sizeof(NetHead) + sizeof(NetMsg) <= NET_ROOM) return true;
    if (!r) net_peek(a);
  }
  return false;
}
static bool net_calm(Air *a, int k) { int i = a->net->at[k]; return i >= 0 && a->net->peer[i].s != NO_SOCK && a->net->peer[i].keep_n < NET_CALM; }
static bool net_send(Air *a, int k, uint32_t type, const void *d, uint32_t n) {
  struct AirNet *w = a->net;
  if (w->inside) {
    uint32_t h[3] = {(uint32_t)k, type, n};
    if (w->after_n + sizeof h + n > NET_ROOM) return false;
    memcpy(w->after + w->after_n, h, sizeof h);
    if (n) memcpy(w->after + w->after_n + sizeof h, d, n);
    w->after_n += (uint32_t)sizeof h + n;
    return true;
  }
  if (w->at[k] < 0) return false;
  NetMsg m = {type, a->session, a->net->peer[a->net->at[k]].seat.session};
  return net_say(a->net, &a->net->peer[a->net->at[k]], N_MSG, &m, sizeof m, d, n);
}

/* ---------- a área comum ---------- */
static void net_area_say(Air *a, NetPeer *to, bool give) { /* give: e com ela a posse */
  struct AirNet *w = a->net;
  static const uint8_t none[NET_CELL];
  uint32_t head[3] = {w->area, give, 0}, n = 0;
  const uint8_t *s = (const uint8_t *)a->shm->common;
  for (uint32_t i = 0; i < NET_CELLS; i++) {
    if (!memcmp(s + i * NET_CELL, none, NET_CELL)) continue;
    memcpy(w->cells + n, &i, 4); memcpy(w->cells + n + 4, s + i * NET_CELL, NET_CELL);
    n += 4 + NET_CELL;
  }
  for (int i = 0; i < NET_PEERS; i++) if (w->peer[i].used && (!to || to == &w->peer[i])) net_say(w, &w->peer[i], N_AREA, head, sizeof head, w->cells, n);
}
static void net_area_take(Air *a, NetPeer *p, const uint8_t *d, uint32_t n) {
  struct AirNet *w = a->net;
  uint32_t head[3];
  if (n < sizeof head || (n - sizeof head) % (4 + NET_CELL)) return;
  memcpy(head, d, sizeof head);
  if ((int32_t)(head[0] - w->area) >= 0 && !w->owner) {
    uint8_t *s = (uint8_t *)a->shm->common;
    memset(s, 0, AIR_COMMON);
    for (uint32_t at = sizeof head; at < n; at += 4 + NET_CELL) { uint32_t i; memcpy(&i, d + at, 4); if (i < NET_CELLS) memcpy(s + i * NET_CELL, d + at + 4, NET_CELL); }
    memcpy(w->copy, s, AIR_COMMON);
    w->area = head[0];
    w->holder = p->id;
  }
  if (head[1] == 1 && !w->owner) { w->owner = w->fresh = true; w->wait = false; w->holder = w->id; w->own_ms = ms_now(); }
}
/* dois donos: dois grupos se encontraram, ou um assumiu enquanto o outro estava fora. Fica a versão mais nova; o que era de cada um os jogos repõem (nexgame.c) */
static void net_rival(Air *a, NetPeer *p) {
  struct AirNet *w = a->net;
  NetSeat me = {.claim = w->claim};
  bool win = w->area != p->seat.area ? (int32_t)(w->area - p->seat.area) > 0 : net_beats(&me, w->id, &(NetSeat){.claim = p->seat.claim}, p->id);
  if (win) { w->area++; net_area_say(a, NULL, false); return; }
  w->owner = w->fresh = w->wait = false;
  w->area = p->seat.area - 1; /* a dele vale, qualquer que seja a minha */
  w->holder = p->id;
}
static void net_area_step(Air *a, int64_t t) {
  struct AirNet *w = a->net;
  int first = AIR_SEATS;
  bool there = false, none = true; /* none: todos responderam que não a têm */
  for (int i = 0; i < NET_PEERS; i++) {
    NetPeer *p = &w->peer[i];
    none &= !p->used || (p->s != NO_SOCK && p->denied);
    if (!p->used || p->s == NO_SOCK) continue;
    if (p->seat.seat >= 0 && p->seat.seat < first) first = p->seat.seat;
    there |= p->id == w->holder;
  }
  if (a->seat < 0) return;
  if (w->owner) {
    if (!w->wait || (w->fresh && t - w->own_ms < 100)) return; /* quem a pediu usa antes de passar adiante */
    NetPeer *to = net_find(w, w->asker);
    if (!to || to->s == NO_SOCK) { w->wait = false; return; }
    for (int i = 0; i < NET_PEERS; i++) { const NetPeer *p = &w->peer[i]; if (p->used && p->s != NO_SOCK && (int32_t)(p->fence - p->kept) > 0) return; } /* tudo que mandei já chegou: o próximo dono não vê nada velho */
    w->wait = w->owner = w->fresh = false;
    w->holder = to->id;
    net_area_say(a, to, true);
    to->gave = to->sent;
    return;
  }
  bool known = w->holder && net_find(w, w->holder); /* o dono existe, mesmo que a conexão com ele esteja caída agora */
  if (!w->want && (known || a->seat > first)) return;
  /* ninguém a tem: o de menor lugar assume a cópia dele já; se quem a tem não responde, só depois de um tempo */
  if (first == AIR_SEATS ? !known || (w->want && t - w->want_ms > 5000) : (a->seat < first && (!known || t - w->want_ms > (there ? 8000 : 5000))) || (w->want && (t - w->want_ms > 10000 || (none && (a->seat < first || t - w->want_ms > 200))))) {
    w->owner = w->fresh = true;
    w->own_ms = t; w->holder = w->id;
    w->area += 1000;
    return;
  }
  if (t - w->ask_ms < 250) return;
  w->ask_ms = t;
  for (int i = 0; i < NET_PEERS; i++) if (w->peer[i].used && w->peer[i].s != NO_SOCK) net_say(w, &w->peer[i], N_ASK, NULL, 0, NULL, 0);
}
static bool net_area(Air *a) { /* posso mexer nela agora? se não, pede */
  struct AirNet *w = a->net;
  if (a->seat < 0) return false;
  if (!w->owner) {
    if (!w->want) { w->want = true; w->want_ms = ms_now(); w->ask_ms = 0; for (int i = 0; i < NET_PEERS; i++) w->peer[i].denied = false; }
    net_area_step(a, ms_now());
  }
  if (w->owner) w->want = false;
  return w->owner;
}
static void net_area_done(Air *a) {
  struct AirNet *w = a->net;
  w->fresh = w->inside = false;
  if (memcmp(w->copy, a->shm->common, AIR_COMMON)) {
    memcpy(w->copy, a->shm->common, AIR_COMMON);
    w->area++;
    net_area_say(a, NULL, false);
  }
  for (uint32_t at = 0; at < w->after_n;) {
    uint32_t h[3];
    memcpy(h, w->after + at, sizeof h);
    net_send(a, (int)h[0], h[1], w->after + at + sizeof h, h[2]);
    at += (uint32_t)sizeof h + h[2];
  }
  w->after_n = 0;
}

/* ---------- cada passo ---------- */
static void net_step(Air *a, bool walk) {
  struct AirNet *w = a->net;
  int64_t t = ms_now(), gap = t - w->poll_ms;
  if (gap > 1000) for (int i = 0; i < NET_PEERS; i++) { w->peer[i].lim_ms += gap; w->peer[i].rx_ms += gap; } /* fui eu que parei: esse tempo não conta contra ninguém */
  w->poll_ms = t;
  while (g_cut_n && !net_cut()) sock_close(g_cut_s[--g_cut_n]);
  net_conns(a, t);
  net_seek(a, t);
  for (int i = 0; i < NET_PEERS; i++) {
    NetPeer *p = &w->peer[i];
    if (!p->used) continue;
    if (p->s == NO_SOCK) { if (t > p->lim_ms) net_forget(w, p); continue; }
    net_read(a, p, t);
    if (!p->used || p->s == NO_SOCK) continue;
    if (t - p->rx_ms > NET_QUIET_MS) { net_down(w, p, false); continue; }
  }
  net_claim(a, t);
  net_map(a, walk);
  net_area_step(a, t);
  for (int i = 0; i < NET_PEERS; i++) {
    NetPeer *p = &w->peer[i];
    if (!p->used || p->s == NO_SOCK) continue;
    if (t - p->seat_ms >= 2000) {
      NetKnown k[NET_PEERS];
      uint32_t n = 0;
      net_say_seat(a, p);
      for (int j = 0; j < NET_PEERS; j++) if (j != i && w->peer[j].used && w->peer[j].s != NO_SOCK && w->peer[j].ip >> 24 != 127) k[n++] = (NetKnown){w->peer[j].id, w->peer[j].ip, w->peer[j].port, 0};
      if (n) net_say(w, p, N_KNOWN, k, n * (uint32_t)sizeof k[0], NULL, 0); /* quem um vê, o outro passa a conhecer */
    }
    if (p->s == NO_SOCK) continue;
    if (p->out_n) net_flush(w, p);
    else if (t - p->walk_ms >= (walk ? 3 : 250)) net_say_walk(a, p, t); /* só com o fio livre: o último horário é o que importa */
  }
}

static bool net_open(Air *a, const char *gen, const char *tag) {
#ifdef _WIN32
  static bool up;
  WSADATA wsa;
  if (!up && WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
  up = true;
#endif
  struct AirNet *w = calloc(1, sizeof *w);
  if (!w) return false;
  a->shm = calloc(1, sizeof *a->shm);
  w->copy = calloc(1, AIR_COMMON); w->cells = malloc(NET_CELLS * (4 + NET_CELL)); w->after = malloc(NET_ROOM);
  if (!a->shm || !w->copy || !w->cells || !w->after) { free(w->after); free(w->copy); free(w->cells); free(w); return false; }
  w->tcp = w->udp = NO_SOCK;
  for (int i = 0; i < NET_PEERS; i++) w->peer[i].s = NO_SOCK;
  for (int k = 0; k < AIR_SEATS; k++) w->at[k] = -1;
  a->net = w;
  snprintf(w->gen, sizeof w->gen, "%s", gen);
  w->tag = 2166136261u;
  for (const char *p = tag ? tag : ""; *p; p++) w->tag = (w->tag ^ (uint8_t)*p) * 16777619u;
  const char *e = getenv("POKE_AIR_PORTS"), *l = getenv("POKE_LAN_LAT_US"), *j = getenv("POKE_LAN_JIT_US");
  w->base = e ? (uint16_t)atoi(e) : 0;
  w->lat_us = l ? strtoull(l, NULL, 10) : 0;
  w->jit_us = j ? strtoull(j, NULL, 10) : 0;
  w->coast = getenv("POKE_AIR_COAST") ? atoi(getenv("POKE_AIR_COAST")) : NET_COAST_MS;
  struct in_addr x;
  if (g_lan_ip[0] && inet_pton(AF_INET, g_lan_ip, &x) == 1 && net_private(ntohl(x.s_addr))) w->ip = ntohl(x.s_addr);
  w->id = (uint64_t)new_session(a) << 32 | new_session(a);
  w->rnd = (uint32_t)w->id | 1;
  w->tcp = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (w->tcp == NO_SOCK) return false;
  struct sockaddr_in at;
  socklen_t n = sizeof at;
  int on = 1;
  memset(&at, 0, sizeof at);
  at.sin_family = AF_INET;
  at.sin_addr.s_addr = htonl(w->base && !w->ip ? INADDR_LOOPBACK : INADDR_ANY);
  bool ok = false;
#ifndef _WIN32
  if (w->base) setsockopt(w->tcp, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof on); /* no Windows esta opção deixaria duas janelas na mesma porta */
#endif
  for (int i = 0; i < (w->base ? NET_PORTS : 1) && !ok; i++) { at.sin_port = htons((uint16_t)(w->base ? w->base + i : 0)); ok = bind(w->tcp, (struct sockaddr *)&at, sizeof at) == 0 && listen(w->tcp, 8) == 0; }
  if (!ok || getsockname(w->tcp, (struct sockaddr *)&at, &n) != 0) return false;
  w->port = ntohs(at.sin_port);
  net_flags(w->tcp);
  if (!w->base) {
    w->udp = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (w->udp == NO_SOCK) return false;
    setsockopt(w->udp, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof on); /* duas janelas no mesmo computador ouvem a mesma difusão */
#if !defined(_WIN32) && defined(SO_REUSEPORT)
    setsockopt(w->udp, SOL_SOCKET, SO_REUSEPORT, (const char *)&on, sizeof on);
#endif
    setsockopt(w->udp, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof on);
    memset(&at, 0, sizeof at);
    at.sin_family = AF_INET; at.sin_port = htons(NET_PORT); at.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(w->udp, (struct sockaddr *)&at, sizeof at) != 0) return false;
    net_flags(w->udp);
  }
  w->poll_ms = w->open_ms = ms_now();
  w->claim_ms = w->open_ms + (w->base ? 300 : NET_LOOK_MS); /* ouve antes de escolher um lugar */
  return true;
}
static void net_part(NetPeer *p) { /* fechar com dados por ler apagaria a despedida no caminho */
  int64_t end = ms_now() + 50;
#ifdef _WIN32
  shutdown(p->s, SD_SEND);
#else
  shutdown(p->s, SHUT_WR);
#endif
  while (ms_now() < end) { int r = (int)recv(p->s, (char *)p->rx, NET_RX, 0); if (r == 0 || (r < 0 && !sock_later())) break; }
}
static void net_close(Air *a) {
  struct AirNet *w = a->net;
  if (!w) return;
  for (int i = 0; i < NET_PEERS; i++) if (w->peer[i].used) { NetPeer *p = &w->peer[i]; if (p->s != NO_SOCK) net_say(w, p, N_BYE, NULL, 0, NULL, 0); if (p->s != NO_SOCK) net_part(p); net_forget(w, p); }
  for (int i = 0; i < NET_CONNS; i++) if (w->conn[i].used) net_conn_end(&w->conn[i], true);
  if (w->tcp != NO_SOCK) sock_close(w->tcp);
  if (w->udp != NO_SOCK) sock_close(w->udp);
  free(w->copy); free(w->cells); free(w->after);
  free(w);
  free(a->shm);
  a->net = NULL; a->shm = NULL;
}

int air_trouble(const Air *a) {
  const struct AirNet *w = a ? a->net : NULL;
  if (!w) return AIR_FINE;
  for (int k = 0; k < AIR_SEATS; k++) if (w->at[k] >= 0 && w->peer[w->at[k]].s == NO_SOCK && w->peer[w->at[k]].lim_ms - ms_now() < NET_LOST_MS - 500) return AIR_DOWN; /* a queda de um instante não se conta */
  return w->odd_ms && ms_now() - w->odd_ms < 10000 && !air_count(a) ? AIR_ODD : AIR_FINE;
}

void air_debug(Air *a) {
  struct AirNet *w = a->net;
  if (!w) return;
  fprintf(stderr, "[air] lugar %d, sessao %08X, area %u%s%s%s%s, quedas %u, voltas %u\n", a->seat, a->session, w->area, w->owner ? " dono" : "", w->fresh ? " nova" : "", w->want ? " quer" : "", w->wait ? " pedida" : "", w->drops, w->backs);
  for (int i = 0; i < NET_PEERS; i++) {
    const NetPeer *p = &w->peer[i];
    if (p->used) fprintf(stderr, "[air]   aparelho %08X no lugar %d%s: %s, recebidas %u, mandadas %u, confirmadas %u, cerca %u, guardado %u, na fila %u, notícia há %lld ms, adiantado %lld ms (eu em %lld, ele em %lld), parado %d\n", (unsigned)p->id, p->seat.seat, p->seat.owner ? " (dono)" : "", p->s == NO_SOCK ? "caido" : "ligado", p->got, p->sent, p->kept, p->fence, p->keep_n, p->out_n, (long long)(ms_now() - p->rx_ms), (long long)(air_lead(a, p->seat.seat) / AIR_HZ_MS), (long long)((a->now - a->shift) / AIR_HZ_MS), (long long)(p->walk / AIR_HZ_MS), p->seat.paused);
  }
}
