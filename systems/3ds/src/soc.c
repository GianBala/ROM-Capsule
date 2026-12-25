/* soc:U, os sockets do console. O jogo só usa UDP: fala com o servidor (que aqui é o de nex.c, no próprio processo) e, depois de apresentado, direto com o outro console, que aqui é
 * outra janela. Nada disto toca a rede do computador (NF-08).
 * Números e formato dos comandos: libctru (soc_*.c) e o Azahar, só como referência de comportamento. Endereços e portas ficam na ordem da rede dentro da memória do jogo. */
#include <stdio.h>
#include <string.h>

#include "nex.h"
#include "soc.h"
#include "svcutil.h"
#include "uds.h"

#define RES_OK 0u
#define TRACE(n) ((n)->trace_net || (n)->trace_services)
#define TICKS_MS(ms) ((uint64_t)(ms) * (ARM11_HZ / 1000))
enum { SOCKETS = 32, QUEUE = 48, WAITS = 8, PORT_FREE = 49152, ADDR_LEN = 8,
       E_AGAIN = -6, E_BADF = -8, E_INVAL = -28, E_ADDRINUSE = -3, E_NOTCONN = -56, E_NOENT = -44, E_MFILE = -33 };
enum { P_READ = 1, P_WRITE = 8, P_BAD = 0x80 };
enum { O_NONBLOCK_3DS = 4 };
enum { M_UDP = SOC_MSG_UDP };

typedef struct { uint32_t ip; uint16_t port, len; uint8_t d[SOC_DGRAM_MAX]; } Dgram;
typedef struct { bool used, connected, shut; uint32_t flags, peer_ip; uint16_t port, peer_port; Dgram *q; uint32_t head, count; } Sock;
typedef struct { Thread *t; uint32_t cmd[72]; uint64_t at; } Wait;
struct Soc { Sock s[SOCKETS]; Wait w[WAITS]; uint16_t next_port; };
typedef struct { uint32_t ip; uint16_t from, to; } UdpHead;

static struct Soc *get(N3DS *n) {
  if (!n->soc) { n->soc = calloc(1, sizeof *n->soc); if (n->soc) n->soc->next_port = PORT_FREE; }
  return n->soc;
}
uint32_t soc_my_ip(const N3DS *n) {
  Air *a = n3ds_air((N3DS *)n);
  int seat = a ? air_seat(a) : 0;
  return SOC_IP(10, 0, 1, (seat < 0 ? 0 : seat) + 1);
}

static Sock *sock(struct Soc *k, uint32_t fd) { return fd >= 1 && fd <= SOCKETS && k->s[fd - 1].used ? &k->s[fd - 1] : NULL; }
static bool taken(const struct Soc *k, uint16_t port) { for (int i = 0; i < SOCKETS; i++) if (k->s[i].used && k->s[i].port == port) return true; return false; }
static uint16_t free_port(struct Soc *k) {
  for (;;) { uint16_t p = k->next_port++; if (k->next_port < PORT_FREE) k->next_port = PORT_FREE; if (p >= PORT_FREE && !taken(k, p)) return p; }
}

/* sockaddr_in do 3DS: tamanho, família (2), porta e endereço na ordem da rede */
static void put_addr(uint8_t o[ADDR_LEN], uint32_t ip, uint16_t port) {
  o[0] = ADDR_LEN; o[1] = 2; o[2] = (uint8_t)(port >> 8); o[3] = (uint8_t)port;
  for (int i = 0; i < 4; i++) o[4 + i] = (uint8_t)(ip >> (24 - 8 * i));
}
static bool get_addr(N3DS *n, uint32_t va, uint32_t len, uint32_t *ip, uint16_t *port) {
  uint8_t b[ADDR_LEN];
  if (len < ADDR_LEN || !sys_read(n, va, b, ADDR_LEN) || b[1] != 2) return false;
  *port = (uint16_t)(b[2] << 8 | b[3]);
  *ip = SOC_IP(b[4], b[5], b[6], b[7]);
  return true;
}

/* ---------- datagramas ---------- */
bool soc_deliver(N3DS *n, uint16_t port, uint32_t ip, uint16_t from, const void *d, uint32_t len) {
  struct Soc *k = n->soc;
  if (!k || len > SOC_DGRAM_MAX) return false;
  for (int i = 0; i < SOCKETS; i++) {
    Sock *s = &k->s[i];
    if (!s->used || s->port != port || (s->connected && (s->peer_ip != ip || s->peer_port != from))) continue;
    if (!s->q) s->q = malloc(QUEUE * sizeof *s->q);
    if (!s->q || s->count == QUEUE) return true; /* fila cheia: o datagrama se perde, como no aparelho */
    Dgram *g = &s->q[(s->head + s->count++) % QUEUE];
    g->ip = ip; g->port = from; g->len = (uint16_t)len;
    memcpy(g->d, d, len);
    return true;
  }
  return false;
}

void soc_message(N3DS *n, int from, uint32_t type, const uint8_t *d, uint32_t len) {
  UdpHead h;
  if (type == SOC_MSG_NEX) { nexgame_message(n, from, d, len); return; }
  if (type != M_UDP || len < sizeof h) return;
  memcpy(&h, d, sizeof h);
  nexp2p_heard(n, from, h.from, h.to, d + sizeof h, len - (uint32_t)sizeof h);
  bool heard = soc_deliver(n, h.to, h.ip, h.from, d + sizeof h, len - (uint32_t)sizeof h);
  if (TRACE(n)) fprintf(stderr, "[soc] %u chegam %u bytes de %u.%u.%u.%u:%u em :%u%s\n", (unsigned)n->frames, len - (uint32_t)sizeof h, h.ip >> 24, h.ip >> 16 & 255, h.ip >> 8 & 255, h.ip & 255, h.from, h.to, heard ? "" : " (ninguém ouve)");
}

/* Os dois servidores que dizem ao jogo que tipo de rede ele tem. A mensagem são quatro palavras (big-endian): o tipo, a porta e o endereço de quem perguntou como o servidor os vê, e
 * um endereço próprio. O tipo diz de onde a resposta deve vir: de outro servidor (2), de outra porta (3 e 102) ou do mesmo lugar. Entre as janelas não há nada no caminho, então todas
 * chegam, e o jogo conclui que a rede é aberta. Formato: página "NAT Check Server" da documentação pública do NEX. */
enum { NAT_PORT = 10025, NAT_PORT_2 = 10125 };
#define NAT_IP SOC_IP(10, 0, 0, 2)
#define NAT_IP_2 SOC_IP(10, 0, 0, 3)
static void put_be(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (24 - 8 * i)); }
static void nat_check(N3DS *n, uint32_t ip, uint16_t port, uint16_t from, const uint8_t *d, uint32_t len) {
  uint8_t o[16];
  if (len < 16) return;
  uint32_t type = d[3], other_ip = ip == NAT_IP ? NAT_IP_2 : NAT_IP;
  uint16_t other_port = port == NAT_PORT ? NAT_PORT_2 : NAT_PORT;
  memcpy(o, d, 4); put_be(o + 4, from); put_be(o + 8, soc_my_ip(n)); put_be(o + 12, ip);
  soc_deliver(n, from, type == 2 ? other_ip : ip, type == 2 || type == 3 || type == 102 ? other_port : port, o, sizeof o);
}

static int32_t send_to(N3DS *n, Sock *s, uint32_t ip, uint16_t port, uint32_t va, uint32_t len) {
  uint8_t b[sizeof(UdpHead) + SOC_DGRAM_MAX];
  if (len > SOC_DGRAM_MAX || !sys_read(n, va, b + sizeof(UdpHead), len)) return E_INVAL;
  if (!s->port) s->port = free_port(n->soc);
  uint32_t me = soc_my_ip(n);
  if (TRACE(n)) {
    fprintf(stderr, "[soc] %u envia %u bytes de :%u para %u.%u.%u.%u:%u", (unsigned)n->frames, len, s->port, ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255, port);
    if (ip != SOC_SERVER_IP) for (uint32_t i = 0; i < len && i < 64; i++) fprintf(stderr, " %02X", b[sizeof(UdpHead) + i]);
    fputc('\n', stderr);
  }
  if (ip == NAT_IP || ip == NAT_IP_2) nat_check(n, ip, port, s->port, b + sizeof(UdpHead), len);
  else if ((ip & 0xFFFFFF00u) == (SOC_SERVER_IP & 0xFFFFFF00u)) nex_input(n, ip, port, s->port, b + sizeof(UdpHead), len);
  else if (ip == me) soc_deliver(n, port, me, s->port, b + sizeof(UdpHead), len);
  else if ((ip & 0xFFFFFF00u) == SOC_IP(10, 0, 1, 0) && (ip & 255) >= 1 && (ip & 255) <= AIR_SEATS && n3ds_air(n)) {
    UdpHead h = {me, s->port, port};
    memcpy(b, &h, sizeof h);
    nexp2p_send(n, (int)(ip & 255) - 1, s->port, port, b + sizeof h, len);
    air_send(n3ds_air(n), (int)(ip & 255) - 1, M_UDP, b, (uint32_t)sizeof h + len);
  }
  return (int32_t)len; /* UDP: quem envia não fica sabendo se chegou */
}

/* ---------- pedidos que esperam (recvfrom sem dados, poll) ---------- */
static uint32_t ready(struct Soc *k, uint32_t fd, uint32_t want) {
  Sock *s = sock(k, fd);
  return !s ? P_BAD : ((s->count || s->shut ? P_READ : 0) & want) | (want & P_WRITE);
}

/* devolve false se o pedido ainda não tem resposta; cmd é o do pedido e vira a resposta */
static bool answer(N3DS *n, uint32_t *cmd, bool last) {
  struct Soc *k = n->soc;
  uint32_t id = cmd[0] >> 16;
  if (id == 0x14) { /* Poll */
    uint32_t count = cmd[1], in = cmd[6], out = cmd[65], hits = 0, p[SOCKETS][3];
    if (count > SOCKETS || !sys_read(n, in, p, count * 12)) { reply(cmd, id, 2, 2, RES_OK); cmd[2] = (uint32_t)E_INVAL; cmd[3] = 2; cmd[4] = out; return true; }
    for (uint32_t i = 0; i < count; i++) { p[i][2] = ready(k, p[i][0], p[i][1]); hits += p[i][2] != 0; }
    if (!hits && !last) return false;
    sys_write(n, out, p, count * 12);
    reply(cmd, id, 2, 2, RES_OK); cmd[2] = hits; cmd[3] = count * 12 << 14 | 2; cmd[4] = out;
    return true;
  }
  /* RecvFrom (os dados no buffer estático 0, o endereço no 1) e recvfrom_other (os dados num buffer mapeado, o endereço no estático 0) */
  bool other = id == 7;
  Sock *s = sock(k, cmd[1]);
  uint32_t max = cmd[2], alen = cmd[4], data = other ? cmd[8] : cmd[65], addr = other ? cmd[65] : cmd[67], got = 0, desc = cmd[7];
  int32_t r = E_BADF;
  uint8_t a[ADDR_LEN] = {0};
  if (s) {
    if (!s->count) { if (s->shut) r = 0; else if (!last) return false; else r = E_AGAIN; }
    else {
      const Dgram *g = &s->q[s->head];
      got = g->len < max ? g->len : max;
      if (!sys_write(n, data, g->d, got)) got = 0;
      put_addr(a, g->ip, g->port);
      r = (int32_t)got;
      if (!(cmd[3] & 2)) { s->head = (s->head + 1) % QUEUE; s->count--; } /* MSG_PEEK deixa o datagrama na fila */
    }
  }
  if (alen > ADDR_LEN) alen = ADDR_LEN;
  if (addr && alen) sys_write(n, addr, a, alen);
  if (other) { reply(cmd, id, 2, 4, RES_OK); cmd[2] = (uint32_t)r; cmd[3] = alen << 14 | 2; cmd[4] = addr; cmd[5] = desc; cmd[6] = data; }
  else { reply(cmd, id, 3, 4, RES_OK); cmd[2] = (uint32_t)r; cmd[3] = got; cmd[4] = got << 14 | 2; cmd[5] = data; cmd[6] = alen << 14 | 1 << 10 | 2; cmd[7] = addr; }
  return true;
}

static void later(N3DS *n, uint32_t *cmd, uint64_t at) {
  struct Soc *k = n->soc;
  for (int i = 0; i < WAITS; i++) {
    Wait *w = &k->w[i];
    if (w->t) continue;
    w->t = n->running; w->at = at;
    memcpy(w->cmd, cmd, sizeof w->cmd);
    kernel_sleep(n, n->running);
    return;
  }
  answer(n, cmd, true); /* sem lugar para esperar: responde como se o prazo tivesse acabado */
}

void soc_tick(N3DS *n) {
  struct Soc *k = n->soc;
  nex_tick(n);
  if (!k) return;
  for (int i = 0; i < WAITS; i++) {
    Wait *w = &k->w[i];
    if (!w->t || !answer(n, w->cmd, n->now >= w->at)) continue;
    Thread *t = w->t;
    w->t = NULL;
    if (!t->used || t->state != TS_SLEEP) continue;
    sys_write(n, t->tls_va + 0x80, w->cmd, 32);
    kernel_wake(n, t);
  }
}

static void close_sock(Sock *s) { free(s->q); memset(s, 0, sizeof *s); }

void soc_free(N3DS *n) {
  nex_free(n);
  if (!n->soc) return;
  for (int i = 0; i < SOCKETS; i++) close_sock(&n->soc->s[i]);
  free(n->soc);
  n->soc = NULL;
}

static void word(uint32_t *cmd, uint32_t id, int32_t v) { reply(cmd, id, 2, 0, RES_OK); cmd[2] = (uint32_t)v; }

void soc_request(Cpu *c, KObj *o, uint32_t *cmd) {
  N3DS *n = c->sys;
  struct Soc *k = get(n);
  uint32_t id = cmd[0] >> 16, out = cmd[65], ip;
  uint16_t port;
  (void)o;
  if (!k) { reply(cmd, id, 1, 0, 0xD86007F3u); return; }
  Sock *s = sock(k, cmd[1]);
  switch (id) {
  case 0x02: { /* Socket(família, tipo, protocolo): só datagramas */
    int i = 0;
    while (i < SOCKETS && k->s[i].used) i++;
    if (i == SOCKETS || cmd[2] != 2) { word(cmd, id, i == SOCKETS ? E_MFILE : E_INVAL); return; }
    memset(&k->s[i], 0, sizeof k->s[i]);
    k->s[i].used = true;
    word(cmd, id, i + 1);
    return;
  }
  case 0x05: /* Bind */
    if (!s) { word(cmd, id, E_BADF); return; }
    if (!get_addr(n, cmd[6], cmd[2], &ip, &port)) { word(cmd, id, E_INVAL); return; }
    if (port && taken(k, port)) { word(cmd, id, E_ADDRINUSE); return; }
    s->port = port ? port : free_port(k);
    word(cmd, id, 0);
    return;
  case 0x06: /* Connect */
    if (!s) { word(cmd, id, E_BADF); return; }
    if (!get_addr(n, cmd[6], cmd[2], &s->peer_ip, &s->peer_port)) { word(cmd, id, E_INVAL); return; }
    s->connected = true;
    word(cmd, id, 0);
    return;
  case 0x07: case 0x08:
    if (!answer(n, cmd, s && ((s->flags & O_NONBLOCK_3DS) || (cmd[3] & 4)))) later(n, cmd, UINT64_MAX); /* 4: MSG_DONTWAIT */
    return;
  case 0x14: {
    int32_t ms = (int32_t)cmd[2];
    if (!answer(n, cmd, ms == 0)) later(n, cmd, ms < 0 ? UINT64_MAX : n->now + TICKS_MS((uint32_t)ms));
    return;
  }
  case 0x09: { /* SendToOther: os dados num buffer mapeado, o endereço num estático */
    uint32_t desc = cmd[9], va = cmd[10], len = cmd[2], alen = cmd[4], at = cmd[8];
    int32_t r = !s ? E_BADF : get_addr(n, at, alen, &ip, &port) ? send_to(n, s, ip, port, va, len) : s->connected ? send_to(n, s, s->peer_ip, s->peer_port, va, len) : E_NOTCONN;
    reply(cmd, id, 2, 2, RES_OK); cmd[2] = (uint32_t)r; cmd[3] = desc; cmd[4] = va;
    return;
  }
  case 0x0A: /* SendToSingle: os dois em estáticos */
    word(cmd, id, !s ? E_BADF : get_addr(n, cmd[10], cmd[4], &ip, &port) ? send_to(n, s, ip, port, cmd[8], cmd[2]) : s->connected ? send_to(n, s, s->peer_ip, s->peer_port, cmd[8], cmd[2]) : E_NOTCONN);
    return;
  case 0x0B: if (s) close_sock(s); word(cmd, id, s ? 0 : E_BADF); return;
  case 0x0C: if (s && cmd[2] != 1) s->shut = true; word(cmd, id, s ? 0 : E_BADF); return; /* Shutdown: quem estiver lendo é solto (é assim que o jogo termina a thread de leitura) */
  case 0x0D: { /* GetHostByName: os nomes conhecidos são os dos testes de rede; qualquer outro vira o servidor de nex.c */
    uint8_t h[0x1A88] = {0};
    char name[128] = {0};
    sys_read(n, cmd[4], name, cmd[1] < sizeof name ? cmd[1] : sizeof name - 1);
    uint32_t ip = strstr(name, "nncs1") ? NAT_IP : strstr(name, "nncs2") ? NAT_IP_2 : SOC_SERVER_IP;
    if (TRACE(n)) fprintf(stderr, "[soc] %u procura \"%s\"\n", (unsigned)n->frames, name);
    h[0] = 2; h[2] = 4; h[4] = 1;                                                     /* família, tamanho do endereço, quantos nomes e endereços */
    for (int i = 0; i < 4; i++) h[0x1908 + i] = (uint8_t)(ip >> (24 - 8 * i));
    if (out) sys_write(n, out, h, cmd[2] < sizeof h ? cmd[2] : sizeof h);
    reply(cmd, id, 2, 2, RES_OK); cmd[2] = 0; cmd[3] = (uint32_t)sizeof h << 14 | 2; cmd[4] = out;
    return;
  }
  case 0x0F: case 0x10: reply(cmd, id, 3, 2, RES_OK); cmd[2] = (uint32_t)E_NOENT; cmd[3] = 0; cmd[4] = 2; cmd[5] = out; return; /* GetAddrInfo, GetNameInfo */
  case 0x11: { /* GetSockOpt: tudo em zero (sem erro pendente) */
    uint32_t len = cmd[4] < 64 ? cmd[4] : 64;
    static const uint8_t none[64];
    if (out) sys_write(n, out, none, len);
    reply(cmd, id, 3, 2, RES_OK); cmd[2] = s ? 0 : (uint32_t)E_BADF; cmd[3] = len; cmd[4] = len << 14 | 2; cmd[5] = out;
    return;
  }
  case 0x12: word(cmd, id, s ? 0 : E_BADF); return; /* SetSockOpt */
  case 0x13: { /* Fcntl: só ler e trocar o "não esperar" */
    int32_t r = !s ? E_BADF : cmd[2] == 3 ? (int32_t)s->flags : 0;
    if (s && cmd[2] == 4) s->flags = cmd[3];
    word(cmd, id, r);
    return;
  }
  case 0x16: { uint32_t me = soc_my_ip(n); word(cmd, id, (int32_t)(me >> 24 | (me >> 8 & 0xFF00) | (me << 8 & 0xFF0000) | me << 24)); return; } /* GetHostId, na ordem da rede */
  case 0x17: case 0x18: { /* GetSockName, GetPeerName */
    uint8_t a[ADDR_LEN] = {0};
    if (s) put_addr(a, id == 0x17 ? soc_my_ip(n) : s->peer_ip, id == 0x17 ? s->port : s->peer_port);
    uint32_t len = cmd[2] < ADDR_LEN ? cmd[2] : ADDR_LEN;
    if (out) sys_write(n, out, a, len);
    reply(cmd, id, 2, 2, RES_OK); cmd[2] = s ? 0 : (uint32_t)E_BADF; cmd[3] = len << 14 | 2; cmd[4] = out;
    return;
  }
  case 0x1A: { /* GetNetworkOpt: endereço, máscara e difusão da interface (0x4003); o resto em zero */
    uint8_t b[256] = {0};
    uint32_t len = cmd[3] < sizeof b ? cmd[3] : (uint32_t)sizeof b;
    if (cmd[2] == 0x4003) {
      uint8_t a[ADDR_LEN];
      put_addr(a, soc_my_ip(n), 0); memcpy(b, a + 4, 4);
      memset(b + 4, 255, 2);
      memcpy(b + 8, a + 4, 2); memset(b + 10, 255, 2);
    }
    if (out) sys_write(n, out, b, len);
    reply(cmd, id, 3, 2, RES_OK); cmd[2] = 0; cmd[3] = len; cmd[4] = len << 14 | 2; cmd[5] = out;
    return;
  }
  case 0x1F: { /* GetResolverInfo */
    static const uint8_t none[0x158];
    uint32_t len = cmd[1] < sizeof none ? cmd[1] : (uint32_t)sizeof none;
    if (out) sys_write(n, out, none, len);
    reply(cmd, id, 2, 2, RES_OK); cmd[2] = 0; cmd[3] = len << 14 | 2; cmd[4] = out;
    return;
  }
  case 0x19: case 0x21: for (int i = 0; i < SOCKETS; i++) close_sock(&k->s[i]); reply(cmd, id, 1, 0, RES_OK); return; /* ShutdownSockets, CloseSockets */
  default: word(cmd, id, 0); return;
  }
}
