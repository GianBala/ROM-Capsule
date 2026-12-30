/* nwm::UDS, a rede local do 3DS: anunciar uma rede, procurar as dos outros, entrar numa delas e trocar pacotes entre os membros (nós). O jogo entrega pacotes prontos ao sistema, então aqui
 * não há rádio: o anúncio fica no quadro de avisos da janela e os pacotes vão direto à janela do destinatário (air.h).
 * Comandos, estruturas e formatos da documentação pública e dos cabeçalhos da libctru (3ds/services/uds.h); o comportamento foi conferido com o do Azahar. Os dois lados são sempre este motor:
 * a lista de nós do anúncio, que o console cifra, vai aqui no mesmo lugar e tamanho, sem cifra. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "svcutil.h"
#include "cecd.h"
#include "depot.h"
#include "frd.h"
#include "boss.h"
#include "http.h"
#include "ir.h"
#include "soc.h"
#include "uds.h"

#define RES_OK 0u
/* código de resultado: nível, resumo, módulo (68 = UDS) e descrição */
#define UDS_ERR(level, sum, desc) ((uint32_t)(level) << 27 | (uint32_t)(sum) << 21 | 68u << 10 | (uint32_t)(desc))
#define ERR_NOT_INIT UDS_ERR(25, 10, 1016)
#define ERR_STATE UDS_ERR(25, 5, 490)
#define ERR_DENIED UDS_ERR(25, 5, 1002)      /* a operação não vale fora de uma rede */
#define ERR_ARG UDS_ERR(28, 8, 1002)
#define ERR_TOO_LARGE UDS_ERR(28, 8, 1001)
#define ERR_NOT_FOUND UDS_ERR(25, 8, 1018)
#define ERR_NO_MEMORY UDS_ERR(25, 3, 1011)
#define ERR_BUSY UDS_ERR(25, 3, 1008)        /* 0xC86113F0: a fila de envio está cheia, tente de novo */
#define ERR_TIMEOUT UDS_ERR(25, 9, 1022)

enum { NODES = 16, BINDS = 16, FRAME_MAX = 0x5C6, NODE_INFO = 0x28, NET_INFO = 0x108, APPDATA_MAX = 0xC8, QUEUE_MAX = 1 << 16 };
enum { ST_OFF = 3, ST_HOST = 6, ST_CONNECTING = 7, ST_CLIENT = 9, ST_SPECTATOR = 10 };
enum { WHY_NONE = 0, WHY_JOINED = 1, WHY_LOST = 4 };
enum { ATTR_NO_SPECTATORS = 1, ATTR_NO_CLIENTS = 2 };
#define TICKS_MS(ms) ((uint64_t)(ms) * (ARM11_HZ / 1000))
enum { SCAN_MS = 300, CONNECT_MS = 5000, LEAD_FRAMES = 3 };

/* mensagens entre as janelas */
enum { M_JOIN = 1, M_WELCOME, M_DENY, M_MEMBERS, M_LEAVE, M_EJECT, M_DATA };
typedef struct { uint32_t net; uint8_t kind, pad[3]; uint8_t node[NODE_INFO], pass[20]; } MsgJoin;
typedef struct { uint32_t net; uint16_t your_id, mask; uint8_t total, max, watchers, pad; int8_t seat[NODES]; uint8_t node[NODES][NODE_INFO]; } MsgMembers; /* a rede inteira, a cada mudança */
typedef struct { uint32_t net; uint16_t src, dst; uint8_t channel, pad[3]; } MsgData; /* seguido dos dados */
/* o quadro de avisos de quem hospeda */
typedef struct { uint32_t net; uint8_t info[NET_INFO]; uint8_t node[NODES][NODE_INFO]; } Beacon;
_Static_assert(sizeof(Beacon) <= AIR_BOARD_MAX, "o anúncio cabe no quadro");

typedef struct Pkt { struct Pkt *next; uint16_t src; uint16_t len; uint8_t data[FRAME_MAX]; } Pkt;
typedef struct { bool used; uint32_t id; uint8_t channel; uint16_t from; KObj *ev; Pkt *first, *last; uint32_t bytes; } Bind;

struct Uds {
  Air *air;
  bool ready;
  KObj *status_ev;
  uint8_t me[NODE_INFO], info[NET_INFO], pass[20];
  uint32_t net;                 /* o número da rede (0 = nenhuma), para mensagem velha não valer numa rede nova */
  int status, why;
  uint16_t my_id, mask, changed;
  uint8_t total, max;
  int8_t seat[NODES];           /* em que janela está cada nó; -1 = vago */
  uint32_t sess[AIR_SEATS];     /* quem ocupava a janela quando entrou na rede */
  uint8_t watchers;             /* as janelas que só assistem */
  uint8_t node[NODES][NODE_INFO];
  int host_seat;
  Bind bind[BINDS];
  bool with[AIR_SEATS]; /* as janelas da mesma rede: andam juntas (n3ds_net_wait) */
  /* a resposta que ainda vai ser dada: a thread dorme até lá */
  struct { int kind; Thread *t; uint64_t at; uint32_t cmd[IPC_WORDS]; uint8_t join; } wait[4];
  uint32_t lost;
  uint32_t my_sess;             /* o lugar que esta janela ocupava no último passo */
};
enum { W_NONE = 0, W_SCAN, W_CONNECT };

static uint32_t get32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t get16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }

static uint32_t rol(uint32_t v, int s) { return v << s | v >> (32 - s); }
void n3ds_sha1(const void *data, uint32_t n, uint8_t out[20]) { /* FIPS 180-4 */
  uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
  const uint8_t *d = data;
  uint32_t total = (n + 9 + 63) & ~63u;
  for (uint32_t o = 0; o < total; o += 64) {
    uint32_t w[80];
    for (uint32_t i = 0; i < 16; i++) {
      w[i] = 0;
      for (uint32_t k = 0; k < 4; k++) {
        uint32_t p = o + 4 * i + k;
        uint8_t b = p < n ? d[p] : p == n ? 0x80 : p >= total - 8 ? (uint8_t)((uint64_t)n * 8 >> (8 * (total - 1 - p))) : 0;
        w[i] = w[i] << 8 | b;
      }
    }
    for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = h[0], b = h[1], c = h[2], e = h[3], g = h[4];
    for (int i = 0; i < 80; i++) {
      uint32_t f = i < 20 ? ((b & c) | (~b & e)) + 0x5A827999u : i < 40 ? (b ^ c ^ e) + 0x6ED9EBA1u : i < 60 ? ((b & c) | (b & e) | (c & e)) + 0x8F1BBCDCu : (b ^ c ^ e) + 0xCA62C1D6u;
      uint32_t t = rol(a, 5) + f + g + w[i];
      g = e; e = c; c = rol(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += e; h[4] += g;
  }
  for (int i = 0; i < 20; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
}

uint64_t friend_code_of(uint32_t principal) { /* o código de amigo: o número da conta e, acima dele, 7 bits de conferência */
  uint8_t h[20];
  if (!principal) return 0;
  n3ds_sha1(&principal, 4, h);
  return (uint64_t)(h[0] >> 1) << 32 | principal;
}

void n3ds_set_identity(N3DS *n, const char *who) {
  N3dsIdent *d = &n->ident;
  memset(d, 0, sizeof *d);
  if (!who) return;
  uint8_t h[20];
  char s[200];
  snprintf(s, sizeof s, "ROM-Capsule 3DS %s", who);
  n3ds_sha1(s, (uint32_t)strlen(s), h);
  d->set = true;
  memcpy(d->console_id, h, 8);
  d->mac[0] = 0x40; d->mac[1] = 0xF4; d->mac[2] = 0x07; memcpy(d->mac + 3, h + 8, 3); /* 40:F4:07 é uma faixa da Nintendo */
  d->principal = (get32(h + 11) & 0x3FFFFFFF) | 0x40000000; /* longe dos números pequenos, que o servidor da Nintendo dava aos primeiros */
  d->friend_code = friend_code_of(d->principal);
  memcpy(&d->seed, h + 4, 8);
  const char *slash = strrchr(who, '/'); /* "jogo/perfil" (main.c) */
  d->profile = slash ? atoi(slash + 1) : 0;
}

/* ---------- a rede ---------- */
static void signal_ev(N3DS *n, KObj *e) { if (e) kobj_signal(n, e); }
static void set_attr(uint8_t *info, uint16_t set, uint16_t clear) {
  uint16_t a = (uint16_t)((info[0x16] << 8 | info[0x17]) | set);
  a = (uint16_t)(a & ~clear);
  info[0x16] = (uint8_t)(a >> 8); info[0x17] = (uint8_t)a;
}
static void bind_flush(Bind *b) { for (Pkt *p = b->first; p;) { Pkt *x = p->next; free(p); p = x; } b->first = b->last = NULL; b->bytes = 0; }
static void bind_drop(N3DS *n, Bind *b) {
  if (!b->used) return;
  signal_ev(n, b->ev); /* quem espera por dados acorda e vê que acabou */
  kobj_keep(&b->ev, NULL);
  bind_flush(b);
  b->used = false;
}
static void net_clear(Uds *u) {
  u->net = 0; u->mask = 0; u->total = 0; u->watchers = 0; u->host_seat = -1;
  memset(u->node, 0, sizeof u->node);
  memset(u->seat, -1, sizeof u->seat);
  memset(u->sess, 0, sizeof u->sess);
  memset(u->with, 0, sizeof u->with);
}
static void net_end(N3DS *n, int why) { /* saiu da rede, ou ela acabou */
  Uds *u = n->uds;
  if (u->status == ST_HOST) air_publish(u->air, AIR_BEACON, NULL, 0);
  net_clear(u);
  u->status = ST_OFF; u->why = why; u->changed = 0;
  signal_ev(n, u->status_ev);
  for (int i = 0; i < BINDS; i++) bind_drop(n, &u->bind[i]);
}

static void publish(N3DS *n) {
  Uds *u = n->uds;
  if (u->status != ST_HOST) return;
  Beacon b;
  memset(&b, 0, sizeof b);
  b.net = u->net;
  u->info[0x1C] = u->total;
  memcpy(b.info, u->info, NET_INFO);
  memcpy(b.node, u->node, sizeof b.node);
  air_publish(u->air, AIR_BEACON, &b, sizeof b);
}
static void members_msg(const Uds *u, MsgMembers *m, uint16_t your_id) {
  memset(m, 0, sizeof *m);
  m->net = u->net; m->your_id = your_id; m->mask = u->mask; m->total = u->total; m->max = u->max; m->watchers = u->watchers;
  memcpy(m->seat, u->seat, sizeof m->seat);
  memcpy(m->node, u->node, sizeof m->node);
}
static void tell_members(N3DS *n, int except) {
  Uds *u = n->uds;
  MsgMembers m;
  uint8_t done = 0;
  for (int i = 0; i < NODES; i++) {
    int s = u->seat[i];
    if (s < 0 || s == air_seat(u->air) || s == except) continue;
    members_msg(u, &m, (uint16_t)(i + 1));
    air_send(u->air, s, M_MEMBERS, &m, sizeof m);
    done |= (uint8_t)(1 << s);
  }
  members_msg(u, &m, 0);
  for (int s = 0; s < AIR_SEATS; s++) if ((u->watchers >> s & 1) && s != except && !(done >> s & 1)) air_send(u->air, s, M_MEMBERS, &m, sizeof m);
}
static void drop_seat(N3DS *n, int seat) { /* quem hospeda: a janela saiu */
  Uds *u = n->uds;
  bool any = false;
  u->watchers &= (uint8_t)~(1 << seat);
  for (int i = 1; i < NODES; i++) {
    if (u->seat[i] != seat) continue;
    u->seat[i] = -1; u->mask &= (uint16_t)~(1 << i); u->changed |= (uint16_t)(1 << i); u->total--;
    memset(u->node[i], 0, NODE_INFO);
    any = true;
  }
  u->sess[seat] = 0; u->with[seat] = false;
  if (!any) return;
  signal_ev(n, u->status_ev);
  publish(n);
  tell_members(n, -1);
}

static void finish(N3DS *n, int w, uint32_t res);

static void on_join(N3DS *n, int from, const MsgJoin *m) {
  Uds *u = n->uds;
  uint16_t attr = (uint16_t)(u->info[0x16] << 8 | u->info[0x17]);
  bool watch = m->kind == 2;
  if (u->status != ST_HOST || m->net != u->net || memcmp(m->pass, u->pass, sizeof u->pass) || (attr & (watch ? ATTR_NO_SPECTATORS : ATTR_NO_CLIENTS))) { air_send(u->air, from, M_DENY, &m->net, 4); return; }
  if (u->sess[from]) drop_seat(n, from); /* voltou sem ter avisado que saiu */
  int k = 0;
  if (!watch) {
    for (k = 1; k < u->max && k < NODES; k++) if (u->seat[k] < 0) break;
    if (k >= u->max || k >= NODES) { air_send(u->air, from, M_DENY, &m->net, 4); return; }
    memcpy(u->node[k], m->node, NODE_INFO);
    put16(u->node[k] + 0x20, (uint32_t)k + 1);
    u->seat[k] = (int8_t)from; u->mask |= (uint16_t)(1 << k); u->changed |= (uint16_t)(1 << k); u->total++;
  } else u->watchers |= (uint8_t)(1 << from);
  u->sess[from] = air_session(u->air, from);
  u->with[from] = true;
  MsgMembers w;
  members_msg(u, &w, watch ? 0 : (uint16_t)(k + 1));
  air_send(u->air, from, M_WELCOME, &w, sizeof w);
  tell_members(n, from);
  publish(n);
  signal_ev(n, u->status_ev);
}

static void on_members(N3DS *n, int from, const MsgMembers *m, bool welcome) {
  Uds *u = n->uds;
  if (from != u->host_seat || m->net != u->net) return;
  if (welcome ? u->status != ST_CONNECTING : u->status != ST_CLIENT && u->status != ST_SPECTATOR) return;
  if (m->total > NODES || m->max > NODES || m->your_id > NODES) return;
  u->changed |= u->mask ^ m->mask;
  u->mask = m->mask; u->total = m->total; u->max = m->max; u->watchers = m->watchers;
  memcpy(u->node, m->node, sizeof u->node);
  for (int i = 0; i < NODES; i++) u->seat[i] = (m->mask >> i & 1) && m->seat[i] >= 0 && m->seat[i] < AIR_SEATS ? m->seat[i] : -1;
  for (int s = 0; s < AIR_SEATS; s++) {
    bool in = u->watchers >> s & 1;
    for (int i = 0; i < NODES; i++) in |= u->seat[i] == s;
    u->with[s] = in && s != air_seat(u->air);
  }
  if (welcome) air_align(u->air, from); /* quem entra conta do mesmo ponto que o anfitrião */
  if (welcome) {
    u->my_id = m->your_id;
    int w = -1;
    for (int i = 0; i < 4; i++) if (u->wait[i].kind == W_CONNECT) w = i;
    u->status = w >= 0 && u->wait[w].join == 2 ? ST_SPECTATOR : ST_CLIENT;
    u->why = WHY_JOINED;
    if (w >= 0) finish(n, w, RES_OK);
  }
  signal_ev(n, u->status_ev);
}

static void on_data(N3DS *n, const MsgData *m, const uint8_t *data, uint32_t len) {
  Uds *u = n->uds;
  if (m->net != u->net || !u->net || len > FRAME_MAX || m->src == u->my_id) return;
  if (m->dst != 0xFFFF && m->dst != u->my_id) return;
  for (int i = 0; i < BINDS; i++) {
    Bind *b = &u->bind[i];
    if (!b->used || b->channel != m->channel || (b->from != 0xFFFF && b->from != m->src)) continue;
    Pkt *p = b->bytes + len > QUEUE_MAX ? NULL : malloc(sizeof *p); /* fila cheia: o pacote se perde, como no rádio */
    if (!p) { u->lost++; continue; }
    p->next = NULL; p->src = m->src; p->len = (uint16_t)len;
    memcpy(p->data, data, len);
    if (b->last) b->last->next = p; else b->first = p;
    b->last = p; b->bytes += len;
    signal_ev(n, b->ev);
  }
}

static void pump(N3DS *n) {
  Uds *u = n->uds;
  uint8_t buf[AIR_MSG_MAX];
  int from; uint32_t type, len;
  while (air_recv(u->air, &from, &type, buf, &len)) {
    switch (type) {
    case M_JOIN: if (len == sizeof(MsgJoin)) { MsgJoin m; memcpy(&m, buf, sizeof m); on_join(n, from, &m); } break;
    case M_WELCOME: case M_MEMBERS: if (len == sizeof(MsgMembers)) { MsgMembers m; memcpy(&m, buf, sizeof m); on_members(n, from, &m, type == M_WELCOME); } break;
    case M_DENY:
      if (len == 4 && u->status == ST_CONNECTING && from == u->host_seat && get32(buf) == u->net)
        for (int i = 0; i < 4; i++) if (u->wait[i].kind == W_CONNECT) finish(n, i, ERR_TIMEOUT);
      break;
    case M_LEAVE: if (len == 4 && u->status == ST_HOST && get32(buf) == u->net) drop_seat(n, from); break;
    case M_EJECT: if (len == 4 && (u->status == ST_CLIENT || u->status == ST_SPECTATOR) && from == u->host_seat && get32(buf) == u->net) net_end(n, WHY_LOST); break;
    case M_DATA: if (len >= sizeof(MsgData)) { MsgData m; memcpy(&m, buf, sizeof m); on_data(n, &m, buf + sizeof m, len - (uint32_t)sizeof m); } break;
    default: if (type >= DEP_MSG_FIRST) depot_message(n, from, type, buf, len); else if (type >= SOC_MSG_FIRST) soc_message(n, from, type, buf, len); else if (type >= CEC_MSG_FIRST) cecd_message(n, from, type, buf, len); else if (type >= IR_MSG_FIRST) ir_message(n, from, type, buf, len); break;
    }
  }
}

static void check_peers(N3DS *n) { /* janelas que fecharam sem se despedir */
  Uds *u = n->uds;
  if (u->status == ST_HOST) { for (int s = 0; s < AIR_SEATS; s++) if (u->sess[s] && air_session(u->air, s) != u->sess[s]) drop_seat(n, s); }
  else if ((u->status == ST_CLIENT || u->status == ST_SPECTATOR) && air_session(u->air, u->host_seat) != u->sess[u->host_seat]) net_end(n, WHY_LOST);
}

/* O lugar pode chegar depois de ligar (a quinta janela, a rede local que ainda procura os outros) e até mudar (dois grupos que se encontram): o que valia no anterior acabou. */
static void new_seat(N3DS *n) {
  Uds *u = n->uds;
  uint32_t s = air_my_session(u->air);
  if (s == u->my_sess) return;
  bool had = u->my_sess != 0;
  u->my_sess = s;
  if (had) {
    if (u->status == ST_HOST) { for (int k = 0; k < AIR_SEATS; k++) if (u->sess[k]) drop_seat(n, k); }
    else if (u->status == ST_CLIENT || u->status == ST_SPECTATOR) net_end(n, WHY_LOST);
  }
  if (s && u->status == ST_HOST) { u->host_seat = air_seat(u->air); u->seat[0] = (int8_t)u->host_seat; publish(n); }
}

static void leave(N3DS *n) {
  Uds *u = n->uds;
  if (u->status == ST_CLIENT || u->status == ST_SPECTATOR || u->status == ST_CONNECTING) air_send(u->air, u->host_seat, M_LEAVE, &u->net, 4);
  if (u->status == ST_HOST) for (int s = 0; s < AIR_SEATS; s++) if (u->sess[s]) air_send(u->air, s, M_EJECT, &u->net, 4);
}

/* ---------- respostas que esperam ---------- */
static uint32_t scan_write(N3DS *n, const uint32_t *cmd, bool on_connection);

static void finish(N3DS *n, int w, uint32_t res) {
  Uds *u = n->uds;
  uint32_t cmd[64] = {0};
  Thread *t = u->wait[w].t;
  int kind = u->wait[w].kind;
  uint32_t id = u->wait[w].cmd[0] >> 16;
  u->wait[w].kind = W_NONE;
  if (kind == W_SCAN) {
    bool oc = id == 0x22;
    scan_write(n, u->wait[w].cmd, oc);
    reply(cmd, id, 1, 2, RES_OK);
    cmd[2] = u->wait[w].cmd[oc ? 17 : 19]; cmd[3] = u->wait[w].cmd[oc ? 18 : 20];
  } else {
    if (res != RES_OK) { net_clear(u); u->status = ST_OFF; u->why = WHY_NONE; signal_ev(n, u->status_ev); }
    reply(cmd, id, 1, 0, res);
  }
  if (n->trace_services || n->trace_net) fprintf(stderr, "[uds] comando %04X respondido: %08X\n", id, res);
  if (!t->used || t->state != TS_SLEEP) return;
  sys_write(n, t->tls_va + 0x80, cmd, 16);
  kernel_wake(n, t);
}
static bool defer(N3DS *n, int kind, const uint32_t *cmd, uint32_t ms) {
  Uds *u = n->uds;
  for (int i = 0; i < 4; i++) {
    if (u->wait[i].kind) continue;
    u->wait[i].kind = kind; u->wait[i].t = n->running; u->wait[i].at = n->now + TICKS_MS(ms);
    memcpy(u->wait[i].cmd, cmd, sizeof u->wait[i].cmd);
    u->wait[i].join = kind == W_CONNECT ? (uint8_t)cmd[1] : 0;
    kernel_sleep(n, n->running); /* a resposta fica para finish() */
    return true;
  }
  return false;
}

void uds_tick(N3DS *n) {
  Uds *u = n->uds;
  if (!u) return;
  if (u->air) { air_poll(u->air, n->now); new_seat(n); pump(n); check_peers(n); ir_tick(n); cecd_tick(n); frd_tick(n); depot_tick(n); }
  soc_tick(n); /* depois de pump: quem espera um datagrama acorda no mesmo passo em que ele chega */
  for (int i = 0; i < 4; i++) if (u->wait[i].kind && n->now >= u->wait[i].at) finish(n, i, u->wait[i].kind == W_CONNECT ? ERR_TIMEOUT : RES_OK);
}

/* ---------- o anúncio, como o rádio o entregaria ---------- */
static uint32_t tag_nodes(uint8_t *o, uint8_t type, const uint8_t *d, uint32_t k) { o[0] = 0xDD; o[1] = (uint8_t)(4 + k); o[2] = 0x00; o[3] = 0x1F; o[4] = 0x32; o[5] = type; memcpy(o + 6, d, k); return 6 + k; }

static uint32_t beacon_frame(const Beacon *b, uint8_t *o) {
  static const uint8_t FIXED[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0x64, 0, 0x31, 0x04}; /* tempo de vida, intervalo (100 TU) e capacidades */
  uint32_t k = 0, app = b->info[0x3F] > APPDATA_MAX ? APPDATA_MAX : b->info[0x3F];
  memcpy(o, FIXED, 12); k = 12;
  o[k++] = 0; o[k++] = 8; memset(o + k, 0, 8); k += 8;                         /* SSID: 8 zeros */
  /* a rede e os dados do jogo */
  uint8_t *t = o + k;
  t[0] = 0xDD; t[1] = (uint8_t)(0x1F + 20 + 1 + app);
  memcpy(t + 2, b->info + 0x0C, 0x1F);
  memset(t + 2 + 0x1F, 0, 20);
  t[2 + 0x1F + 20] = (uint8_t)app;
  memcpy(t + 2 + 0x1F + 21, b->info + 0x40, app);
  uint8_t h[20];
  n3ds_sha1(t + 2, 0x1F + 21 + app, h);
  memcpy(t + 2 + 0x1F, h, 20);
  k += 2 + 0x1F + 21 + app;
  /* os nós: 16 bytes de conferência, a máscara e 0x1E bytes por nó, com os números na ordem da rede */
  uint8_t d[0x12 + NODES * 0x1E] = {0};
  uint32_t max = b->info[0x1D] > NODES ? NODES : b->info[0x1D], dn = 0x12 + max * 0x1E, mask = 0;
  for (uint32_t i = 0; i < max; i++) {
    const uint8_t *s = b->node[i];
    uint8_t *q = d + 0x12 + i * 0x1E;
    for (int j = 0; j < 8; j++) q[j] = s[7 - j];
    for (int j = 0; j < 10; j++) { q[8 + 2 * j] = s[8 + 2 * j + 1]; q[9 + 2 * j] = s[8 + 2 * j]; }
    q[0x1C] = s[0x21]; q[0x1D] = s[0x20];
    if (get16(s + 0x20)) mask |= 1u << i;
  }
  d[0x10] = (uint8_t)(mask >> 8); d[0x11] = (uint8_t)mask;
  uint32_t first = dn > 0xFA ? 0xFA : dn;
  k += tag_nodes(o + k, 0x18, d, first);
  if (dn > first) k += tag_nodes(o + k, 0x19, d + first, dn - first);
  return k;
}

/* RecvBeaconBroadcastData e ScanOnConnection: as redes deste jogo que estão no ar */
static void trace_net(const N3DS *n, const char *what, const uint8_t *f) { /* a rede e os dados que o jogo anuncia nela */
  if (!n->trace_services && !n->trace_net) return;
  fprintf(stderr, "[uds] %s %02X%02X de %u/%u atributos %02X%02X:", what, f[4], f[5], f[0x1C], f[0x1D], f[0x16], f[0x17]);
  for (int i = 0; i < f[0x3F] && i < APPDATA_MAX; i++) fprintf(stderr, "%s%02X", i % 4 ? "" : " ", f[0x40 + i]);
  fputc('\n', stderr);
}

static uint32_t scan_write(N3DS *n, const uint32_t *cmd, bool on_connection) {
  Uds *u = n->uds;
  uint32_t size = cmd[1], comm = cmd[15], id8 = cmd[16] & 0xFF, out = on_connection ? cmd[18] : cmd[20], at = 12, count = 0;
  uint8_t want[6];
  memcpy(want, (const uint8_t *)&cmd[4], 6);
  bool any = true;
  for (int i = 0; i < 6; i++) any &= want[i] == 0xFF;
  for (int s = 0; s < AIR_SEATS; s++) {
    union { Beacon b; uint8_t raw[AIR_BOARD_MAX]; } r;
    if (air_read(u->air, s, AIR_BEACON, r.raw) != sizeof(Beacon)) continue;
    const uint8_t *f = r.b.info;
    uint32_t his = (uint32_t)f[0x10] << 24 | (uint32_t)f[0x11] << 16 | (uint32_t)f[0x12] << 8 | f[0x13];
    if ((comm != 0xFFFFFFFFu && his != comm) || (id8 != 0xFF && f[0x14] != id8) || (!any && memcmp(f, want, 6))) continue; /* tudo em FF: qualquer rede */
    uint8_t o[0x1C + 1024] = {0};
    uint32_t k = 0x1C + beacon_frame(&r.b, o + 0x1C);
    put32(o, k); o[5] = f[6]; memcpy(o + 8, f, 6); put32(o + 0x14, k); put32(o + 0x18, 0x1C);
    if (at + k > size) break;
    sys_write(n, out + at, o, k);
    at += k; count++;
    trace_net(n, "achada", f);
  }
  uint32_t h[3] = {size, at, count};
  if (size >= 12) sys_write(n, out, h, 12);
  if (n->trace_services || n->trace_net) fprintf(stderr, "[uds] procura %08X/%u: %u rede(s)\n", comm, id8, count);
  return count;
}

/* ---------- os comandos ---------- */
static uint32_t do_host(N3DS *n, const uint32_t *cmd) {
  Uds *u = n->uds;
  uint8_t info[NET_INFO] = {0}, pass[0x100] = {0};
  uint32_t pn = cmd[1] > sizeof pass ? (uint32_t)sizeof pass : cmd[1];
  if (!sys_read(n, cmd[3], info, NET_INFO) || !sys_read(n, cmd[5], pass, pn)) return ERR_ARG;
  if (info[0x1D] < 1 || info[0x1D] > NODES || info[0x3F] > APPDATA_MAX) return ERR_ARG;
  if (u->status != ST_OFF) return ERR_STATE;
  net_clear(u);
  memcpy(u->info, info, NET_INFO);
  memcpy(u->info, n->ident.mac, 6);
  if (!u->info[6]) u->info[6] = 11;
  u->info[0x0C] = 0x00; u->info[0x0D] = 0x1F; u->info[0x0E] = 0x32; u->info[0x0F] = 0x15;
  n3ds_sha1(pass, pn, u->pass);
  uint64_t r = (n->now ^ (uint64_t)n->ident.console_id[0] << 32 ^ n->ident.console_id[1]) * 0x9E3779B97F4A7C15ull;
  u->net = (uint32_t)(r >> 32) | 1;
  if (!get32(u->info + 0x18)) put32(u->info + 0x18, u->net);
  u->max = info[0x1D]; u->total = 1; u->my_id = 1; u->mask = 1; u->changed = 1;
  u->status = ST_HOST; u->why = WHY_JOINED; u->host_seat = air_seat(u->air);
  put16(u->me + 0x20, 1);
  memcpy(u->node[0], u->me, NODE_INFO);
  u->seat[0] = (int8_t)u->host_seat;
  publish(n);
  signal_ev(n, u->status_ev);
  return RES_OK;
}

static bool do_connect(N3DS *n, uint32_t *cmd) { /* true: a resposta vem depois */
  Uds *u = n->uds;
  uint32_t id = cmd[0] >> 16, pn = cmd[2] > 0x100 ? 0x100 : cmd[2];
  uint8_t info[NET_INFO] = {0}, pass[0x100] = {0};
  if (!sys_read(n, cmd[4], info, NET_INFO) || !sys_read(n, cmd[6], pass, pn) || cmd[1] < 1 || cmd[1] > 2) { reply(cmd, id, 1, 0, ERR_ARG); return false; }
  if (u->status != ST_OFF) { reply(cmd, id, 1, 0, ERR_STATE); return false; }
  for (int s = 0; s < AIR_SEATS; s++) {
    union { Beacon b; uint8_t raw[AIR_BOARD_MAX]; } r;
    if (air_read(u->air, s, AIR_BEACON, r.raw) != sizeof(Beacon) || memcmp(r.b.info, info, 6) || memcmp(r.b.info + 0x10, info + 0x10, 5)) continue;
    MsgJoin m;
    memset(&m, 0, sizeof m);
    m.net = r.b.net; m.kind = (uint8_t)cmd[1];
    memcpy(m.node, u->me, NODE_INFO);
    n3ds_sha1(pass, pn, m.pass);
    net_clear(u);
    memcpy(u->info, r.b.info, NET_INFO);
    u->net = r.b.net; u->host_seat = s; u->sess[s] = air_session(u->air, s);
    if (!air_send(u->air, s, M_JOIN, &m, sizeof m)) { net_clear(u); break; }
    u->status = ST_CONNECTING; u->changed = 0;
    if (defer(n, W_CONNECT, cmd, CONNECT_MS)) return true;
    leave(n); net_clear(u); u->status = ST_OFF;
    break;
  }
  if (defer(n, W_CONNECT, cmd, SCAN_MS)) return true; /* a rede já não está no ar: o console também demora para desistir */
  reply(cmd, id, 1, 0, ERR_TIMEOUT);
  return false;
}

static uint32_t do_send(N3DS *n, const uint32_t *cmd) {
  Uds *u = n->uds;
  uint16_t dst = (uint16_t)cmd[2];
  uint32_t len = cmd[5];
  uint8_t buf[AIR_MSG_MAX];
  if (u->status != ST_HOST && u->status != ST_CLIENT) return ERR_DENIED;
  if (dst == 0 || dst == u->my_id) return ERR_NOT_FOUND;
  if (len > FRAME_MAX) return ERR_TOO_LARGE;
  if (dst != 0xFFFF && (dst > NODES || !(u->mask >> (dst - 1) & 1))) return ERR_NOT_FOUND;
  MsgData m = {u->net, u->my_id, dst, (uint8_t)cmd[3], {0}};
  memcpy(buf, &m, sizeof m);
  if (!sys_read(n, cmd[8], buf + sizeof m, len)) return ERR_ARG;
  uint8_t to = 0;
  for (int i = 0; i < NODES; i++) if (u->seat[i] >= 0 && (dst == 0xFFFF || dst == i + 1)) to |= (uint8_t)(1 << u->seat[i]);
  if (dst == 0xFFFF) to |= u->watchers;
  int me = air_seat(u->air);
  if (me >= 0) to &= (uint8_t)~(1 << me);
  uint32_t total = (uint32_t)sizeof m + len;
  for (int s = 0; s < AIR_SEATS; s++) if ((to >> s & 1) && air_present(u->air, s) && !(air_room(u->air, s, AIR_MSG_MAX) && air_room(u->air, s, total))) return ERR_BUSY;
  for (int s = 0; s < AIR_SEATS; s++) if (to >> s & 1) air_send(u->air, s, M_DATA, buf, total);
  return RES_OK;
}

/* No aparelho cada consulta passa por outro processo, e nesse tempo as threads de menor prioridade andam. Há jogo que consulta em laço até uma delas fechar a rede que acabou (a troca do X):
 * com a resposta instantânea a que fecha nunca rodava, e a tela parava. */
static void do_pull(N3DS *n, uint32_t *cmd);
static void pull_wait(N3DS *n, uint32_t *cmd) {
  do_pull(n, cmd);
  if (cmd[1] == RES_OK && cmd[2]) return;
  kernel_sleep(n, n->running);
  n->running->wake_at = n->now + TICKS_MS(1) / 10;
}
static void do_pull(N3DS *n, uint32_t *cmd) {
  Uds *u = n->uds;
  uint32_t id = cmd[0] >> 16, bind = cmd[1], max = cmd[3], cap = (cmd[2] > 0x172 ? 0x172 : cmd[2]) << 2, dst = cmd[65];
  if (u->status != ST_HOST && u->status != ST_CLIENT && u->status != ST_SPECTATOR) { reply(cmd, id, 1, 0, ERR_DENIED); return; }
  for (int i = 0; i < BINDS; i++) {
    Bind *b = &u->bind[i];
    if (!b->used || b->id != bind) continue;
    Pkt *p = b->first;
    uint32_t k = p ? p->len : 0, src = p ? p->src : 0;
    if (p && (k > max || k > cap)) { reply(cmd, id, 1, 0, ERR_TOO_LARGE); return; }
    if (p) {
      sys_write(n, dst, p->data, k);
      b->first = p->next; if (!b->first) b->last = NULL;
      b->bytes -= k;
      free(p);
    }
    reply(cmd, id, 3, 2, RES_OK);
    cmd[2] = k; cmd[3] = src; cmd[4] = cap << 14 | 2; cmd[5] = dst;
    return;
  }
  reply(cmd, id, 1, 0, ERR_DENIED);
}

static void do_decode(N3DS *n, uint32_t *cmd) { /* DecryptBeaconData: dos dois blocos de nós do anúncio para a lista de 16 nós */
  uint8_t info[NET_INFO] = {0}, d[600] = {0}, out[NODES * NODE_INFO] = {0};
  uint32_t a = cmd[3] >> 14, b = cmd[5] >> 14, dst = cmd[65];
  bool ok = sys_read(n, cmd[2], info, NET_INFO) && a >= 4 && a <= 0xFE && sys_read(n, cmd[4] + 4, d, a - 4);
  if (ok && b > 4 && b <= 0xFE + 4) ok = sys_read(n, cmd[6] + 4, d + a - 4, b - 4);
  if (!ok) { reply(cmd, 0x1F, 1, 0, ERR_ARG); return; }
  for (int i = 0; i < NODES && i < info[0x1D]; i++) {
    const uint8_t *q = d + 0x12 + i * 0x1E;
    uint8_t *o = out + i * NODE_INFO;
    for (int j = 0; j < 8; j++) o[j] = q[7 - j];
    for (int j = 0; j < 10; j++) { o[8 + 2 * j] = q[9 + 2 * j]; o[8 + 2 * j + 1] = q[8 + 2 * j]; }
    o[0x20] = q[0x1D]; o[0x21] = q[0x1C];
  }
  sys_write(n, dst, out, sizeof out);
  reply(cmd, 0x1F, 1, 2, RES_OK);
  cmd[2] = (uint32_t)sizeof out << 14 | 2; cmd[3] = dst;
}

void uds_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  Uds *u = n->uds;
  uint32_t id = cmd[0] >> 16;
  if (!u) { reply(cmd, id, 1, 0, ERR_NO_MEMORY); return; }
  if (u->air) { pump(n); check_peers(n); }
  if (!u->ready && id != 0x01 && id != 0x1B && id != 0x03) { reply(cmd, id, 1, 0, ERR_NOT_INIT); return; }
  switch (id) {
  case 0x0001: case 0x001B: { /* Initialize: 10 palavras com o nó deste console e a memória compartilhada (que aqui não é usada); devolve o evento de mudança de estado */
    if (u->ready) net_end(n, WHY_NONE);
    memcpy(u->me, &cmd[2], NODE_INFO);
    u->ready = true; u->status = ST_OFF; u->why = WHY_NONE; u->my_id = 0; u->changed = 0; u->max = 0;
    KObj *e = new_event(n, RESET_ONESHOT);
    if (!e) { reply(cmd, id, 1, 0, ERR_NO_MEMORY); return; }
    kobj_keep(&u->status_ev, e);
    reply(cmd, id, 1, 2, RES_OK);
    put_handle(n, cmd, 2, e);
    return;
  }
  case 0x0003: /* Shutdown */
    leave(n);
    if (u->ready) net_end(n, WHY_NONE);
    u->ready = false;
    kobj_keep(&u->status_ev, NULL);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x0005: { /* EjectClient(nó; 0xFFFF = todos) */
    uint16_t k = (uint16_t)cmd[1];
    uint32_t r = RES_OK;
    if (k == 1) r = ERR_ARG;
    else if (u->status != ST_HOST) r = UDS_ERR(28, 5, 1002);
    else for (int i = 1; i < NODES; i++) if (u->seat[i] >= 0 && (k == 0xFFFF || k == i + 1)) { int seat = u->seat[i]; air_send(u->air, seat, M_EJECT, &u->net, 4); drop_seat(n, seat); }
    reply(cmd, id, 1, 0, r);
    return;
  }
  case 0x0006: /* EjectSpectators */
    if (u->status == ST_HOST) { set_attr(u->info, ATTR_NO_SPECTATORS, 0); for (int k = 0; k < AIR_SEATS; k++) if (u->watchers >> k & 1) { air_send(u->air, k, M_EJECT, &u->net, 4); drop_seat(n, k); } publish(n); }
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x0007: /* UpdateNetworkAttribute(máscara, liga ou desliga): fecha ou abre a rede a quem quiser entrar */
    if (u->status == ST_HOST) { set_attr(u->info, cmd[2] & 1 ? (uint16_t)cmd[1] : 0, cmd[2] & 1 ? 0 : (uint16_t)cmd[1]); publish(n); }
    reply(cmd, id, 1, 0, u->status == ST_HOST ? RES_OK : ERR_STATE);
    return;
  case 0x0008: /* DestroyNetwork */
    if (u->status != ST_HOST) { reply(cmd, id, 1, 0, ERR_STATE); return; }
    leave(n);
    net_end(n, WHY_NONE);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x000A: /* DisconnectNetwork */
    if (u->status == ST_HOST) { reply(cmd, id, 1, 0, ERR_STATE); return; }
    leave(n);
    net_end(n, WHY_NONE);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x000B: { /* GetConnectionStatus */
    uint8_t b[0x30] = {0};
    put32(b, (uint32_t)u->status); put32(b + 4, (uint32_t)u->why); put16(b + 8, u->my_id); put16(b + 10, u->changed);
    for (int i = 0; i < NODES; i++) put16(b + 12 + 2 * i, u->mask >> i & 1 ? (uint32_t)i + 1 : 0);
    b[0x2C] = u->total; b[0x2D] = u->max; put16(b + 0x2E, u->mask);
    u->changed = 0;
    reply(cmd, id, 13, 0, RES_OK);
    memcpy(&cmd[2], b, sizeof b);
    return;
  }
  case 0x000D: { /* GetNodeInformation(nó) */
    uint16_t k = (uint16_t)cmd[1];
    if (k < 1 || k > NODES || !(u->mask >> (k - 1) & 1)) { reply(cmd, id, 1, 0, ERR_NOT_FOUND); return; }
    reply(cmd, id, 11, 0, RES_OK);
    memcpy(&cmd[2], u->node[k - 1], NODE_INFO);
    return;
  }
  case 0x000F: case 0x0022: /* RecvBeaconBroadcastData, ScanOnConnection */
    if (defer(n, W_SCAN, cmd, SCAN_MS)) return;
    reply(cmd, id, 1, 0, ERR_NO_MEMORY);
    return;
  case 0x0010: { /* SetApplicationData: os dados do jogo que vão no anúncio */
    uint8_t d[APPDATA_MAX] = {0};
    if (cmd[1] > APPDATA_MAX) { reply(cmd, id, 1, 0, ERR_TOO_LARGE); return; }
    if (!sys_read(n, cmd[3], d, cmd[1])) { reply(cmd, id, 1, 0, ERR_ARG); return; }
    u->info[0x3F] = (uint8_t)cmd[1];
    memcpy(u->info + 0x40, d, sizeof d);
    publish(n);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  case 0x0011: { /* GetApplicationData */
    union { Beacon b; uint8_t raw[AIR_BOARD_MAX]; } r;
    if ((u->status == ST_CLIENT || u->status == ST_SPECTATOR) && air_read(u->air, u->host_seat, AIR_BEACON, r.raw) == sizeof(Beacon) && r.b.net == u->net) memcpy(u->info + 0x3F, r.b.info + 0x3F, 1 + APPDATA_MAX); /* quem hospeda pode ter mudado */
    uint32_t k = u->info[0x3F] <= cmd[1] ? u->info[0x3F] : 0, dst = cmd[65];
    if (k) sys_write(n, dst, u->info + 0x40, k);
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = k; cmd[3] = k << 14 | 2; cmd[4] = dst;
    return;
  }
  case 0x0012: { /* Bind(número, tamanho da fila, canal, nó de origem): devolve o evento de chegada */
    if (!cmd[1] || !(cmd[3] & 0xFF)) { reply(cmd, id, 1, 0, ERR_ARG); return; }
    int k = 0;
    while (k < BINDS && u->bind[k].used) k++;
    KObj *e = k < BINDS ? new_event(n, RESET_ONESHOT) : NULL;
    if (!e) { reply(cmd, id, 1, 0, ERR_NO_MEMORY); return; }
    Bind *b = &u->bind[k];
    memset(b, 0, sizeof *b);
    b->used = true; b->id = cmd[1]; b->channel = (uint8_t)cmd[3]; b->from = (uint16_t)cmd[4];
    kobj_keep(&b->ev, e);
    reply(cmd, id, 1, 2, RES_OK);
    put_handle(n, cmd, 2, e);
    return;
  }
  case 0x0013: { /* Unbind */
    uint32_t b = cmd[1];
    for (int i = 0; i < BINDS; i++) if (u->bind[i].used && u->bind[i].id == b) bind_drop(n, &u->bind[i]);
    reply(cmd, id, 5, 0, RES_OK);
    cmd[2] = b; cmd[3] = cmd[4] = cmd[5] = 0;
    return;
  }
  case 0x0014: pull_wait(n, cmd); return;
  case 0x0015: reply(cmd, id, 1, 0, RES_OK); return;                               /* SetMaxSendDelay */
  case 0x0017: { uint32_t r = do_send(n, cmd); reply(cmd, id, 1, 0, r); return; }
  case 0x001A: reply(cmd, id, 2, 0, RES_OK); cmd[2] = u->status == ST_OFF ? 0 : u->info[6]; return; /* GetChannel */
  case 0x001D: { uint32_t r = do_host(n, cmd); reply(cmd, id, 1, 0, r); return; }
  case 0x001E: do_connect(n, cmd); return;
  case 0x001F: do_decode(n, cmd); return;
  case 0x0020: case 0x0021: reply(cmd, id, 1, 0, RES_OK); return;                  /* Flush, SetProbeResponseParam */
  default: svc_miss(n, s->name, id); reply(cmd, id, 1, 0, RES_OK); return;
  }
}

/* ---------- ligar, desligar e andar juntas ---------- */
bool uds_init(N3DS *n) {
  Uds *u = calloc(1, sizeof *u);
  if (!u) return false;
  net_clear(u);
  u->status = ST_OFF;
  n->uds = u;
  return true;
}
bool n3ds_net_open(N3DS *n, const char *gen, const char *tag, const char *name, int profile) {
  Uds *u = n->uds;
  if (!u || u->air) return u != NULL;
  u->air = air_open(gen, tag, name, profile);
  if (!u->air) return false;
  if (u->status == ST_HOST) { u->host_seat = air_seat(u->air); u->seat[0] = (int8_t)u->host_seat; publish(n); } /* já hospedava sozinha: agora aparece */
  return true;
}
void n3ds_net_close(N3DS *n) {
  Uds *u = n->uds;
  if (!u || !u->air) return;
  ir_close(n);
  leave(n);
  if (u->status == ST_HOST) { for (int s = 0; s < AIR_SEATS; s++) if (u->sess[s]) drop_seat(n, s); }
  else if (u->status == ST_CLIENT || u->status == ST_SPECTATOR) net_end(n, WHY_LOST);
  for (int i = 0; i < 4; i++) if (u->wait[i].kind == W_CONNECT) finish(n, i, ERR_TIMEOUT);
  air_close(u->air);
  u->air = NULL;
}
void uds_free(N3DS *n) {
  Uds *u = n->uds;
  if (!u) return;
  ir_close(n);
  ir_free(n);
  cecd_free(n);
  frd_free(n);
  soc_free(n);
  http_free(n);
  boss_free(n);
  depot_free(n);
  leave(n);
  air_close(u->air);
  for (int i = 0; i < BINDS; i++) { kobj_keep(&u->bind[i].ev, NULL); bind_flush(&u->bind[i]); }
  kobj_keep(&u->status_ev, NULL);
  free(u);
  n->uds = NULL;
}
Air *n3ds_air(N3DS *n) { return n->uds ? n->uds->air : NULL; }
int n3ds_net_peers(N3DS *n) {
  Uds *u = n->uds;
  int k = 0;
  if (u && u->air) for (int s = 0; s < AIR_SEATS; s++) k += u->with[s] || ir_with(n, s);
  return k;
}
/* Os jogos contam o tempo de espera pela resposta do outro em quadros próprios: se uma janela dispara (ou a outra para no menu), a conexão cai por demora. Por isso a adiantada espera. */
bool n3ds_net_wait(N3DS *n, bool paused_too) {
  Uds *u = n->uds;
  if (!u || !u->air) return false;
  for (int s = 0; s < AIR_SEATS; s++) {
    if (!(u->with[s] || ir_with(n, s)) || !air_present(u->air, s) || (!paused_too && air_paused(u->air, s))) continue;
    if (air_lead(u->air, s) > (int64_t)LEAD_FRAMES * FRAME_CYCLES) return true;
  }
  return false;
}
/* sem janela nada segura o tempo real, e vizinhos de fora da mesma rede (que só se veem pelos anúncios) se afastariam: esta espera os mantém a menos de meio segundo */
bool n3ds_net_near(N3DS *n, bool restart) {
  Uds *u = n->uds;
  if (!u || !u->air) return false;
  if (restart && !n3ds_net_peers(n)) /* dentro de uma rede o avanço já foi acertado */
    for (int s = 0; s < AIR_SEATS; s++) if (air_present(u->air, s) && !air_paused(u->air, s)) { air_align(u->air, s); break; }
  for (int s = 0; s < AIR_SEATS; s++) if (air_present(u->air, s) && !air_paused(u->air, s) && air_lead(u->air, s) > (int64_t)30 * FRAME_CYCLES) return true;
  return false;
}
void n3ds_net_idle(N3DS *n) { if (n->uds) air_idle(n->uds->air); }
void n3ds_net_paused(N3DS *n, bool paused) { if (n->uds) air_set_paused(n->uds->air, paused); }
