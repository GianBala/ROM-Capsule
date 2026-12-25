/* Infravermelho (ir:USER, o protocolo IrNOP). Os jogos usam a forma "compartilhada": entregam um bloco de memória e leem o estado e os pacotes direto dele. O formato do bloco e do pacote é o da
 * referência (Azahar, ir_user.cpp, que só tem o Circle Pad Pro do outro lado); o resto (conexão entre dois consoles, papéis, erros) foi conferido no código do X, que lê o bloco sem passar pelo
 * serviço: estado 1 = procurando, 2 = ligado, 4 = erro sem volta; papel e "procurando como" só valem nesses estados; sem pacote ele espera o código NO_DATA.
 * Do bloco: +0 último erro de recepção, +4 de envio, +8 estado, +9 procurando como, +A papel (1 = quem esperou, 2 = quem pediu), +B número desta máquina, +C da outra, +D número da ligação,
 * +E iniciado, +10 a fila de recepção (primeiro, próximo, quantos) e +20 os pacotes: uma tabela {deslocamento, tamanho} e os dados em volta. */
#include <stdio.h>
#include <string.h>

#include "ir.h"
#include "svcutil.h"
#include "uds.h"

#define RES_OK 0u
#define ERR_NOT_CONNECTED 0xC8A10C0Du
#define ERR_NOT_READY 0xC8A10C01u
#define ERR_NO_DATA 0xC8810FEFu
#define ERR_TOO_BIG 0xC8610C0Fu
#define TICKS_MS(ms) ((uint64_t)(ms) * (ARM11_HZ / 1000))

enum { M_ASK = IR_MSG_FIRST, M_ACCEPT, M_REFUSE, M_BYE, M_PACKET };
enum { ST_OFF = 0, ST_SEEKING = 1, ST_ON = 2 };
enum { ROLE_WAIT = 1, ROLE_ASK = 2 };
enum { MODE_AUTO = 1, MODE_WAIT, MODE_ASK, MODE_PAD }; /* MODE_PAD: procura o Circle Pad Pro, que não existe aqui */
enum { INFO = 0x10, RING = 0x20, PAYLOAD_MAX = 1024, QUEUE_MAX = 64, ASK_MS = 500 };

typedef struct Pkt { struct Pkt *next; uint32_t len; uint8_t data[]; } Pkt;
typedef struct { uint32_t link; uint8_t machine, pad[3]; } MsgLink;
struct Ir {
  KObj *shm, *conn_ev, *send_ev, *recv_ev;
  uint32_t ring_size, slots, send_size, send_slots; /* a fila de recepção e o limite do envio */
  uint32_t first, count;                            /* dos pacotes na fila */
  int status, mode;
  uint32_t link;                                    /* a ligação atual, ou a que foi pedida */
  int seat, asked;                                  /* o lugar da outra janela; a quem pedi (-1 = ninguém) */
  uint32_t sess;
  uint64_t asked_until;
  Pkt *head, *tail;                                 /* o que ainda não coube na fila do jogo */
  int waiting;
  uint32_t seed;
};
typedef struct Ir Ir;

static uint8_t *shm(N3DS *n) { Ir *r = n->ir; return !r->shm ? NULL : r->shm->shm_host ? r->shm->shm_host : n->fcram + r->shm->shm_off; }
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void signal_ev(N3DS *n, KObj *e) { if (e) kobj_signal(n, e); }

static void trace(const N3DS *n, const char *what, int seat, uint32_t v) {
  if (n->trace_services || n->trace_net) fprintf(stderr, "[ir] %u %s janela %d (%u)\n", (unsigned)n->frames, what, seat, (unsigned)v);
}

/* ---------- a fila de recepção no bloco do jogo ---------- */
static void ring_info(N3DS *n) {
  Ir *r = n->ir;
  uint8_t *m = shm(n);
  if (!m) return;
  put32(m + INFO, r->first); put32(m + INFO + 4, r->slots ? (r->first + r->count) % r->slots : 0); put32(m + INFO + 8, r->count); put32(m + INFO + 12, 0);
}
static bool ring_put(N3DS *n, const uint8_t *d, uint32_t len) {
  Ir *r = n->ir;
  uint8_t *m = shm(n);
  uint32_t cap = r->ring_size - 8 * r->slots, at = 0;
  if (!m || r->count == r->slots || len > cap) return false;
  if (r->count) { /* a tabela está na memória do jogo: os valores passam pelo limite antes de virar endereço */
    const uint8_t *a = m + RING + 8 * r->first, *z = m + RING + 8 * ((r->first + r->count - 1) % r->slots);
    uint32_t begin = get32(a) % cap;
    at = (get32(z) % cap + get32(z + 4) % (cap + 1)) % cap;
    if (len > (begin + cap - at) % cap) return false;
  }
  uint8_t *e = m + RING + 8 * ((r->first + r->count) % r->slots), *data = m + RING + 8 * r->slots;
  put32(e, at); put32(e + 4, len);
  for (uint32_t i = 0; i < len; i++) data[(at + i) % cap] = d[i];
  r->count++;
  ring_info(n);
  return true;
}
static void feed(N3DS *n) { /* entrega o que estava esperando lugar */
  Ir *r = n->ir;
  bool any = false;
  while (r->head && ring_put(n, r->head->data, r->head->len)) {
    Pkt *p = r->head;
    r->head = p->next; if (!r->head) r->tail = NULL;
    free(p); r->waiting--; any = true;
  }
  if (any) signal_ev(n, r->recv_ev);
}
static void drop_all(N3DS *n) {
  Ir *r = n->ir;
  while (r->head) { Pkt *p = r->head; r->head = p->next; free(p); }
  r->tail = NULL; r->waiting = 0; r->first = r->count = 0;
  ring_info(n);
}

static uint8_t crc8(const uint8_t *d, uint32_t n) {
  uint8_t c = 0;
  while (n--) { c ^= *d++; for (int i = 0; i < 8; i++) c = (uint8_t)(c << 1 ^ (c & 0x80 ? 7 : 0)); }
  return c;
}
static uint32_t frame(uint8_t *o, uint8_t link, const uint8_t *d, uint32_t len) { /* A5, número da ligação, tamanho (1 ou 2 bytes), dados, conferência */
  uint32_t k = 0;
  o[k++] = 0xA5; o[k++] = link;
  if (len < 0x40) o[k++] = (uint8_t)len;
  else { o[k++] = (uint8_t)(0x40 | len >> 8); o[k++] = (uint8_t)len; }
  memcpy(o + k, d, len); k += len;
  o[k] = crc8(o, k);
  return k + 1;
}

/* ---------- o estado ---------- */
static void show(N3DS *n, int status, int role, uint8_t other) {
  Ir *r = n->ir;
  uint8_t *m = shm(n);
  bool changed = r->status != status;
  r->status = status;
  if (m) { m[8] = (uint8_t)status; m[9] = status == ST_SEEKING ? (r->mode == MODE_WAIT ? 1 : 2) : 0; m[10] = (uint8_t)role; m[12] = other; m[13] = status == ST_ON ? (uint8_t)(r->link | 1) : 0; }
  if (changed) signal_ev(n, r->conn_ev);
}
static void publish(N3DS *n) { if (!n3ds_air(n)) return; uint8_t v = (uint8_t)n->ir->mode; air_publish(n3ds_air(n), AIR_IR, &v, n->ir->status == ST_SEEKING ? 1 : 0); }
static void link_msg(N3DS *n, int seat, uint32_t type, uint32_t link) {
  if (!n3ds_air(n)) return;
  uint8_t *m = shm(n);
  MsgLink l = {link, m ? m[11] : 0, {0}};
  air_send(n3ds_air(n), seat, type, &l, sizeof l);
}
static void linked(N3DS *n, int seat, uint32_t link, int role, uint8_t other) {
  Ir *r = n->ir;
  Air *a = n3ds_air(n);
  r->seat = seat; r->sess = air_session(a, seat); r->link = link; r->asked = -1;
  drop_all(n);
  if (role == ROLE_ASK) air_align(a, seat); /* daqui em diante as duas andam juntas */
  show(n, ST_ON, role, other);
  publish(n);
  trace(n, role == ROLE_ASK ? "ligado (pediu) à" : "ligado (esperou) à", seat, link);
}
static void unlink_(N3DS *n, bool tell) {
  Ir *r = n->ir;
  if (r->status == ST_ON && tell) link_msg(n, r->seat, M_BYE, r->link);
  if (r->status == ST_ON) trace(n, tell ? "desligou da" : "perdeu a", r->seat, r->link);
  r->seat = r->asked = -1; r->sess = 0; r->mode = 0;
  show(n, ST_OFF, 0, 0);
  publish(n);
}

void ir_message(N3DS *n, int from, uint32_t type, const uint8_t *d, uint32_t len) {
  Ir *r = n->ir;
  MsgLink l;
  if (len < sizeof l) return;
  memcpy(&l, d, sizeof l);
  if (type == M_ASK) {
    bool ok = r && r->status == ST_SEEKING && (r->mode == MODE_AUTO || r->mode == MODE_WAIT) && r->asked < 0;
    if (!r) { MsgLink no = {l.link, 0, {0}}; air_send(n3ds_air(n), from, M_REFUSE, &no, sizeof no); return; }
    link_msg(n, from, ok ? M_ACCEPT : M_REFUSE, l.link);
    if (ok) linked(n, from, l.link, ROLE_WAIT, l.machine);
    return;
  }
  if (!r) return;
  bool mine = r->status == ST_SEEKING && r->asked == from && r->link == l.link;
  switch (type) {
  case M_ACCEPT: if (mine) linked(n, from, l.link, ROLE_ASK, l.machine); else link_msg(n, from, M_BYE, l.link); break; /* a resposta que demorou demais */
  case M_REFUSE: if (mine) r->asked = -1; break;
  case M_BYE: if (r->status == ST_ON && r->seat == from && r->link == l.link) unlink_(n, false); break;
  case M_PACKET: {
    uint32_t k = len - (uint32_t)sizeof l;
    if (r->status != ST_ON || r->seat != from || r->link != l.link || k > PAYLOAD_MAX || r->waiting >= QUEUE_MAX || k + (k < 0x40 ? 4 : 5) > r->ring_size - 8 * r->slots) break; /* o que nunca caberia não pode entupir a fila */
    Pkt *p = malloc(sizeof *p + k + 5);
    if (!p) break;
    p->next = NULL;
    p->len = frame(p->data, (uint8_t)(l.link | 1), d + sizeof l, k);
    if (r->tail) r->tail->next = p; else r->head = p;
    r->tail = p; r->waiting++;
    feed(n);
    break;
  }
  default: break;
  }
}

/* Quem procura avisa no quadro; o de lugar menor pede ao primeiro que servir, e só um pedido por vez: quem está com um pedido na rua recusa os que chegam, e assim ninguém fica ligado a dois. */
void ir_tick(N3DS *n) {
  Ir *r = n->ir;
  Air *a = n3ds_air(n);
  if (!r || !a) return;
  if (r->status == ST_ON) { if (air_session(a, r->seat) != r->sess) unlink_(n, false); return; }
  if (r->status != ST_SEEKING) return;
  if (r->asked >= 0 && (n->now > r->asked_until || !air_present(a, r->asked))) r->asked = -1;
  if (r->asked >= 0 || r->mode == MODE_WAIT || r->mode == MODE_PAD) return;
  int me = air_seat(a);
  for (int s = 0; s < AIR_SEATS && me >= 0; s++) {
    uint8_t v[AIR_BOARD_MAX];
    if (s == me || air_read(a, s, AIR_IR, v) != 1) continue;
    if (v[0] == MODE_ASK || v[0] == MODE_PAD || (v[0] == MODE_AUTO && r->mode == MODE_AUTO && s < me)) continue;
    r->seed = r->seed * 1103515245u + 12345u;
    r->link = r->seed ^ (uint32_t)me << 24;
    r->asked = s; r->asked_until = n->now + TICKS_MS(ASK_MS);
    link_msg(n, s, M_ASK, r->link);
    return;
  }
}

bool ir_with(const N3DS *n, int seat) { return n->ir && n->ir->status == ST_ON && n->ir->seat == seat; }
void ir_close(N3DS *n) { if (n->ir && n->ir->status != ST_OFF) unlink_(n, true); }
void ir_free(N3DS *n) {
  Ir *r = n->ir;
  if (!r) return;
  drop_all(n);
  kobj_keep(&r->shm, NULL); kobj_keep(&r->conn_ev, NULL); kobj_keep(&r->send_ev, NULL); kobj_keep(&r->recv_ev, NULL);
  free(r);
  n->ir = NULL;
}

/* ---------- o serviço ---------- */
static Ir *ir_get(N3DS *n) {
  if (n->ir) return n->ir;
  Ir *r = calloc(1, sizeof *r);
  if (!r) return NULL;
  r->seat = r->asked = -1;
  r->seed = (uint32_t)n->ident.seed ^ (uint32_t)n->now;
  KObj **ev[] = {&r->conn_ev, &r->send_ev, &r->recv_ev};
  for (int i = 0; i < 3; i++) {
    KObj *e = new_event(n, RESET_ONESHOT);
    if (e) { e->patient = true; kobj_keep(ev[i], e); e->refs--; }
  }
  return n->ir = r;
}
static void give_event(N3DS *n, uint32_t *cmd, uint32_t id, KObj *e) {
  if (!e) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
  reply(cmd, id, 1, 2, RES_OK);
  cmd[2] = 0; cmd[3] = kobj_handle(n, e);
}
static void do_init(N3DS *n, Ir *r, uint32_t *cmd, uint32_t id) { /* InitializeIrNopShared(bloco, fila de recepção, pacotes, fila de envio, pacotes, velocidade, handle) */
  uint32_t size = cmd[1], ring = cmd[2], slots = cmd[3], ssize = cmd[4], sslots = cmd[5];
  KObj *m = kobj_get(n, cmd[8], KT_SHMEM);
  if (!m || size > m->shm_size || !slots || slots > 0x400 || ring <= 8 * slots || ring > size || RING + ring > size || !sslots || sslots > 0x400 || ssize <= 8 * sslots || ssize > size) { reply(cmd, id, 1, 0, 0xE0E10C02); return; }
  if (r->status != ST_OFF) unlink_(n, true);
  kobj_keep(&r->shm, m);
  r->ring_size = ring; r->slots = slots; r->send_size = ssize; r->send_slots = sslots;
  memset(shm(n), 0, RING + ring);
  shm(n)[14] = 1;
  drop_all(n);
  reply(cmd, id, 1, 0, RES_OK);
}
static void do_send(N3DS *n, Ir *r, uint32_t *cmd, uint32_t id) { /* SendIrNop(tamanho, dados), e a forma para pacotes grandes: só muda como os dados vêm */
  uint32_t len = cmd[1], src = cmd[3];
  uint8_t b[sizeof(MsgLink) + PAYLOAD_MAX];
  if (r->status != ST_ON) { reply(cmd, id, 1, 0, ERR_NOT_CONNECTED); return; }
  if (len > PAYLOAD_MAX || len + 5 > r->send_size - 8 * r->send_slots) { reply(cmd, id, 1, 0, ERR_TOO_BIG); return; }
  MsgLink l = {r->link, 0, {0}};
  memcpy(b, &l, sizeof l);
  if (len && !sys_read(n, src, b + sizeof l, len)) { reply(cmd, id, 1, 0, 0xE0E10C02); return; }
  air_send(n3ds_air(n), r->seat, M_PACKET, b, (uint32_t)sizeof l + len);
  if (n->trace_net) { fprintf(stderr, "[ir] %u envia %u:", (unsigned)n->frames, (unsigned)len); for (uint32_t i = 0; i < len && i < 16; i++) fprintf(stderr, " %02X", b[sizeof l + i]); fputc('\n', stderr); }
  signal_ev(n, r->send_ev);
  reply(cmd, id, 1, 0, RES_OK);
}
static void seek(N3DS *n, uint32_t *cmd, uint32_t id, int mode) {
  Ir *r = n->ir;
  if (!r->shm) { reply(cmd, id, 1, 0, ERR_NOT_READY); return; }
  reply(cmd, id, 1, 0, RES_OK);
  if (r->status == ST_ON || (r->status == ST_SEEKING && r->mode == mode)) return; /* os jogos repetem o comando a cada quadro: o pedido que está na rua continua valendo */
  r->mode = mode; r->asked = -1;
  show(n, ST_SEEKING, 0, 0);
  publish(n);
  trace(n, "procura, modo", mode, 0);
}

void ir_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  Ir *r = ir_get(n);
  if (!r) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
  uint8_t *m = shm(n);
  switch (id) {
  case 0x0002: /* FinalizeIrNop */
    if (r->status != ST_OFF) unlink_(n, true);
    drop_all(n);
    kobj_keep(&r->shm, NULL);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x0003: drop_all(n); reply(cmd, id, 1, 0, RES_OK); return;                              /* ClearReceiveBuffer */
  case 0x0004: reply(cmd, id, 1, 0, RES_OK); return;                                           /* ClearSendBuffer: o envio é na hora */
  case 0x0005: seek(n, cmd, id, MODE_WAIT); return;                                            /* WaitConnection */
  case 0x0006: seek(n, cmd, id, (cmd[1] & 0xFF) == 1 ? MODE_PAD : MODE_ASK); return;           /* RequireConnection(máquina); a 1 é o Circle Pad Pro */
  case 0x0007: case 0x0008: seek(n, cmd, id, MODE_AUTO); return;                               /* AutoConnection, AnyConnection: um dos dois acaba pedindo */
  case 0x0009: if (r->status != ST_OFF) unlink_(n, true); reply(cmd, id, 1, 0, RES_OK); return; /* Disconnect */
  case 0x000A: give_event(n, cmd, id, r->recv_ev); return;
  case 0x000B: give_event(n, cmd, id, r->send_ev); return;
  case 0x000C: give_event(n, cmd, id, r->conn_ev); return;
  case 0x000D: case 0x000E: do_send(n, r, cmd, id); return;
  case 0x0011: case 0x0012: /* GetLatestReceiveErrorResult / GetLatestSendErrorResult: aqui o meio não erra */
    reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;
  case 0x0013: reply(cmd, id, 2, 0, RES_OK); cmd[2] = (uint32_t)r->status; return;
  case 0x0014: reply(cmd, id, 2, 0, RES_OK); cmd[2] = m ? m[9] : 0; return;
  case 0x0015: /* GetReceiveSizeFreeAndUsed: bytes livres, pacotes livres, bytes usados, pacotes usados */
    reply(cmd, id, 5, 0, RES_OK);
    cmd[2] = r->count ? 0 : r->ring_size - 8 * r->slots; cmd[3] = r->slots - r->count; cmd[4] = r->count ? r->ring_size - 8 * r->slots : 0; cmd[5] = r->count;
    return;
  case 0x0016: /* GetSendSizeFreeAndUsed: o envio é na hora, então está sempre vazio */
    reply(cmd, id, 5, 0, RES_OK);
    cmd[2] = r->send_size - 8 * r->send_slots; cmd[3] = r->send_slots; cmd[4] = cmd[5] = 0;
    return;
  case 0x0017: reply(cmd, id, 2, 0, RES_OK); cmd[2] = m ? m[10] : 0; return;
  case 0x0018: do_init(n, r, cmd, id); return;
  case 0x0019: { /* ReleaseReceivedData(quantos): o jogo já copiou do bloco */
    uint32_t k = cmd[1];
    if (k > r->count) { reply(cmd, id, 1, 0, ERR_NO_DATA); return; }
    r->count -= k;
    if (r->slots) r->first = (r->first + k) % r->slots;
    ring_info(n);
    feed(n);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  case 0x001A: if (m) m[11] = (uint8_t)cmd[1]; reply(cmd, id, 1, 0, RES_OK); return;           /* SetOwnMachineId */
  default: svc_miss(n, s->name, id); reply(cmd, id, 1, 0, RES_OK); return;
  }
}
