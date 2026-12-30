/* A conexão pela rede local (air_lan.inc) por dentro: aparelhos num processo só, falando por TCP em 127.0.0.1. Os dois discarem ao mesmo tempo, um esquecer a conversa que o outro guarda, quedas a
 * esmo e lixo na conexão não podem perder, repetir nem trocar a ordem de uma mensagem, nem deixar os dois se derrubando para sempre. */
#include "../src/air.c"

static int g_ok, g_bad;
#define OK(c, ...) do { if (c) g_ok++; else { g_bad++; printf("FALHOU %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { MAX = 4 };
static Air *g_a[MAX];
static uint32_t g_sent[MAX][MAX], g_got[MAX][MAX], g_sess[MAX][MAX], g_dice = 12345;
static uint64_t g_now[MAX];
static bool g_order;
static uint32_t dice(uint32_t n) { g_dice ^= g_dice << 13; g_dice ^= g_dice >> 17; g_dice ^= g_dice << 5; return g_dice % n; }
static int64_t ms(void) { return ms_now(); }
static void port(void) {
  static int base;
  char p[16];
  if (!base) base = 24000 + (int)(us_now() / 1000 % 900) * 8;
  base = base >= 45000 ? 24000 : base + 8;
  snprintf(p, sizeof p, "%d", base);
#ifdef _WIN32
  _putenv_s("POKE_AIR_PORTS", p);
#else
  setenv("POKE_AIR_PORTS", p, 1);
#endif
}
static int who(uint32_t session) { for (int i = 0; i < MAX; i++) if (g_a[i] && g_a[i]->seat >= 0 && g_a[i]->session == session) return i; return -1; }
/* um passo de um aparelho, com o que chegou conferido: cada mensagem traz o próprio número */
static void step(int i) {
  int seat;
  uint32_t type, n;
  static uint8_t b[AIR_MSG_MAX];
  if (!g_a[i]) return;
  air_poll(g_a[i], g_now[i] += 100000);
  while (air_recv(g_a[i], &seat, &type, b, &n)) {
    uint32_t v = 0;
    int k = who(air_session(g_a[i], seat));
    if (n >= 4) memcpy(&v, b, 4);
    bool body = n == 4 + v % 700;
    for (uint32_t j = 4; body && j < n; j++) body = b[j] == (uint8_t)(v * 7 + j);
    if (k < 0 || !body || type != 7) { OK(false, "mensagem estragada (de %d, tipo %u, %u bytes)", k, type, n); continue; }
    if (v != g_got[i][k] + 1) g_order = false;
    g_got[i][k] = v;
  }
}
static bool say(int i, int k) {
  static uint8_t b[AIR_MSG_MAX];
  if (g_a[k]->seat < 0 || !air_present(g_a[i], g_a[k]->seat)) return false;
  uint32_t v = g_sent[i][k] + 1, n = 4 + v % 700;
  memcpy(b, &v, 4);
  for (uint32_t j = 4; j < n; j++) b[j] = (uint8_t)(v * 7 + j);
  if (!air_send(g_a[i], g_a[k]->seat, 7, b, n)) return false;
  g_sent[i][k] = v;
  return true;
}
static bool met(int n) { for (int i = 0; i < n; i++) if (g_a[i]->seat < 0 || air_count(g_a[i]) != n - 1) return false; return true; }
static bool settle(int n, int64_t lim) { for (int64_t t = ms(); ms() - t < lim;) { if (met(n)) return true; step((int)dice((uint32_t)n)); } return met(n); }
static bool arrive(int n, int64_t lim) {
  for (int64_t t = ms(); ms() - t < lim;) {
    bool all = true;
    for (int i = 0; i < n; i++) for (int k = 0; k < n; k++) all &= i == k || g_got[k][i] == g_sent[i][k];
    if (all) return true;
    step((int)dice((uint32_t)n));
  }
  return false;
}
static void start(int n) {
  port();
  memset(g_sent, 0, sizeof g_sent); memset(g_got, 0, sizeof g_got); memset(g_sess, 0, sizeof g_sess);
  g_order = true;
  for (int i = 0; i < n; i++) { char nm[16]; snprintf(nm, sizeof nm, "j%d", i); g_a[i] = air_open("ensaio", "x", nm, i + 1); g_now[i] = 0; if (!g_a[i]) { printf("a rede nao abre\n"); exit(3); } }
}
static void stop(void) { for (int i = 0; i < MAX; i++) { air_close(g_a[i]); g_a[i] = NULL; } }
static NetPeer *peer(int i, int k) { return net_find(g_a[i]->net, g_a[k]->net->id); }
static unsigned drops(int n) { unsigned d = 0; for (int i = 0; i < n; i++) d += g_a[i]->net->drops; return d; }
static void debug(int n) { for (int i = 0; i < n; i++) air_debug(g_a[i]); }

/* todos chegam juntos e discam uns para os outros em qualquer ordem: a conexão tem de assentar, e sem uma queda atrás da outra */
static void test_cross(int rounds) {
  int lost = 0, many = 0, order = 0;
  for (int r = 0; r < rounds; r++) {
    int n = 2 + r % 3;
    start(n);
    bool ok = settle(n, 4000);
    for (int j = 0; ok && j < 12; j++) for (int i = 0; i < n; i++) for (int k = 0; k < n; k++) if (i != k) say(i, k);
    ok = ok && arrive(n, 3000);
    if (!ok && !lost++) debug(n);
    many += drops(n) > 6; order += !g_order;
    stop();
  }
  OK(!lost, "%d de %d encontros nao assentaram", lost, rounds);
  OK(!many, "%d encontros com quedas demais", many);
  OK(!order, "%d encontros com mensagem fora de ordem", order);
}
/* um esqueceu a conversa (o tempo dele acabou antes) e o outro ainda a guarda: os dois recomeçam, e o que se diz depois chega */
static void test_forget(void) {
  for (int both = 0; both < 2; both++) for (int early = 0; early < 2; early++) {
    start(2);
    OK(settle(2, 4000), "nao se acharam");
    for (int j = 0; j < 9; j++) { say(0, 1); say(1, 0); }
    OK(arrive(2, 2000), "as primeiras nao chegaram");
    net_down(g_a[1]->net, peer(1, 0), false);
    if (early) say(1, 0); /* o que ficou por mandar era da conversa velha: some com ela */
    net_forget(g_a[0]->net, peer(0, 1));
    if (both) net_forget(g_a[1]->net, peer(1, 0));
    int64_t t = ms();
    while (ms() - t < 60) { step(0); step(1); }
    OK(settle(2, 4000), "nao voltaram a se ver");
    for (int i = 0; i < 2; i++) { g_got[1 - i][i] = g_sent[i][1 - i]; }
    g_order = true;
    unsigned d = drops(2);
    for (int j = 0; j < 20; j++) { OK(say(0, 1) && say(1, 0), "nao mandou depois da volta"); }
    OK(arrive(2, 2000) && g_order, "as de depois da volta nao chegaram em ordem");
    OK(drops(2) == d, "caiu de novo sem motivo (%u)", drops(2) - d);
    if (g_bad) debug(2);
    stop();
  }
}
/* quedas a esmo no meio da conversa: nada se perde, nada se repete */
static void test_drops(int rounds) {
  int lost = 0, order = 0;
  for (int r = 0; r < rounds; r++) {
    int n = 2 + r % 3;
    start(n);
    if (!settle(n, 4000)) { lost++; stop(); continue; }
    for (int j = 0; j < 400; j++) {
      int i = (int)dice((uint32_t)n), k = (int)dice((uint32_t)n);
      if (i != k) for (uint32_t q = dice(6); q; q--) say(i, k);
      if (i != k && !dice(20)) { NetPeer *p = peer(i, k); if (p) net_down(g_a[i]->net, p, false); }
      step((int)dice((uint32_t)n));
    }
    if (!arrive(n, 8000) && !lost++) debug(n);
    order += !g_order;
    stop();
  }
  OK(!lost, "%d de %d conversas perderam mensagem", lost, rounds);
  OK(!order, "%d conversas fora de ordem ou repetidas", order);
}
/* outro programa na porta: bytes a esmo, um HELLO certo seguido de lixo, mensagens cortadas. O jogo não cai e a conversa dos outros continua. */
static void test_noise(int rounds) {
  start(2);
  OK(settle(2, 4000), "nao se acharam");
  for (int r = 0; r < rounds; r++) {
    Sock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in to;
    memset(&to, 0, sizeof to);
    to.sin_family = AF_INET; to.sin_port = htons(g_a[r & 1]->net->port); to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (s == NO_SOCK) continue;
    if (connect(s, (struct sockaddr *)&to, sizeof to) == 0) {
      uint8_t b[6000];
      uint32_t n = 0;
      if (r % 3) { /* passa por um aparelho do grupo */
        NetHello h;
        NetHead k = {sizeof h, N_HELLO, 0};
        net_hello(g_a[r & 1], &h);
        h.who.id = 1000 + dice(3); h.who.port = (uint16_t)(1 + dice(65535));
        memcpy(b, &k, sizeof k); memcpy(b + sizeof k, &h, sizeof h); n = sizeof k + sizeof h;
        for (uint32_t q = dice(12); q && n < 4000; q--) {
          static const uint32_t SIZE[] = {0, 4, 12, 16, 24, sizeof(NetSeat), sizeof(NetConv), 80, 1200};
          NetHead m = {SIZE[dice(9)], 1 + dice(20), dice(4)};
          if (!dice(30)) m.len = dice(0xFFFFFFFFu);
          memcpy(b + n, &m, sizeof m); n += sizeof m;
          for (uint32_t j = 0; j < m.len && j < 1200; j++) b[n++] = dice(3) ? 0 : (uint8_t)dice(256);
        }
      } else for (n = dice(3000); n && dice(2000);) { for (uint32_t j = 0; j < n; j++) b[j] = (uint8_t)dice(256); break; }
      if (n) (void)!send(s, (const char *)b, (int)n, SEND_FLAGS);
    }
    for (int j = 0; j < 6; j++) { step(0); step(1); }
    sock_close(s);
    for (int j = 0; j < 3; j++) { step(0); step(1); }
  }
  g_order = true; memset(g_sent, 0, sizeof g_sent); memset(g_got, 0, sizeof g_got);
  OK(settle(2, 14000) || (g_a[0]->seat >= 0 && g_a[1]->seat >= 0 && air_present(g_a[0], g_a[1]->seat)), "os dois se perderam com o lixo");
  for (int j = 0; j < 10; j++) OK(say(0, 1) && say(1, 0), "a conversa parou com o lixo");
  OK(arrive(2, 3000) && g_order, "a conversa se perdeu com o lixo");
  stop();
}

static NetHead first_kept(NetPeer *p) { NetHead h = {0, 0, 0}; if (p->keep_n) memcpy(&h, p->keep, sizeof h); return h; }
/* cada proteção da conversa sozinha: nas quedas a esmo, a falta de uma delas só aparece de vez em quando, ou vira uma queda a mais que se conserta */
static void test_guards(void) {
  static const uint8_t junk[64];
  start(2);
  OK(settle(2, 4000), "nao se acharam");
  for (int j = 0; j < 5; j++) { say(0, 1); say(1, 0); }
  OK(arrive(2, 2000), "as primeiras nao chegaram");
  NetPeer *p = peer(0, 1);
  /* a repetida é ignorada, e a conexão fica */
  OK(p->got >= 5, "contou %u", p->got);
  uint32_t got = p->got;
  for (uint32_t back = 0; back < 3; back++) OK(net_take(g_a[0], p, &(NetHead){8, N_MSG, got - back}, junk, ms()) && p->s != NO_SOCK && p->got == got, "a repetida %u derrubou ou contou", back);
  /* enquanto os dois não falam da mesma conversa, uma numerada não conta */
  p->fit = false;
  OK(net_take(g_a[0], p, &(NetHead){8, N_MSG, got + 1}, junk, ms()) && p->got == got, "a da conversa velha contou");
  p->fit = true;
  /* só sai do guardado o que ele confirmou */
  net_down(g_a[0]->net, p, false);
  uint32_t base = p->sent;
  for (int j = 0; j < 3; j++) OK(say(0, 1), "com a rede fora, guarda");
  OK(p->sent == base + 3 && p->keep_n, "guardou %u", p->sent - base);
  net_ack(p, base + 1);
  OK(first_kept(p).seq == base + 2, "confirmada a %u, a primeira guardada e a %u", base + 1, first_kept(p).seq);
  net_ack(p, base + 9);
  OK(first_kept(p).seq == base + 2 && p->kept == base + 1, "confirmou o que nao mandei");
  stop();
  /* ele fala de uma conversa que esqueci, e eu acompanhava outra dele: recomeça, em vez de os dois ficarem mudos */
  start(2);
  OK(settle(2, 4000) && say(0, 1) && say(1, 0) && arrive(2, 2000), "nao se acharam");
  p = peer(0, 1);
  net_conv(g_a[0], p, &(NetConv){p->his + 1, p->mine + 1, 0});
  int64_t t = ms();
  while (ms() - t < 60) { step(0); step(1); }
  OK(settle(2, 4000), "nao voltaram a se ver");
  for (int i = 0; i < 2; i++) g_got[1 - i][i] = g_sent[i][1 - i];
  g_order = true;
  OK(say(0, 1) && say(1, 0) && arrive(2, 2000) && g_order, "ficaram mudos");
  /* um tamanho impossível derruba na hora, sem esperar os bytes que não virão */
  p = peer(0, 1);
  if (p && p->s != NO_SOCK) {
    NetHead h = {NET_FRAME + 1, N_MSG, p->got + 1};
    memcpy(p->rx, &h, sizeof h); p->rx_n = p->rx_ok = sizeof h;
    net_read(g_a[0], p, ms());
    OK(p->s == NO_SOCK, "esperou uma mensagem grande demais");
  } else OK(false, "sem conexao para o tamanho");
  stop();
}
/* quem acabou de entregar a área comum não pode dizer que não a tem antes de ela chegar: o terceiro assumiria uma cópia velha, e haveria dois donos */
static void test_given(void) {
  start(3);
  OK(settle(3, 4000), "nao se acharam");
  int64_t t = ms();
  while (!net_area(g_a[0]) && ms() - t < 6000) for (int i = 0; i < 3; i++) step(i);
  OK(g_a[0]->net->owner, "o primeiro nao ficou com a area");
  net_area_done(g_a[0]);
  for (t = ms(); ms() - t < 60;) for (int i = 0; i < 3; i++) step(i);
  for (t = ms(); g_a[0]->net->owner && ms() - t < 3000;) { if (!g_a[1]->net->owner) net_area(g_a[1]); step(1); step(2); step(0); }
  OK(!g_a[0]->net->owner && !g_a[1]->net->owner, "a entrega nao ficou no caminho"); /* o segundo ainda não leu */
  net_area(g_a[2]);
  for (t = ms(); ms() - t < 40;) { step(0); net_read(g_a[2], peer(2, 0), ms()); }
  OK(!peer(2, 0)->denied, "disse que nao a tem com a entrega no caminho");
  for (t = ms(); !g_a[1]->net->owner && ms() - t < 2000;) step(1);
  OK(g_a[1]->net->owner, "a entrega nao chegou");
  net_area_done(g_a[1]);
  for (t = ms(); !g_a[2]->net->owner && ms() - t < 3000;) { net_area(g_a[2]); for (int i = 0; i < 3; i++) step(i); }
  OK(g_a[2]->net->owner && !g_a[0]->net->owner && !g_a[1]->net->owner, "o terceiro nao a recebeu, ou ha dois donos");
  stop();
}

int main(void) {
  air_use_lan(true, NULL);
  test_guards();
  test_given();
  test_forget();
  test_cross(40);
  test_drops(9);
  test_noise(200);
  printf("%d conferencias certas, %d falhas\n", g_ok, g_bad);
  return g_bad != 0;
}
