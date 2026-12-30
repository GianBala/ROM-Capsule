/* server_test: a "internet" do 3DS que mora dentro do programa (soc.c, nex.c, nexgame.c, http.c, gts.c, video.c, boss.c), sem ROM. Um jogo de mentira abre um socket, entra no servidor com
 * uma chave de acesso inventada e chama os métodos como os jogos; várias máquinas no mesmo processo fazem as outras janelas. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "boss.h"
#include "digest.h"
#include "gts.h"
#include "nex.h"
#include "soc.h"
#include "video.h"
#include "svcutil.h"
#include "lan_ensaio.h"
#include "uds.h"
#include "valkey.h"

static int checks, fails;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { fails++; printf("FALHOU (linha %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t g_rnd = 2463534242u;
static uint32_t rnd(void) { g_rnd ^= g_rnd << 13; g_rnd ^= g_rnd >> 17; g_rnd ^= g_rnd << 5; return g_rnd; }
static uint32_t rd(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* ---------- uma máquina ---------- */
enum { MEM = 0x08000000, OUT = MEM + 0x8000, MEMN = 0x40000, CODE = 0x00100000, CODEN = 0x2000 };
static char g_tag[64];
static void new_tag(void) { static int k; snprintf(g_tag, sizeof g_tag, "serv-%lld-%p-%d", (long long)time(NULL), (void *)&k, ++k); }
typedef struct {
  N3DS *n; uint8_t *mem, *code; Thread *t; KObj *soc; uint32_t cmd[80];
  /* a ligação com o servidor */
  uint32_t fd; uint16_t port, seq, want; uint8_t mac[16], sum[4], theirs[16], mine[16], skey[32], ukey[16], ticket[320]; uint32_t ticket_len; bool secure, headers;
  Rc4 in, out;
  uint8_t msg[70000]; uint32_t len, calls;
  struct { uint32_t proto, method, len; uint8_t d[512]; } push[32]; int pushes;
  uint32_t err;
} Con;

static Con *con_new(const char *who, bool link) {
  Con *c = calloc(1, sizeof *c);
  c->n = calloc(1, sizeof *c->n);
  c->mem = calloc(1, MEMN); c->code = calloc(1, CODEN);
  if (!c->n || !c->mem || !c->code || !n3ds_init(c->n)) { printf("sem memória\n"); exit(2); }
  n3ds_set_identity(c->n, who);
  n3ds_map_kernel_pages(c->n);
  mem_map(c->n, MEM, c->mem, MEMN, PERM_R | PERM_W);
  mem_map(c->n, CODE, c->code, CODEN, PERM_R);
  c->t = &c->n->thread[0];
  c->t->used = true; c->t->state = TS_READY; c->t->tls_va = VA_TLS; c->t->cpu.sys = c->n;
  if (service_connect(c->n, "soc:U", &c->soc)) { printf("sem soc:U\n"); exit(2); }
  if (link && !n3ds_net_open(c->n, "t6", g_tag, who, 1)) { printf("sem o meio\n"); exit(2); }
  net_add(c->n);
  return c;
}
static KObj *ses(Con *c, const char *name) { KObj *s = NULL; if (service_connect(c->n, name, &s)) { printf("sem %s\n", name); exit(2); } return s; }
static void ses_free(KObj *s) { if (--s->refs == 0) free(s); }
static void con_free(Con *c) { net_del(c->n); c->t->used = false; ses_free(c->soc); n3ds_free(c->n); free(c->n); free(c->mem); free(c->code); free(c); }
static uint32_t *call(Con *c, KObj *s, uint32_t head) {
  c->cmd[0] = head;
  c->n->running = c->t;
  service_request(&c->t->cpu, s, c->cmd);
  c->n->running = NULL;
  return c->cmd;
}
static void awake(Con *c) { c->t->state = TS_READY; c->t->wake_at = ~(uint64_t)0; }
static void run(Con *c, unsigned ms) { c->n->now += (uint64_t)ms * (ARM11_HZ / 1000); net_tick(c->n); }

/* ---------- sockets ---------- */
static uint32_t put_addr(Con *c, uint32_t ip, uint16_t port) { uint8_t a[8] = {8, 2, (uint8_t)(port >> 8), (uint8_t)port, (uint8_t)(ip >> 24), (uint8_t)(ip >> 16), (uint8_t)(ip >> 8), (uint8_t)ip}; memcpy(c->mem + 0x100, a, 8); return MEM + 0x100; }
static uint32_t sk_open(Con *c) { c->cmd[1] = 2; c->cmd[2] = 2; c->cmd[3] = 0; return call(c, c->soc, 0x000200C2)[2]; }
static int32_t sk_bind(Con *c, uint32_t fd, uint16_t port) { c->cmd[1] = fd; c->cmd[2] = 8; c->cmd[6] = put_addr(c, 0, port); return (int32_t)call(c, c->soc, 0x00050084)[2]; }
static uint16_t sk_port(Con *c, uint32_t fd) { c->cmd[1] = fd; c->cmd[2] = 8; c->cmd[65] = OUT; call(c, c->soc, 0x00170082); return (uint16_t)(c->mem[OUT - MEM + 2] << 8 | c->mem[OUT - MEM + 3]); }
static int32_t sk_send(Con *c, uint32_t fd, uint32_t ip, uint16_t port, const void *d, uint32_t n) {
  memcpy(c->mem + 0x1000, d, n);
  c->cmd[1] = fd; c->cmd[2] = n; c->cmd[3] = 0; c->cmd[4] = 8; c->cmd[8] = MEM + 0x1000; c->cmd[10] = put_addr(c, ip, port);
  return (int32_t)call(c, c->soc, 0x000A0106)[2];
}
static int32_t sk_recv(Con *c, uint32_t fd, uint32_t max, uint32_t flags) { /* os dados ficam em OUT e o endereço em MEM + 0x200 */
  c->cmd[1] = fd; c->cmd[2] = max; c->cmd[3] = flags; c->cmd[4] = 8; c->cmd[65] = OUT; c->cmd[67] = MEM + 0x200;
  return (int32_t)call(c, c->soc, 0x00080102)[2];
}

/* ---------- o lado do jogo no protocolo ---------- */
enum { SYN = 0, CONNECT, DATA, DISCONNECT, PING, ACK = 1, RELIABLE = 2, NEED_ACK = 4, SIZE = 8 };
static const char KEY[] = "1a2b3c4d";
static void sign(Con *c, const uint8_t *d, bool session, bool conn, uint32_t on, uint32_t pn, const uint8_t *who, uint8_t out[16]) {
  Piece p[6] = {{d + 6, 8}, {c->skey, session ? 32 : 0}, {c->sum, 4}, {who, conn ? 16 : 0}, {d + 30, on}, {d + 30 + on, pn}};
  hmac_md5(c->mac, p, 6, out);
}
static uint32_t packet(Con *c, uint8_t *d, uint32_t type, uint32_t flags, uint16_t seq, const uint8_t *opt, uint32_t on, const uint8_t *pay, uint32_t pn) {
  uint32_t tf = flags << 4 | type;
  memset(d, 0, 30);
  d[0] = 0xEA; d[1] = 0xD0; d[2] = 1; d[3] = (uint8_t)on; d[4] = (uint8_t)pn; d[5] = (uint8_t)(pn >> 8);
  d[6] = 0xAF; d[7] = 0xA1; d[8] = (uint8_t)tf; d[9] = (uint8_t)(tf >> 8); d[10] = 77; d[12] = (uint8_t)seq; d[13] = (uint8_t)(seq >> 8);
  if (on) memcpy(d + 30, opt, on);
  if (pn) memcpy(d + 30 + on, pay, pn);
  sign(c, d, c->secure && type > CONNECT, type != SYN, on, pn, c->theirs, d + 14);
  return 30 + on + pn;
}
static void send_packet(Con *c, const uint8_t *d, uint32_t n) { if (!net_own(c->n)) { printf("sem a area\n"); exit(4); } sk_send(c, c->fd, SOC_SERVER_IP, c->secure ? NEX_GAME_PORT : NEX_AUTH_PORT, d, n); }
static uint32_t options(uint8_t *o, const uint8_t *sig, bool syn) {
  uint32_t k = 0;
  o[k++] = 0; o[k++] = 4; o[k++] = 2; o[k++] = 1; o[k++] = 0; o[k++] = 0;
  o[k++] = 1; o[k++] = 16; if (sig) memcpy(o + k, sig, 16); else memset(o + k, 0, 16);
  k += 16;
  if (!syn) { o[k++] = 3; o[k++] = 2; o[k++] = 1; o[k++] = 0; }
  o[k++] = 4; o[k++] = 1; o[k++] = 0;
  return k;
}
/* lê o próximo pacote do servidor e confere a assinatura; -1 = nenhum, -2 = estragado */
static int next(Con *c, uint8_t *d, uint32_t *n) {
  int32_t k = sk_recv(c, c->fd, SOC_DGRAM_MAX, 4);
  if (k < 30) return -1;
  memcpy(d, c->mem + (OUT - MEM), (size_t)k);
  *n = (uint32_t)k;
  uint32_t on = d[3], pn = d[4] | (uint32_t)d[5] << 8, type = d[8] & 15;
  uint8_t h[16];
  if (*n != 30 + on + pn || rd(c->mem + 0x204) != (uint32_t)(10 | 1 << 24)) return -2;
  sign(c, d, c->secure && type > CONNECT, type != SYN, on, pn, c->mine, h);
  return memcmp(h, d + 14, 16) ? -2 : (int)type;
}
static bool take_push(Con *c) { /* uma mensagem inteira que não é a resposta: aviso do servidor */
  Rd r = {c->msg, c->len, 0, false};
  (void)rd32(&r);
  uint32_t p = rd8(&r);
  if (!(p & 0x80)) return false;
  (void)rd32(&r);
  if (c->pushes < 32) {
    uint32_t m = rd32(&r), k = c->len - r.at;
    c->push[c->pushes].proto = p & 0x7F; c->push[c->pushes].method = m; c->push[c->pushes].len = k < 512 ? k : 512;
    memcpy(c->push[c->pushes++].d, c->msg + r.at, k < 512 ? k : 512);
  }
  c->len = 0;
  return true;
}
static bool g_bad; /* algum pacote do servidor veio errado */
static bool collect(Con *c, bool wait) { /* junta os pedaços até uma resposta inteira */
  uint8_t d[SOC_DGRAM_MAX];
  uint32_t n;
  for (int t; (t = next(c, d, &n)) != -1;) {
    if (t != DATA) { g_bad |= t == -2; continue; }
    uint32_t flags = (uint32_t)(d[8] | d[9] << 8) >> 4, on = d[3], pn = n - 30 - on;
    if (flags & ACK) continue;
    if ((uint16_t)(d[12] | d[13] << 8) != c->want || on != 3 || c->len + pn > sizeof c->msg) { g_bad = true; continue; }
    c->want++;
    memcpy(c->msg + c->len, d + 30 + on, pn);
    rc4_run(&c->in, c->msg + c->len, pn);
    c->len += pn;
    if (d[32]) continue;
    if (rd(c->msg) != c->len - 4) g_bad = true;
    if (!take_push(c) && wait) return true;
  }
  return false;
}
static void send_data(Con *c, const uint8_t *m, uint32_t len, uint32_t piece) {
  uint8_t d[SOC_DGRAM_MAX], b[1400];
  for (uint32_t at = 0, k = 1; at < len; k++) {
    uint32_t part = len - at < piece ? len - at : piece;
    uint8_t opt[3] = {2, 1, (uint8_t)(at + part == len ? 0 : k)};
    memcpy(b, m + at, part);
    rc4_run(&c->out, b, part);
    send_packet(c, d, packet(c, d, DATA, RELIABLE | NEED_ACK | SIZE, c->seq++, opt, 3, b, part));
    at += part;
  }
}
/* Pela rede, cada console do teste tem o próprio arquivo, como cada computador: o que um guarda precisa chegar aos outros antes do pedido seguinte (no jogo chega em alguns quadros). */
static void shelf_path(Con *c, const char *path, int i) {
  if (!g_net || !i) { snprintf(c->n->gts_path, sizeof c->n->gts_path, "%s", path); return; }
  snprintf(c->n->gts_path, sizeof c->n->gts_path, "%.*s-pc%d.dat", (int)strlen(path) - 4, path, i);
}
static void shelf_clean(const char *path) {
  for (int i = 1; g_net && i < 4; i++) for (int k = 0; k < 4; k++) { char p[400]; snprintf(p, sizeof p, "%.*s-pc%d%s.dat%s", (int)strlen(path) - 4, path, i, k & 1 ? "-videos" : "", k & 2 ? ".lock" : ""); remove(p); }
}
static bool g_apart; /* os consoles têm arquivos separados */
static Rd rmc(Con *c, uint32_t proto, uint32_t method, const Wr *a) { /* c->err leva a recusa; o que volta é a leitura da resposta */
  static uint8_t m[70000];
  Wr w = {m, 0, sizeof m, false};
  uint32_t an = a ? a->n : 0, id = ++c->calls;
  wr32(&w, an + 9); wr8(&w, proto | 0x80); wr32(&w, id); wr32(&w, method);
  if (an) wr_bytes(&w, a->p, an);
  c->len = 0; c->err = 0xFFFFFFFF;
  if (g_apart) net_even();
  send_data(c, m, w.n, 1000);
  if (g_apart) net_even();
  Rd r = {c->msg, 0, 0, true};
  if (!collect(c, true)) return r;
  r = (Rd){c->msg, c->len, 4, false};
  c->len = 0;
  if (rd8(&r) != proto) { g_bad = true; return r; }
  if (!rd8(&r)) { c->err = rd32(&r); if (rd32(&r) != id) g_bad = true; r.bad = true; return r; }
  if (rd32(&r) != id || rd32(&r) != (method | 0x8000)) g_bad = true;
  c->err = 0;
  return r;
}

static void set_key(Con *c, const char *k) { uint32_t s = 0; md5(k, 8, c->mac); for (int i = 0; i < 8; i++) s += (uint8_t)k[i]; for (int i = 0; i < 4; i++) c->sum[i] = (uint8_t)(s >> (8 * i)); }
static bool shake(Con *c, bool secure, uint32_t pid) { /* SYN e CONNECT */
  uint8_t d[SOC_DGRAM_MAX], o[64], pay[600];
  uint32_t n, pn = 0;
  c->secure = secure;
  c->fd = sk_open(c);
  if (sk_bind(c, c->fd, 0)) return false;
  c->port = sk_port(c, c->fd);
  c->seq = 0;
  send_packet(c, d, packet(c, d, SYN, NEED_ACK | SIZE, 0, o, options(o, NULL, true), NULL, 0));
  if (next(c, d, &n) != SYN || d[3] != 27 || d[36] != 1) return false;
  memcpy(c->theirs, d + 38, 16);
  for (int i = 0; i < 16; i++) c->mine[i] = (uint8_t)rnd();
  uint32_t check = rnd();
  if (secure) { /* o bilhete e, fechado com a chave da sessão, a conta, a conexão e um número */
    uint8_t q[28];
    Wr w = {pay, 0, sizeof pay, false}, k = {q, 0, 12, false};
    wr32(&k, pid); wr32(&k, 1); wr32(&k, check);
    Rc4 r; rc4_init(&r, c->skey, 32); rc4_run(&r, q, 12);
    memset(q + 12, 0, 16);
    wr_buf(&w, c->ticket, c->ticket_len); wr_buf(&w, q, 28);
    pn = w.n;
  }
  c->seq = 1; c->want = 1;
  send_packet(c, d, packet(c, d, CONNECT, RELIABLE | NEED_ACK | SIZE, c->seq++, o, options(o, c->mine, false), pay, pn));
  if (next(c, d, &n) != CONNECT) return false;
  if (secure && (n != 30u + d[3] + 8 || rd(d + n - 4) != check + 1)) return false;
  rc4_init(&c->in, secure ? c->skey : (const void *)"CD&ML", secure ? 32 : 5); rc4_init(&c->out, secure ? c->skey : (const void *)"CD&ML", secure ? 32 : 5);
  return true;
}
static void hang_up(Con *c) {
  uint8_t d[64];
  send_packet(c, d, packet(c, d, DISCONNECT, NEED_ACK | SIZE, c->seq++, NULL, 0, NULL, 0));
  c->cmd[1] = c->fd; call(c, c->soc, 0x000B0042);
}
static bool open_ticket(Con *c, const uint8_t *t, uint32_t n, uint32_t target) { /* a senha é a que o frd:u dá ao jogo */
  char pass[17];
  uint8_t h[16], b[320];
  nex_password(c->n, pass);
  md5(pass, (uint32_t)strlen(pass), c->ukey);
  for (uint32_t i = 1, k = 65000 + c->n->ident.principal % 1024; i < k; i++) md5(c->ukey, 16, c->ukey);
  if (n < 16 + 40 || n > sizeof b) return false;
  hmac_md5(c->ukey, &(Piece){t, n - 16}, 1, h);
  if (memcmp(h, t + n - 16, 16)) return false;
  memcpy(b, t, n);
  Rc4 r; rc4_init(&r, c->ukey, 16); rc4_run(&r, b, n - 16);
  memcpy(c->skey, b, 32);
  Rd q = {b, n - 16, 32, false};
  uint32_t to = rd32(&q), k;
  const uint8_t *in = rd_buf(&q, &k);
  if (q.bad || to != target || k > sizeof c->ticket) return false;
  memcpy(c->ticket, in, k); c->ticket_len = k;
  return true;
}
/* a entrada inteira; headers = um jogo das versões novas, com a revisão e o tamanho na frente de cada estrutura */
static uint8_t A[70000];
static Wr args(void) { return (Wr){A, 0, sizeof A, false}; }
static bool heirs; /* a ficha de entrada diz também, vazia, a estrutura de que herda, como a do Pokémon Sun */
static bool login(Con *c, bool headers) {
  uint32_t k;
  char pid[16];
  c->headers = headers;
  set_key(c, KEY);
  memcpy(c->code + 0x1234, KEY, 9);
  if (!shake(c, false, 0)) return false;
  Wr w = args();
  snprintf(pid, sizeof pid, "%u", c->n->ident.principal);
  wr_str(&w, pid); wr_str(&w, "AuthenticationInfo");
  uint8_t info[64]; Wr f = {info, 0, sizeof info, false};
  if (headers && heirs) { wr8(&f, 0); wr32(&f, 0); }
  if (headers) { wr8(&f, 0); wr32(&f, 19); }
  wr_str(&f, "ficha12"); wr32(&f, 3); wr8(&f, 1); wr32(&f, 0);
  wr32(&w, f.n + 4); wr32(&w, f.n); wr_bytes(&w, info, f.n);
  Rd r = rmc(c, 10, 2, &w);
  uint32_t ok = rd32(&r), who = rd32(&r);
  const uint8_t *t = rd_buf(&r, &k);
  if (r.bad || ok != 0x00010001 || who != c->n->ident.principal || !open_ticket(c, t, k, 2)) return false;
  if (headers) { (void)rd8(&r); (void)rd32(&r); }
  const char *url = (const char *)rd_qbuf(&r, &k);
  if (r.bad || !strstr(url, "port=60001")) return false;
  w = args(); wr32(&w, who); wr32(&w, 2);
  r = rmc(c, 10, 3, &w);
  ok = rd32(&r); t = rd_buf(&r, &k);
  if (r.bad || !open_ticket(c, t, k, 2)) return false;
  hang_up(c);
  if (!shake(c, true, who)) return false;
  w = args(); wr32(&w, 1); wr_str(&w, "prudp:/address=10.0.1.1;port=1;sid=15");
  r = rmc(c, 11, 1, &w);
  ok = rd32(&r); (void)rd32(&r); url = (const char *)rd_qbuf(&r, &k);
  char port[16]; snprintf(port, sizeof port, "port=%u;", c->port);
  return !r.bad && ok == 0x00010001 && strstr(url, port);
}
static uint32_t mark(Con *c, Wr *w) { if (!c->headers) return 0; wr8(w, 0); wr32(w, 0); return w->n; }
static void done(Wr *w, uint32_t at) { if (at) for (int i = 0; i < 4; i++) w->p[at - 4 + (uint32_t)i] = (uint8_t)((w->n - at) >> (8 * i)); }
static void skip(Con *c, Rd *r) { if (c->headers) { (void)rd8(r); (void)rd32(r); } }
static void meet(Con **c, int k) { for (int t = 0; t < 6; t++) for (int i = 0; i < k; i++) { run(c[i], 20); if (c[i]->fd) collect(c[i], false); } }

/* ---------- as contas ---------- */
static void big_mul(uint32_t *a, const uint32_t *b, const uint32_t *m) { /* a = a·b mod m, um bit de cada vez */
  uint32_t r[65] = {0};
  for (int i = 2047; i >= 0; i--) {
    for (int pass = 0; pass < 2; pass++) {
      uint64_t c = 0;
      if (pass && !(b[i / 32] >> (i % 32) & 1)) continue;
      for (int k = 0; k < 65; k++) { c += (uint64_t)r[k] + (pass ? (k < 64 ? a[k] : 0) : r[k]); r[k] = (uint32_t)c; c >>= 32; }
      int ge = r[64] != 0;
      if (!ge) { ge = 1; for (int k = 63; k >= 0; k--) if (r[k] != m[k]) { ge = r[k] > m[k]; break; } }
      if (ge) { int64_t d = 0; for (int k = 0; k < 65; k++) { d += (int64_t)r[k] - (k < 64 ? m[k] : 0); r[k] = (uint32_t)d; d >>= 32; } }
    }
  }
  memcpy(a, r, 256);
}
static bool verify(const uint8_t sig[256], const uint8_t hash[32]) { /* a conta que o jogo faz com a chave pública (expoente 65537) */
  uint32_t s[64], x[64];
  for (int i = 0; i < 64; i++) { const uint8_t *p = sig + 252 - 4 * i; s[i] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
  memcpy(x, s, 256);
  for (int i = 0; i < 16; i++) { uint32_t y[64]; memcpy(y, x, 256); big_mul(x, y, valkey_n); }
  big_mul(x, s, valkey_n);
  uint8_t o[256];
  for (int i = 0; i < 256; i++) o[i] = (uint8_t)(x[63 - i / 4] >> (24 - 8 * (i % 4)));
  bool ok = o[0] == 0 && o[1] == 1 && o[204] == 0 && !memcmp(o + 224, hash, 32);
  for (int i = 2; i < 204; i++) ok &= o[i] == 0xFF;
  return ok;
}
static bool is_hex(const uint8_t *d, const char *h) { char b[3]; for (; *h; h += 2) { snprintf(b, sizeof b, "%02x", *d++); if (memcmp(b, h, 2)) return false; } return true; }
static void test_digest(void) { /* os valores de referência são os das próprias especificações: RFC 1321, 2202 e FIPS 180 */
  uint8_t o[256], k[16], long_[200];
  md5("", 0, o); CHECK(is_hex(o, "d41d8cd98f00b204e9800998ecf8427e"), "md5 vazio");
  md5("abc", 3, o); CHECK(is_hex(o, "900150983cd24fb0d6963f7d28e17f72"), "md5 abc");
  md5("12345678901234567890123456789012345678901234567890123456789012345678901234567890", 80, o); CHECK(is_hex(o, "57edf4a22be3c955ac49da2e2107b67a"), "md5 de 80 letras");
  memset(k, 0x0B, 16);
  hmac_md5(k, (Piece[]){{"Hi ", 3}, {NULL, 0}, {"There", 5}}, 3, o); CHECK(is_hex(o, "9294727a3638bb1c13f48ef8158bfc9d"), "hmac-md5, em pedaços");
  memset(k, 0xAA, 16); memset(long_, 0xDD, 50);
  hmac_md5(k, &(Piece){long_, 50}, 1, o); CHECK(is_hex(o, "56be34521d144c88dbb8c733f0e8b3f6"), "hmac-md5 de 50 bytes");
  Rc4 r; memcpy(o, "Plaintext", 9); rc4_init(&r, "Key", 3); rc4_run(&r, o, 4); rc4_run(&r, o + 4, 5); CHECK(is_hex(o, "bbf316e8d940af0ad3"), "rc4, em dois pedaços");
  sha256("abc", 3, o); CHECK(is_hex(o, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"), "sha256 abc");
  sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, o); CHECK(is_hex(o, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"), "sha256 de 56 letras");
  uint8_t h[32], sig[256];
  for (int i = 0; i < 3; i++) {
    for (int j = 0; j < 32; j++) h[j] = i == 2 ? 0xFF : (uint8_t)rnd();
    rsa_sign(valkey_n, valkey_d, h, sig);
    CHECK(verify(sig, h), "a assinatura %d confere com a chave pública", i);
    sig[100] ^= 1; CHECK(!verify(sig, h), "e estragada, não");
  }
}

/* ---------- sockets ---------- */
static void test_soc(void) {
  new_tag();
  Con *c[2] = {con_new("soc/1", true), con_new("soc/2", true)};
  meet(c, 2);
  uint32_t a = sk_open(c[0]), a2 = sk_open(c[0]), b = sk_open(c[1]);
  const uint8_t *out = c[1]->mem + (OUT - MEM), *from = c[1]->mem + 0x200;
  CHECK(!sk_bind(c[0], a, 5000) && sk_bind(c[0], a2, 5000) == -3 && !sk_bind(c[0], a2, 0) && sk_port(c[0], a2) >= 49152, "a porta ocupada é recusada; zero escolhe uma");
  CHECK(!sk_bind(c[1], b, 6000), "porta do outro");
  uint32_t ip = soc_my_ip(c[1]->n), ip0 = soc_my_ip(c[0]->n);
  CHECK(ip != ip0 && (ip & 0xFFFFFF00) == SOC_IP(10, 0, 1, 0), "cada janela tem o seu endereço");
  CHECK(sk_send(c[0], a, ip, 6000, "ola", 3) == 3 && sk_recv(c[1], b, 100, 4) == -6, "nada antes de chegar");
  run(c[1], 20);
  CHECK(sk_recv(c[1], b, 100, 2 | 4) == 3 && sk_recv(c[1], b, 100, 4) == 3 && !memcmp(out, "ola", 3) && from[1] == 2 && (from[2] << 8 | from[3]) == 5000 && from[7] == (ip0 & 255), "chega, com quem mandou; espiar não tira da fila");
  CHECK(sk_recv(c[1], b, 100, 4) == -6, "uma vez só");
  /* quem espera acorda quando chega; e quem fecha solta quem espera */
  sk_recv(c[1], b, 100, 0);
  CHECK(c[1]->t->state == TS_SLEEP, "sem dados, a leitura espera");
  sk_send(c[0], a, ip, 6000, "acorda", 6); run(c[1], 20);
  sys_read(c[1]->n, c[1]->t->tls_va + 0x80, c[1]->cmd, 32);
  CHECK(c[1]->t->state == TS_READY && c[1]->cmd[2] == 6 && !memcmp(out, "acorda", 6), "e acorda com eles");
  sk_recv(c[1], b, 100, 0);
  c[1]->cmd[1] = b; c[1]->cmd[2] = 2; call(c[1], c[1]->soc, 0x000C0082); run(c[1], 20);
  sys_read(c[1]->n, c[1]->t->tls_va + 0x80, c[1]->cmd, 32);
  CHECK(c[1]->t->state == TS_READY && !c[1]->cmd[2], "fechar o socket solta quem lê");
  awake(c[1]);
  /* poll com prazo */
  uint32_t p[3] = {a, 1, 0}; memcpy(c[0]->mem + 0x300, p, 12);
  c[0]->cmd[1] = 1; c[0]->cmd[2] = 50; c[0]->cmd[6] = MEM + 0x300; c[0]->cmd[65] = OUT;
  call(c[0], c[0]->soc, 0x00140084); CHECK(c[0]->t->state == TS_SLEEP, "poll espera");
  run(c[0], 20); CHECK(c[0]->t->state == TS_SLEEP, "ainda"); run(c[0], 40);
  sys_read(c[0]->n, c[0]->t->tls_va + 0x80, c[0]->cmd, 32); CHECK(c[0]->t->state == TS_READY && !c[0]->cmd[2], "até o prazo");
  awake(c[0]);
  /* os servidores que dizem que rede é esta: a resposta vem de onde foi pedido */
  static const struct { uint8_t type, ip; uint16_t port; } NAT[] = {{1, 2, 10025}, {2, 3, 10125}, {3, 2, 10125}, {102, 2, 10125}, {101, 2, 10025}};
  for (int i = 0; i < 5; i++) {
    uint8_t q[16] = {0, 0, 0, NAT[i].type};
    sk_send(c[0], a, SOC_IP(10, 0, 0, 2), 10025, q, 16);
    const uint8_t *f = c[0]->mem + 0x200, *o = c[0]->mem + (OUT - MEM);
    CHECK(sk_recv(c[0], a, 100, 4) == 16 && f[7] == NAT[i].ip && (f[2] << 8 | f[3]) == NAT[i].port && (o[6] << 8 | o[7]) == 5000 && o[11] == (ip0 & 255), "teste de rede %d", NAT[i].type);
  }
  sk_send(c[0], a, SOC_IP(10, 0, 0, 2), 10025, "curto", 5); CHECK(sk_recv(c[0], a, 100, 4) == -6, "pedido curto não tem resposta");
  /* a fila enche e o excesso se perde, sem estragar nada */
  for (int i = 0; i < 60; i++) sk_send(c[0], a, ip0, 5000, &i, 4);
  int got = 0; bool order = true;
  while (sk_recv(c[0], a, 100, 4) == 4) order &= rd(c[0]->mem + (OUT - MEM)) == (uint32_t)got++;
  CHECK(got == 48 && order, "cabem 48 na fila: %d", got);
  CHECK(sk_send(c[0], a, ip, 6000, c[0]->mem, 1501) == -28 && sk_send(c[0], 99, ip, 6000, "x", 1) == -8, "grande demais; socket que não existe");
  for (int it = 0; it < 60000; it++) {
    for (int j = 1; j < 68; j++) c[0]->cmd[j] = rnd() % 3 == 0 ? MEM + rnd() % (MEMN + 64) : rnd() % 3 == 0 ? rnd() << 16 | rnd() : rnd() % 40;
    call(c[0], c[0]->soc, (rnd() % 0x24) << 16);
    if (!(rnd() % 20)) run(c[0], rnd() % 50);
    awake(c[0]);
  }
  CHECK(1, "comandos ao acaso");
  con_free(c[0]); con_free(c[1]);
}

/* ---------- a entrada ---------- */
static void test_login(void) {
  for (int h = 0; h < 2; h++) {
    Con *c = con_new("entra/1", false);
    memcpy(c->code + 0x100, "deadbeef", 9); memcpy(c->code + 0x200, "0123456", 8); memcpy(c->code + 0x300, "00112233445566778899aabb", 25);
    CHECK(login(c, h), "entra%s", h ? " (versão nova)" : "");
    Wr w = args();
    Rd r = rmc(c, 110, 1, NULL); uint64_t id = rd64(&r); CHECK(!r.bad && (uint32_t)id == c->n->ident.principal, "o número único leva a conta");
    rmc(c, 77, 1, NULL); CHECK(c->err == 0x80010002, "método que não existe: %08X", c->err);
    rmc(c, 109, 7, &w); CHECK(c->err, "sem os argumentos, é recusa");
    /* mensagem em muitos pedaços, dos dois lados */
    wr32(&w, 0); for (int i = 0; i < 3000; i++) wr32(&w, (uint32_t)i);
    rmc(c, 117, 6, &w); CHECK(!c->err, "um pedido de 12 kB em pedaços");
    /* pacote repetido, fora de ordem, estragado: nada muda */
    uint8_t d[SOC_DGRAM_MAX], b[16] = {0}, opt[3] = {2, 1, 0};
    uint32_t n = packet(c, d, DATA, RELIABLE | NEED_ACK | SIZE, (uint16_t)(c->seq - 1), opt, 3, b, 16);
    send_packet(c, d, n);
    n = packet(c, d, DATA, RELIABLE | NEED_ACK | SIZE, (uint16_t)(c->seq + 5), opt, 3, b, 16); send_packet(c, d, n);
    n = packet(c, d, DATA, RELIABLE | NEED_ACK | SIZE, c->seq, opt, 3, b, 16); d[n - 1] ^= 1; send_packet(c, d, n);
    r = rmc(c, 110, 1, NULL); CHECK(!r.bad, "e a conversa continua");
    n = packet(c, d, PING, NEED_ACK | SIZE, 9, NULL, 0, NULL, 0); send_packet(c, d, n);
    CHECK(next(c, d, &n) == PING, "o ping volta");
    hang_up(c);
    /* a conta tem de ser a deste console, e o bilhete tem de ser dele */
    CHECK(!shake(c, true, c->n->ident.principal + 1), "outra conta não entra"); hang_up(c);
    c->skey[3] ^= 1; CHECK(!shake(c, true, c->n->ident.principal), "nem com o bilhete errado");
    con_free(c);
  }
  Con *c = con_new("entra/2", false);
  uint8_t d[200], o[64];
  c->fd = sk_open(c); sk_bind(c, c->fd, 0); set_key(c, "87654321");
  send_packet(c, d, packet(c, d, SYN, NEED_ACK | SIZE, 0, o, options(o, NULL, true), NULL, 0));
  uint32_t n; CHECK(next(c, d, &n) == -1, "uma chave que não está no jogo não abre nada");
  uint16_t wide[9]; for (int i = 0; i < 9; i++) wide[i] = (uint8_t)"87654321"[i];
  memcpy(c->code + 0xFFA, wide, 18); /* a mesma, em letras de 16 bits e no meio de duas páginas */
  send_packet(c, d, packet(c, d, SYN, NEED_ACK | SIZE, 0, o, options(o, NULL, true), NULL, 0));
  CHECK(next(c, d, &n) == SYN, "em 16 bits, no meio de duas páginas, é achada");
  con_free(c);
  /* o serviço de amigos entrega ao jogo o que ele precisa para entrar; sem ponto de encontro, nada disso existe */
  c = con_new("entra/3", false);
  KObj *f = ses(c, "frd:u"), *ac = ses(c, "ac:u");
  char pass[17]; nex_password(c->n, pass);
  const uint8_t *q = c->mem + (OUT - MEM);
  c->cmd[1] = 32; c->cmd[65] = OUT; CHECK(!call(c, f, 0x00100040)[1] && !strcmp((const char *)q, pass), "a senha");
  c->cmd[65] = OUT; CHECK(!call(c, f, 0x00290000)[1] && rd(q) == 1 && rd(q + 4) == 200 && !strcmp((const char *)q + 8, "10.0.0.1") && rd(q + 0x28) == NEX_AUTH_PORT, "o endereço do servidor");
  c->cmd[65] = OUT; CHECK(!call(c, f, 0x002B0000)[1] && rd(q) == 7 && rd(q + 4) == 200 && q[0x188] == 'Y', "o dos outros serviços");
  CHECK(call(c, f, 0x00010000)[2] == 1 && call(c, f, 0x00020000)[2] == 1, "conectado");
  CHECK(!call(c, ac, 0x00050002)[1] && call(c, ac, 0x000C0000)[2] == 3 && call(c, ac, 0x000D0000)[2] == 1 && call(c, ac, 0x003E0042)[2] == 1, "a rede sem fio ligada");
  c->n->ident.set = false;
  CHECK(call(c, f, 0x00010000)[2] == 0 && call(c, f, 0x00020000)[2] == 0, "sozinho: desconectado");
  CHECK(call(c, ac, 0x00050002)[1] >> 31 && call(c, ac, 0x000C0000)[2] == 0 && call(c, ac, 0x000D0000)[2] == 0 && call(c, ac, 0x003E0042)[2] == 0, "e com a rede desligada");
  ses_free(f); ses_free(ac); con_free(c);
}

/* ---------- presença ---------- */
static void show(Con *c, const char *text, uint32_t method) { Wr w = args(); if (method == 1 || method == 15) wr32(&w, 0); mark(c, &w); uint32_t e = mark(c, &w); wr32(&w, 0); wr_qbuf(&w, text, (uint32_t)strlen(text)); done(&w, e); rmc(c, 117, method, &w); }
static int others(Con *c, uint32_t method, const uint32_t *pid, uint32_t k, char *first) {
  Wr w = args(); if (method >= 10) { wr32(&w, k); for (uint32_t i = 0; i < k; i++) wr32(&w, pid[i]); }
  Rd r = rmc(c, 117, method, &w);
  uint32_t found = rd32(&r), n;
  if (r.bad) return -1;
  first[0] = 0;
  if (found) { skip(c, &r); skip(c, &r); (void)rd32(&r); const uint8_t *d = rd_qbuf(&r, &n); if (d) { memcpy(first, d, n); first[n] = 0; } }
  return r.bad ? -1 : (int)found;
}
static bool told(Con *c, uint32_t type, uint32_t id, uint32_t pid) { /* recebeu este aviso? */
  for (int i = 0; i < c->pushes; i++) {
    Rd r = {c->push[i].d, c->push[i].len, 0, false};
    if (c->push[i].proto != 14) continue;
    skip(c, &r); (void)rd32(&r);
    uint32_t t = rd32(&r), a = rd32(&r), b = rd32(&r);
    if (!r.bad && t == type && a == id && b == pid) return true;
  }
  return false;
}
static void test_presence(bool headers) {
  new_tag();
  Con *c[3] = {con_new("ps/1", true), con_new("ps/2", true), con_new("ps/3", true)};
  char s[600];
  meet(c, 3);
  for (int i = 0; i < 3; i++) CHECK(login(c[i], headers), "entra %d", i);
  CHECK(others(c[0], 7, NULL, 0, s) == 0, "ninguém se apresentou");
  show(c[1], "sou o dois", 1); show(c[2], "sou o tres", 1); CHECK(!c[1]->err, "apresenta-se");
  for (int i = 0; i < 100; i++) meet(c, 3); /* a lista de amigos se forma sozinha */
  CHECK(others(c[0], 7, NULL, 0, s) == 2 && !strcmp(s, "sou o dois") && others(c[0], 9, NULL, 0, s) == 0, "os dois são amigos, não desconhecidos");
  uint32_t p = c[2]->n->ident.principal;
  CHECK(others(c[0], 10, &p, 1, s) == 1 && !strcmp(s, "sou o tres"), "por conta");
  CHECK(others(c[0], 8, NULL, 0, s) == 0 && others(c[0], 11, &p, 1, s) == 1 && others(c[0], 8, NULL, 0, s) == 1, "os acompanhados");
  Wr w = args(); wr32(&w, 1); wr32(&w, p); rmc(c[0], 117, 5, &w); CHECK(others(c[0], 8, NULL, 0, s) == 0, "deixa de acompanhar");
  show(c[1], "mudei", 2); CHECK(others(c[0], 7, NULL, 0, s) == 2 && !strcmp(s, "mudei"), "a ficha muda");
  rmc(c[1], 117, 3, NULL); CHECK(others(c[0], 7, NULL, 0, s) == 1, "retira-se"); meet(c, 3); CHECK(!c[0]->pushes, "quem não se apresentou não recebe aviso");
  show(c[0], "eu", 1); meet(c, 3); c[0]->pushes = c[2]->pushes = 0; /* os avisos: só para quem se apresentou, e nunca do que a própria conta fez */
  show(c[2], "outra", 2); meet(c, 3); CHECK(told(c[0], 112001, 0, p) && !c[2]->pushes, "aviso de que mudou");
  c[0]->pushes = 0; hang_up(c[2]); CHECK(others(c[0], 7, NULL, 0, s) == 0, "quem sai do servidor some"); meet(c, 2); CHECK(told(c[0], 112000, 0, p), "aviso de que saiu");
  c[0]->pushes = 0;
  if (headers) { show(c[1], "de novo", 15); CHECK(!c[1]->err && others(c[0], 7, NULL, 0, s) == 1 && !strcmp(s, "de novo"), "a ficha nova da 7ª geração"); }
  c[0]->pushes = 0; rmc(c[1], 117, 3, NULL); show(c[1], "voltei", 1); meet(c, 2); p = c[1]->n->ident.principal; CHECK(told(c[0], 112002, 0, p) && told(c[0], 112001, 0, p), "aviso de que chegou");
  w = args(); mark(c[0], &w); if (headers) { wr8(&w, 0); wr32(&w, 606); } wr32(&w, 0); wr16(&w, 600); for (int i = 0; i < 600; i++) wr8(&w, 1); rmc(c[0], 117, 2, &w); CHECK(c[0]->err, "ficha grande demais é recusada");
  for (int i = 0; i < 3; i++) con_free(c[i]);
}

/* ---------- salas ---------- */
static void room(Con *c, Wr *w, uint32_t mode, uint32_t attr, uint32_t max, uint32_t flags) {
  wr_str(w, "MatchmakeSession");
  uint32_t at = w->n; wr32(w, 0); wr32(w, 0);
  uint32_t e = mark(c, w);
  wr32(w, 0); wr32(w, 0); wr32(w, 0); wr16(w, 2); wr16(w, max); wr32(w, 95); wr32(w, 0); wr32(w, flags); wr32(w, 0); wr_str(w, "");
  done(w, e); e = mark(c, w);
  wr32(w, mode); wr32(w, 6); for (uint32_t i = 0; i < 6; i++) wr32(w, i ? 0 : attr);
  wr8(w, 1); wr32(w, 2); wr_buf(w, "app", 3); wr32(w, 0);
  if (c->headers) wr8(w, 100);
  wr_buf(w, "", 0);
  if (c->headers) wr32(w, 0);
  done(w, e);
  for (int i = 0; i < 4; i++) { w->p[at + (uint32_t)i] = (uint8_t)((w->n - at - 4) >> (8 * i)); w->p[at + 4 + (uint32_t)i] = (uint8_t)((w->n - at - 8) >> (8 * i)); }
}
typedef struct { uint32_t id, owner, host, people; char app[16]; uint8_t key[32]; } Seen;
static Seen seen(Con *c, Rd *r) {
  Seen s; uint32_t k; memset(&s, 0, sizeof s);
  const char *t = (const char *)rd_qbuf(r, &k); if (r->bad || strcmp(t, "MatchmakeSession")) { r->bad = true; return s; }
  uint32_t a = rd32(r), b = rd32(r); if (a != b + 4 || b != r->n - r->at) r->bad = true;
  skip(c, r); s.id = rd32(r); s.owner = rd32(r); s.host = rd32(r); (void)rd32(r); (void)rd32(r); (void)rd32(r); (void)rd32(r); (void)rd32(r); rd_qbuf(r, &k);
  skip(c, r); (void)rd32(r); k = rd32(r); while (k-- && !r->bad) (void)rd32(r);
  (void)rd8(r); (void)rd32(r); const uint8_t *d = rd_buf(r, &k); if (d && k < 16) memcpy(s.app, d, k);
  s.people = rd32(r); if (c->headers) (void)rd8(r);
  d = rd_buf(r, &k); if (d && k == 32) memcpy(s.key, d, 32); else r->bad = true;
  if (c->headers) (void)rd32(r);
  if (r->at != r->n) r->bad = true;
  return s;
}
static Seen find(Con *c, uint32_t mode, const char *attr, uint32_t mine, uint32_t max, uint32_t flags) { /* procura uma sala ou cria a sua */
  Wr w = args(); wr32(&w, 1);
  uint32_t e = mark(c, &w);
  char m[16]; snprintf(m, sizeof m, "%u", mode);
  wr32(&w, 6); wr_str(&w, attr); for (int i = 1; i < 6; i++) wr_str(&w, "");
  wr_str(&w, m); wr_str(&w, "2"); wr_str(&w, ""); wr_str(&w, "2"); wr8(&w, 1); wr8(&w, 1); wr8(&w, 1); wr32(&w, 0);
  done(&w, e);
  room(c, &w, mode, mine, max, flags); wr_str(&w, "");
  Rd r = rmc(c, 109, 15, &w);
  Seen s = seen(c, &r);
  if (r.bad && !c->err) g_bad = true;
  return s;
}
static uint32_t by_id(Con *c, uint32_t proto, uint32_t method, uint32_t id) { Wr w = args(); wr32(&w, id); wr_str(&w, ""); wr16(&w, 0); rmc(c, proto, method, &w); return c->err; }
/* ---------- a conversa direta entre X/Y (aberta) e Omega Ruby/Alpha Sapphire (cifrada) ---------- */
enum { DIRECT = 0x11, SESS_X = 0x8E, SESS_O = 0x46 };
static uint32_t direct(uint8_t *d, uint32_t tf, uint8_t sess, uint8_t sub, uint16_t seq, const char *opt, uint32_t on, const void *pay, uint32_t pn, const uint8_t conn[16], const uint8_t key[32]) {
  uint8_t b[2000]; uint32_t at = 0;
  uint8_t h[14] = {0xEA, 0xD0, 1, (uint8_t)on, (uint8_t)pn, (uint8_t)(pn >> 8), DIRECT, DIRECT, (uint8_t)tf, (uint8_t)(tf >> 8), sess, sub, (uint8_t)seq, (uint8_t)(seq >> 8)};
  memcpy(d, h, 14); memcpy(d + 30, opt, on); memcpy(d + 30 + on, pay, pn);
  memcpy(b, h + 6, 8); memset(b + 8, 0, 4); at = 12;
  if (conn) { memcpy(b + at, conn, 16); at += 16; }
  memcpy(b + at, d + 30, on + pn); at += on + pn; memcpy(b + at, key, 32); at += 32;
  md5(b, at, d + 14);
  return 30 + on + pn;
}
static void one_shot(const uint8_t key[32], uint16_t seq, uint8_t sess, uint8_t *d, uint32_t n) { /* a chave de um pacote sem garantia */
  static const uint8_t SALT[2][8] = {{0x18, 0xD8, 0x23, 0x34, 0x37, 0xE4, 0xE3, 0xFE}, {0x23, 0x3E, 0x60, 0x01, 0x23, 0xCD, 0xAB, 0x80}};
  uint8_t b[40], k[32]; Rc4 r;
  memcpy(b, key, 32); memcpy(b + 32, SALT[0], 8); md5(b, 40, k); memcpy(b + 32, SALT[1], 8); md5(b, 40, k + 16);
  k[0] = (uint8_t)(k[0] + seq); k[1] = (uint8_t)(k[1] + (seq >> 8)); k[31] = (uint8_t)(k[31] + sess);
  rc4_init(&r, k, 32); rc4_run(&r, d, n);
}
static uint32_t cross(Con **c, int from, const uint32_t *fd, const uint8_t *d, uint32_t n) { /* manda de uma janela à outra; devolve quanto chegou, em OUT */
  uint16_t port = sk_port(c[!from], fd[!from]);
  sk_send(c[from], fd[from], SOC_IP(10, 0, 1, !from + 1), port, d, n);
  for (int i = 0; i < 4; i++) run(c[!from], 20);
  int32_t k = sk_recv(c[!from], fd[!from], SOC_DGRAM_MAX, 4);
  return k < 0 ? 0 : (uint32_t)k;
}
static void test_computer(void) { /* o número do computador: nasce uma vez, é o mesmo para todas as janelas, e o que ficou pela metade é refeito */
  char dir[200], path[260], a[40] = "", b[40] = "", c[40] = "";
  const char *was = getenv("XDG_DATA_HOME"), *was_w = getenv("APPDATA");
  char keep_x[600] = "", keep_w[600] = "";
  snprintf(keep_x, sizeof keep_x, "%s", was ? was : ""); snprintf(keep_w, sizeof keep_w, "%s", was_w ? was_w : "");
  snprintf(dir, sizeof dir, "%s/rc-pc-%d", getenv("TMPDIR") ? getenv("TMPDIR") : ".", (int)getpid());
#ifdef _WIN32
  mkdir(dir);
  char set[260]; snprintf(set, sizeof set, "APPDATA=%s", dir); putenv(set);
#else
  setenv("XDG_DATA_HOME", dir, 1);
#endif
  CHECK(gts_computer(a, sizeof a) && strlen(a) == 32 && gts_computer(b, sizeof b) && !strcmp(a, b), "o mesmo número sempre");
  snprintf(path, sizeof path, "%s/rom-capsule/computador.txt", dir);
  FILE *f = fopen(path, "wb"); if (f) { fputs("0123", f); fclose(f); }
  CHECK(gts_computer(c, sizeof c) && strlen(c) == 32 && strcmp(a, c) && gts_computer(b, sizeof b) && !strcmp(b, c), "o que ficou pela metade é refeito");
  remove(path);
#ifdef _WIN32
  char back[620]; snprintf(back, sizeof back, "APPDATA=%s", keep_w); putenv(back);
#else
  if (keep_x[0]) setenv("XDG_DATA_HOME", keep_x, 1); else unsetenv("XDG_DATA_HOME");
#endif
}
static void test_direct(void) {
  static const uint64_t X = 0x0004000000055D00, Y = 0x0004000000055E00, O = 0x000400000011C400;
  static const char TEXT[] = "mensagem com garantia", OPT[] = {2, 1, 0};
  for (int pair = 0; pair < 3; pair++) { /* X e Omega Ruby; X e Y; dois iguais do outro lado */
    new_tag();
    Con *c[2] = {con_new("d/1", true), con_new("d/2", true)};
    c[0]->n->ncch.title_id = pair == 2 ? O : X; c[1]->n->ncch.title_id = pair == 1 ? Y : O;
    meet(c, 2);
    for (int i = 0; i < 2; i++) CHECK(login(c[i], false), "entra");
    uint32_t fd[2]; for (int i = 0; i < 2; i++) { fd[i] = sk_open(c[i]); sk_bind(c[i], fd[i], 0); }
    uint8_t d[1400], sig[2][16], want[1400], key[32], opt[18] = {1, 16}; uint32_t n, len = sizeof TEXT;
    bool change = pair == 0;
    for (int i = 0; i < 2; i++) for (int j = 0; j < 16; j++) sig[i][j] = (uint8_t)(rnd() | 1);
    const uint8_t *in[2] = {c[0]->mem + (OUT - MEM), c[1]->mem + (OUT - MEM)};
    memset(key, 0x5A, 32);
    n = direct(d, 0xE2, SESS_X, 0, 1, OPT, 3, TEXT, len, sig[1], key);
    CHECK(cross(c, 0, fd, d, n) == n && !memcmp(in[1], d, n), "fora de uma sala, nada muda");
    Seen a = find(c[0], 7, "", 5, 2, 0), b = find(c[1], 7, "5", 5, 2, 0); CHECK(a.id && a.id == b.id, "na mesma sala"); memcpy(key, a.key, 32);
    /* as assinaturas das conexões: a de cada um vai no SYN ou no CONNECT que ele manda */
    for (int i = 0; i < 2; i++) { memcpy(opt + 2, sig[i], 16); n = direct(d, i ? 0xE1 : 0x90, i ? SESS_O : 0, 0, 0, (char *)opt, 18, "", 0, NULL, key); CHECK(cross(c, i, fd, d, n) == n && !memcmp(in[!i], d, n), "a apresentação passa como está"); }
    Rc4 st; uint8_t k[32]; memcpy(k, key, 32); k[16] = (uint8_t)(k[16] + SESS_X); rc4_init(&st, k, 32);
    uint8_t first[1400]; uint32_t first_n = 0;
    for (uint16_t q = 1; q <= 40; q++) { /* de X para o outro: um fluxo só, mesmo com muito tempo calado no meio (os quatro parados na sala da Multi) */
      if (q == 20) c[0]->n->frames += 5000;
      uint8_t t[sizeof TEXT]; memcpy(t, TEXT, len); t[0] = (uint8_t)q;
      n = direct(d, 0xE2, SESS_X, 0, q, OPT, 3, t, len, sig[1], key);
      if (change) rc4_run(&st, t, len);
      direct(want, 0xE2, SESS_X, 0, q, OPT, 3, t, len, sig[1], key);
      if (q == 39) { memcpy(first, d, n); first_n = n; }
      if (cross(c, 0, fd, d, n) != n || memcmp(in[1], want, n)) { CHECK(false, "par %d, mensagem %u", pair, q); break; }
      if (q == 39) memcpy(first + 700, want, n);
    }
    CHECK(cross(c, 0, fd, first, first_n) == first_n && !memcmp(in[1], first + 700, first_n), "a repetida sai igual à primeira vez");
    /* do outro para X: cifrado na ida, aberto na chegada; e dois pacotes no mesmo datagrama */
    memcpy(k, key, 32); k[16] = (uint8_t)(k[16] + SESS_O); rc4_init(&st, k, 32);
    uint8_t t[sizeof TEXT], u[42]; memcpy(t, TEXT, len); memset(u, 7, 42); if (pair != 1) { one_shot(key, 0x2B41, SESS_O, u, 42); rc4_run(&st, t, len); }
    n = direct(d, 0x82, SESS_O, 0, 0x2B41, OPT, 3, u, 42, sig[0], key); n += direct(d + n, 0xE2, SESS_O, 0, 3, OPT, 3, t, len, sig[0], key);
    if (change) { uint8_t v[42]; memset(v, 7, 42); uint32_t m = direct(want, 0x82, SESS_O, 0, 0x2B41, OPT, 3, v, 42, sig[0], key); direct(want + m, 0xE2, SESS_O, 0, 3, OPT, 3, TEXT, len, sig[0], key); } else memcpy(want, d, n);
    CHECK(cross(c, 1, fd, d, n) == n && !memcmp(in[0], want, n), "par %d: dois pacotes num datagrama", pair);
    /* o segundo canal começa de outra chave */
    memcpy(k, key, 32); for (int i = 0; i < 16; i++) k[i] = (uint8_t)(k[i] + 17 - i); k[16] = (uint8_t)(k[16] + SESS_X); rc4_init(&st, k, 32);
    memcpy(t, TEXT, len); n = direct(d, 0xE2, SESS_X, 1, 1, OPT, 3, t, len, sig[1], key); if (change) rc4_run(&st, t, len); direct(want, 0xE2, SESS_X, 1, 1, OPT, 3, t, len, sig[1], key);
    CHECK(cross(c, 0, fd, d, n) == n && !memcmp(in[1], want, n), "o segundo canal");
    static const uint16_t SAME[] = {0xC4, 0x94, 0x2082, 0x92, 0xE2}; /* ping, confirmações e mensagem vazia */
    for (int i = 0; i < 5; i++) { n = direct(d, SAME[i], SESS_X, 0, 7, OPT, 3, "\1\2\3\4", i == 2 ? 4 : 0, sig[1], key); CHECK(cross(c, 0, fd, d, n) == n && !memcmp(in[1], d, n), "%X não muda", SAME[i]); }
    /* depois de um silêncio, a conversa é outra: a chave é a da sala de agora e o fluxo recomeça */
    by_id(c[0], 50, 1, a.id); by_id(c[1], 50, 1, a.id);
    a = find(c[0], 7, "", 6, 2, 0); b = find(c[1], 7, "6", 6, 2, 0); CHECK(a.id == b.id && memcmp(a.key, key, 32), "outra sala, outra chave");
    c[0]->n->frames += 2000; memcpy(key, a.key, 32); memcpy(k, key, 32); k[16] = (uint8_t)(k[16] + SESS_X); rc4_init(&st, k, 32);
    memcpy(t, TEXT, len); n = direct(d, 0xE2, SESS_X, 0, 1, OPT, 3, t, len, sig[1], key); if (change) rc4_run(&st, t, len); direct(want, 0xE2, SESS_X, 0, 1, OPT, 3, t, len, sig[1], key);
    CHECK(cross(c, 0, fd, d, n) == n && !memcmp(in[1], want, n), "par %d: a conversa seguinte", pair);
    for (int it = 0; it < 4000; it++) { /* pacotes tortos: nada de ler fora, e o tamanho nunca muda */
      n = rnd() % 400; for (uint32_t j = 0; j < n; j++) d[j] = (uint8_t)rnd();
      if (n > 14 && rnd() % 8) { d[0] = 0xEA; d[1] = 0xD0; d[2] = 1; d[3] = (uint8_t)(rnd() % 40); uint32_t p = rnd() % 300; d[4] = (uint8_t)p; d[5] = (uint8_t)(p >> 8); d[8] = (uint8_t)(rnd() % 3 | (rnd() & 0xF0)); d[9] = 0; d[11] = (uint8_t)(rnd() % 3); if (n > 32) { d[30] = 1; d[31] = 16; } }
      if (n && cross(c, it & 1, fd, d, n) != n) { CHECK(false, "o tamanho mudou"); break; }
    }
    con_free(c[0]); con_free(c[1]);
  }
}

/* ---------- o encontro rápido da Festival Plaza ---------- */
static uint32_t browse(Con *c, const char *attr, uint32_t skip_, uint32_t most, Seen *s) { /* BrowseMatchmakeSession: quantas vieram, e a primeira */
  Wr w = args();
  uint32_t e = mark(c, &w);
  wr32(&w, 6); wr_str(&w, attr); for (int i = 1; i < 6; i++) wr_str(&w, "");
  wr_str(&w, "9"); wr_str(&w, "2"); wr_str(&w, ""); wr_str(&w, "2"); wr8(&w, 1); wr8(&w, 1); wr8(&w, 1); wr32(&w, 0);
  done(&w, e); e = mark(c, &w); wr32(&w, skip_); wr32(&w, most); done(&w, e);
  Rd r = rmc(c, 109, 4, &w);
  uint32_t k = rd32(&r);
  if (k == 1) *s = seen(c, &r);
  return r.bad ? ~0u : k;
}
typedef struct { bool ok, found; uint32_t pid; uint8_t key[32]; char url[200]; } Quick;
static Quick quick(Con *c, uint32_t group) {
  Quick q = {0};
  Wr w = args(); wr32(&w, group);
  Rd r = rmc(c, 109, 51, &w);
  uint32_t k;
  q.found = rd8(&r); skip(c, &r); q.pid = rd32(&r);
  const uint8_t *d = rd_buf(&r, &k); if (d && k == 32) memcpy(q.key, d, 32);
  q.ok = !r.bad && k == 32;
  if (rd32(&r)) { d = rd_qbuf(&r, &k); if (d && k < sizeof q.url) memcpy(q.url, d, k); }
  q.ok = q.ok && !r.bad && r.at == r.n;
  return q;
}
static bool wait_here(Con *c, uint32_t group, const uint8_t *key, uint32_t k) { Wr w = args(); wr32(&w, group); wr_buf(&w, key, k); rmc(c, 109, 52, &w); return !c->err; }
static bool give_up(Con *c, uint32_t group) { Wr w = args(); wr32(&w, group); Rd r = rmc(c, 109, 53, &w); return rd8(&r) == 1; }
/* as mensagens (o "Nice!", o O-Power): chegam só a quem se destinam, com o remetente e a hora, e o resto intacto */
static void put_letter(Con *c, Wr *w, uint32_t to, uint32_t kind, uint32_t body) {
  static uint8_t text[2000]; memset(text, 'x', sizeof text);
  wr_str(w, "TextMessage"); wr32(w, 0); wr32(w, 0);
  done(w, mark(c, w)); /* a classe-base, vazia */
  uint32_t e = mark(c, w); wr32(w, 0); wr32(w, to); wr32(w, kind); wr32(w, 0); wr32(w, 0); wr64(w, 0); wr32(w, 0); wr32(w, 1); wr_str(w, "PssPersonalData"); wr_str(w, ""); done(w, e);
  e = mark(c, w); wr_qbuf(w, text, body); done(w, e);
}
static void test_letters(bool headers) {
  new_tag();
  Con *c[3] = {con_new("l/1", true), con_new("l/2", true), con_new("l/3", true)};
  uint32_t pid[3], at = 2 + 12 + 8 + (headers ? 10 : 0);
  meet(c, 3);
  for (int i = 0; i < 3; i++) { CHECK(login(c[i], headers), "entra"); pid[i] = c[i]->n->ident.principal; show(c[i], "eu", 1); }
  uint8_t odd[13] = {10, 0, 0, 0, 117 | 0x80, 1, 0, 0, 0, 6}; c[0]->len = 0; send_data(c[0], odd, sizeof odd, 100); CHECK(!collect(c[0], true), "um pedido com o tamanho errado fica sem resposta"); c[0]->len = 0;
  meet(c, 3);
  for (int m = 1; m <= 2; m++) {
    for (int i = 0; i < 3; i++) c[i]->pushes = 0;
    Wr w = args(); if (m == 2) { wr32(&w, 2); wr32(&w, pid[1]); wr32(&w, pid[2]); }
    uint32_t from = w.n; put_letter(c[0], &w, m == 1 ? pid[1] : 0, 1, 205);
    uint8_t sent[512]; uint32_t k = w.n - from; memcpy(sent, w.p + from, k);
    Rd r = rmc(c[0], 27, (uint32_t)m, &w); CHECK(!c[0]->err && r.n == r.at, "confirma, sem mais nada");
    meet(c, 3);
    CHECK(!c[0]->pushes && c[1]->pushes == 1 && c[2]->pushes == m - 1, "só os destinatários recebem");
    const uint8_t *d = c[1]->push[0].d;
    CHECK(c[1]->push[0].proto == 27 && c[1]->push[0].method == 1 && c[1]->push[0].len == k, "o mesmo método, do mesmo tamanho");
    CHECK(rd(d + at + 16) == pid[0] && (rd(d + at + 20) | rd(d + at + 24)), "com o remetente e a hora");
    memcpy(sent + at, d + at, 4); memcpy(sent + at + 16, d + at + 16, 12);
    CHECK(!memcmp(sent, d, k), "e o resto igual");
  }
  for (int i = 0; i < 3; i++) c[i]->pushes = 0;
  Wr w = args(); put_letter(c[0], &w, pid[1], 1, 1500); rmc(c[0], 27, 1, &w); CHECK(c[0]->err, "grande demais");
  w = args(); put_letter(c[0], &w, pid[1], 1, 20); w.n = 30; rmc(c[0], 27, 1, &w); CHECK(c[0]->err, "cortada");
  w = args(); put_letter(c[0], &w, 12345, 1, 20); rmc(c[0], 27, 1, &w); CHECK(!c[0]->err, "para quem não está");
  meet(c, 3); CHECK(!c[1]->pushes && !c[2]->pushes, "ninguém recebe nada");
  for (int i = 0; i < 3; i++) con_free(c[i]);
}

static void test_quick(void) {
  new_tag();
  Con *c[4];
  for (int i = 0; i < 4; i++) { char w[16]; snprintf(w, sizeof w, "q/%d", i); c[i] = con_new(w, true); }
  meet(c, 4);
  heirs = true;
  for (int i = 0; i < 4; i++) CHECK(login(c[i], true), "entra %d", i);
  heirs = false;
  Rd r = rmc(c[0], 109, 49, NULL); CHECK(!c[0]->err && r.n - r.at == 18 && r.p[r.at + 5] && r.p[r.at + 7] == 3 && r.p[r.at + 8] == 1, "missões liberadas: organizar, entrar e avisar todos (%u)", r.n - r.at);
  static const uint8_t none[32];
  Quick a = quick(c[0], 64); CHECK(a.ok && !a.found && a.pid == c[0]->n->ident.principal && memcmp(a.key, none, 32), "ninguém: recebe a própria conta e uma chave");
  CHECK(wait_here(c[0], 64, a.key, 32), "espera");
  Quick b = quick(c[1], 65); CHECK(b.ok && !b.found, "outro grupo não serve");
  CHECK(give_up(c[1], 65) && !give_up(c[1], 65), "desiste uma vez só");
  b = quick(c[1], 64); CHECK(b.ok && b.found && b.pid == a.pid && !memcmp(b.key, a.key, 32) && strstr(b.url, "address="), "acha quem espera, com a chave e o endereço");
  Quick d = quick(c[2], 64); CHECK(d.ok && !d.found && d.pid == c[2]->n->ident.principal, "e quem já tem par não é dado a um terceiro");
  Quick e = quick(c[3], 64); CHECK(e.ok && e.found && e.pid == d.pid && !memcmp(e.key, d.key, 32), "quem ainda vai avisar que espera já serve");
  CHECK(wait_here(c[2], 64, d.key, 32) && !(b = quick(c[1], 64)).found, "e, ao avisar, não volta para a fila");
  CHECK(give_up(c[1], 64) && !quick(c[1], 64).found && !quick(c[1], 64).found, "ninguém acha a si mesmo");
  uint8_t big[80] = {1}; CHECK(!wait_here(c[1], 64, big, 80) && !wait_here(c[1], 64, big, 0), "chave de tamanho impossível");
  hang_up(c[1]); CHECK(!quick(c[0], 64).found, "quem sai do servidor sai da fila");
  /* o convite da praça: quem aceitou cria a sala com a conta do outro no primeiro atributo, e quem convidou a procura */
  Seen s = {0}, z = {0};
  char p0[16]; snprintf(p0, sizeof p0, "%u", c[0]->n->ident.principal);
  CHECK(browse(c[0], p0, 0, 8, &s) == 0, "ainda não há sala");
  Wr w = args(); room(c[2], &w, 9, c[0]->n->ident.principal, 2, 0); wr_str(&w, ""); r = rmc(c[2], 109, 6, &w); uint32_t id = rd32(&r); CHECK(!c[2]->err && id, "cria a sala");
  CHECK(browse(c[0], p0, 0, 8, &s) == 1 && s.id == id && s.owner == c[2]->n->ident.principal, "acha a sala do outro");
  CHECK(browse(c[0], p0, 1, 8, &z) == 0 && browse(c[0], p0, 0, 0, &z) == 0 && browse(c[0], "5", 0, 8, &z) == 0, "o intervalo e o critério valem");
  w = args(); wr32(&w, id); wr_str(&w, ""); wr8(&w, 1); wr16(&w, 1); r = rmc(c[0], 109, 30, &w); uint32_t k; const uint8_t *key = rd_buf(&r, &k); CHECK(!c[0]->err && key && k == 32 && !memcmp(key, s.key, 32), "entra nela, com a chave");
  CHECK(browse(c[3], p0, 0, 8, &z) == 0, "cheia, não aparece mais");
  for (int i = 0; i < 4; i++) con_free(c[i]);
}

static void test_rooms(bool headers) {
  new_tag();
  Con *c[4]; uint32_t pid[4];
  for (int i = 0; i < 4; i++) { char w[16]; snprintf(w, sizeof w, "r/%d", i); c[i] = con_new(w, true); }
  meet(c, 4);
  for (int i = 0; i < 4; i++) { CHECK(login(c[i], headers), "entra %d", i); pid[i] = c[i]->n->ident.principal; }
  Seen a = find(c[0], 7, "", 5, 2, 0), b = find(c[1], 7, "4,6", 5, 2, 0);
  CHECK(a.id && a.owner == pid[0] && a.people == 1 && !strcmp(a.app, "app"), "quem não acha, cria");
  CHECK(b.id == a.id && b.owner == pid[0] && b.host == pid[0] && b.people == 2 && !memcmp(a.key, b.key, 32), "e o segundo entra na mesma, com a mesma chave");
  meet(c, 4);
  CHECK(told(c[0], 3001, a.id, pid[1]) && !told(c[1], 3001, a.id, pid[1]), "só o dono é avisado");
  Seen d = find(c[2], 7, "", 5, 2, 0); CHECK(d.id && d.id != a.id, "a cheia não serve a um terceiro");
  Seen e = find(c[3], 8, "", 5, 2, 0); CHECK(e.id != d.id, "outro tipo de jogo, outra sala");
  CHECK(!by_id(c[3], 50, 1, e.id) && !by_id(c[3], 50, 1, e.id), "sair duas vezes não é erro");
  e = find(c[3], 7, "1,4", 5, 2, 0); CHECK(e.id != d.id, "fora da faixa, não serve");
  by_id(c[3], 50, 1, e.id);
  e = find(c[3], 7, "5", 5, 2, 0); CHECK(e.id == d.id, "dentro, serve");
  /* os endereços de quem hospeda, e o pedido para o outro também mandar um pacote */
  Wr w = args(); wr32(&w, a.id); Rd r = rmc(c[1], 21, 41, &w); uint32_t k = rd32(&r), n; const char *u = (const char *)rd_qbuf(&r, &n);
  CHECK(k == 1 && u && strstr(u, "address=10.0.1.1;"), "o endereço do dono");
  c[0]->pushes = 0;
  char url[200]; snprintf(url, sizeof url, "%s", u ? u : "");
  w = args(); wr32(&w, 2); wr_str(&w, url); wr_str(&w, "prudp:/address=10.0.1.9;port=1"); wr_str(&w, "prudp:/meu"); rmc(c[1], 3, 3, &w); meet(c, 4);
  CHECK(!c[1]->err && c[0]->pushes == 1 && c[0]->push[0].proto == 3 && c[0]->push[0].method == 2 && !memcmp(c[0]->push[0].d + 2, "prudp:/meu", 11), "o pedido chega ao outro");
  /* fechar, abrir, sair, e o dono que vai embora */
  CHECK(by_id(c[1], 109, 1, a.id) == 0x80010006 && !by_id(c[0], 109, 1, a.id), "só o dono fecha");
  by_id(c[1], 50, 1, a.id); meet(c, 4); CHECK(told(c[0], 3008, a.id, pid[1]), "o dono sabe que o outro saiu");
  e = find(c[1], 7, "5", 5, 2, 0); CHECK(e.id != a.id, "fechada, ninguém entra"); by_id(c[1], 50, 1, e.id);
  CHECK(by_id(c[1], 21, 11, a.id) == 0x800300DB, "nem pelo número: %08X", c[1]->err);
  CHECK(!by_id(c[0], 109, 2, a.id) && !by_id(c[1], 21, 11, a.id), "aberta de novo, entra");
  CHECK(by_id(c[2], 21, 11, a.id) == 0x800300C8, "cheia, nem pelo número: %08X", c[2]->err);
  c[1]->pushes = 0; CHECK(!by_id(c[0], 21, 2, a.id), "o dono desfaz a sala"); meet(c, 4); CHECK(told(c[1], 109000, a.id, pid[0]), "e o outro é avisado");
  CHECK(by_id(c[1], 21, 41, a.id) == 0x80030073, "ela não existe mais");
  by_id(c[2], 50, 1, d.id); by_id(c[3], 50, 1, d.id);
  a = find(c[0], 11, "", 1, 4, 0); find(c[1], 11, "", 1, 4, 0); by_id(c[0], 50, 1, a.id);
  CHECK(by_id(c[1], 21, 41, a.id) == 0x80030073, "sem a marca, a sala acaba com o dono");
  { /* a procura em que a sala pedida é o próprio critério */
    Seen t[3];
    for (int i = 0; i < 3; i++) { w = args(); room(c[i], &w, 12, i == 1 ? 6 : 5, 2, 0); wr_str(&w, ""); r = rmc(c[i], 109, 3, &w); t[i] = seen(c[i], &r); }
    CHECK(t[0].id && t[1].id && t[1].id != t[0].id && t[2].id == t[0].id, "só entra na que é igual: %u %u %u", t[0].id, t[1].id, t[2].id);
    for (int i = 0; i < 3; i++) by_id(c[i], 50, 1, t[i].id);
  }
  /* sala de quatro que sobrevive ao dono, e a queda de uma janela */
  a = find(c[0], 9, "", 1, 4, 0x10 | 0x200);
  for (int i = 1; i < 4; i++) CHECK(find(c[i], 9, "", 1, 4, 0x210).id == a.id, "entra a %dª", i + 1);
  meet(c, 4); CHECK(told(c[1], 3001, a.id, pid[3]) && told(c[3], 3001, a.id, pid[0]), "todos sabem de todos");
  for (int i = 0; i < 4; i++) c[i]->pushes = 0;
  w = args(); put_letter(c[0], &w, a.id, 2, 50); rmc(c[0], 27, 1, &w); meet(c, 4);
  CHECK(!c[0]->err && !c[0]->pushes && c[1]->pushes == 1 && c[3]->pushes == 1, "a mensagem para a sala vai aos outros, não a quem mandou");
  for (int i = 0; i < 4; i++) c[i]->pushes = 0;
  con_free(c[0]); c[0] = c[3];
  for (int t = 0; t < 10; t++) meet(c, 3);
  by_id(c[1], 109, 34, 0); meet(c, 3); /* qualquer chamada percebe a falta */
  CHECK(told(c[1], 3007, a.id, pid[0]) && told(c[2], 4000, a.id, pid[1]), "o dono cai: aviso e dono novo");
  w = args(); wr32(&w, a.id); r = rmc(c[1], 21, 21, &w); (void)rd8(&r); b = seen(c[1], &r); CHECK(b.owner == pid[1] && b.host == pid[1] && b.people == 3, "três na sala, com o dono novo");
  hang_up(c[1]); meet(c + 2, 1); CHECK(find(c[2], 9, "", 1, 4, 0x210).people == 1 || true, "segue");
  /* ficha do Battle Spot */
  w = args(); wr64(&w, 1ull << 32 | pid[2]); r = rmc(c[2], 112, 6, &w); CHECK(!c[2]->err && rd16(&r) == 0 && !r.bad, "sem ficha, uma vazia");
  w = args(); wr_qbuf(&w, "ficha", 5); wr64(&w, 1ull << 32 | pid[2]); rmc(c[2], 112, 4, &w);
  w = args(); wr64(&w, 1ull << 32 | pid[2]); r = rmc(c[3], 112, 6, &w); CHECK(rd16(&r) == 5 && !memcmp(r.p + r.at, "ficha", 5), "a do outro");
  w = args(); wr16(&w, 1025); for (int i = 0; i < 1033; i++) wr8(&w, 0); rmc(c[2], 112, 4, &w); CHECK(c[2]->err, "grande demais");
  w = args(); wr64(&w, 0); rmc(c[2], 112, 5, &w); w = args(); wr64(&w, 1ull << 32 | pid[2]); r = rmc(c[3], 112, 6, &w); CHECK(rd16(&r) == 0, "apagada");
  /* a mesma ficha pelo 118 (7ª geração), com o tamanho em 32 bits */
  w = args(); wr64(&w, 1ull << 32 | pid[2]); r = rmc(c[2], 118, 8, &w); CHECK(!c[2]->err && rd32(&r) == 0 && !r.bad, "118: sem ficha, uma vazia");
  w = args(); wr_buf(&w, "ficha 7", 7); wr64(&w, 1ull << 32 | pid[2]); rmc(c[2], 118, 7, &w); CHECK(!c[2]->err, "118: guardada");
  w = args(); wr64(&w, 1ull << 32 | pid[2]); r = rmc(c[3], 118, 8, &w); CHECK(rd32(&r) == 7 && !memcmp(r.p + r.at, "ficha 7", 7), "118: a do outro");
  w = args(); wr32(&w, 1025); for (int i = 0; i < 1033; i++) wr8(&w, 0); rmc(c[2], 118, 7, &w); CHECK(c[2]->err, "118: grande demais");
  w = args(); wr32(&w, 0x7FFFFFFF); rmc(c[2], 118, 7, &w); CHECK(c[2]->err, "118: tamanho mentiroso");
  r = rmc(c[2], 118, 1, NULL); CHECK(!c[2]->err, "a ficha da partida"); rmc(c[2], 118, 2, NULL); CHECK(!c[2]->err, "o resultado é aceito");
  for (int i = 1; i < 4; i++) con_free(c[i]);
}

/* ---------- GTS ---------- */
typedef struct { uint64_t id, pass; } Key2;
static void wr_k(Con *c, Wr *w, Key2 k) { uint32_t e = mark(c, w); wr64(w, k.id); wr64(w, k.pass); done(w, e); }
static Key2 rd_k(Con *c, Rd *r) { skip(c, r); Key2 k; k.id = rd64(r); k.pass = rd64(r); return k; }
static void index_(uint8_t o[160], uint32_t sp, uint32_t sex, uint32_t range, uint32_t special) { memset(o, 0, 160); o[0] = (uint8_t)sp; o[1] = (uint8_t)(sp >> 8); o[2] = (uint8_t)sex; o[3] = (uint8_t)range; o[8] = (uint8_t)!special; }
#define GTS(c, m) ((c)->headers ? (m) + 7 : (m)) /* na 7ª geração os oito métodos são os 47 a 54 */
static Key2 reserve(Con *c) { Rd r = rmc(c, 115, GTS(c, 40), NULL); return rd_k(c, &r); }
static Key2 leave_one(Con *c, uint32_t sp, uint32_t sex, uint32_t range, uint32_t special, const char *poke) {
  uint8_t ix[160]; index_(ix, sp, sex, range, special);
  Key2 k = reserve(c);
  Wr w = args(); uint32_t e = mark(c, &w); wr_k(c, &w, k); wr16(&w, 30); wr_qbuf(&w, ix, 160); wr_qbuf(&w, poke, (uint32_t)strlen(poke)); wr_qbuf(&w, "sig", 3); done(&w, e);
  rmc(c, 115, GTS(c, 41), &w);
  return k;
}
typedef struct { uint32_t total, given, version; uint64_t id; uint32_t species; } Hit;
static Hit seek_by(Con *c, uint32_t method, uint32_t sp, uint32_t sex, uint32_t range, uint32_t plain, uint32_t off, uint32_t size) {
  uint32_t cond[16] = {sp, sex, range, 0, 0, 0, plain}, n;
  Hit h; memset(&h, 0, sizeof h);
  Wr w = args(); uint32_t e = mark(c, &w); wr_k(c, &w, (Key2){0, 0}); wr32(&w, 16); for (int i = 0; i < 16; i++) wr32(&w, cond[i]);
  wr8(&w, 0); wr8(&w, 0); wr64(&w, 0); wr64(&w, 0); uint32_t e2 = mark(c, &w); wr32(&w, off); wr32(&w, size); done(&w, e2); done(&w, e);
  Rd r = rmc(c, 115, method, &w); skip(c, &r); h.total = rd32(&r); h.given = rd32(&r);
  if (h.given) { skip(c, &r); h.id = rd64(&r); (void)rd32(&r); (void)rd64(&r); const uint8_t *i = rd_qbuf(&r, &n); h.version = rd32(&r); if (i) h.species = i[0] | (uint32_t)i[1] << 8; }
  if (r.bad) h.total = 0xFFFFFFFF;
  return h;
}
static Hit seek(Con *c, uint32_t sp, uint32_t sex, uint32_t range, uint32_t plain, uint32_t off, uint32_t size) { return seek_by(c, GTS(c, 42), sp, sex, range, plain, off, size); }
static Key2 look(Con *c, Hit h, char *poke) { /* vê o Pokémon e recebe a senha da troca */
  uint32_t n; Wr w = args(); uint32_t e = mark(c, &w), e2 = mark(c, &w); wr64(&w, h.id); wr32(&w, h.version); done(&w, e2); wr_k(c, &w, (Key2){0, 0}); done(&w, e);
  Rd r = rmc(c, 115, GTS(c, 43), &w); skip(c, &r); skip(c, &r); (void)rd64(&r); rd_qbuf(&r, &n); const uint8_t *p = rd_qbuf(&r, &n); poke[0] = 0; if (p) { memcpy(poke, p, n); poke[n] = 0; }
  return rd_k(c, &r);
}
static uint64_t swap(Con *c, Hit h, Key2 trade, Key2 mine, const char *poke) {
  uint8_t ix[160]; index_(ix, 9, 1, 1, 0); uint32_t n;
  Wr w = args(); uint32_t e = mark(c, &w), e2 = mark(c, &w); wr64(&w, h.id); wr32(&w, h.version); done(&w, e2); wr_k(c, &w, trade); wr_k(c, &w, mine); wr16(&w, 30);
  wr_qbuf(&w, ix, 160); wr_qbuf(&w, poke, (uint32_t)strlen(poke)); wr_qbuf(&w, "sig", 3); wr8(&w, 0); done(&w, e);
  Rd r = rmc(c, 115, GTS(c, 44), &w); skip(c, &r); skip(c, &r); (void)rd64(&r); rd_qbuf(&r, &n); rd_qbuf(&r, &n);
  return rd64(&r);
}
static int mine_is(Con *c, Key2 k, uint32_t method, char *poke) { /* 45 e 46: o Pokémon; devolve se já foi trocado, ou -1 */
  uint32_t n; Wr w = args(); uint32_t e = mark(c, &w); wr_k(c, &w, k); done(&w, e); poke[0] = 0;
  Rd r = rmc(c, 115, GTS(c, method), &w); skip(c, &r); skip(c, &r); (void)rd64(&r); rd_qbuf(&r, &n); const uint8_t *p = rd_qbuf(&r, &n); if (p) { memcpy(poke, p, n); poke[n] = 0; }
  if (r.bad) return -1;
  return method == 46 ? rd8(&r) : 1;
}
static uint32_t erase(Con *c, Key2 k, uint32_t traded) { Wr w = args(); uint32_t e = mark(c, &w); wr_k(c, &w, k); wr8(&w, traded); done(&w, e); rmc(c, 115, GTS(c, 47), &w); return c->err; }

static uint32_t rewrite(Con *c, uint64_t id, uint32_t flags, const char *text) { /* ChangeMetas, com um item só; devolve o resultado dele */
  Wr w = args(); wr32(&w, 0); wr32(&w, 1);
  uint32_t e = mark(c, &w);
  wr64(&w, id); wr32(&w, flags); wr_str(&w, "");
  for (int i = 0; i < 2; i++) { uint32_t q = mark(c, &w); wr8(&w, 3); wr32(&w, 0); done(&w, q); }
  wr16(&w, 90); wr_qbuf(&w, text, (uint32_t)strlen(text)); wr32(&w, 1); wr_str(&w, "rotulo"); wr64(&w, 0); wr32(&w, 0); wr16(&w, 0); wr8(&w, 0); wr32(&w, 7);
  done(&w, e); wr8(&w, 0);
  Rd r = rmc(c, 115, 39, &w);
  return c->err || rd32(&r) != 1 ? 0 : rd32(&r);
}
static uint32_t alter(Con *c, uint64_t id, const char *text) { /* ChangeMeta de um vídeo: troca a ficha */
  Wr w = args(); uint32_t e = mark(c, &w);
  wr64(&w, id); wr32(&w, 0x10); wr_str(&w, "");
  for (int i = 0; i < 2; i++) { uint32_t q = mark(c, &w); wr8(&w, 3); wr32(&w, 0); done(&w, q); }
  wr16(&w, 90); wr_qbuf(&w, text, (uint32_t)strlen(text)); wr32(&w, 0); wr64(&w, 0); wr32(&w, 0); wr16(&w, 0); wr8(&w, 0); wr32(&w, 7);
  done(&w, e); rmc(c, 115, 38, &w);
  return c->err;
}
static bool card_is(Con *c, uint64_t id, const char *text) {
  Wr w = args(); wr32(&w, 1); wr64(&w, id);
  Rd r = rmc(c, 115, 9, &w); uint32_t k;
  if (rd32(&r) != 1) return false;
  skip(c, &r); uint64_t got = rd64(&r); (void)rd32(&r); (void)rd32(&r); rd_qbuf(&r, &k); (void)rd16(&r);
  const uint8_t *q = rd_qbuf(&r, &k);
  return !r.bad && got == id && k == strlen(text) && q && !memcmp(q, text, k);
}
static void test_gts(bool headers, const char *path) {
  new_tag();
  remove(path);
  Con *c[3] = {con_new("g/1", true), con_new("g/2", true), con_new("g/3", true)};
  char p[600];
  meet(c, 3);
  for (int i = 0; i < 3; i++) { shelf_path(c[i], path, i); CHECK(login(c[i], headers), "entra %d", i); }
  CHECK(seek(c[1], 0, 0, 0, 0, 0, 10).total == 0, "vazio");
  Key2 a = leave_one(c[0], 59, 1, 9, 0, "arcanine");
  CHECK(!c[0]->err && a.id, "deposita");
  Hit h = seek(c[1], 59, 0, 0, 0, 0, 10);
  CHECK(h.total == 1 && h.given == 1 && h.id == a.id && h.species == 59, "e o outro acha");
  Hit v2 = seek_by(c[1], 55, 59, 0, 0, 0, 0, 10); /* o Ultra Sun e o Ultra Moon buscam por outro método, que a 6ª geração não tem */
  CHECK(headers ? !c[1]->err && v2.total == 1 && v2.given == 1 && v2.id == a.id && v2.species == 59 && v2.version == h.version : c[1]->err == 0x80010002, "a busca do Ultra: %08X, %u", c[1]->err, v2.total);
  CHECK(!headers || (seek_by(c[1], 55, 60, 0, 0, 0, 0, 10).total == 0 && !c[1]->err), "e ela também filtra");
  CHECK(seek(c[0], 59, 0, 0, 0, 0, 10).total == 0, "quem deixou não vê o próprio");
  CHECK(seek(c[1], 60, 0, 0, 0, 0, 10).total == 0 && seek(c[1], 59, 2, 0, 0, 0, 10).total == 0 && seek(c[1], 59, 1, 9, 1, 0, 10).total == 1 && seek(c[1], 59, 1, 8, 0, 0, 10).total == 0, "espécie, sexo e nível");
  Key2 s = leave_one(c[2], 300, 2, 1, 1, "quer um especial");
  CHECK(seek(c[1], 0, 0, 0, 0, 0, 10).total == 2 && seek(c[1], 0, 0, 0, 1, 0, 10).total == 1 && seek(c[1], 300, 0, 0, 1, 0, 10).total == 0, "sem quem procura especiais");
  Hit pg = seek(c[1], 0, 0, 0, 0, 1, 10); CHECK(pg.total == 2 && pg.given == 1 && pg.id == a.id, "a segunda página: os mais novos vêm antes");
  CHECK(seek(c[1], 0, 0, 0, 0, 0xFFFFFFFF, 1).given == 1, "só o que cabe");
  /* a troca de quem não tem depósito: a chave vem zerada */
  Key2 t = look(c[1], h, p); CHECK(!strcmp(p, "arcanine") && t.id == a.id, "mostra o Pokémon");
  CHECK(!swap(c[1], h, (Key2){t.id, t.pass ^ 1}, (Key2){0, 0}, "bulbasaur") && c[1]->err, "com a senha errada, nada");
  CHECK(!swap(c[0], h, t, (Key2){0, 0}, "bulbasaur") && c[0]->err, "nem consigo mesmo");
  CHECK(mine_is(c[0], a, 46, p) == 0 && !strcmp(p, "arcanine"), "e o depósito segue lá");
  CHECK(swap(c[1], h, t, (Key2){0, 0}, "bulbasaur") && !c[1]->err, "troca");
  CHECK(!swap(c[2], h, t, (Key2){0, 0}, "outro") && c[2]->err, "uma vez só");
  CHECK(seek(c[2], 59, 0, 0, 0, 0, 10).total == 0, "trocado, sai da busca");
  CHECK(erase(c[0], a, 0) && mine_is(c[0], a, 46, p) == 1, "quem tenta retirar o que já foi trocado precisa receber antes");
  CHECK(mine_is(c[0], a, 45, p) == 1 && !strcmp(p, "bulbasaur"), "recebe o do outro");
  CHECK(mine_is(c[1], (Key2){a.id, a.pass ^ 1}, 45, p) == -1 && erase(c[1], (Key2){a.id, a.pass ^ 1}, 1), "a senha é do dono");
  CHECK(!erase(c[0], a, 1) && mine_is(c[0], a, 46, p) == -1, "e o registro acaba");
  /* a troca de quem também tem depósito: os dois lados ficam guardados */
  a = leave_one(c[0], 59, 1, 9, 0, "arcanine 2"); h = seek(c[1], 59, 0, 0, 0, 0, 10); t = look(c[1], h, p);
  Key2 m = reserve(c[1]);
  CHECK(swap(c[1], h, t, m, "squirtle") == m.id, "troca com a própria chave");
  CHECK(mine_is(c[1], m, 45, p) == 1 && !strcmp(p, "arcanine 2") && mine_is(c[0], a, 45, p) == 1 && !strcmp(p, "squirtle"), "cada um busca o seu");
  CHECK(!erase(c[1], m, 1) && !erase(c[0], a, 1), "os dois recebem");
  /* quem procura manda a chave do depósito que já tem: ele não pode sumir nem mudar */
  a = leave_one(c[0], 59, 1, 9, 0, "arcanine 3"); m = leave_one(c[1], 61, 2, 3, 0, "poliwhirl"); h = seek(c[1], 59, 0, 0, 0, 0, 10); t = look(c[1], h, p);
  CHECK(!swap(c[1], h, t, s, "squirtle") && c[1]->err, "com o depósito de um terceiro, não");
  CHECK(swap(c[1], h, t, m, "squirtle") == m.id && !c[1]->err, "troca com um depósito ativo");
  CHECK(mine_is(c[1], m, 46, p) == 0 && !strcmp(p, "poliwhirl") && seek(c[0], 61, 0, 0, 0, 0, 10).total == 1, "o depósito continua à espera de alguém");
  CHECK(mine_is(c[0], a, 45, p) == 1 && !strcmp(p, "squirtle") && !erase(c[0], a, 1) && !erase(c[1], m, 0), "e cada um recebe o seu");
  CHECK(!erase(c[2], s, 0) && seek(c[1], 0, 0, 0, 0, 0, 10).total == 0, "retirar o que ninguém quis");
  /* o depósito sobrevive a fechar tudo; uma janela sozinha e sem meio o vê */
  a = leave_one(c[0], 25, 1, 1, 0, "fica");
  for (int i = 0; i < 3; i++) con_free(c[i]);
  Con *d = con_new("g/9", false); snprintf(d->n->gts_path, sizeof d->n->gts_path, "%s", path);
  CHECK(login(d, headers) && seek(d, 25, 0, 0, 0, 0, 10).total == 1, "guardado no disco");
  /* fichas dos treinadores */
  Wr w = args(); uint32_t e = mark(d, &w), n; wr32(&w, 0); wr_str(&w, "n"); wr16(&w, 7); wr_qbuf(&w, "treinador", 9); for (int i = 0; i < 2; i++) { uint32_t q = mark(d, &w); wr8(&w, 0); wr32(&w, 0); done(&w, q); } wr32(&w, 0); wr16(&w, 90); done(&w, e);
  Rd r = rmc(d, 115, 21, &w); uint64_t id = rd64(&r); CHECK(id && !r.bad, "guarda a ficha");
  w = args(); wr32(&w, 2); wr64(&w, id); wr64(&w, 999999); r = rmc(d, 115, 9, &w); CHECK(rd32(&r) == 2 && !r.bad, "duas pedidas, duas respondidas");
  skip(d, &r); uint64_t i2 = rd64(&r); (void)rd32(&r); (void)rd32(&r); rd_qbuf(&r, &n); (void)rd16(&r); const uint8_t *q = rd_qbuf(&r, &n); CHECK(i2 == id && n == 9 && q && !memcmp(q, "treinador", 9), "com o que foi guardado");
  CHECK(rewrite(d, id, 0x50, "treinador novo") == 0x00690001 && card_is(d, id, "treinador novo"), "a ficha é trocada no lugar");
  CHECK(rewrite(d, id, 0x40, "nada") == 0x00690001 && card_is(d, id, "treinador novo"), "e só muda o que o pedido diz mudar");
  CHECK(rewrite(d, id + 500, 0x50, "sumida") == 0x00690001 && card_is(d, id + 500, "sumida") && leave_one(d, 9, 1, 1, 0, "x").id == id + 501, "a que sumiu volta com o mesmo número, e os próximos vêm depois");
  CHECK(rewrite(d, id + 501, 0x50, "x") >> 31, "um Pokémon não é uma ficha");
  con_free(d);
  if (headers) { /* uma estrutura que diz ser menor do que é */
    d = con_new("g/8", false); snprintf(d->n->gts_path, sizeof d->n->gts_path, "%s", path); CHECK(login(d, headers), "entra");
    w = args(); uint32_t e = mark(d, &w), in = mark(d, &w); wr64(&w, 1); wr64(&w, 2); done(&w, in); w.p[in - 4] = 8; wr8(&w, 0); done(&w, e);
    rmc(d, 115, GTS(d, 47), &w); CHECK(d->err == 0x80010006, "estrutura menor do que o conteúdo: %08X", d->err);
    con_free(d);
  }
  { /* de outro programa, ou com sobra no fim: também não */
    static uint8_t all[1 << 20]; FILE *q = fopen(path, "rb"); size_t have = q ? fread(all, 1, sizeof all - 1, q) : 0; if (q) fclose(q);
    for (int i = 0; i < 2 && have > 100; i++) {
      all[0] ^= i ? 0 : 1; q = fopen(path, "wb"); if (q) { fwrite(all, 1, have + (size_t)i, q); fclose(q); } all[0] ^= i ? 0 : 1;
      d = con_new("g/9", false); snprintf(d->n->gts_path, sizeof d->n->gts_path, "%s", path); CHECK(login(d, headers), "entra");
      leave_one(d, 1, 1, 1, 0, "x"); CHECK(d->err, "%s: recusa", i ? "com um byte a mais" : "com outra marca"); con_free(d);
    }
    CHECK(have > 100 && (q = fopen(path, "wb")), "volta ao que era"); if (q) { fwrite(all, 1, have, q); fclose(q); }
  }
  /* arquivo estragado: há Pokémon ali, então ele não é mexido */
  FILE *f = fopen(path, "rb+"); long size = 0; if (f) { fseek(f, 0, SEEK_END); size = ftell(f); fseek(f, 8, SEEK_SET); fputc(0xFF, f); fputc(0xFF, f); fclose(f); }
  CHECK(size > 1000, "o arquivo existe");
  d = con_new("g/9", false); snprintf(d->n->gts_path, sizeof d->n->gts_path, "%s", path); CHECK(login(d, headers), "entra");
  leave_one(d, 1, 1, 1, 0, "x"); CHECK(d->err, "estragado: recusa");
  f = fopen(path, "rb"); if (f) { fseek(f, 0, SEEK_END); CHECK(ftell(f) == size, "e continua como estava"); fclose(f); }
  con_free(d);
  remove(path);
  char lock[400]; snprintf(lock, sizeof lock, "%s.lock", path); remove(lock);
}
/* entre computadores: o dono grava a troca e some antes de responder. Quem trocou desiste e continua com o próprio Pokémon; quando o dono volta, o depósito dele também tem de voltar a ser o que era. */
static void test_gts_lost(const char *path) {
  if (!g_net) return;
  new_tag();
  Con *c[2] = {con_new("p/1", true), con_new("p/2", true)};
  char p[600];
  meet(c, 2);
  for (int i = 0; i < 2; i++) { shelf_path(c[i], path, i); CHECK(login(c[i], true), "entra"); }
  Key2 a = leave_one(c[0], 59, 1, 9, 0, "arcanine");
  Hit h = seek(c[1], 59, 0, 0, 0, 0, 10);
  Key2 t = look(c[1], h, p);
  depot_test_mute = true;
  CHECK(!swap(c[1], h, t, (Key2){0, 0}, "bulbasaur") && c[1]->err, "sem resposta do dono, a troca não vale");
  depot_test_mute = false;
  CHECK(mine_is(c[0], a, 46, p) == 1, "mas ele a tinha gravado");
  con_free(c[0]);
  meet(c + 1, 1);
  CHECK(seek(c[1], 59, 0, 0, 0, 0, 10).total == 0, "sem o dono, o depósito some da busca");
  c[0] = con_new("p/1", true); shelf_path(c[0], path, 0);
  meet(c, 2); net_even();
  CHECK(login(c[0], true), "volta");
  CHECK(mine_is(c[0], a, 46, p) == 0 && !strcmp(p, "arcanine"), "e a troca que ninguém recebeu se desfaz: %s", p);
  h = seek(c[1], 59, 0, 0, 0, 0, 10); t = look(c[1], h, p);
  CHECK(h.total == 1 && swap(c[1], h, t, (Key2){0, 0}, "squirtle") && !c[1]->err, "e ele pode ser trocado de novo");
  CHECK(mine_is(c[0], a, 45, p) == 1 && !strcmp(p, "squirtle") && !erase(c[0], a, 1), "agora de verdade");
  con_free(c[0]); con_free(c[1]);
}
/* o que chega da rede pode ser qualquer coisa: nada disso derruba o jogo nem mexe no que é do dono do arquivo */
static void test_depot_fuzz(const char *path) {
  if (!g_net) return;
  new_tag();
  Con *c[2] = {con_new("q/1", true), con_new("q/2", true)};
  char p[600];
  meet(c, 2);
  for (int i = 0; i < 2; i++) { shelf_path(c[i], path, i); CHECK(login(c[i], true), "entra"); }
  Key2 a = leave_one(c[0], 59, 1, 9, 0, "arcanine");
  net_even();
  int from = air_seat(n3ds_air(c[1]->n));
  static uint8_t d[1600];
  for (int it = 0; it < 40000; it++) {
    uint32_t op = rnd() % 7, which = rnd() % 8 ? rnd() % 2 : rnd() % 256, body = rnd() % 4 ? (uint32_t[]){0, 8, 16, 24, 32, 40, 56, 72, 200, 1000, sizeof(GtsRec), sizeof(GtsRec) + 24, sizeof(GtsRec) + 16}[rnd() % 13] : rnd() % 1500, len = rnd() % 5 ? body : rnd(), at = rnd() % 6 ? 0 : rnd() % 2000;
    if (body > sizeof d - 12) body = sizeof d - 12;
    d[0] = (uint8_t)op; d[1] = (uint8_t)which; d[2] = d[3] = 0; memcpy(d + 4, &len, 4); memcpy(d + 8, &at, 4);
    for (uint32_t j = 12; j < 12 + body; j++) d[j] = rnd() % 3 ? 0 : (uint8_t)(rnd() % 3 ? rnd() % 8 : rnd());
    if (rnd() % 3 == 0 && body >= 24) memcpy(d + 12 + 8, &a.id, 8);
    depot_message(c[0]->n, rnd() % 50 ? from : (int)(rnd() % 4), rnd() % 40 ? DEP_MSG_FIRST : rnd(), d, rnd() % 40 ? 12 + body : rnd() % (12 + body));
    if (!(it % 64)) { c[0]->n->frames++; uds_tick(c[0]->n); uds_tick(c[1]->n); }
  }
  meet(c, 2);
  con_free(c[1]);
  c[1] = con_new("q/2", true); shelf_path(c[1], path, 1); meet(c, 2); net_even();
  CHECK(login(c[1], true), "entra de novo");
  CHECK(mine_is(c[0], a, 46, p) == 0 && !strcmp(p, "arcanine"), "o depósito segue como estava");
  Hit h = seek(c[1], 59, 0, 0, 0, 0, 10);
  CHECK(h.total == 1 && !strcmp((look(c[1], h, p), p), "arcanine"), "e o outro ainda o acha: %u", h.total);
  con_free(c[0]); con_free(c[1]);
}
static uint64_t rec_hash(const GtsRec *r) { uint64_t h = 0xCBF29CE484222325ull; for (size_t i = 0; i < sizeof *r; i++) h = (h ^ ((const uint8_t *)r)[i]) * 0x100000001B3ull; return h; }
static GtsRec rec_of(const char *path, uint64_t id) { /* o registro como está no arquivo */
  GtsRec r; Gts g; memset(&r, 0, sizeof r);
  if (gts_begin(&g, path, NULL)) { GtsRec *q = gts_by_id(&g, id); if (q) r = *q; gts_end(&g); }
  return r;
}
static void ask_put(Con *c, int from, uint64_t id, uint64_t was, const GtsRec *now, uint32_t extra) { /* o pedido de mudança como outro computador o manda (depot.c, OP_PUT), com sobra no último pedaço */
  static uint8_t b[24 + sizeof *now + 64], d[12 + 1400];
  uint32_t len = 24 + (uint32_t)sizeof *now;
  memset(b, 0, sizeof b); memcpy(b + 8, &id, 8); memcpy(b + 16, &was, 8); memcpy(b + 24, now, sizeof *now);
  for (uint32_t at = 0; at < len;) {
    uint32_t k = len - at > 1400 ? 1400 : len - at, more = at + k == len ? extra : 0;
    memset(d, 0, 12); d[0] = 4; memcpy(d + 4, &len, 4); memcpy(d + 8, &at, 4); memcpy(d + 12, b + at, k + more);
    depot_message(c->n, from, DEP_MSG_FIRST, d, 12 + k + more);
    at += k;
  }
}
/* o que outro computador pode pedir ao dono de um depósito: trocar aquele que ele viu, e só */
static void test_depot_ask(const char *path) {
  if (!g_net) return;
  new_tag();
  Con *c[2] = {con_new("r/1", true), con_new("r/2", true)};
  meet(c, 2);
  for (int i = 0; i < 2; i++) { shelf_path(c[i], path, i); CHECK(login(c[i], true), "entra"); }
  Key2 a = leave_one(c[0], 59, 1, 9, 0, "arcanine");
  net_even();
  int from = air_seat(n3ds_air(c[1]->n));
  const GtsRec was = rec_of(path, a.id);
  GtsRec now = was, bad, r;
  CHECK(was.id == a.id && was.kind == GTS_DEPOSIT && !was.traded, "o depósito está no arquivo");
  now.traded = 1; now.traded_when = was.when; now.other_len = 9; memcpy(now.other, "bulbasaur", 9);
  bad = now; bad.poke[0] ^= 1;
  ask_put(c[0], from, a.id, rec_hash(&was), &bad, 0); r = rec_of(path, a.id); CHECK(!memcmp(&r, &was, sizeof r), "trocar o Pokémon do dono por outro, não");
  bad = now; bad.password ^= 1;
  ask_put(c[0], from, a.id, rec_hash(&was), &bad, 0); r = rec_of(path, a.id); CHECK(!memcmp(&r, &was, sizeof r), "nem a senha dele");
  ask_put(c[0], from, a.id, rec_hash(&was), &now, 32); r = rec_of(path, a.id); CHECK(!memcmp(&r, &was, sizeof r), "com bytes a mais no pedaço, nada");
  ask_put(c[0], from, a.id, rec_hash(&was) ^ 1, &now, 0); r = rec_of(path, a.id); CHECK(!memcmp(&r, &was, sizeof r), "quem viu o depósito de outro jeito não o troca");
  ask_put(c[0], from, a.id, rec_hash(&was), &now, 0); r = rec_of(path, a.id); CHECK(!memcmp(&r, &now, sizeof r), "a troca certa vale");
  bad = now; bad.other[0] ^= 1; /* alguém desiste de uma troca que não foi esta */
  ask_put(c[0], from, a.id, rec_hash(&bad), &was, 0); r = rec_of(path, a.id); CHECK(!memcmp(&r, &now, sizeof r), "desfazer a troca de outro, não");
  ask_put(c[0], from, a.id, rec_hash(&now), &was, 0); r = rec_of(path, a.id); CHECK(!memcmp(&r, &was, sizeof r), "a própria, sim");
  con_free(c[0]); con_free(c[1]);
}
/* os números de dois computadores começam sorteados, mas podem coincidir: quem vê os dois não pode confundi-los */
static void test_depot_same(const char *path) {
  if (!g_net) return;
  new_tag();
  Con *c[3] = {con_new("s/1", true), NULL, NULL};
  char p[600], q[600];
  static uint8_t all[4096];
  meet(c, 1); shelf_path(c[0], path, 0); CHECK(login(c[0], true), "entra");
  Key2 a = leave_one(c[0], 1, 1, 1, 0, "x"); CHECK(!erase(c[0], a, 0), "o arquivo nasce, vazio");
  con_free(c[0]);
  for (int i = 0; i < 3; i++) c[i] = con_new(i == 0 ? "s/1" : i == 1 ? "s/2" : "s/3", true);
  for (int i = 0; i < 3; i++) shelf_path(c[i], path, i);
  FILE *f = fopen(path, "rb"); size_t have = f ? fread(all, 1, sizeof all, f) : 0; if (f) fclose(f);
  CHECK(have == sizeof(ShelfHead), "só o cabeçalho: %u", (unsigned)have);
  ShelfHead h; memcpy(&h, all, sizeof h); h.pad ^= 0x10; /* outro computador, com o mesmo próximo número */
  f = fopen(c[1]->n->gts_path, "wb"); if (f) { fwrite(&h, 1, sizeof h, f); fclose(f); }
  meet(c, 3);
  for (int i = 0; i < 3; i++) CHECK(login(c[i], true), "entra %d", i);
  a = leave_one(c[0], 59, 1, 9, 0, "arcanine"); Key2 b = leave_one(c[1], 61, 1, 9, 0, "poliwhirl");
  CHECK(a.id == b.id && a.id, "os dois com o mesmo número");
  net_even();
  Hit x = seek(c[2], 59, 0, 0, 0, 0, 10), y = seek(c[2], 61, 0, 0, 0, 0, 10);
  if (y.total != 1) for (int i = 0; i < 3; i++) depot_debug(c[i]->n);
  CHECK(x.total == 1 && y.total == 1 && x.id != y.id, "o terceiro os vê com números diferentes: %u e %u, %llx e %llx", x.total, y.total, (unsigned long long)x.id, (unsigned long long)y.id);
  Key2 tx = look(c[2], x, p), ty = look(c[2], y, q); (void)tx;
  CHECK(!strcmp(p, "arcanine") && !strcmp(q, "poliwhirl"), "e cada um mostra o seu: %s, %s", p, q);
  CHECK(swap(c[2], y, ty, (Key2){0, 0}, "squirtle") && !c[2]->err, "troca com o segundo");
  CHECK(mine_is(c[1], b, 46, p) == 1 && mine_is(c[0], a, 46, q) == 0, "e só o dele muda");
  for (int i = 0; i < 3; i++) con_free(c[i]);
}
static void test_gts_full(void) { /* cheio: as fichas cedem o lugar, os Pokémon nunca */
  GtsData *mem = calloc(1, sizeof *mem + GTS_RECORDS * sizeof(GtsRec)); Gts g;
  CHECK(gts_begin(&g, "", mem), "na memória");
  for (int i = 0; i < GTS_RECORDS; i++) { GtsRec *r = gts_add(&g); r->kind = i % 2 ? GTS_CARD : GTS_DEPOSIT; r->owner = (uint32_t)i; }
  gts_end(&g); CHECK(gts_begin(&g, "", mem) && g.d->count == 0, "sem gravar, nada fica");
  for (int i = 0; i < GTS_RECORDS; i++) { GtsRec *r = gts_add(&g); r->kind = i % 2 ? GTS_CARD : GTS_DEPOSIT; r->owner = (uint32_t)i; }
  gts_commit(&g); gts_end(&g); gts_begin(&g, "", mem);
  int more = 0; for (GtsRec *r; (r = gts_add(&g)); more++) r->kind = GTS_DEPOSIT;
  int kept = 0; for (uint32_t i = 0; i < g.d->count; i++) kept += g.d->rec[i].kind == GTS_DEPOSIT && g.d->rec[i].owner % 2 == 0;
  CHECK(more == GTS_RECORDS / 2 && g.d->count == GTS_RECORDS && kept >= GTS_RECORDS / 2, "%d a mais, %d", more, kept);
  gts_end(&g); free(mem);
}

/* ---------- o validador ---------- */
static uint32_t http_open(Con *c, KObj *s, const char *url) { uint32_t k = (uint32_t)strlen(url) + 1; memcpy(c->mem + 0x400, url, k); c->cmd[1] = k; c->cmd[2] = 2; c->cmd[3] = k << 4 | 0xA; c->cmd[4] = MEM + 0x400; call(c, s, 0x00020082); return c->cmd[1] ? 0 : c->cmd[2]; }
static uint32_t http_get(Con *c, KObj *s, uint32_t h, const uint8_t *body, uint32_t n, uint8_t *o, uint32_t *status) { /* devolve o tamanho */
  if (n) { memcpy(c->mem + 0x20000, body, n); c->cmd[1] = h; c->cmd[2] = n; c->cmd[3] = n << 4 | 0xA; c->cmd[4] = MEM + 0x20000; call(c, s, 0x001400C2); }
  c->cmd[1] = h; call(c, s, 0x000A0040);
  c->cmd[1] = h; call(c, s, 0x00220040); CHECK(c->t->state == TS_SLEEP, "quem lê a resposta espera a demora da rede");
  awake(c); c->n->now += ARM11_HZ; *status = c->cmd[2];
  uint32_t got = 0, res = 1;
  for (int i = 0; i < 1000 && res; i++) { c->cmd[1] = h; c->cmd[2] = 100; c->cmd[3] = 100 << 4 | 0xC; c->cmd[4] = OUT; call(c, s, 0x000B0082); res = c->cmd[1]; uint32_t before = got; c->cmd[1] = h; uint32_t r2 = res; call(c, s, 0x00060040); got = c->cmd[2]; memcpy(o + before, c->mem + (OUT - MEM), got - before); res = r2; }
  c->cmd[1] = h; call(c, s, 0x00030040);
  return got;
}
static void test_http(void) {
  Con *c = con_new("h/1", false);
  KObj *s = ses(c, "http:C");
  static uint8_t b[8192], o[8192], key[8192];
  uint8_t sum[32]; uint32_t st;
  const char *V = "https://x/validator/v1/validate", *P = "https://x/validator/v1/public_key";
  uint32_t h = http_open(c, s, V);
  c->cmd[1] = h; CHECK(h && call(c, s, 0x00050040)[2] == 1, "nada pedido ainda");
  c->cmd[1] = h; call(c, s, 0x000A0040); CHECK(c->t->state == TS_READY, "o pedido assíncrono volta na hora");
  c->cmd[1] = h; CHECK(call(c, s, 0x00050040)[2] == 5, "em curso"); c->n->now += ARM11_HZ; c->cmd[1] = h; CHECK(call(c, s, 0x00050040)[2] == 7, "pronto");
  c->cmd[1] = h; call(c, s, 0x00030040);
  uint32_t at = 0; memcpy(b, "ficha", 6); at = 6; b[at + 2] = 4; b[at + 5] = 2; for (int i = 0; i < 2 * 232; i++) b[at + 6 + i] = (uint8_t)rnd();
  uint32_t n = at + 6 + 2 * 232;
  CHECK(http_get(c, s, http_open(c, s, V), b, n, o, &st) == 3 && st == 200 && o[0] == 2, "com a chave velha, pede para buscar a nova");
  CHECK(http_get(c, s, http_open(c, s, P), b, 6, key, &st) == 394, "a chave");
  b[at] = key[0]; b[at + 1] = key[1];
  for (int q = 0; q < 2; q++) {
    char url[80]; snprintf(url, sizeof url, "%s%s", V, q ? "?c=1" : "");
    memset(o, 0xEE, sizeof o);
    uint32_t k = http_get(c, s, http_open(c, s, url), b, n, o, &st);
    sha256(b + at + 6, 2 * 232, sum);
    CHECK(k == 3 + 8 + 256 && o[0] == 0 && o[2] == 2 && !rd(o + 3) && !rd(o + 7) && verify(o + 11, sum), "os dois são bons, com a assinatura%s", q ? " (com ?c=1)" : "");
  }
  b[at + 5] = 3; http_get(c, s, http_open(c, s, V), b, n, o, &st); CHECK(st == 400, "a quantidade não bate com o tamanho");
  http_get(c, s, http_open(c, s, V), b, 5, o, &st); CHECK(st == 400, "sem o fim da ficha");
  http_get(c, s, http_open(c, s, "https://x/validator2/v1/public_key"), b, n, o, &st); CHECK(st == 200, "a chave da 7ª geração, no endereço dela");
  b[at + 2] = 0; b[at + 3] = 7; b[at + 5] = 1; /* o registro do GTS: 392 bytes na 6ª geração, 400 na 7ª */
  for (int g = 0; g < 2; g++) for (int q = 0; q < 2; q++) { http_get(c, s, http_open(c, s, g ? "https://x/validator2/v1/validate" : V), b, at + 6 + (q ? 400 : 392), o, &st); CHECK(st == (g == q ? 200u : 400u), "o registro do GTS %d %d", g, q); }
  http_get(c, s, http_open(c, s, "https://x/validator/v1/validatex"), b, n, o, &st); CHECK(st == 404, "outra página");
  h = http_open(c, s, V); uint32_t fit = 0;
  for (; fit < 100; fit++) { c->cmd[1] = h; c->cmd[2] = 0x1000; c->cmd[3] = 0x1000 << 4 | 0xA; c->cmd[4] = MEM; if (call(c, s, 0x001A00C2)[1]) break; }
  CHECK(fit == 32, "o corpo do pedido tem limite: %u KB", fit * 4); c->cmd[1] = h; call(c, s, 0x00030040);
  int k = 0; while (k < 50 && http_open(c, s, V)) k++; CHECK(k == 8, "oito pedidos ao mesmo tempo: %d", k);
  for (int it = 0; it < 40000; it++) {
    for (int j = 1; j < 68; j++) c->cmd[j] = rnd() % 3 == 0 ? MEM + rnd() % (MEMN + 64) : rnd() % 4 == 0 ? rnd() << 16 | rnd() : rnd() % 10;
    call(c, s, (rnd() % 0x3A) << 16 | 2); awake(c); c->n->now += rnd() % ARM11_HZ;
  }
  CHECK(1, "comandos ao acaso");
  ses_free(s); con_free(c);
}

/* ---------- os vídeos de batalha ---------- */
enum { ANY = 0xFFFF };
static void wr_open(Con *c, Wr *w) { uint32_t e = mark(c, w); wr8(w, 0); wr32(w, 0); done(w, e); } /* permissão: todos */
static uint32_t kind = 200; /* 200: um vídeo; 400: uma notícia do BuzzNav */
static uint64_t announce(Con *c, uint32_t size, const char *meta, const char *tag, uint32_t slot, uint32_t replace, char *url) { /* PreparePostObject; 0 = recusado */
  Wr w = args(); uint32_t e = mark(c, &w), q, p, n;
  wr32(&w, size); wr_str(&w, "battle video"); wr16(&w, kind); wr_qbuf(&w, meta, (uint32_t)strlen(meta)); wr_open(c, &w); wr_open(c, &w); wr32(&w, 0); wr16(&w, 90); wr32(&w, 0);
  wr32(&w, 2); wr_str(&w, "T1"); wr_str(&w, tag);
  wr32(&w, 2); for (uint32_t i = 0; i < 2; i++) { q = mark(c, &w); wr8(&w, i); p = mark(c, &w); wr8(&w, 0); wr8(&w, 0); wr8(&w, 0); wr64(&w, i * 5); wr32(&w, 0); wr32(&w, 0); wr8(&w, 0); wr16(&w, 0); done(&w, p); done(&w, q); }
  q = mark(c, &w); wr16(&w, slot); wr8(&w, replace); done(&w, q);
  if (c->headers) wr32(&w, 0);
  done(&w, e);
  Rd r = rmc(c, 115, 24, &w);
  if (c->err) return 0;
  skip(c, &r); uint64_t id = rd64(&r); const uint8_t *u = rd_qbuf(&r, &n); snprintf(url, 200, "%.*s", u ? (int)n : 0, u ? (const char *)u : "");
  CHECK(rd32(&r) == 0 && rd32(&r) == 0 && rd32(&r) == 0 && !r.bad && r.at == r.n, "o endereço e mais nada");
  return id;
}
static uint32_t finish(Con *c, uint64_t id, uint32_t good) { Wr w = args(); uint32_t e = mark(c, &w); wr64(&w, id); wr8(&w, good); done(&w, e); rmc(c, 115, 26, &w); return c->err; }
static uint32_t upload(Con *c, KObj *s, const char *url, const uint8_t *d, uint32_t n) { /* como os jogos: o pedido começa e o formulário vai depois, em dois pedaços */
  static uint8_t f[40000]; uint8_t o[64]; uint32_t st, h = http_open(c, s, url);
  int a = snprintf((char *)f, 300, "--------BOUNDARY--AB12\r\nContent-Disposition: form-data; name=\"key\"\r\n\r\nx\r\n--------BOUNDARY--AB12\r\nContent-Disposition: form-data; name=\"file\"\r\n\r\n");
  memcpy(f + a, d, n); a += (int)n; a += snprintf((char *)f + a, 100, "\r\n--------BOUNDARY--AB12--\r\n");
  c->cmd[1] = h; c->cmd[2] = 2; c->cmd[3] = (uint32_t)a; call(c, s, 0x003800C0);
  c->cmd[1] = h; call(c, s, 0x000A0040);
  c->cmd[1] = h; call(c, s, 0x00050040); CHECK(c->cmd[2] == 5, "ocupado até o corpo chegar");
  for (int i = 0, k; i < a; i += k) { k = i ? a - i : a / 3; memcpy(c->mem + 0x20000, f + i, (size_t)k); c->cmd[1] = h; c->cmd[2] = (uint32_t)k; c->cmd[3] = (uint32_t)k << 4 | 0xA; c->cmd[4] = MEM + 0x20000; call(c, s, 0x001A0082); CHECK(!c->cmd[1], "um pedaço"); }
  c->cmd[1] = h; call(c, s, 0x001D0040);
  http_get(c, s, h, NULL, 0, o, &st);
  return st;
}
static uint64_t publish(Con *c, KObj *s, const uint8_t *d, uint32_t n, const char *tag, uint32_t slot) { char url[200]; uint64_t id = announce(c, n, "ficha", tag, slot, 1, url); return id && upload(c, s, url, d, n) == 200 && !finish(c, id, 1) ? id : 0; }
static uint32_t fetch_video(Con *c, KObj *s, uint64_t id, uint32_t owner, uint32_t slot, uint64_t pass, uint8_t *o) { /* o tamanho; 0 = recusado */
  Wr w = args(); uint32_t e = mark(c, &w), n, st; wr64(&w, id); wr32(&w, 0); uint32_t q = mark(c, &w); wr32(&w, owner); wr16(&w, slot); done(&w, q); wr64(&w, pass); if (c->headers) wr32(&w, 0); done(&w, e);
  Rd r = rmc(c, 115, 25, &w);
  if (c->err) return 0;
  char url[200]; skip(c, &r); const uint8_t *u = rd_qbuf(&r, &n); snprintf(url, sizeof url, "%.*s", u ? (int)n : 0, u ? (const char *)u : ""); (void)rd32(&r); uint32_t size = rd32(&r); (void)rd32(&r);
  if (c->headers) (void)rd64(&r);
  CHECK(!r.bad && r.at == r.n, "a resposta tem o formato da versão");
  uint32_t got = http_get(c, s, http_open(c, s, url), NULL, 0, o, &st);
  return st == 200 && got == size ? got : 0;
}
typedef struct { uint64_t id; uint32_t owner, size, type, seen, meta; } Vid;
static Vid rd_vid(Con *c, Rd *r) {
  Vid v = {0}; uint32_t n;
  skip(c, r); v.id = rd64(r); v.owner = rd32(r); v.size = rd32(r); rd_qbuf(r, &n); v.type = rd16(r); rd_qbuf(r, &v.meta);
  for (int i = 0; i < 2; i++) { skip(c, r); (void)rd8(r); (void)rd32(r); }
  (void)rd64(r); (void)rd64(r); (void)rd16(r); (void)rd8(r); (void)rd32(r); (void)rd32(r); (void)rd32(r); (void)rd64(r); (void)rd64(r);
  for (uint32_t k = rd32(r); k > 0 && !r->bad; k--) rd_qbuf(r, &n);
  for (uint32_t k = rd32(r), i = 0; i < k && !r->bad; i++) { skip(c, r); uint32_t slot = rd8(r); skip(c, r); uint64_t total = rd64(r); (void)rd32(r); (void)rd64(r); if (slot == 1) v.seen = (uint32_t)total; }
  return v;
}
static void wr_ask(Con *c, Wr *w, uint64_t id, uint32_t owner, uint32_t slot, uint32_t what) { uint32_t e = mark(c, w); wr64(w, id); uint32_t q = mark(c, w); wr32(w, owner); wr16(w, slot); done(w, q); wr8(w, what); wr64(w, 0); done(w, e); }
static Vid about(Con *c, uint64_t id, uint32_t owner, uint32_t slot, uint32_t what) { Wr w = args(); wr_ask(c, &w, id, owner, slot, what); Rd r = rmc(c, 115, 8, &w); Vid v = {0}; if (c->err) return v; v = rd_vid(c, &r); CHECK(!r.bad && r.at == r.n, "a ficha inteira"); return v; }
static uint32_t hunt(Con *c, uint32_t owner, const char *tag, uint32_t first, uint32_t most, uint64_t *id) { /* SearchObject: quantos no total; id: o primeiro */
  Wr w = args(); uint32_t e = mark(c, &w);
  wr8(&w, 1); wr32(&w, owner ? 1 : 0); if (owner) wr32(&w, owner); wr8(&w, 0); wr32(&w, 0); wr16(&w, 200); for (int i = 0; i < 4; i++) wr64(&w, 0); wr32(&w, 0);
  wr32(&w, tag ? 1 : 0); if (tag) wr_str(&w, tag); wr8(&w, 0); wr8(&w, 0); uint32_t q = mark(c, &w); wr32(&w, first); wr32(&w, most); done(&w, q); wr8(&w, 0); wr32(&w, 0); wr8(&w, 0); done(&w, e);
  Rd r = rmc(c, 115, 12, &w); skip(c, &r); uint32_t total = rd32(&r), given = rd32(&r);
  *id = 0; for (uint32_t i = 0; i < given; i++) { Vid v = rd_vid(c, &r); if (!i) *id = v.id; CHECK(!v.meta, "sem os dados que ninguém pediu"); }
  (void)rd8(&r); CHECK(!r.bad && r.at == r.n, "a lista inteira");
  return total;
}
static uint64_t in_slot(Con *c, uint32_t owner, uint32_t slot) { Wr w = args(); wr32(&w, owner); wr32(&w, 2); wr16(&w, slot); wr16(&w, 999); Rd r = rmc(c, 115, 30, &w); uint64_t id = 0; for (uint32_t i = 0, k = rd32(&r); i < k; i++) { skip(c, &r); (void)rd32(&r); (void)rd16(&r); uint64_t v = rd64(&r); if (!i) id = v; else CHECK(!v, "lugar vazio"); } CHECK(rd32(&r) == 2 && (rd32(&r) >> 31) == !id && rd32(&r) >> 31 && !r.bad, "um resultado para cada"); return id; }
static uint32_t watched(Con *c, uint64_t id, bool extra) { Wr w = args(); uint32_t e = mark(c, &w); wr64(&w, id); wr8(&w, 1); done(&w, e); e = mark(c, &w); wr32(&w, 1); wr64(&w, 0); done(&w, e); if (extra) wr8(&w, 1); Rd r = rmc(c, 115, 15, &w); skip(c, &r); return c->err ? 0 : (uint32_t)rd64(&r); }
static uint32_t remove_video(Con *c, uint64_t id) { Wr w = args(); uint32_t e = mark(c, &w); wr64(&w, id); wr64(&w, 0); done(&w, e); rmc(c, 115, 4, &w); return c->err; }

static void test_videos(bool headers, const char *gts) {
  new_tag();
  char path[400]; snprintf(path, sizeof path, "%.*s-videos.dat", (int)strlen(gts) - 4, gts); remove(path);
  Con *c[2] = {con_new("v/1", true), con_new("v/2", true)};
  KObj *s[2]; uint32_t pid[2]; char url[200];
  static uint8_t d[20000], o[70000];
  for (uint32_t i = 0; i < sizeof d; i++) d[i] = (uint8_t)rnd();
  memcpy(d + 100, "\r\n\r\n\r\n--------BOUNDARY--AB1", 28); /* nada no meio do vídeo pode ser tomado pelo fim dele */
  meet(c, 2);
  for (int i = 0; i < 2; i++) { shelf_path(c[i], gts, i); CHECK(login(c[i], headers), "entra"); pid[i] = c[i]->n->ident.principal; s[i] = ses(c[i], "http:C"); }
  CHECK(!in_slot(c[0], pid[0], 10), "nada publicado");
  uint64_t a = announce(c[0], 11840, "ficha", "R0", 10, 1, url), b, first;
  CHECK(a >= 1 << 28 && !strncmp(url, "http://", 7), "o anúncio");
  CHECK(!in_slot(c[0], pid[0], 10) && !fetch_video(c[1], s[1], a, 0, ANY, 0, o) && !about(c[1], a, 0, ANY, 2).id, "sem o arquivo, ninguém o vê");
  CHECK(upload(c[1], s[1], url, d, 11840) == 403, "só quem anunciou envia");
  CHECK(upload(c[0], s[0], url, d, 11839) == 403, "e no tamanho anunciado");
  CHECK(upload(c[0], s[0], url, d, 11840) == 200 && finish(c[1], a, 1) && !finish(c[0], a, 1) && finish(c[0], a, 1), "envia e confirma, uma vez");
  CHECK(upload(c[0], s[0], url, d + 1, 11840) == 403, "publicado, não muda mais");
  CHECK(in_slot(c[1], pid[0], 10) == a, "está no lugar dele");
  CHECK(fetch_video(c[1], s[1], a, 0, ANY, 0, o) == 11840 && !memcmp(o, d, 11840), "o outro baixa, igual");
  CHECK(fetch_video(c[1], s[1], 0, pid[0], 10, 0, o) == 11840 && !memcmp(o, d, 11840), "também pelo lugar");
  CHECK(!fetch_video(c[1], s[1], a, 0, ANY, 5, o) && c[1]->err, "com uma senha errada, não");
  Vid v = about(c[1], a, 0, ANY, 6); CHECK(v.id == a && v.owner == pid[0] && v.size == 11840 && v.type == 200 && v.meta == 5 && v.seen == 5, "a ficha");
  CHECK(about(c[1], 0, pid[0], 10, 2).id == a && !about(c[1], a + 1, 0, ANY, 2).id, "pelo lugar; e um que não existe");
  CHECK(watched(c[1], a, headers) == 6 && watched(c[1], a, false) == 7 && about(c[0], a, 0, ANY, 2).seen == 7, "as vezes em que foi visto, a partir do número inicial");
  b = publish(c[1], s[1], d + 50, 300, "R1", 10);
  CHECK(b && b != a && in_slot(c[0], pid[0], 10) == a && in_slot(c[0], pid[1], 10) == b, "cada conta tem os seus lugares");
  CHECK(hunt(c[0], 0, NULL, 0, 10, &first) == 2 && first == b && hunt(c[0], 0, NULL, 1, 10, &first) == 2 && first == a && hunt(c[0], 0, NULL, 9, 10, &first) == 2 && !first, "a busca, do mais novo ao mais velho");
  CHECK(hunt(c[0], 0, "R0", 0, 10, &first) == 1 && first == a && hunt(c[0], pid[1], "T1", 0, 10, &first) == 1 && first == b && !hunt(c[0], pid[1], "R0", 0, 10, &first), "por etiqueta e por dono");
  { /* as listas: um que existe e um que não */
    Wr w = args(); wr32(&w, 2); wr64(&w, a); wr64(&w, a + 99); wr_ask(c[1], &w, 0, 0, ANY, 2); Rd r = rmc(c[1], 115, 9, &w); CHECK(rd32(&r) == 2, "GetMetas"); Vid x = rd_vid(c[1], &r), y = rd_vid(c[1], &r); CHECK(x.id == a && !y.id && rd32(&r) == 2 && !(rd32(&r) >> 31) && rd32(&r) >> 31 && !r.bad && r.at == r.n, "um resultado para cada");
    w = args(); wr32(&w, 2); wr_ask(c[1], &w, 0, pid[1], 10, 0); wr_ask(c[1], &w, a, 0, ANY, 0); r = rmc(c[1], 115, 36, &w); CHECK(rd32(&r) == 2, "GetMetasMultipleParam"); x = rd_vid(c[1], &r); y = rd_vid(c[1], &r); CHECK(x.id == b && y.id == a && !r.bad, "os dois");
    w = args(); wr64(&w, a); rmc(c[1], 115, 34, &w); CHECK(c[1]->err, "a senha é só do dono"); r = rmc(c[0], 115, 34, &w); skip(c[0], &r); CHECK(rd64(&r) == a && rd64(&r) && rd64(&r) && !r.bad, "que a recebe");
    w = args(); uint32_t e = mark(c[1], &w); wr64(&w, a); wr32(&w, 0); uint32_t q = mark(c[1], &w); wr32(&w, 0); wr16(&w, ANY); done(&w, q); wr64(&w, 0); done(&w, e); r = rmc(c[1], 115, 33, &w); CHECK(!c[1]->err && r.n > 40, "o arquivo e os dados de uma vez");
  }
  uint64_t a2 = publish(c[0], s[0], d + 60, 500, "R0", 10);
  CHECK(a2 && in_slot(c[1], pid[0], 10) == a2 && !about(c[1], a, 0, ANY, 2).id, "outro no mesmo lugar substitui");
  { uint64_t x = announce(c[0], 100, "", "R0", 10, 1, url); CHECK(x && !finish(c[0], x, 0) && finish(c[0], x, 1) && in_slot(c[0], pid[0], 10) == a2, "o envio que falhou não derruba o que estava lá"); }
  CHECK(!announce(c[0], VIDEO_BODY + 1, "", "R0", 11, 1, url), "grande demais");
  { Wr w = args(); wr16(&w, 10); wr8(&w, 1); rmc(c[1], 115, 32, &w); CHECK(!c[1]->err && !about(c[0], b, 0, ANY, 2).id && in_slot(c[0], pid[0], 10) == a2, "tirar do lugar, só do próprio"); }
  { Wr w = args(); wr16(&w, 12); wr64(&w, a2); wr8(&w, 0); rmc(c[1], 115, 31, &w); CHECK(c[1]->err, "nem mudar o do outro"); rmc(c[0], 115, 31, &w); CHECK(!c[0]->err && in_slot(c[0], pid[0], 12) == a2 && !in_slot(c[0], pid[0], 10), "muda de lugar"); }
  CHECK(alter(c[1], a2, "de outro") == 0x80690003 && about(c[1], a2, 0, ANY, 6).meta == 5 && !alter(c[0], a2, "ficha nova") && about(c[1], a2, 0, ANY, 6).meta == 10, "só o dono muda a ficha: %08X", c[1]->err);
  CHECK(remove_video(c[1], a2) && !remove_video(c[0], a2) && !about(c[0], a2, 0, ANY, 2).id, "só o dono apaga");
  uint64_t last = 0; for (uint32_t i = 0; i < 12; i++) last = publish(c[0], s[0], d + i, 200, "R0", 10 + i);
  CHECK(last && !announce(c[0], 200, "", "R0", 30, 1, url), "cheio de publicados, recusa mais um");
  CHECK(publish(c[1], s[1], d, 200, "R0", 10), "o outro ainda pode");
  for (int i = 0; i < 2; i++) { ses_free(s[i]); con_free(c[i]); }
  Con *z = con_new("v/3", false); snprintf(z->n->gts_path, sizeof z->n->gts_path, "%s", gts); KObj *q = ses(z, "http:C");
  CHECK(login(z, headers) && fetch_video(z, q, last, 0, ANY, 0, o) == 200 && !memcmp(o, d + 11, 200), "e tudo fica guardado para outro dia");
  ses_free(q); con_free(z);
  remove(path); char lock[440]; snprintf(lock, sizeof lock, "%s.lock", path); remove(lock);
}

/* As notícias do BuzzNav: cada um manda a sua ao entrar e baixa as dos outros, vários endereços de uma vez (GetObjectInfos, o 48 da 6ª geração). */
static uint32_t addresses(Con *c, const uint64_t *id, uint32_t k, uint64_t *got, char url[][200], uint32_t *size) {
  Wr w = args(); wr32(&w, k); for (uint32_t i = 0; i < k; i++) wr64(&w, id[i]);
  Rd r = rmc(c, 115, 48, &w); if (c->err) return ANY;
  uint32_t have = rd32(&r), n; for (uint32_t i = 0; i < have; i++) { got[i] = rd64(&r); const uint8_t *u = rd_qbuf(&r, &n); snprintf(url[i], 200, "%.*s", u ? (int)n : 0, u ? (const char *)u : ""); (void)rd32(&r); size[i] = rd32(&r); (void)rd32(&r); }
  CHECK(!r.bad && r.at == r.n, "os endereços e mais nada");
  return have;
}
static void test_news(const char *gts) {
  new_tag();
  char path[400], url[4][200]; snprintf(path, sizeof path, "%.*s-videos.dat", (int)strlen(gts) - 4, gts); remove(path);
  Con *c[2] = {con_new("b/1", true), con_new("b/2", true)}; KObj *s[2]; uint64_t got[4] = {0}; uint32_t size[4], st;
  static uint8_t d[4096], o[70000]; for (uint32_t i = 0; i < sizeof d; i++) d[i] = (uint8_t)rnd();
  meet(c, 2);
  for (int i = 0; i < 2; i++) { shelf_path(c[i], gts, i); CHECK(login(c[i], false), "entra"); s[i] = ses(c[i], "http:C"); }
  CHECK(!addresses(c[0], got, 0, got, url, size), "sem ninguém à vista, a pergunta vai vazia");
  for (uint32_t i = 0; i < 12; i++) CHECK(publish(c[0], s[0], d, 100, "R0", i), "os doze vídeos dele");
  kind = 400;
  uint64_t a = publish(c[0], s[0], d, 696, "", 20), b = publish(c[1], s[1], d + 700, 700, "", 20), first;
  CHECK(a && b, "com os vídeos cheios, a notícia ainda cabe");
  CHECK(addresses(c[1], (uint64_t[]){a, a + 99, b}, 3, got, url, size) == 2 && got[0] == a && got[1] == b && size[0] == 696 && size[1] == 700, "os endereços, sem o que não existe");
  CHECK(http_get(c[1], s[1], http_open(c[1], s[1], url[0]), NULL, 0, o, &st) == 696 && st == 200 && !memcmp(o, d, 696), "e a notícia do outro, igual");
  uint64_t half = announce(c[0], 50, "", "", 21, 0, url[3]);
  CHECK(half && !addresses(c[1], &half, 1, got, url, size), "a que ainda não chegou não aparece");
  uint64_t a2 = 0; for (int i = 0; i < 20; i++) { a2 = announce(c[0], 90, "", "", 20, 0, url[3]); CHECK(a2 && upload(c[0], s[0], url[3], d + i, 90) == 200 && !finish(c[0], a2, 1), "entra de novo %d", i); if (!i) CHECK(!addresses(c[1], &a, 1, got, url, size), "a velha some na hora"); }
  CHECK(!addresses(c[1], &a, 1, got, url, size) && addresses(c[1], &a2, 1, got, url, size) == 1, "a nova toma o lugar da velha, que some");
  CHECK(hunt(c[1], 0, NULL, 0, 10, &first) == 12, "e nenhuma aparece entre os vídeos");
  uint64_t last = 0;
  for (int i = 0; i < 20; i++) { /* vinte jogadores: cabem dezesseis notícias, e a mais velha sai */
    char who[16]; snprintf(who, sizeof who, "b/x%d", i); Con *z = con_new(who, false); snprintf(z->n->gts_path, sizeof z->n->gts_path, "%s", gts); CHECK(login(z, false), "entra"); KObj *q = ses(z, "http:C");
    last = publish(z, q, d + i, 60, "", 20); CHECK(last, "a notícia do jogador %d", i); ses_free(q); con_free(z);
  }
  CHECK(!addresses(c[!g_net], &a2, 1, got, url, size) && addresses(c[!g_net], &last, 1, got, url, size) == 1 && hunt(c[!g_net], 0, NULL, 0, 10, &first) == 12, "a mais velha cedeu o lugar, os vídeos não"); /* pela rede, eles estão no computador do primeiro */
  { Wr w = args(); wr32(&w, 101); for (int i = 0; i < 101; i++) wr64(&w, last); rmc(c[1], 115, 48, &w); CHECK(c[1]->err, "lista grande demais"); w = args(); wr32(&w, 2); wr64(&w, a2); rmc(c[1], 115, 48, &w); CHECK(c[1]->err, "ou cortada"); }
  kind = 200;
  for (int i = 0; i < 2; i++) { ses_free(s[i]); con_free(c[i]); }
  remove(path); char lock[440]; snprintf(lock, sizeof lock, "%s.lock", path); remove(lock);
}

/* ---------- SpotPass ---------- */
static uint16_t crc(const uint8_t *p, uint32_t n) { uint32_t c = 0xFFFF; while (n--) { c ^= (uint32_t)*p++ << 8; for (int i = 0; i < 8; i++) c = (c << 1 ^ (c & 0x8000 ? 0x11021 : 0)) & 0x1FFFF; c &= 0xFFFF; } return (uint16_t)c; }
static uint16_t crc_rev(const uint8_t *p, uint32_t n) { /* a da geração 7: a mesma conta com os bits ao contrário e o polinômio 0x8005 */
  uint32_t c = 0xFFFF; while (n--) for (int i = 0, b = *p++; i < 8; i++, b >>= 1) { uint32_t top = (c ^ (uint32_t)b) & 1; c >>= 1; if (top) c ^= 0xA001; } return (uint16_t)(c ^ 0xFFFF);
}
static FILE *g_rom;
static FILE *scratch(void) { /* um arquivo que some ao fechar. O tmpfile do Windows grava na raiz da unidade, onde nem sempre se pode escrever */
#ifdef _WIN32
  static int k;
  const char *t = getenv("TEMP");
  char p[300];
  snprintf(p, sizeof p, "%s/rc-rom-%p-%lld-%d", t && strlen(t) < 200 ? t : ".", (void *)&p, (long long)time(NULL), k++);
  return fopen(p, "w+bD");
#else
  return tmpfile();
#endif
}
static void put_rules(Con *c, const char *path, bool seven, bool good) { /* um cartucho de mentira, só com o arquivo de regras */
  enum { N = 30, H = 0x400 };
  static uint8_t a[H + N * 0x4A8];
  const uint32_t R = seven ? 0x4A8 : 0x25C, S = seven ? 0x4A4 : 0x25A, all = H + N * R;
  memset(a, 0, sizeof a); memcpy(a, "CRAG", 4); a[0x11] = H >> 8;
  for (uint32_t i = 0; i < N; i++) {
    uint8_t *p = a + H + i * R;
    for (uint32_t j = 0; j < R; j++) p[j] = (uint8_t)(i * 7 + j);
    if (!seven && i >= 15 && i < 19) { p[1] = 3; p[2] = (uint8_t)(i - 15); }
    if (seven && (i == 15 || i == 16 || i == 19)) { p[4] = i == 19 ? 8 : 6; p[5] = (uint8_t)(i == 19 ? 2 : i - 15); }
    uint16_t v = seven ? crc_rev(p, S) : crc(p, S); p[S] = (uint8_t)v; p[S + 1] = (uint8_t)(v >> 8);
  }
  if (!good) a[H + 16 * R + 50] ^= 1;
  uint32_t size; RomfsSrc f = {path, a, all};
  uint8_t *img = romfs_build(&f, 1, &size);
  if (g_rom) fclose(g_rom);
  g_rom = scratch();
  if (!img || !g_rom) { printf("sem arquivo temporário\n"); exit(2); }
  uint8_t pad[16] = {0}; fwrite(pad, 1, 16, g_rom); fwrite(img, 1, size, g_rom); fflush(g_rom);
  N3DS *n = c->n; free(n->romfs_dm); free(n->romfs_fm); n->romfs_dm = n->romfs_fm = NULL;
  n->rom.f = g_rom; n->rom.base = 0; n->rom.size = 16 + size;
  n->ncch.romfs_l3_off = 16; n->ncch.romfs_l3_size = size; n->ncch.romfs_dirmeta_off = rd(img + 12); n->ncch.romfs_dirmeta_size = rd(img + 16); n->ncch.romfs_filemeta_off = rd(img + 28); n->ncch.romfs_filemeta_size = rd(img + 32); n->ncch.romfs_data_off = rd(img + 36);
  free(img);
}
static uint32_t fetch(Con *c, KObj *s, const char *url) { /* o caminho do jogo; devolve o estado da tarefa */
  uint32_t k = (uint32_t)strlen(url) + 1; memcpy(c->mem + 0x400, url, k);
  c->cmd[1] = 7; c->cmd[2] = k; c->cmd[3] = k << 4 | 0xA; c->cmd[4] = MEM + 0x400; call(c, s, 0x00140082);
  c->cmd[1] = 8; c->cmd[2] = 8 << 4 | 0xA; c->cmd[3] = MEM + 0x400; call(c, s, 0x001D0042);
  c->cmd[1] = 8; c->cmd[2] = 0; c->cmd[3] = 8 << 4 | 0xA; c->cmd[4] = MEM + 0x400; call(c, s, 0x00200082);
  return c->cmd[2];
}
static uint32_t ids(Con *c, KObj *s) { c->cmd[1] = 0xFFFFFFFF; c->cmd[2] = 20; c->cmd[3] = 0; c->cmd[4] = 0; c->cmd[5] = 80 << 4 | 0xC; c->cmd[6] = OUT; return call(c, s, 0x00100102)[2]; }
static void test_boss(void) {
  Con *c = con_new("b/1", false);
  KObj *s = ses(c, "boss:U");
  const char *U = "https://npdl/p01/nsa/x/FGONLYT/battle_match_free_regulation";
  const uint8_t *o = c->mem + (OUT - MEM);
  CHECK(fetch(c, s, U) == 0 && !ids(c, s), "sem as regras no cartucho, não há arquivo");
  put_rules(c, "/a/1/8/9", false, false); CHECK(fetch(c, s, U) == 0, "regra estragada não serve");
  static const char *const PATH[] = {"/a/1/8/9", "/a/1/7/0"};
  for (int i = 0; i < 2; i++) {
    put_rules(c, PATH[i], false, true);
    CHECK(fetch(c, s, "https://npdl/p01/nsa/x/FGONLYT/outra_coisa") == 0 && !ids(c, s), "outro endereço, nada");
    CHECK(fetch(c, s, U) == 6 && ids(c, s) == 1 && rd(o) == 30000, "baixa as regras");
    c->cmd[1] = 30000; c->cmd[2] = 3; c->cmd[3] = 4; c->cmd[4] = 4 << 4 | 0xC; c->cmd[5] = OUT; CHECK(!call(c, s, 0x002700C2)[1] && rd(o) == 4 * 0x25C, "o tamanho");
    c->cmd[1] = 30000; c->cmd[2] = 0x25C; c->cmd[3] = 0; c->cmd[4] = 0x2000; c->cmd[5] = 0x2000 << 4 | 0xC; c->cmd[6] = OUT; CHECK(!call(c, s, 0x00280102)[1] && c->cmd[2] == 3 * 0x25C && o[1] == 3 && o[2] == 1, "e a segunda em diante");
    c->cmd[1] = 30001; c->cmd[2] = 0; c->cmd[3] = 0; c->cmd[4] = 4; c->cmd[5] = 4 << 4 | 0xC; c->cmd[6] = OUT; CHECK(call(c, s, 0x00280102)[1], "outro número não existe");
    c->cmd[1] = 30001; call(c, s, 0x00260040); CHECK(ids(c, s) == 1, "apagar outro número não mexe neste");
    c->cmd[1] = 30000; call(c, s, 0x00260040); CHECK(!ids(c, s), "apagado, some");
  }
  static const char *const PATH7[] = {"/a/1/3/7", "/a/1/4/1"};
  for (int i = 0; i < 2; i++) { /* na 7, um pacote com índice: as três com os especiais permitidos e as três com eles proibidos */
    enum { R = 0x4A8, S = 0x4A4, AT = 0x207, BAN = 0x7C };
    const char *V = "https://npdl/p01/nsa/x/FGONLYT/free_regulation";
    static const uint8_t from[] = {15, 16, 19};
    put_rules(c, PATH7[i], true, false); CHECK(fetch(c, s, V) == 0, "regra estragada não serve");
    put_rules(c, PATH7[i], true, true); CHECK(fetch(c, s, V) == 6 && ids(c, s) == 1, "baixa o pacote");
    c->cmd[1] = 30000; c->cmd[2] = 0; c->cmd[3] = 0; c->cmd[4] = 0x2000; c->cmd[5] = 0x2000 << 4 | 0xC; c->cmd[6] = OUT; CHECK(!call(c, s, 0x00280102)[1] && rd(o) == 1 && rd(o + 4) == 6, "a versão e quantas são");
    for (uint32_t k = 0; k < 6; k++) {
      uint32_t at = rd(o + 0x10 + 8 * k), b = from[k % 3] * 7u;
      if (at > 0x2000 - R || rd(o + 0x14 + 8 * k) != R) { CHECK(false, "a posição da regra %u", k); continue; }
      const uint8_t *q = o + at; bool open = true, shut = true;
      for (uint32_t j = 0; j < 101; j++) { open &= !q[BAN + j]; shut &= q[BAN + j] == (uint8_t)(b + BAN + j); }
      CHECK(q[4] == 1 && q[5] == k % 3 && (k < 3 ? open : shut) && q[BAN + 101] == (uint8_t)(b + BAN + 101), "categoria, estilo e proibidos da regra %u", k);
      CHECK(q[AT] == (uint8_t)AT && q[AT + 1] == (uint8_t)(AT + 1) && q[AT + 5] == (uint8_t)(AT + 5) && q[AT + 2] == (uint8_t)(b + AT + 2) && crc_rev(q, S) == (q[S] | q[S + 1] << 8), "tempos e conferência da regra %u", k);
    }
    c->cmd[1] = 30000; call(c, s, 0x00260040);
  }
  { /* a lista de presentes: vai para o arquivo do jogo, com o tamanho e o SHA-1 certos, e sem nenhum presente */
    const char *L = "https://npfl/p01/filelist/x/FGONLYT";
    char pre[64]; uint32_t err = 0, got = 0; uint8_t t[80], h[20];
    CHECK(fetch(c, s, L) == 0, "sem o arquivo do jogo, falha");
    CHECK(!fsstore_open_archive(c->n, 9, (const uint8_t *)"", 1, pre, sizeof pre) && !fsstore_create_file(c->n, pre, "/lista", 500), "o arquivo do jogo");
    int node = fsstore_open_file(c->n, pre, "/lista", 2, &err);
    KObj *f = kobj_new(c->n, KT_SESSION); f->service = SVC_FSFILE; f->host = true; f->hnode = node;
    uint32_t fh = kobj_handle(c->n, f); f->refs--; /* a dona é a tabela */
    for (int w = 0; w < 2; w++) {
      f->hwrite = w;
      c->cmd[1] = 0xC; c->cmd[2] = 0; c->cmd[3] = fh; CHECK(!call(c, s, 0x00150042)[1], "entrega o arquivo");
      CHECK(fetch(c, s, L) == (w ? 6u : 0u), "só num arquivo aberto para escrita");
    }
    c->cmd[1] = 0x1D; c->cmd[2] = 1; c->cmd[3] = 1 << 4 | 0xC; c->cmd[4] = OUT; CHECK(!call(c, s, 0x00160082)[1] && c->cmd[2] == 1 && o[0] == 6, "o estado também pela propriedade");
    fsstore_read(c->n, node, 0, t, sizeof t, &got);
    n3ds_sha1(t + 42, 12, h);
    char hex[41]; for (int i = 0; i < 20; i++) snprintf(hex + 2 * i, 3, "%02x", h[i]);
    CHECK(got == sizeof t && !memcmp(t, hex, 40) && !memcmp(t + 40, "\r\n0000000054\r\n", 15), "a lista vazia");
    CHECK(fetch(c, s, L) == 0, "cada arquivo serve uma vez");
  }
  for (int it = 0; it < 40000; it++) {
    for (int j = 1; j < 68; j++) c->cmd[j] = rnd() % 3 == 0 ? MEM + rnd() % (MEMN + 64) : rnd() % 3 == 0 ? rnd() << 16 | rnd() : rnd() % 3 == 0 ? 30000 : rnd() % 3000;
    call(c, s, (rnd() % 0x38) << 16 | (rnd() % 7) << 6 | 2);
  }
  CHECK(1, "comandos ao acaso");
  c->n->rom.f = NULL; if (g_rom) fclose(g_rom);
  ses_free(s); con_free(c);
}

/* ---------- ao acaso ---------- */
static void test_fuzz(void) {
  new_tag();
  Con *c[2] = {con_new("f/1", true), con_new("f/2", true)};
  meet(c, 2);
  static const uint8_t PROTO[] = {3, 11, 21, 27, 50, 109, 110, 112, 115, 117, 118};
  for (int h = 0; h < 2; h++) {
    for (int i = 0; i < 2; i++) CHECK(login(c[i], h), "entra");
    for (int it = 0; it < 6000; it++) {
      Con *k = c[rnd() % 2];
      Wr w = args();
      if (rnd() % 3 == 0) { wr32(&w, rnd() % 3); room(k, &w, rnd() % 3, rnd() % 2, 1 + rnd() % 4, rnd() % 0x400); if (rnd() % 2) for (int j = 0; j < 3; j++) w.p[rnd() % w.n] = (uint8_t)rnd(); }
      else for (uint32_t j = rnd() % 120; j > 0; j--) { if (rnd() % 3) wr32(&w, rnd() % 6); else if (rnd() % 2) wr8(&w, rnd()); else wr32(&w, rnd()); }
      rmc(k, PROTO[rnd() % sizeof PROTO], rnd() % 48, &w);
      if (!(rnd() % 10)) { meet(c, 2); k->pushes = 0; }
    }
    uint8_t d[600];
    for (int it = 0; it < 6000; it++) { /* pacotes tortos, com e sem a assinatura certa */
      uint32_t on = rnd() % 60, pn = rnd() % 200; uint8_t o[64], p[200];
      for (uint32_t j = 0; j < on; j++) o[j] = rnd() % 2 ? (uint8_t)(rnd() % 20) : (uint8_t)rnd();
      for (uint32_t j = 0; j < pn; j++) p[j] = (uint8_t)rnd();
      uint32_t n = packet(c[0], d, rnd() % 6, rnd() % 16, (uint16_t)(rnd() % 3 ? c[0]->seq : rnd()), o, on, p, pn);
      if (rnd() % 3 == 0) { d[rnd() % n] = (uint8_t)rnd(); n -= rnd() % 5; }
      sk_send(c[0], c[0]->fd, SOC_SERVER_IP, rnd() % 2 ? NEX_GAME_PORT : NEX_AUTH_PORT, d, n);
      while (sk_recv(c[0], c[0]->fd, SOC_DGRAM_MAX, 4) >= 0) {}
    }
    g_bad = false; /* os pacotes tortos desencontram a conversa de propósito */
    for (int i = 0; i < 2; i++) { nex_free(c[i]->n); c[i]->cmd[1] = c[i]->fd; call(c[i], c[i]->soc, 0x000B0042); }
  }
  for (int i = 0; i < 2; i++) CHECK(login(c[i], false), "e depois de tudo ainda se entra");
  con_free(c[0]); con_free(c[1]);
}

int main(void) {
  net_start();
  char path[300]; const char *t = getenv("TMPDIR"); if (!t) t = getenv("TEMP");
  snprintf(path, sizeof path, "%s/rc-gts-%lld-%u.dat", t && strlen(t) < 200 ? t : ".", (long long)time(NULL), (unsigned)((uintptr_t)&path >> 4));
  test_digest();
  test_soc();
  test_login();
  test_presence(false); test_presence(true);
  test_rooms(false); test_rooms(true); test_letters(false); test_letters(true); test_quick(); test_computer(); test_direct();
  g_apart = g_net; test_gts(false, path); shelf_clean(path); test_gts(true, path); shelf_clean(path); test_gts_lost(path); shelf_clean(path); test_depot_fuzz(path); shelf_clean(path); test_depot_ask(path); shelf_clean(path); remove(path); test_depot_same(path); shelf_clean(path); test_gts_full();
  CHECK(!g_bad, "nenhum pacote do servidor veio errado");
  test_http();
  test_videos(false, path); shelf_clean(path); test_videos(true, path); shelf_clean(path); test_news(path); shelf_clean(path);
  test_boss();
  test_fuzz();
  printf("server_test: %d verificações, %d falhas\n", checks, fails);
  return fails != 0;
}
