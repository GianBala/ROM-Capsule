/* O transporte, a entrada e a chamada de métodos do servidor de jogos. O formato veio da documentação pública do protocolo (as páginas de NintendoClients e do Pretendo; nenhum código
 * deles foi usado) e do que os próprios jogos enviam. Só o que os jogos usam existe: PRUDP versão 1, um fluxo só, sem compressão, com o aviso de recebimento agrupado da revisão 2.
 *
 * A assinatura dos pacotes leva a chave de acesso do jogo, que está dentro dele. Ela não fica no projeto: ao receber o primeiro pacote, o servidor experimenta as palavras de oito dígitos
 * hexadecimais que há no código do jogo e fica com a que confere. Um pacote que não confere é ignorado, como no servidor de verdade.
 * Os dois lados estão no mesmo processo, então nada se perde no caminho e não há retransmissão do lado do servidor; a repetida do jogo é reconhecida pelo número e só recebe o aviso. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "digest.h"
#include "depot.h"
#include "nex.h"
#include "soc.h"
#include "svcutil.h"
#include "uds.h"

enum { T_SYN = 0, T_CONNECT, T_DATA, T_DISCONNECT, T_PING };
enum { F_ACK = 1, F_RELIABLE = 2, F_NEED_ACK = 4, F_SIZE = 8, F_MULTI_ACK = 0x200 };
enum { O_FUNCTIONS = 0, O_SIGNATURE, O_FRAGMENT, O_UNRELIABLE_SEQ, O_SUBSTREAM };
enum { HEAD = 30, PIECE_MAX = 1000, IN_MAX = 262144, SESSION_KEY = 32, SERVER_PID = 2, CONNS = 4 };
enum { P_AUTH = 10, P_SECURE = 11 };
#define ERR_NOT_IMPLEMENTED 0x80010002u /* Core::NotImplemented */
#define ERR_ACCESS 0x80010006u          /* Core::AccessDenied */
#define TRACE(n) ((n)->trace_net || (n)->trace_services)

typedef struct {
  bool used, open, secure;
  uint16_t from, port;             /* a porta do jogo e a do servidor */
  uint8_t src, dst, session;       /* as portas virtuais e a sessão do jogo */
  uint8_t mine[16], theirs[16];    /* as assinaturas de conexão: a que o servidor deu, a que o jogo deu */
  bool have_theirs;
  uint32_t functions;
  uint16_t in_seq, out_seq;
  Rc4 in, out;
  uint8_t *msg; uint32_t len;      /* a mensagem que chega em pedaços */
  uint32_t calls, serial;          /* serial: qual das conexões desta vaga é esta */
} Conn;
typedef struct Late { struct Late *next; int conn; uint32_t serial, len; uint8_t m[]; } Late; /* um pedido que espera o servidor poder atender; len 0 = o jogo saiu */
struct Nex {
  char key[9];
  uint8_t mac[16], sum[4], user_key[16], ticket_key[SESSION_KEY];
  bool have_user_key, have_ticket;
  Conn c[CONNS];
  uint8_t reply[NEX_REPLY_MAX];
  uint32_t rng, serial;
  bool headers;
  Late *late, *late_end;
};

/* ---------- leitura e escrita ---------- */
const uint8_t *rd_bytes(Rd *r, uint32_t n) {
  if (r->bad || n > r->n - r->at) { r->bad = true; return NULL; }
  const uint8_t *p = r->p + r->at;
  r->at += n;
  return p;
}
static uint64_t num(Rd *r, int k) { const uint8_t *p = rd_bytes(r, (uint32_t)k); uint64_t v = 0; for (int i = 0; p && i < k; i++) v |= (uint64_t)p[i] << (8 * i); return v; }
uint8_t rd8(Rd *r) { return (uint8_t)num(r, 1); }
uint16_t rd16(Rd *r) { return (uint16_t)num(r, 2); }
uint32_t rd32(Rd *r) { return (uint32_t)num(r, 4); }
uint64_t rd64(Rd *r) { return num(r, 8); }
const uint8_t *rd_buf(Rd *r, uint32_t *n) { *n = rd32(r); const uint8_t *p = rd_bytes(r, *n); if (!p) *n = 0; return p; }
const uint8_t *rd_qbuf(Rd *r, uint32_t *n) { *n = rd16(r); const uint8_t *p = rd_bytes(r, *n); if (!p) *n = 0; return p; }

void wr_bytes(Wr *w, const void *d, uint32_t n) { if (n > w->cap - w->n) { w->full = true; return; } if (n) memcpy(w->p + w->n, d, n); w->n += n; }
static void put(Wr *w, uint64_t v, int k) { uint8_t b[8]; for (int i = 0; i < k; i++) b[i] = (uint8_t)(v >> (8 * i)); wr_bytes(w, b, (uint32_t)k); }
void wr8(Wr *w, uint32_t v) { put(w, v, 1); }
void wr16(Wr *w, uint32_t v) { put(w, v, 2); }
void wr32(Wr *w, uint32_t v) { put(w, v, 4); }
void wr64(Wr *w, uint64_t v) { put(w, v, 8); }
void wr_buf(Wr *w, const void *d, uint32_t n) { wr32(w, n); wr_bytes(w, d, n); }
void wr_qbuf(Wr *w, const void *d, uint32_t n) { wr16(w, n); wr_bytes(w, d, n); }
void wr_str(Wr *w, const char *s) { wr_qbuf(w, s, (uint32_t)strlen(s) + 1); }

bool nex_headers(const N3DS *n) { return n->nex && n->nex->headers; }
uint32_t rd_begin(const N3DS *n, Rd *r) {
  if (!nex_headers(n)) return 0;
  rd8(r);
  uint32_t k = rd32(r);
  if (r->bad || k > r->n - r->at) { r->bad = true; return 0; }
  return r->at + k;
}
void rd_end(Rd *r, uint32_t end) { if (end && !r->bad) { if (r->at > end) r->bad = true; else r->at = end; } }
uint32_t wr_begin(const N3DS *n, Wr *w, uint32_t rev) { if (!nex_headers(n)) return 0; wr8(w, rev); wr32(w, 0); return w->n; }
void wr_end(Wr *w, uint32_t at) { if (at && !w->full) for (int i = 0; i < 4; i++) w->p[at - 4 + (uint32_t)i] = (uint8_t)((w->n - at) >> (8 * i)); }

/* ---------- a conta deste console ---------- */
static struct Nex *get(N3DS *n) {
  if (!n->nex) { n->nex = calloc(1, sizeof *n->nex); if (n->nex) n->nex->rng = n->ident.principal ^ 0x9E3779B9u; }
  return n->nex;
}
static uint32_t rnd(struct Nex *x) { x->rng ^= x->rng << 13; x->rng ^= x->rng >> 17; x->rng ^= x->rng << 5; return x->rng; }
uint32_t nex_random(N3DS *n) { struct Nex *x = get(n); return x ? rnd(x) : 1; }
static void fill(struct Nex *x, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = (uint8_t)(rnd(x) >> 11); }

void nex_password(const N3DS *n, char out[17]) { /* não protege nada: só precisa ser a mesma dos dois lados */
  uint8_t h[20];
  struct { uint32_t id; char s[12]; } in = {n->ident.principal, "nex"};
  n3ds_sha1(&in, sizeof in, h);
  for (int i = 0; i < 16; i++) out[i] = "0123456789abcdefghijklmnopqrstuv"[h[i] & 31];
  out[16] = 0;
}
uint64_t nex_time(const N3DS *n) {
  (void)n;
  time_t t = time(NULL);
  struct tm m;
#ifdef _WIN32
  gmtime_s(&m, &t);
#else
  gmtime_r(&t, &m);
#endif
  return (uint64_t)(m.tm_year + 1900) << 26 | (uint64_t)(m.tm_mon + 1) << 22 | (uint64_t)m.tm_mday << 17 | (uint64_t)m.tm_hour << 12 | (uint64_t)m.tm_min << 6 | (uint64_t)m.tm_sec;
}
static const uint8_t *user_key(N3DS *n) { /* a senha resumida milhares de vezes; o jogo faz a mesma conta */
  struct Nex *x = n->nex;
  if (!x->have_user_key) {
    char pass[17];
    nex_password(n, pass);
    md5(pass, (uint32_t)strlen(pass), x->user_key);
    for (uint32_t i = 1, k = 65000 + n->ident.principal % 1024; i < k; i++) md5(x->user_key, 16, x->user_key);
    x->have_user_key = true;
  }
  return x->user_key;
}
/* cifra com RC4 e põe o resumo no fim (o formato dos bilhetes) */
static uint32_t seal(uint8_t *d, uint32_t n, const uint8_t *key, uint32_t kn) {
  Rc4 r;
  uint8_t k16[16];
  rc4_init(&r, key, kn);
  rc4_run(&r, d, n);
  if (kn == 16) memcpy(k16, key, 16); else return n;
  hmac_md5(k16, &(Piece){d, n}, 1, d + n);
  return n + 16;
}

/* ---------- pacotes ---------- */
static void sign(const struct Nex *x, const uint8_t *head, const uint8_t *session, const uint8_t *conn, const uint8_t *opt, uint32_t on, const uint8_t *pay, uint32_t pn, uint8_t out[16]) {
  Piece p[6] = {{head + 6, 8}, {session, session ? SESSION_KEY : 0}, {x->sum, 4}, {conn, conn ? 16 : 0}, {opt, on}, {pay, pn}};
  hmac_md5(x->mac, p, 6, out);
}
static bool try_key(struct Nex *x, const char *k, const uint8_t *d, uint32_t len) {
  uint8_t h[16];
  uint32_t s = 0;
  for (int i = 0; i < 8; i++) s += (uint8_t)k[i];
  md5(k, 8, x->mac);
  for (int i = 0; i < 4; i++) x->sum[i] = (uint8_t)(s >> (8 * i));
  sign(x, d, NULL, NULL, d + HEAD, d[3], d + HEAD + d[3], len - HEAD - d[3], h);
  if (memcmp(h, d + 14, 16)) return false;
  memcpy(x->key, k, 8);
  return true;
}
static bool hex(uint8_t c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }
/* procura no código do jogo a chave que assina este primeiro pacote (texto de 8 ou de 16 bits por letra) */
static bool find_key(N3DS *n, const uint8_t *d, uint32_t len) {
  struct Nex *x = n->nex;
  enum { CHUNK = 0x1000 };
  uint8_t b[CHUNK + 24];
  int tried = 0;
  for (uint32_t va = 0x00100000; va < 0x08000000 && sys_read(n, va, b, CHUNK); va += CHUNK) {
    uint32_t have = CHUNK + (sys_read(n, va + CHUNK, b + CHUNK, 24) ? 24 : 0);
    for (uint32_t w = 1; w <= 2; w++)
      for (uint32_t i = 0; i < CHUNK && i + 9 * w <= have; i++) {
        char k[8];
        uint32_t j = 0;
        while (j < 8 && hex(b[i + j * w]) && (w == 1 || !b[i + j * w + 1])) { k[j] = (char)b[i + j * w]; j++; }
        if (j < 8 || b[i + 8 * w] || (i && hex(b[i - 1]) && w == 1)) continue;
        tried++;
        if (try_key(x, k, d, len)) { if (TRACE(n)) fprintf(stderr, "[nex] chave de acesso achada em %08X (%d tentativas)\n", va + i, tried); return true; }
      }
  }
  if (TRACE(n)) fprintf(stderr, "[nex] nenhuma das %d palavras do jogo assina o pacote\n", tried);
  return false;
}

static const uint8_t *skey(const struct Nex *x, const Conn *c) { return c->secure ? x->ticket_key : NULL; }

static void send_raw(N3DS *n, Conn *c, uint32_t type, uint32_t flags, uint16_t seq, const uint8_t *opt, uint32_t on, const uint8_t *pay, uint32_t pn) {
  struct Nex *x = n->nex;
  uint8_t d[HEAD + 64 + SOC_DGRAM_MAX];
  uint32_t tf = flags << 4 | type;
  if (on > 64 || pn > SOC_DGRAM_MAX - HEAD - on) return;
  d[0] = 0xEA; d[1] = 0xD0; d[2] = 1; d[3] = (uint8_t)on; d[4] = (uint8_t)pn; d[5] = (uint8_t)(pn >> 8);
  d[6] = c->dst; d[7] = c->src; d[8] = (uint8_t)tf; d[9] = (uint8_t)(tf >> 8); d[10] = c->session; d[11] = 0; d[12] = (uint8_t)seq; d[13] = (uint8_t)(seq >> 8);
  if (on) memcpy(d + HEAD, opt, on);
  if (pn) memcpy(d + HEAD + on, pay, pn);
  bool syn = type == T_SYN;
  sign(x, d, syn || type == T_CONNECT ? NULL : skey(x, c), !syn && c->have_theirs ? c->theirs : NULL, opt, on, pay, pn, d + 14);
  soc_deliver(n, c->from, SOC_SERVER_IP, c->port, d, HEAD + on + pn);
}

static void send_msg(N3DS *n, Conn *c, const uint8_t *m, uint32_t len) { /* em pedaços, cada um cifrado na ordem */
  for (uint32_t at = 0, k = 1; at < len; k++) {
    uint32_t part = len - at > PIECE_MAX ? PIECE_MAX : len - at;
    uint8_t b[PIECE_MAX], opt[3] = {O_FRAGMENT, 1, (uint8_t)(at + part == len ? 0 : k)};
    memcpy(b, m + at, part);
    rc4_run(&c->out, b, part);
    send_raw(n, c, T_DATA, F_RELIABLE | F_NEED_ACK | F_SIZE, c->out_seq++, opt, 3, b, part);
    at += part;
  }
}
static void ack(N3DS *n, Conn *c, uint32_t type, uint16_t seq, const uint8_t *opt, uint32_t on) { send_raw(n, c, type, F_ACK | F_SIZE, seq, opt, on, NULL, 0); }

/* ---------- a entrada ---------- */
static const char *RETURN_MSG = "ROM Capsule";

/* o bilhete para o servidor de jogos, fechado com a chave da conta. A parte de dentro é para o próprio servidor: como os dois são este, basta um número */
static uint32_t make_ticket(N3DS *n, uint32_t target, uint8_t *o) {
  struct Nex *x = n->nex;
  if (!x->have_ticket) { fill(x, x->ticket_key, SESSION_KEY); x->have_ticket = true; }
  Wr w = {o, 0, 256, false};
  uint8_t inner[36];
  fill(x, inner, sizeof inner);
  wr_bytes(&w, x->ticket_key, SESSION_KEY); wr32(&w, target); wr_buf(&w, inner, sizeof inner);
  return seal(o, w.n, user_key(n), 16);
}

static uint32_t auth_call(N3DS *n, uint32_t method, Rd *r, Wr *w) {
  uint8_t t[320];
  uint32_t k;
  switch (method) {
  case 1: case 2: /* Login, LoginEx(nome e a ficha que o frd:u deu ao jogo) */
    rd_qbuf(r, &k);
    if (r->bad) return ERR_ACCESS;
    if (method == 2) { /* a ficha começa pelo texto do bilhete; se antes dele vier a revisão e o tamanho, as estruturas deste jogo têm cabeçalho */
      uint32_t tn;
      rd_qbuf(r, &tn); (void)rd32(r); (void)rd32(r);
      uint32_t left = r->n - r->at, at = r->at;
      bool head = rd8(r) == 0;
      uint32_t size = rd32(r);
      n->nex->headers = head && (size == left - 5 || (!size && left >= 10 && !rd8(r) && rd32(r) == left - 10)); /* no segundo caso, a ficha vem depois da estrutura vazia de que ela deriva */
      r->at = at;
      if (r->bad) return ERR_ACCESS;
    }
    k = make_ticket(n, SERVER_PID, t);
    wr32(w, 0x00010001); wr32(w, n->ident.principal); wr_buf(w, t, k);
    uint32_t s = wr_begin(n, w, 1);
    wr_str(w, "prudps:/address=" NEX_AUTH_HOST ";port=60001;CID=1;PID=2;sid=1;stream=10;type=2"); wr32(w, 0); wr_str(w, "");
    if (nex_headers(n)) wr64(w, nex_time(n));
    wr_end(w, s);
    wr_str(w, RETURN_MSG);
    return 0;
  case 3: { /* RequestTicket(de quem, para quem) */
    uint32_t to; (void)rd32(r); to = rd32(r);
    if (r->bad) return ERR_ACCESS;
    k = make_ticket(n, to, t);
    wr32(w, 0x00010001); wr_buf(w, t, k);
    return 0;
  }
  case 4: wr32(w, n->ident.principal); return 0; /* GetPID */
  default: return ERR_NOT_IMPLEMENTED;
  }
}

static uint32_t secure_call(N3DS *n, Conn *c, uint32_t method, Wr *w) {
  char url[160];
  switch (method) {
  case 1: case 4: { /* Register, RegisterEx: o servidor devolve o endereço do jogo como ele o vê */
    uint32_t ip = soc_my_ip(n);
    snprintf(url, sizeof url, "prudp:/address=%u.%u.%u.%u;port=%u;natf=1;natm=1;sid=15;type=3;RVCID=%u;PID=%u", ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255, c->from, ip & 255, n->ident.principal);
    nexgame_station(n, url);
    wr32(w, 0x00010001); wr32(w, ip & 255); wr_str(w, url);
    return 0;
  }
  case 5: case 6: case 7: case 8: return 0; /* só avisos: TestConnectivity, UpdateURLs, ReplaceURL, SendReport */
  default: return ERR_NOT_IMPLEMENTED;
  }
}

static void dump(const char *what, const uint8_t *d, uint32_t n) {
  fprintf(stderr, "[nex] %s (%u):", what, n);
  for (uint32_t i = 0; i < n && i < 1200; i++) fprintf(stderr, " %02X", d[i]);
  fputc('\n', stderr);
}

/* ---------- a chamada de um método (RMC) ---------- */
static bool later(N3DS *n, const Conn *c, const uint8_t *m, uint32_t len, bool must) { /* true = ficou na fila; nenhum passa à frente de outro */
  struct Nex *x = n->nex;
  if (!must && !x->late && nexgame_ready(n)) return false;
  Late *l = calloc(1, sizeof *l + len);
  if (!l) return false;
  l->conn = (int)(c - x->c); l->serial = c->serial; l->len = len;
  if (len) memcpy(l->m, m, len);
  if (x->late) x->late_end->next = l; else x->late = l;
  x->late_end = l;
  return true;
}
static bool call(N3DS *n, Conn *c, const uint8_t *m, uint32_t len, bool now) { /* false = continua na fila (só com now) */
  struct Nex *x = n->nex;
  Rd r = {m, len, 0, false};
  uint32_t size = rd32(&r), proto = rd8(&r);
  if (r.bad || size != len - 4) return true;
  bool request = (proto & 0x80) != 0;
  proto &= 0x7F;
  if (proto == 0x7F) proto = rd16(&r);
  if (!request) { if (TRACE(n)) dump("resposta do jogo", m, len); return true; }
  uint32_t id = rd32(&r), method = rd32(&r);
  if (r.bad || (!now && c->secure && proto != P_SECURE && later(n, c, m, len, false))) return true;
  if (TRACE(n)) { fprintf(stderr, "[nex] %u pede %u.%u", (unsigned)n->frames, proto, method); dump("", m + r.at, len - r.at); }
  Wr w = {x->reply, 0, NEX_REPLY_MAX, false};
  wr32(&w, 0); wr8(&w, proto); wr8(&w, 1); wr32(&w, id); wr32(&w, method | 0x8000);
  uint32_t err = !c->secure ? (proto == P_AUTH ? auth_call(n, method, &r, &w) : ERR_NOT_IMPLEMENTED) : proto == P_SECURE ? secure_call(n, c, method, &w) : nexgame_call(n, proto, method, &r, &w);
  if (err == NEX_WAIT) return now ? false : later(n, c, m, len, true);
  if (r.bad || w.full) err = ERR_ACCESS;
  if (err) { w.n = 5; w.full = false; wr8(&w, 0); wr32(&w, err); wr32(&w, id); }
  for (int i = 0; i < 4; i++) x->reply[i] = (uint8_t)((w.n - 4) >> (8 * i));
  if (TRACE(n)) { if (err) fprintf(stderr, "[nex]   recusado: %08X\n", err); else dump("  responde", x->reply, w.n); }
  send_msg(n, c, x->reply, w.n);
  return true;
}

void nex_push(N3DS *n, uint32_t proto, uint32_t method, const Wr *body) {
  struct Nex *x = n->nex;
  for (int i = 0; x && i < CONNS; i++) {
    Conn *c = &x->c[i];
    if (!c->used || !c->open || !c->secure) continue;
    Wr w = {x->reply, 0, NEX_REPLY_MAX, false};
    wr32(&w, body->n + 9); wr8(&w, proto | 0x80); wr32(&w, 0x10000000u + ++c->calls); wr32(&w, method); wr_bytes(&w, body->p, body->n);
    if (TRACE(n)) dump("avisa", x->reply, w.n);
    if (!w.full) send_msg(n, c, x->reply, w.n);
  }
}

/* ---------- chegada ---------- */
static void drop(Conn *c) { free(c->msg); memset(c, 0, sizeof *c); }

static uint32_t options(Conn *c, uint8_t *o, bool with_sig, bool syn) {
  uint32_t k = 0;
  o[k++] = O_FUNCTIONS; o[k++] = 4; for (int i = 0; i < 4; i++) o[k++] = (uint8_t)(c->functions >> (8 * i));
  o[k++] = O_SIGNATURE; o[k++] = 16; if (with_sig) memcpy(o + k, c->mine, 16); else memset(o + k, 0, 16);
  k += 16;
  if (!syn) { o[k++] = O_UNRELIABLE_SEQ; o[k++] = 2; o[k++] = 1; o[k++] = 0; }
  o[k++] = O_SUBSTREAM; o[k++] = 1; o[k++] = 0;
  return k;
}

static void on_connect(N3DS *n, Conn *c, const uint8_t *pay, uint32_t pn, uint16_t seq) {
  struct Nex *x = n->nex;
  uint8_t o[64], back[8];
  uint32_t bn = 0;
  if (c->secure && !c->open) { /* o bilhete e, fechado com a chave da sessão, quem é, a conexão e um número que volta somado de um */
    Rd r = {pay, pn, 0, false};
    uint32_t tn, qn;
    uint8_t q[64];
    rd_buf(&r, &tn);
    const uint8_t *e = rd_buf(&r, &qn);
    if (r.bad || qn < 28 || qn > sizeof q || !x->have_ticket) return;
    Rc4 k;
    memcpy(q, e, qn);
    rc4_init(&k, x->ticket_key, SESSION_KEY);
    rc4_run(&k, q, qn - 16);
    Rd a = {q, qn - 16, 0, false};
    uint32_t pid = rd32(&a); (void)rd32(&a);
    uint32_t check = rd32(&a) + 1;
    if (TRACE(n)) fprintf(stderr, "[nex] entra a conta %u (esperada %u)\n", pid, n->ident.principal);
    if (pid != n->ident.principal) return;
    Wr w = {back, 0, sizeof back, false};
    wr32(&w, 4); wr32(&w, check);
    bn = w.n;
    rc4_init(&c->in, x->ticket_key, SESSION_KEY); rc4_init(&c->out, x->ticket_key, SESSION_KEY);
  } else if (!c->open) { rc4_init(&c->in, "CD&ML", 5); rc4_init(&c->out, "CD&ML", 5); }
  if (!c->open) { c->open = true; c->in_seq = (uint16_t)(seq + 1); c->out_seq = 1; }
  send_raw(n, c, T_CONNECT, F_ACK | F_SIZE, seq, o, options(c, o, false, false), back, bn);
}

static void on_data(N3DS *n, Conn *c, uint32_t flags, uint16_t seq, uint8_t frag, const uint8_t *pay, uint32_t pn) {
  if (flags & (F_ACK | F_MULTI_ACK)) return;
  if (flags & F_NEED_ACK) {
    uint8_t opt[3] = {O_FRAGMENT, 1, frag};
    ack(n, c, T_DATA, seq, opt, 3);
  }
  if (!(flags & F_RELIABLE) || seq != c->in_seq) return; /* repetido, ou adiantado: o jogo manda outra vez */
  c->in_seq++;
  if (c->len + pn > IN_MAX) { drop(c); return; }
  uint8_t *m = realloc(c->msg, c->len + pn + 1);
  if (!m) return;
  c->msg = m;
  if (pn) memcpy(m + c->len, pay, pn);
  rc4_run(&c->in, m + c->len, pn);
  c->len += pn;
  if (frag) return;
  uint32_t len = c->len;
  c->len = 0;
  if (len) call(n, c, c->msg, len, false);
}

void nex_input(N3DS *n, uint32_t ip, uint16_t port, uint16_t from, const uint8_t *d, uint32_t len) {
  struct Nex *x = get(n);
  if (!x || ip != SOC_SERVER_IP || len < HEAD || d[0] != 0xEA || d[1] != 0xD0 || d[2] != 1) return;
  uint32_t on = d[3], pn = d[4] | (uint32_t)d[5] << 8, tf = d[8] | (uint32_t)d[9] << 8, type = tf & 15, flags = tf >> 4;
  uint16_t seq = (uint16_t)(d[12] | d[13] << 8);
  if (len != HEAD + on + pn || (port != NEX_AUTH_PORT && port != NEX_GAME_PORT)) return;
  const uint8_t *opt = d + HEAD, *pay = opt + on;
  uint32_t functions = 0;
  uint8_t frag = 0;
  const uint8_t *their = NULL;
  for (uint32_t i = 0; i + 2 <= on && i + 2 + opt[i + 1] <= on; i += 2u + opt[i + 1]) {
    const uint8_t *v = opt + i + 2;
    if (opt[i] == O_FUNCTIONS && opt[i + 1] == 4) functions = (uint32_t)v[0] | (uint32_t)v[1] << 8 | (uint32_t)v[2] << 16 | (uint32_t)v[3] << 24;
    if (opt[i] == O_SIGNATURE && opt[i + 1] == 16) their = v;
    if (opt[i] == O_FRAGMENT && opt[i + 1] == 1) frag = v[0];
  }
  if (type == T_SYN) {
    if (!x->key[0] && !find_key(n, d, len)) return;
    Conn *c = NULL;
    for (int i = 0; i < CONNS; i++) if (x->c[i].used && x->c[i].from == from && x->c[i].port == port) c = &x->c[i];
    for (int i = 0; !c && i < CONNS; i++) if (!x->c[i].used) c = &x->c[i];
    if (!c) c = &x->c[0];
    drop(c);
    c->used = true; c->serial = ++x->serial; c->secure = port == NEX_GAME_PORT; c->from = from; c->port = port; c->src = d[6]; c->dst = d[7]; c->functions = functions & 0xFF; /* só a versão menor: com o resto do que o Sun oferece devolvido, ele desiste */
    fill(x, c->mine, 16);
    uint8_t o[64];
    send_raw(n, c, T_SYN, F_ACK | F_SIZE, seq, o, options(c, o, true, true), NULL, 0);
    return;
  }
  Conn *c = NULL;
  for (int i = 0; i < CONNS; i++) if (x->c[i].used && x->c[i].from == from && x->c[i].port == port) c = &x->c[i];
  if (!c) return;
  uint8_t h[16];
  sign(x, d, type == T_CONNECT ? NULL : skey(x, c), c->mine, opt, on, pay, pn, h);
  if (memcmp(h, d + 14, 16)) {
    if (TRACE(n)) { sign(x, d, skey(x, c), c->mine, opt, on, pay, pn, h); fprintf(stderr, "[nex] assinatura errada: tipo %u, marcas %X%s\n", type, flags, memcmp(h, d + 14, 16) ? "" : " (com a chave da sessão confere)"); }
    return;
  }
  c->session = d[10];
  switch (type) {
  case T_CONNECT: if (their && !(flags & F_ACK)) { memcpy(c->theirs, their, 16); c->have_theirs = true; on_connect(n, c, pay, pn, seq); } break;
  case T_DATA: if (c->open) on_data(n, c, flags, seq, frag, pay, pn); break;
  case T_PING: if (!(flags & F_ACK)) ack(n, c, T_PING, seq, NULL, 0); break;
  case T_DISCONNECT:
    if (flags & F_ACK) break;
    for (int i = 0; i < 3; i++) ack(n, c, T_DISCONNECT, seq, NULL, 0);
    if (TRACE(n)) fprintf(stderr, "[nex] o jogo saiu do servidor %u\n", port);
    if (c->secure && !later(n, c, NULL, 0, false)) nexgame_leave(n);
    drop(c);
    break;
  default: break;
  }
}

void nex_tick(N3DS *n) {
  struct Nex *x = n->nex;
  while (x && x->late && !depot_waiting(n) && nexgame_ready(n)) {
    Late *l = x->late;
    Conn *c = &x->c[l->conn];
    if (!l->len) nexgame_leave(n);
    else if (c->used && c->serial == l->serial && !call(n, c, l->m, l->len, true)) break;
    x->late = l->next;
    free(l);
  }
  nexgame_tick(n);
}

void nex_free(N3DS *n) {
  nexgame_free(n);
  nexp2p_free(n);
  if (!n->nex) return;
  while (n->nex->late) { Late *l = n->nex->late; n->nex->late = l->next; free(l); }
  for (int i = 0; i < CONNS; i++) drop(&n->nex->c[i]);
  free(n->nex);
  n->nex = NULL;
}
