/* net_test: a conexão entre janelas do 3DS (air.c e uds.c), sem ROM: várias máquinas no mesmo processo, cada uma no seu lugar do mesmo ponto de encontro, chamando nwm::UDS como um jogo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <uchar.h>

#include "cecd.h"
#include "frd.h"
#include "ir.h"
#include "lan_ensaio.h"
#include "svcutil.h"
#include "uds.h"

static int checks, fails;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { fails++; printf("FALHOU (linha %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static char g_tag[64];
static void new_tag(void) { static int k; snprintf(g_tag, sizeof g_tag, "teste-%lld-%p-%d", (long long)time(NULL), (void *)&k, ++k); }

/* ---------- o meio ---------- */
static void test_air(void) {
  new_tag();
  Air *a[5];
  for (int i = 0; i < 5; i++) { char nm[16]; snprintf(nm, sizeof nm, "J%d", i); a[i] = air_open("t6", g_tag, nm, i + 1); CHECK(a[i], "abre %d", i); }
  for (int i = 0; i < 4; i++) CHECK(air_seat(a[i]) == i, "lugar de %d: %d", i, air_seat(a[i]));
  CHECK(air_seat(a[4]) == -1, "a quinta janela não tem lugar");
  Air *other = air_open("t7", g_tag, "outra", 1);
  CHECK(air_seat(other) == 0, "outra geração tem os seus lugares");
  for (int r = 0; r < 2; r++) for (int i = 0; i < 5; i++) air_poll(a[i], 100 + (uint64_t)i);
  air_poll(other, 1);
  CHECK(air_count(a[0]) == 3 && air_count(a[4]) == 0 && air_count(other) == 0, "quem vê quem: %d %d %d", air_count(a[0]), air_count(a[4]), air_count(other));
  int prof = 0;
  CHECK(!strcmp(air_name(a[0], 2, &prof), "J2") && prof == 3, "nome e perfil do vizinho");
  CHECK(air_lead(a[0], 3) == -3, "o avanço do vizinho: %lld", (long long)air_lead(a[0], 3));
  air_align(a[0], 3); air_poll(a[3], 110);
  CHECK(air_lead(a[0], 3) == -7 && air_lead(a[3], 0) == 7 && air_lead(a[0], 0) == 0, "acertado, conta do mesmo ponto");
  CHECK(!air_present(a[1], 1), "ninguém é vizinho de si mesmo");
  uint8_t d[AIR_MSG_MAX], o[AIR_MSG_MAX], big[AIR_BOARD_MAX];
  int from; uint32_t type, n;
  for (int i = 0; i < AIR_MSG_MAX; i++) o[i] = (uint8_t)(i * 7);
  /* mensagens: tamanho, conteúdo e ordem, dando muitas voltas na fila */
  uint32_t sent = 0, got = 0;
  bool good = true;
  for (int i = 0; i < 4000; i++) {
    uint32_t len = (uint32_t)(i * 37 % (AIR_MSG_MAX + 1));
    if (air_send(a[0], 1, 1000 + sent, o, len)) sent++; else good = false;
    if (i % 3 == 2) while (air_recv(a[1], &from, &type, d, &n)) { good &= from == 0 && type == 1000 + got && !memcmp(d, o, n); got++; }
  }
  while (air_recv(a[1], &from, &type, d, &n)) got++;
  CHECK(good && sent == 4000 && got == sent, "4000 mensagens na ordem: %u e %u", sent, got);
  while (air_send(a[0], 1, 5, o, 1000)) sent++;
  CHECK(!air_room(a[0], 1, 1000) && air_room(a[0], 2, 1000), "fila cheia só para quem não lê");
  got = 0;
  while (air_recv(a[1], &from, &type, d, &n)) got++;
  CHECK(got >= 60 && air_room(a[0], 1, 1000), "esvaziada, cabe de novo (%u)", got);
  CHECK(!air_send(a[0], 1, 1, o, AIR_MSG_MAX + 1) && !air_send(a[0], 0, 1, o, 1), "mensagem grande demais, ou para si mesmo, não vai");
  /* avisos */
  CHECK(air_read(a[1], 0, AIR_BEACON, big) == 0, "sem aviso");
  air_publish(a[0], AIR_BEACON, o, 500);
  CHECK(air_read(a[1], 0, AIR_BEACON, big) == 500 && !memcmp(big, o, 500), "o aviso chega");
  CHECK(air_read(a[1], 0, AIR_IR, big) == 0, "cada quadro é separado");
  air_publish(a[0], AIR_BEACON, NULL, 0);
  CHECK(air_read(a[1], 0, AIR_BEACON, big) == 0, "retirado, some");
  air_set_paused(a[0], true);
  CHECK(air_paused(a[1], 0) && !air_paused(a[0], 1), "pausa");
  /* saída e entrada: o lugar vago vai para quem esperava, e nada do anterior sobra */
  uint32_t s0 = air_session(a[1], 0);
  air_publish(a[0], AIR_BEACON, o, 10);
  air_send(a[1], 0, 9, o, 9);
  air_send(a[0], 1, 9, o, 9);
  air_close(a[0]);
  for (int i = 1; i < 4; i++) air_poll(a[i], 1);
  CHECK(!air_present(a[1], 0) && air_count(a[1]) == 2, "quem saiu some");
  clock_t t0 = clock();
  while (air_seat(a[4]) < 0 && (double)(clock() - t0) / CLOCKS_PER_SEC < 5) air_poll(a[4], 7);
  CHECK(air_seat(a[4]) == 0, "a quinta pega a vaga: %d", air_seat(a[4]));
  for (int i = 1; i < 5; i++) air_poll(a[i], 7);
  CHECK(air_session(a[1], 0) && air_session(a[1], 0) != s0, "é outra janela no mesmo lugar");
  CHECK(!air_paused(a[1], 0) && air_read(a[1], 0, AIR_BEACON, big) == 0, "sem a pausa nem o aviso da anterior");
  CHECK(!air_recv(a[4], &from, &type, d, &n), "sem as mensagens para a anterior");
  CHECK(!air_recv(a[1], &from, &type, d, &n), "sem as mensagens da anterior");
  air_close(other);
  for (int i = 1; i < 5; i++) air_close(a[i]);
  air_close(NULL);
}

/* ---------- a rede local ---------- */
enum { MEM = 0x08000000, OUT = MEM + 0x8000, BIG = MEM + 0x10000, MEMN = 0x20000, COMM = 0x00055D10 };
typedef struct { N3DS *n; uint8_t *mem; KObj *ses; Thread *t; uint32_t cmd[80]; } Con;

static Con con_new(const char *who, bool link) {
  Con c;
  memset(&c, 0, sizeof c);
  c.n = calloc(1, sizeof *c.n);
  c.mem = calloc(1, MEMN);
  if (!c.n || !c.mem || !n3ds_init(c.n)) { printf("sem memória\n"); exit(2); }
  n3ds_set_identity(c.n, who);
  n3ds_map_kernel_pages(c.n);
  mem_map(c.n, MEM, c.mem, MEMN, PERM_R | PERM_W);
  c.t = &c.n->thread[0];
  c.t->used = true; c.t->state = TS_READY; c.t->tls_va = VA_TLS; c.t->cpu.sys = c.n;
  if (service_connect(c.n, "nwm::UDS", &c.ses)) { printf("sem o serviço\n"); exit(2); }
  if (link && !n3ds_net_open(c.n, "t6", g_tag, who, 1)) { printf("sem o meio\n"); exit(2); }
  net_add(c.n);
  return c;
}
static void con_free(Con *c) {
  net_del(c->n);
  c->t->used = false;
  if (--c->ses->refs == 0) free(c->ses);
  n3ds_free(c->n); free(c->n); free(c->mem);
  memset(c, 0, sizeof *c);
}
static void run(Con *c, unsigned ms) { c->n->now += (uint64_t)ms * (ARM11_HZ / 1000); net_tick(c->n); }
static int g_nap_bad;
static uint32_t *call(Con *c, uint32_t head) {
  bool was = c->t->state == TS_SLEEP;
  c->cmd[0] = head;
  c->n->running = c->t;
  if (g_net) net_nap(120);
  service_request(&c->t->cpu, c->ses, c->cmd);
  c->n->running = NULL;
  if (head >> 16 == 0x14 && !was) { /* sem dados a consulta custa tempo: as outras threads andam */
    if (!c->cmd[1] || c->cmd[1] == 0xC8A113EA) g_nap_bad += (c->t->state == TS_SLEEP) != (c->cmd[1] || !c->cmd[2]);
    c->t->state = TS_READY; c->t->wake_at = ~(uint64_t)0;
  }
  if (c->t->state == TS_SLEEP) sys_write(c->n, c->t->tls_va + 0x80, c->cmd, 256);
  return c->cmd;
}
#define ASLEEP(c) ((c).t->state == TS_SLEEP)
static uint32_t *answer(Con *c) { sys_read(c->n, c->t->tls_va + 0x80, c->cmd, 256); return c->cmd; } /* a resposta que veio depois */
static bool signaled(Con *c, uint32_t h) { KObj *o = kobj_get(c->n, h, KT_EVENT); bool s = o && o->signaled; if (o) o->signaled = false; return s; }

static uint32_t uds_start(Con *c) { /* o evento de estado */
  uint8_t node[0x28] = {0};
  memcpy(node, &c->n->ident.seed, 8);
  node[8] = 'P'; node[10] = (uint8_t)c->n->ident.mac[5];
  c->cmd[1] = 0x14000; memcpy(&c->cmd[2], node, 0x28); c->cmd[12] = 0x400; c->cmd[13] = 0; c->cmd[14] = 0;
  call(c, 0x1B0302);
  return c->cmd[1] ? 0 : c->cmd[3];
}
static void net_info(uint8_t *f, int max, uint8_t id8, const char *app) {
  memset(f, 0, 0x108);
  f[6] = 11; f[0x10] = (uint8_t)(COMM >> 24); f[0x11] = (uint8_t)(COMM >> 16); f[0x12] = (uint8_t)(COMM >> 8); f[0x13] = (uint8_t)COMM; f[0x14] = id8; f[0x1C] = 1; f[0x1D] = (uint8_t)max;
  f[0x3F] = (uint8_t)strlen(app); memcpy(f + 0x40, app, strlen(app));
}
static uint32_t host(Con *c, int max, uint8_t id8, const char *app, const char *pass) {
  net_info(c->mem, max, id8, app);
  strcpy((char *)c->mem + 0x200, pass);
  c->cmd[1] = (uint32_t)strlen(pass); c->cmd[2] = 0x108 << 14 | 2; c->cmd[3] = MEM; c->cmd[4] = (uint32_t)strlen(pass) << 14 | 0xC02; c->cmd[5] = MEM + 0x200;
  return call(c, 0x1D0044)[1];
}
static void scan(Con *c, uint32_t comm, uint32_t id8) {
  memset(&c->cmd[1], 0, 20 * 4);
  c->cmd[1] = 0x4000; memset(&c->cmd[4], 0xFF, 6); c->cmd[15] = comm; c->cmd[16] = id8; c->cmd[19] = 0x4000 << 4 | 12; c->cmd[20] = BIG;
  call(c, 0xF0404);
}
static uint32_t entries(Con *c) { uint32_t v; memcpy(&v, c->mem + 0x10000 + 8, 4); return v; }
/* lê o anúncio como o jogo: percorre as etiquetas e monta a rede, os dados e os nós */
static bool parse(Con *c, uint32_t at, uint8_t *net, uint8_t *nodes) {
  const uint8_t *e = c->mem + 0x10000 + at;
  uint32_t total, a = 0, b = 0;
  memcpy(&total, e, 4);
  memset(net, 0, 0x108);
  memcpy(net, e + 8, 6); net[6] = e[5];
  for (uint32_t p = 0x1C + 12; p + 2 <= total; p += 2u + e[p + 1]) {
    if (e[p] != 0xDD || e[p + 2] != 0 || e[p + 3] != 0x1F || e[p + 4] != 0x32) continue;
    if (e[p + 5] == 0x15) { memcpy(net + 0x0C, e + p + 2, 0x1F); net[0x3F] = e[p + 2 + 0x33]; memcpy(net + 0x40, e + p + 2 + 0x34, net[0x3F]);
      uint8_t t[256], h[20]; uint32_t n = e[p + 1]; memcpy(t, e + p + 2, n); memset(t + 0x1F, 0, 20); n3ds_sha1(t, n, h); if (memcmp(h, e + p + 2 + 0x1F, 20)) return false; }
    if (e[p + 5] == 0x18) { a = e[p + 1]; memcpy(c->mem + 0x400, e + p + 2, a); }
    if (e[p + 5] == 0x19) { b = e[p + 1]; memcpy(c->mem + 0x600, e + p + 2, b); }
  }
  if (!a) return false;
  memcpy(c->mem, net, 0x108);
  c->cmd[1] = 0x108 << 14 | 2; c->cmd[2] = MEM; c->cmd[3] = a << 14 | 0x402; c->cmd[4] = MEM + 0x400; c->cmd[5] = b << 14 | 0x802; c->cmd[6] = MEM + 0x600; c->cmd[64] = 0x280 << 14 | 2; c->cmd[65] = OUT;
  if (call(c, 0x1F0006)[1]) return false;
  memcpy(nodes, c->mem + 0x8000, 0x280);
  return true;
}
static void join(Con *c, const uint8_t *net, int kind, const char *pass) {
  memcpy(c->mem, net, 0x108); strcpy((char *)c->mem + 0x200, pass);
  c->cmd[1] = (uint32_t)kind; c->cmd[2] = (uint32_t)strlen(pass); c->cmd[3] = 0x108 << 14 | 0x402; c->cmd[4] = MEM; c->cmd[5] = (uint32_t)strlen(pass) << 14 | 2; c->cmd[6] = MEM + 0x200;
  call(c, 0x1E0084);
}
typedef struct { uint32_t status, why; uint16_t id, changed, node[16]; uint8_t total, max; uint16_t mask; } Status;
static Status status(Con *c) { Status s; call(c, 0xB0000); memcpy(&s, &c->cmd[2], sizeof s); return s; }
static uint32_t bind(Con *c, uint32_t id, uint8_t ch, uint16_t from) { c->cmd[1] = id; c->cmd[2] = 0x2E30; c->cmd[3] = ch; c->cmd[4] = from; return call(c, 0x120100)[1] ? 0 : c->cmd[3]; }
static uint32_t send_(Con *c, uint16_t dst, uint8_t ch, const void *d, uint32_t n) {
  memcpy(c->mem + 0x1000, d, n);
  c->cmd[1] = 1; c->cmd[2] = dst; c->cmd[3] = ch; c->cmd[4] = n / 4; c->cmd[5] = n; c->cmd[6] = 2; c->cmd[7] = n << 14 | 0x1402; c->cmd[8] = MEM + 0x1000;
  return call(c, 0x170182)[1];
}
static int pull(Con *c, uint32_t id, uint32_t max, uint16_t *src) { /* -1 = erro */
  c->cmd[1] = id; c->cmd[2] = max / 4; c->cmd[3] = max; c->cmd[64] = max << 14 | 2; c->cmd[65] = OUT;
  call(c, 0x1400C0);
  if (c->cmd[1]) return -1;
  if (src) *src = (uint16_t)c->cmd[3];
  return (int)c->cmd[2];
}

static void test_uds(void) {
  new_tag();
  uint8_t h[20];
  static const uint8_t ABC[20] = {0xA9, 0x99, 0x3E, 0x36, 0x47, 0x06, 0x81, 0x6A, 0xBA, 0x3E, 0x25, 0x71, 0x78, 0x50, 0xC2, 0x6C, 0x9C, 0xD0, 0xD8, 0x9D};
  n3ds_sha1("abc", 3, h);
  CHECK(!memcmp(h, ABC, 20), "SHA-1 de abc");
  static const uint8_t LONGO[20] = {0x84, 0x98, 0x3E, 0x44, 0x1C, 0x3B, 0xD2, 0x6E, 0xBA, 0xAE, 0x4A, 0xA1, 0xF9, 0x51, 0x29, 0xE5, 0xE5, 0x46, 0x70, 0xF1};
  n3ds_sha1("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, h);
  CHECK(!memcmp(h, LONGO, 20), "SHA-1 de dois blocos");
  Con c[4];
  for (int i = 0; i < 4; i++) { char w[16]; snprintf(w, sizeof w, "C%d", i); c[i] = con_new(w, true); }
  for (int i = 0; i < 4; i++) for (int j = 0; j < i; j++) CHECK(c[i].n->ident.principal != c[j].n->ident.principal && memcmp(c[i].n->ident.mac, c[j].n->ident.mac, 6), "aparelhos diferentes");
  CHECK((uint32_t)c[0].n->ident.friend_code == c[0].n->ident.principal && c[0].n->ident.friend_code >> 39 == 0, "código de amigo");
  CHECK(call(&c[0], 0xB0000)[1] != 0, "antes de iniciar, erro");
  uint32_t ev[4];
  for (int i = 0; i < 4; i++) { ev[i] = uds_start(&c[i]); CHECK(ev[i], "inicia"); run(&c[i], 5); }
  for (int i = 0; i < 4; i++) run(&c[i], 5);
  Status s = status(&c[0]);
  CHECK(s.status == 3 && s.mask == 0, "sem rede: %u", s.status);
  scan(&c[1], COMM, 0xFF);
  CHECK(ASLEEP(c[1]), "a busca leva um tempo");
  run(&c[1], 200); CHECK(ASLEEP(c[1]), "ainda buscando");
  run(&c[1], 200); CHECK(!ASLEEP(c[1]) && answer(&c[1])[1] == 0 && entries(&c[1]) == 0, "nenhuma rede");
  CHECK(host(&c[0], 3, 2, "dados do jogo", "senha") == 0 && signaled(&c[0], ev[0]), "hospeda");
  s = status(&c[0]);
  CHECK(s.status == 6 && s.id == 1 && s.total == 1 && s.max == 3 && s.mask == 1 && s.changed == 1 && s.node[0] == 1, "sou o anfitrião");
  CHECK(status(&c[0]).changed == 0, "a mudança é informada uma vez");
  /* filtros da busca */
  static const struct { uint32_t comm, id; uint32_t n; } F[] = {{COMM, 0xFF, 1}, {COMM, 2, 1}, {COMM, 3, 0}, {0xFFFFFFFFu, 0xFF, 1}, {COMM + 0x100, 0xFF, 0}};
  for (size_t i = 0; i < sizeof F / sizeof F[0]; i++) { scan(&c[1], F[i].comm, F[i].id); run(&c[1], 400); CHECK(entries(&c[1]) == F[i].n, "busca %08X/%u: %u", F[i].comm, F[i].id, entries(&c[1])); }
  scan(&c[1], COMM, 0xFF); run(&c[1], 400);
  uint8_t net[0x108], nodes[0x280];
  CHECK(parse(&c[1], 12, net, nodes), "o anúncio se lê");
  CHECK(!memcmp(net, c[0].n->ident.mac, 6) && net[0x14] == 2 && net[0x1C] == 1 && net[0x1D] == 3 && net[0x3F] == 13 && !memcmp(net + 0x40, "dados do jogo", 13), "a rede do anúncio");
  CHECK(!memcmp(nodes, &c[0].n->ident.seed, 8) && nodes[8] == 'P' && nodes[0x20] == 1 && !nodes[0x28 + 0x20], "o nó do anúncio");
  /* senha errada, senha certa */
  join(&c[1], net, 1, "outra");
  CHECK(ASLEEP(c[1]) && status(&c[0]).total == 1, "pedido com a senha errada");
  c[1].t->state = TS_SLEEP; run(&c[1], 5);
  CHECK(!ASLEEP(c[1]) && answer(&c[1])[1] != 0 && status(&c[1]).status == 3, "recusado");
  uint32_t bev1 = bind(&c[1], 2, 0xF3, 0xFFFF), bev0 = bind(&c[0], 2, 0xF3, 0xFFFF);
  CHECK(bev0 && bev1, "liga o canal");
  join(&c[1], net, 1, "senha");
  CHECK(ASLEEP(c[1]), "entrar espera a resposta");
  net_tick(c[0].n); net_tick(c[1].n);
  CHECK(!ASLEEP(c[1]) && answer(&c[1])[1] == 0, "entrou");
  s = status(&c[1]);
  CHECK(s.status == 9 && s.why == 1 && s.id == 2 && s.total == 2 && s.mask == 3 && signaled(&c[1], ev[1]), "sou o nó 2: %u %u", s.status, s.id);
  s = status(&c[0]);
  CHECK(s.status == 6 && s.total == 2 && s.mask == 3 && s.changed == 2 && signaled(&c[0], ev[0]), "o anfitrião viu entrar");
  c[0].cmd[1] = 2; call(&c[0], 0xD0040);
  CHECK(c[0].cmd[1] == 0 && !memcmp(&c[0].cmd[2], &c[1].n->ident.seed, 8), "quem é o nó 2");
  c[0].cmd[1] = 3; CHECK(call(&c[0], 0xD0040)[1] != 0, "não há nó 3");
  CHECK(n3ds_net_peers(c[0].n) == 1 && n3ds_net_peers(c[1].n) == 1, "na mesma rede");
  /* pacotes */
  uint16_t src = 0;
  CHECK(pull(&c[1], 2, 0x5DC, &src) == 0, "nada ainda");
  CHECK(send_(&c[0], 2, 0xF3, "ola", 3) == 0 && send_(&c[0], 0xFFFF, 0xF3, "para todos", 10) == 0, "envia");
  net_tick(c[1].n);
  CHECK(signaled(&c[1], bev1), "o evento do canal avisa");
  CHECK(pull(&c[1], 2, 0x5DC, &src) == 3 && src == 1 && !memcmp(c[1].mem + 0x8000, "ola", 3), "primeiro pacote");
  CHECK(pull(&c[1], 2, 4, &src) == -1, "o buffer pequeno demais não consome o pacote");
  CHECK(pull(&c[1], 2, 0x5DC, &src) == 10 && !memcmp(c[1].mem + 0x8000, "para todos", 10) && pull(&c[1], 2, 0x5DC, &src) == 0, "segundo pacote, e acabou");
  enum { FRAME = 0x5C6 };
  uint8_t big[FRAME + 1];
  for (size_t i = 0; i < sizeof big; i++) big[i] = (uint8_t)(i * 13);
  CHECK(send_(&c[1], 1, 0xF3, big, FRAME) == 0 && send_(&c[1], 1, 0xF3, big, FRAME + 1) != 0, "o maior pacote");
  CHECK(pull(&c[0], 2, 0x5DC, &src) == FRAME && src == 2 && !memcmp(c[0].mem + 0x8000, big, FRAME), "chega inteiro");
  CHECK(send_(&c[1], 2, 0xF3, "x", 1) != 0 && send_(&c[1], 5, 0xF3, "x", 1) != 0, "para si mesmo ou para um nó que não existe");
  CHECK(send_(&c[1], 1, 0x44, "x", 1) == 0 && pull(&c[0], 2, 0x5DC, &src) == 0, "outro canal não chega aqui");
  /* terceira janela, rede cheia, dados novos do anfitrião */
  CHECK(bind(&c[2], 2, 0xF3, 1) != 0, "o canal só do anfitrião");
  join(&c[2], net, 1, "senha"); for (int k = 0; k < 3; k++) net_tick(c[k].n); net_tick(c[2].n);
  CHECK(status(&c[2]).id == 3 && status(&c[1]).mask == 7 && status(&c[0]).total == 3, "três na rede");
  CHECK(send_(&c[1], 3, 0xF3, "do dois", 7) == 0 && pull(&c[2], 2, 0x5DC, &src) == 0, "o canal ligado só ao nó 1 não recebe do 2");
  CHECK(send_(&c[0], 3, 0xF3, "do um", 5) == 0 && pull(&c[2], 2, 0x5DC, &src) == 5 && src == 1, "e recebe do 1");
  join(&c[3], net, 1, "senha"); net_tick(c[0].n); net_tick(c[3].n);
  CHECK(answer(&c[3])[1] != 0 && status(&c[3]).status == 3, "rede cheia");
  memcpy(c[0].mem, "novo", 4); c[0].cmd[1] = 4; c[0].cmd[2] = 4 << 14 | 0x1002; c[0].cmd[3] = MEM;
  CHECK(call(&c[0], 0x100042)[1] == 0, "muda os dados do anúncio");
  c[1].cmd[1] = 0xC8; c[1].cmd[64] = 0xC8 << 14 | 2; c[1].cmd[65] = OUT; call(&c[1], 0x110040);
  CHECK(c[1].cmd[1] == 0 && c[1].cmd[2] == 4 && !memcmp(c[1].mem + 0x8000, "novo", 4), "quem está na rede vê os dados novos");
  /* fechar a rede a novos: o assistente e o cliente */
  c[0].cmd[1] = 1; c[0].cmd[2] = 0; CHECK(call(&c[0], 0x70080)[1] == 0, "abre a quem só assiste");
  CHECK(bind(&c[3], 2, 0xF3, 0xFFFF) != 0, "liga o canal de quem assiste");
  join(&c[3], net, 2, "senha"); net_tick(c[0].n); net_tick(c[3].n);
  CHECK(status(&c[3]).status == 10 && status(&c[0]).total == 3, "quem assiste não é nó");
  for (int k = 0; k < 4; k++) net_tick(c[k].n);
  CHECK(send_(&c[1], 0xFFFF, 0xF3, "a todos", 7) == 0 && pull(&c[3], 2, 0x5DC, &src) == 7 && src == 2 && send_(&c[3], 1, 0xF3, "x", 1) != 0, "quem assiste recebe e não envia");
  call(&c[0], 0x60000); net_tick(c[3].n);
  CHECK(status(&c[3]).status == 3 && status(&c[3]).why == 4, "tirado da rede");
  /* andar juntas */
  for (int k = 0; k < 3; k++) net_tick(c[k].n);
  CHECK(!n3ds_net_wait(c[0].n, true), "ninguém adiantado");
  c[0].n->now += 6ull * FRAME_CYCLES; net_tick(c[0].n);
  CHECK(n3ds_net_wait(c[0].n, true) && !n3ds_net_wait(c[1].n, true), "a adiantada espera, a atrasada não");
  n3ds_net_paused(c[1].n, true); n3ds_net_paused(c[2].n, true);
  net_sync();
  CHECK(!n3ds_net_wait(c[0].n, false) && n3ds_net_wait(c[0].n, true), "a que está no menu conta só para quem pede");
  c[1].n->now += 6ull * FRAME_CYCLES; c[2].n->now += 6ull * FRAME_CYCLES; net_tick(c[1].n); net_tick(c[2].n);
  net_sync();
  CHECK(!n3ds_net_wait(c[0].n, true), "alcançada, anda de novo");
  n3ds_net_paused(c[1].n, false); n3ds_net_paused(c[2].n, false);
  /* o mesmo entre vizinhos de fora da rede, no modo sem janela: folga maior, contada de quando se pede */
  CHECK(!n3ds_net_near(c[3].n, true), "a contagem começa agora");
  c[3].n->now += 20ull * FRAME_CYCLES; net_tick(c[3].n);
  CHECK(!n3ds_net_near(c[3].n, false), "vinte quadros ainda cabem na folga");
  c[3].n->now += 20ull * FRAME_CYCLES; net_tick(c[3].n);
  CHECK(n3ds_net_near(c[3].n, false) && !n3ds_net_near(c[0].n, true), "quarenta não; a atrasada não espera ninguém");
  for (int k = 0; k < 3; k++) n3ds_net_paused(c[k].n, true);
  net_sync();
  CHECK(!n3ds_net_near(c[3].n, false), "parada não segura quem anda");
  for (int k = 0; k < 3; k++) n3ds_net_paused(c[k].n, false);
  CHECK(!n3ds_net_near(c[3].n, true), "e a contagem recomeça");
  net_sync();
  bool circle = false;
  for (int r = 0; r < 2000; r++) { /* andem como andarem, uma das quatro sempre pode seguir: esperar em círculo travaria todas */
    bool free_ = false;
    for (int k = 0; k < 4; k++) {
      if (rand() % 40 == 0) n3ds_net_near(c[k].n, true);
      if (!n3ds_net_wait(c[k].n, true) && !n3ds_net_near(c[k].n, false)) { free_ = true; c[k].n->now += (uint64_t)(rand() % 9) * FRAME_CYCLES; net_tick(c[k].n); }
    }
    if (!free_ && g_net) { net_sync(); for (int k = 0; k < 4; k++) free_ |= !n3ds_net_wait(c[k].n, true) && !n3ds_net_near(c[k].n, false); }
    circle |= !free_;
  }
  CHECK(!circle, "nunca as quatro esperam ao mesmo tempo");
  /* um sai, outro é tirado, o anfitrião fecha */
  call(&c[1], 0xA0000);
  CHECK(status(&c[1]).status == 3 && pull(&c[1], 2, 0x5DC, &src) == -1, "saiu, e os canais fecharam");
  net_tick(c[0].n); s = status(&c[0]); net_tick(c[2].n);
  CHECK(s.total == 2 && s.mask == 5 && (s.changed & 2) && status(&c[2]).mask == 5, "os outros veem a saída: %X", s.mask);
  scan(&c[1], COMM, 0xFF); run(&c[1], 400);
  CHECK(parse(&c[1], 12, net, nodes), "ainda no ar");
  join(&c[1], net, 1, "senha"); net_tick(c[0].n); net_tick(c[1].n);
  CHECK(status(&c[1]).id == 2, "volta para a vaga");
  c[0].cmd[1] = 3; CHECK(call(&c[0], 0x50040)[1] == 0, "tira o nó 3");
  net_tick(c[2].n);
  CHECK(status(&c[2]).status == 3 && status(&c[0]).mask == 3, "tirado");
  CHECK(call(&c[0], 0xA0000)[1] != 0, "o anfitrião não se desconecta: fecha a rede");
  CHECK(call(&c[0], 0x80000)[1] == 0 && call(&c[0], 0x80000)[1] != 0, "fecha uma vez só");
  net_tick(c[1].n);
  CHECK(status(&c[1]).status == 3 && status(&c[1]).why == 4, "a rede acabou para quem estava nela");
  scan(&c[1], COMM, 0xFF); run(&c[1], 400); CHECK(entries(&c[1]) == 0, "saiu do ar");
  join(&c[1], net, 1, "senha"); run(&c[1], 400);
  CHECK(answer(&c[1])[1] != 0 && status(&c[1]).status == 3, "entrar numa rede que já fechou");
  /* a janela do outro some sem avisar */
  for (int quem = 0; quem < 2; quem++) {
    CHECK(host(&c[0], 2, 2, "", "s") == 0, "hospeda de novo");
    scan(&c[1], COMM, 0xFF); run(&c[1], 400);
    CHECK(parse(&c[1], 12, net, nodes), "no ar");
    join(&c[1], net, 1, "s"); net_tick(c[0].n); net_tick(c[1].n);
    CHECK(status(&c[1]).status == 9, "conectados");
    int fica = !quem;
    con_free(&c[quem]);
    net_tick(c[fica].n); net_tick(c[fica].n);
    s = status(&c[fica]);
    CHECK(fica ? s.status == 3 && s.why == 4 : s.status == 6 && s.total == 1, "a que ficou percebe (%d): %u %u", quem, s.status, s.total);
    c[quem] = con_new(quem ? "C1" : "C0", true);
    CHECK(uds_start(&c[quem]), "volta");
    if (!fica) call(&c[0], 0x80000);
    for (int r = 0; r < 2; r++) for (int k = 0; k < 4; k++) net_tick(c[k].n);
  }
  /* desligar a conexão no meio */
  CHECK(host(&c[0], 2, 2, "", "s") == 0, "hospeda");
  scan(&c[1], COMM, 0xFF); run(&c[1], 400); parse(&c[1], 12, net, nodes);
  join(&c[1], net, 1, "s"); net_tick(c[0].n); net_tick(c[1].n);
  n3ds_net_close(c[1].n); net_tick(c[0].n);
  CHECK(status(&c[1]).status == 3 && status(&c[0]).total == 1 && !n3ds_air(c[1].n), "desligar tira da rede");
  scan(&c[1], COMM, 0xFF); run(&c[1], 400); CHECK(entries(&c[1]) == 0, "desligada, não acha ninguém");
  CHECK(n3ds_net_open(c[1].n, "t6", g_tag, "C1", 1), "liga de novo"); net_settle(); net_tick(c[1].n);
  scan(&c[1], COMM, 0xFF); run(&c[1], 400); CHECK(entries(&c[1]) == 1, "e volta a achar");
  call(&c[1], 0x30000);
  CHECK(call(&c[1], 0xB0000)[1] != 0, "encerrado");
  for (int i = 0; i < 4; i++) con_free(&c[i]);
}

/* comandos ao acaso: nada pode travar nem sair da memória (vale sob o ASan) */
static void test_uds_edges(void) { /* os limites da rede, e o pacote de uma rede que já acabou */
  new_tag();
  Con c[2] = {con_new("E0", true), con_new("E1", true)};
  uint8_t net[0x108], nodes[0x280];
  for (int i = 0; i < 2; i++) uds_start(&c[i]);
  for (int r = 0; r < 3; r++) for (int i = 0; i < 2; i++) run(&c[i], 5);
  CHECK(host(&c[0], 0, 1, "x", "senha") && host(&c[0], 17, 1, "x", "senha"), "rede de nenhum ou de 17 lugares não existe");
  CHECK(!host(&c[0], 2, 1, "x", "senha"), "a de dois, sim");
  net_tick(c[1].n); scan(&c[1], COMM, 0xFF); run(&c[1], 400);
  CHECK(parse(&c[1], 12, net, nodes), "o anúncio");
  join(&c[1], net, 1, "senha"); net_tick(c[0].n); net_tick(c[1].n);
  CHECK(status(&c[1]).status == 9 && status(&c[0]).total == 2, "entrou");
  call(&c[0], 0x80000);
  CHECK(!host(&c[0], 2, 1, "x", "senha") && bind(&c[0], 7, 5, 0xFFFF), "o anfitrião abre outra rede");
  struct { uint32_t net; uint16_t src, dst; uint8_t channel, pad[3]; char d[8]; } old = {0xABCD, 2, 1, 5, {0}, "velho"}; /* já estava a caminho */
  CHECK(air_send(n3ds_air(c[1].n), 0, 7, &old, sizeof old), "manda"); net_tick(c[0].n);
  CHECK(pull(&c[0], 7, 0x5DC, NULL) == 0, "o pacote da rede anterior não entra na nova");
  for (int i = 0; i < 2; i++) con_free(&c[i]);
}

static uint32_t g_rnd = 12345;
static uint32_t rnd(void) { g_rnd = g_rnd * 1103515245u + 12345u; return g_rnd >> 16; }
static void test_fuzz(void) {
  new_tag();
  Con c[3];
  for (int i = 0; i < 3; i++) { char w[16]; snprintf(w, sizeof w, "F%d", i); c[i] = con_new(w, true); uds_start(&c[i]); }
  int hosts = 0, joins = 0;
  for (int it = 0; it < 60000; it++) {
    Con *k = &c[rnd() % 3];
    static const uint32_t IDS[] = {3, 5, 6, 7, 8, 0xA, 0xB, 0xD, 0xF, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x17, 0x1A, 0x1B, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x33, 0x17, 0x14, 0x17, 0x14};
    if (!(rnd() % 40)) for (int i = 0; i < 3; i++) run(&c[i], rnd() % 200);
    if (ASLEEP(*k)) { run(k, 50); continue; }
    uint32_t q = rnd() % 12;
    if (q == 0) { hosts += host(k, 1 + (int)(rnd() % 17), 2, "abc", "s") == 0; continue; }
    if (q == 1) { uint8_t b[AIR_BOARD_MAX]; Air *a = n3ds_air(k->n); int s = (int)(rnd() % 4); if (air_read(a, s, AIR_BEACON, b)) { join(k, b + 4, 1 + (int)(rnd() % 2), "s"); for (int i = 0; i < 3; i++) net_tick(c[i].n); net_tick(k->n); joins++; } continue; }
    if (q == 2) { uint8_t z[AIR_MSG_MAX]; for (size_t i = 0; i < sizeof z; i++) z[i] = (uint8_t)rnd(); air_send(n3ds_air(k->n), (int)(rnd() % 4), rnd() % 9, z, rnd() % (AIR_MSG_MAX + 1)); continue; } /* lixo no meio */
    for (int i = 1; i < 66; i++) k->cmd[i] = rnd() % 3 == 0 ? MEM + (rnd() % (MEMN + 0x100)) : rnd() % 3 == 0 ? rnd() << 16 | rnd() : rnd() % 40;
    call(k, IDS[rnd() % (sizeof IDS / sizeof IDS[0])] << 16 | (rnd() & 0xFFF));
  }
  CHECK(hosts > 100 && joins > 100, "o fuzz chegou a hospedar (%d) e a entrar (%d)", hosts, joins);
  for (int i = 0; i < 3; i++) con_free(&c[i]);
}

/* o aviso de erro do sistema, na ordem em que o jogo o abre quando a comunicação cai */
static void frame(Con *c, uint32_t keys, bool touch) { n3ds_set_input(c->n, keys, 0, 0, touch, 10, 10); services_vblank(c->n); }
static void test_applet(void) {
  enum { ERR = 0x406, APP = 0x300 };
  Con c = con_new("aviso", false);
  KObj *uds = c.ses, *apt;
  if (service_connect(c.n, "APT:U", &apt)) { printf("sem o APT\n"); exit(2); }
  c.ses = apt;
  c.cmd[1] = APP; c.cmd[2] = 0; call(&c, 0x20080);
  uint32_t resume = c.cmd[4];
  c.cmd[1] = ERR; CHECK(call(&c, 0x90040)[1] == 0 && c.cmd[2] == 0, "fechado, não está registrado");
  c.cmd[1] = APP; CHECK(call(&c, 0x90040)[2] == 1, "o jogo está");
  c.cmd[1] = APP; CHECK(call(&c, 0x180040)[1] != 0, "só abre miniaplicativos");
  c.cmd[1] = ERR; CHECK(call(&c, 0x180040)[1] == 0, "prepara");
  c.cmd[1] = ERR; CHECK(call(&c, 0x90040)[2] == 1, "fica registrado");
  uint32_t cap[8] = {0xBC000, 0}; /* a cópia da tela */
  memcpy(c.mem, cap, sizeof cap);
  c.cmd[1] = APP; c.cmd[2] = ERR; c.cmd[3] = 2; c.cmd[4] = 32; c.cmd[5] = 0; c.cmd[6] = 0; c.cmd[7] = 32 << 14 | 2; c.cmd[8] = MEM;
  CHECK(call(&c, 0xC0104)[1] == 0 && signaled(&c, resume), "pede a memória da cópia, e o jogo é avisado");
  #define RECV(id) (c.cmd[1] = APP, c.cmd[2] = 0x1000, c.cmd[64] = 0x1000 << 14 | 2, c.cmd[65] = OUT, call(&c, (id) << 16 | 0x80))
  RECV(0xEu); CHECK(c.cmd[2] == ERR && c.cmd[3] == 3 && c.cmd[6], "olha a resposta sem tirar");
  RECV(0xDu); KObj *shm = kobj_get(c.n, c.cmd[6], KT_SHMEM);
  CHECK(c.cmd[2] == ERR && c.cmd[3] == 3 && c.cmd[4] == 0 && shm && shm->shm_size == 0xBC000 && shm->shm_def, "a memória veio");
  RECV(0xDu); CHECK(c.cmd[3] == 0, "e só uma vez");
  static const char16_t MSG[] = u"A comunicação caiu.\nVolte \xD800 já";
  memset(c.mem, 0, 0x1000); c.mem[0] = 1; memcpy(c.mem + 0xC, MSG, sizeof MSG);
  c.cmd[1] = ERR; c.cmd[2] = 0xF80; c.cmd[3] = 0; c.cmd[4] = 0; c.cmd[5] = 0xF80 << 14 | 2; c.cmd[6] = MEM;
  CHECK(call(&c, 0x1E0084)[1] == 0, "inicia");
  const char *t = n3ds_applet_text(c.n);
  CHECK(t && !strcmp(t, "A comunicação caiu.\nVolte   já"), "o texto: %s", t ? t : "(nenhum)");
  signaled(&c, resume);
  frame(&c, KEY_A, false); frame(&c, KEY_A, false);
  CHECK(n3ds_applet_text(c.n) && !signaled(&c, resume), "o A que já estava apertado não fecha");
  frame(&c, 0, false); frame(&c, KEY_UP, false); CHECK(n3ds_applet_text(c.n), "nem o direcional");
  frame(&c, KEY_A, false); CHECK(!n3ds_applet_text(c.n) && signaled(&c, resume), "o A fecha e acorda o jogo");
  CHECK(applet_owns_input(c.n), "o jogo não vê esse A"); frame(&c, 0, false); CHECK(!applet_owns_input(c.n), "até o jogador soltar");
  RECV(0xDu); CHECK(c.cmd[2] == ERR && c.cmd[3] == 10 && c.cmd[4] == 0xF80 && c.mem[0x8000] == 1 && c.mem[0x8000 + 0xF70] == 1 && !memcmp(c.mem + 0x800C, MSG, sizeof MSG), "o parâmetro volta com o resultado");
  c.cmd[1] = ERR; CHECK(call(&c, 0x90040)[2] == 0, "e ele deixa de existir");
  /* um código em vez de texto, fechado pelo toque; o contrato e os outros miniaplicativos respondem sem tela */
  for (int k = 0; k < 3; k++) {
    uint32_t who = k == 2 ? 0x401 : ERR, code = 225001;
    memset(c.mem, 0, 0x1000); c.mem[0] = k == 1 ? 5 : 0; memcpy(c.mem + 4, &code, 4);
    c.cmd[1] = who; call(&c, 0x180040);
    c.cmd[1] = who; c.cmd[2] = 0xF80; c.cmd[5] = 0xF80 << 14 | 2; c.cmd[6] = MEM; call(&c, 0x1E0084);
    t = n3ds_applet_text(c.n);
    if (k == 0) { CHECK(t && strstr(t, "022-5001"), "o código: %s", t ? t : "(nenhum)"); frame(&c, 0, false); frame(&c, 0, true); }
    CHECK(!n3ds_applet_text(c.n), "fechado (%d)", k);
    RECV(0xDu); CHECK(c.cmd[2] == who && c.cmd[3] == 10, "acorda (%d)", k);
  }
  for (int it = 0; it < 40000; it++) {
    static const uint32_t IDS[] = {0x9, 0xB, 0xC, 0xD, 0xE, 0x16, 0x18, 0x1E, 0x3B};
    for (int i = 1; i < 66; i++) c.cmd[i] = rnd() % 3 == 0 ? MEM + rnd() % (MEMN + 0x100) : rnd() % 3 == 0 ? rnd() << 16 | rnd() : rnd() % 3 ? rnd() % 40 : ERR;
    if (rnd() % 2) c.cmd[1] = ERR;
    call(&c, IDS[rnd() % (sizeof IDS / sizeof IDS[0])] << 16);
    if (!(rnd() % 20)) frame(&c, rnd() & 0xFFF, rnd() & 1);
    if (!(it % 500)) for (int h = 1; h < MAX_HANDLES; h++) if (c.n->handles[h] && c.n->handles[h]->type == KT_SHMEM) { KObj *o = c.n->handles[h]; c.n->handles[h] = NULL; if (!--o->refs) free(o); }
  }
  CHECK(1, "comandos ao acaso");
  if (--apt->refs == 0) free(apt);
  c.ses = uds;
  con_free(&c);
}

/* ---------- o infravermelho ---------- */
enum { IRM = 0x1000, RSIZE = 0x25A, SLOTS = 2, CAP = RSIZE - 8 * SLOTS };
static uint32_t *ircall(Con *c, KObj *ses, uint32_t head) {
  c->cmd[0] = head;
  c->n->running = c->t;
  service_request(&c->t->cpu, ses, c->cmd);
  c->n->running = NULL;
  return c->cmd;
}
static KObj *ir_ses(Con *c) { KObj *s = NULL; if (service_connect(c->n, "ir:USER", &s)) { printf("sem ir:USER\n"); exit(2); } return s; }
static uint32_t ir_block(Con *c) { KObj *o = kobj_new(c->n, KT_SHMEM); o->shm_host = c->mem + IRM; o->shm_size = 0x2000; uint32_t h = kobj_handle(c->n, o); o->refs--; return h; }
static uint32_t ir_begin(Con *c, KObj *s, uint32_t size, uint32_t ring, uint32_t slots, uint32_t h) {
  c->cmd[1] = size; c->cmd[2] = ring; c->cmd[3] = slots; c->cmd[4] = RSIZE; c->cmd[5] = SLOTS; c->cmd[6] = 3; c->cmd[7] = 0; c->cmd[8] = h;
  return ircall(c, s, 0x180182)[1];
}
static uint32_t ir_send(Con *c, KObj *s, const void *d, uint32_t k) { memcpy(c->mem + 0x8000, d, k); c->cmd[1] = k; c->cmd[2] = k << 14 | 2; c->cmd[3] = OUT; return ircall(c, s, 0xD0042)[1]; }
static uint32_t rd(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int ir_take(Con *c, KObj *s, uint8_t *o) { /* lê o próximo pacote direto do bloco, como o jogo; -1 = nenhum, -2 = estragado */
  const uint8_t *m = c->mem + IRM, *e = m + 0x20 + 8 * rd(m + 0x10), *data = m + 0x20 + 8 * SLOTS;
  uint8_t p[1200], crc = 0;
  if (!rd(m + 0x18)) return -1;
  uint32_t at = rd(e), len = rd(e + 4), k, h;
  if (at >= CAP || len > CAP) return -2;
  for (uint32_t i = 0; i < len; i++) p[i] = data[(at + i) % CAP];
  for (uint32_t i = 0; i + 1 < len; i++) for (int b = 7; b >= 0; b--) { bool x = (crc >> 7 ^ p[i] >> b) & 1; crc = (uint8_t)(crc << 1); if (x) crc ^= 7; }
  k = p[2] & 0x40 ? (p[2] & 0x3Fu) << 8 | p[3] : p[2]; h = p[2] & 0x40 ? 4 : 3;
  c->cmd[1] = 1;
  if (p[0] != 0xA5 || p[1] != m[13] || len != h + k + 1 || crc != p[len - 1] || ircall(c, s, 0x190040)[1]) return -2;
  memcpy(o, p + h, k);
  return (int)k;
}
static void ticks(Con *c, int k) { for (int r = 0; r < 4; r++) for (int i = 0; i < k; i++) run(&c[i], 5); }
static void test_ir(void) {
  new_tag();
  Con c[3]; KObj *s[3]; uint32_t ev[3][3], h[3];
  const uint8_t *m[3];
  uint8_t d[1100], o[1200];
  for (int i = 0; i < 1100; i++) d[i] = (uint8_t)(i * 13 + 1);
  for (int i = 0; i < 3; i++) {
    char w[16]; snprintf(w, sizeof w, "I%d", i);
    c[i] = con_new(w, true); s[i] = ir_ses(&c[i]); m[i] = c[i].mem + IRM; h[i] = ir_block(&c[i]);
  }
  CHECK(ircall(&c[0], s[0], 0x702C0)[1] == 0xC8A10C01, "sem iniciar não procura");
  CHECK(ir_begin(&c[0], s[0], 0x2000, RSIZE, SLOTS, 0x1234) && ir_begin(&c[0], s[0], 0x4000, RSIZE, SLOTS, h[0]) && ir_begin(&c[0], s[0], 0x2000, 0x3000, SLOTS, h[0]) && ir_begin(&c[0], s[0], 0x2000, RSIZE, 0, h[0])
        && ir_begin(&c[0], s[0], 0x2000, 16, 2, h[0]) && ir_begin(&c[0], s[0], 0x2000, RSIZE, 0x20000001, h[0]), "bloco que não serve");
  for (int i = 0; i < 3; i++) {
    CHECK(!ir_begin(&c[i], s[i], 0x2000, RSIZE, SLOTS, h[i]) && m[i][14] == 1 && m[i][8] == 0, "inicia %d", i);
    for (uint32_t k = 0; k < 3; k++) { ircall(&c[i], s[i], (0xA + k) << 16); ev[i][k] = c[i].cmd[3]; CHECK(!c[i].cmd[1] && kobj_get(c[i].n, ev[i][k], KT_EVENT), "evento %u", (unsigned)k); }
  }
  CHECK(ir_send(&c[0], s[0], d, 4) == 0xC8A10C0D, "enviar sem ligação");
  /* um só procurando não acha ninguém; dois se acham, mesmo repetindo o comando a cada quadro (é o que os jogos fazem) */
  ircall(&c[1], s[1], 0x702C0); ticks(c, 3);
  CHECK(m[1][8] == 1 && signaled(&c[1], ev[1][2]), "procura sozinho");
  for (int r = 0; r < 4; r++) for (int i = 0; i < 2; i++) { ircall(&c[i], s[i], 0x702C0); run(&c[i], 5); }
  CHECK(m[0][8] == 2 && m[1][8] == 2 && signaled(&c[0], ev[0][2]) && signaled(&c[1], ev[1][2]), "ligados: %d %d", m[0][8], m[1][8]);
  CHECK(m[0][10] + m[1][10] == 3 && m[0][10] && m[1][10] && m[0][13] == m[1][13] && m[0][13], "um pediu e o outro esperou, na mesma ligação: %d %d", m[0][10], m[1][10]);
  CHECK(n3ds_net_peers(c[0].n) == 1 && n3ds_net_peers(c[1].n) == 1 && !n3ds_net_peers(c[2].n), "andam juntas");
  ircall(&c[2], s[2], 0x702C0); ticks(c, 3);
  CHECK(m[2][8] == 1, "a terceira fica procurando");
  /* pacotes: conteúdo, ordem, volta na fila e a fila do jogo cheia */
  CHECK(!ir_send(&c[0], s[0], d, 28) && signaled(&c[0], ev[0][1]), "envia");
  ticks(c, 2);
  CHECK(signaled(&c[1], ev[1][0]) && ir_take(&c[1], s[1], o) == 28 && !memcmp(o, d, 28) && ir_take(&c[1], s[1], o) == -1, "chega");
  bool good = true;
  int put = 0, got = 0;
  for (int r = 0; r < 300; r++) {
    uint32_t k = (uint32_t)(r * 31 % 400);
    good &= !ir_send(&c[0], s[0], d + r % 50, k); put++;
    run(&c[1], 1);
    if (r % 3) while (got < put) { int g = ir_take(&c[1], s[1], o); if (g == -1) break; good &= g == got * 31 % 400 && !memcmp(o, d + got % 50, (size_t)g); got++; if (!good) break; }
    if (!good) break;
  }
  for (int g; good && (g = ir_take(&c[1], s[1], o)) != -1; got++) good &= g == got * 31 % 400 && !memcmp(o, d + got % 50, (size_t)g);
  CHECK(good && got == put, "300 pacotes na ordem, com a fila enchendo: %d de %d", got, put);
  CHECK(ir_send(&c[0], s[0], d, 1025) == 0xC8610C0F && ir_send(&c[0], s[0], d, CAP - 4) == 0xC8610C0F && !ir_send(&c[0], s[0], d, CAP - 5), "o maior pacote");
  run(&c[1], 1);
  CHECK(ir_take(&c[1], s[1], o) == CAP - 5 && !memcmp(o, d, CAP - 5), "o maior pacote chega inteiro");
  c[1].cmd[1] = 1; CHECK(ircall(&c[1], s[1], 0x190040)[1] == 0xC8810FEF, "soltar o que não há");
  c[1].mem[IRM + 0x20] = c[1].mem[IRM + 0x23] = c[1].mem[IRM + 0x2F] = 0xFF; /* o jogo pode estragar a tabela: o motor não pode sair do bloco */
  for (int r = 0; r < 4; r++) ir_send(&c[0], s[0], d, 100);
  run(&c[1], 1); c[1].cmd[1] = 0; ircall(&c[1], s[1], 0x30000);
  CHECK(ir_take(&c[1], s[1], o) == -1, "a fila limpa");
  /* quem desliga avisa o outro, e a terceira acha quem ficou */
  ircall(&c[0], s[0], 0x90000); ticks(c, 3);
  CHECK(m[0][8] == 0 && m[1][8] == 0 && signaled(&c[1], ev[1][2]) && !n3ds_net_peers(c[1].n), "desliga os dois lados");
  ircall(&c[1], s[1], 0x702C0); ticks(c, 3);
  CHECK(m[1][8] == 2 && m[2][8] == 2, "a que procurava acha: %d %d", m[1][8], m[2][8]);
  /* três ao mesmo tempo: só um par */
  for (int i = 0; i < 3; i++) ircall(&c[i], s[i], 0x90000);
  ticks(c, 3);
  for (int i = 0; i < 3; i++) ircall(&c[i], s[i], 0x702C0);
  ticks(c, 3); ticks(c, 3);
  int on = 0, seek = 0;
  for (int i = 0; i < 3; i++) { on += m[i][8] == 2; seek += m[i][8] == 1; }
  CHECK(on == 2 && seek == 1, "três procurando, um par: %d ligadas, %d procurando", on, seek);
  /* esperar e pedir, e o Circle Pad Pro, que não existe */
  for (int i = 0; i < 3; i++) ircall(&c[i], s[i], 0x90000);
  ticks(c, 3);
  ircall(&c[0], s[0], 0x502C0); ircall(&c[1], s[1], 0x502C0); ticks(c, 3);
  CHECK(m[0][8] == 1 && m[0][9] == 1 && m[1][8] == 1, "dois esperando não se ligam");
  c[2].cmd[1] = 1; ircall(&c[2], s[2], 0x60040); ticks(c, 3);
  CHECK(m[2][8] == 1 && m[0][8] == 1, "o Circle Pad Pro não é uma janela");
  c[2].cmd[1] = 2; ircall(&c[2], s[2], 0x60040); ticks(c, 3);
  CHECK(m[2][8] == 2 && m[2][10] == 2 && m[0][8] + m[1][8] == 3, "quem pede acha quem espera");
  int peer = m[0][8] == 2 ? 0 : 1;
  /* a janela do outro lado fecha */
  KObj *gone = s[2];
  if (--gone->refs == 0) free(gone);
  con_free(&c[2]); ticks(c, 2);
  CHECK(m[peer][8] == 0 && !n3ds_net_peers(c[peer].n), "o outro fechou: a ligação cai");
  /* quem já fez um pedido recusa os que chegam, e um adeus de outra ligação não derruba esta */
  for (int i = 0; i < 2; i++) ircall(&c[i], s[i], 0x90000);
  ticks(c, 2); ticks(c, 2);
  {
    Con x = con_new("I3", true); KObj *q = ir_ses(&x);
    ir_begin(&x, q, 0x2000, RSIZE, SLOTS, ir_block(&x));
    for (int r = 0; r < 3; r++) { ticks(c, 2); run(&x, 5); }
    int hi = air_seat(n3ds_air(x.n)); /* o lugar que a terceira deixou: o maior */
    CHECK(hi == 2, "no lugar vago: %d", hi);
    for (int i = 0; i < 2; i++) ircall(&c[i], s[i], 0x702C0);
    ircall(&x, q, 0x702C0); run(&x, 1);
    run(&c[1], 1); run(&c[0], 1); run(&c[1], 1);
    CHECK(m[1][8] == 1, "com um pedido na rua, não aceita outro");
    for (int r = 0; r < 6; r++) { ticks(c, 2); run(&x, 5); }
    int a = m[0][8] == 2 ? 0 : 1;
    CHECK(m[a][8] == 2, "e no fim há um par");
    uint32_t bye[2] = {0x12345678, 0}; int other = 0;
    for (int k = 0; k < 3; k++) if (k != a && ((k == 2 ? x.mem + IRM : m[k])[8] == 2)) other = k;
    air_send(n3ds_air(other == 2 ? x.n : c[other].n), a, 67, bye, sizeof bye); run(&c[a], 1);
    CHECK(m[a][8] == 2, "o adeus de outra ligação");
    if (--q->refs == 0) free(q);
    con_free(&x); ticks(c, 2);
  }
  /* lixo no serviço e no meio */
  static const uint32_t IDS[] = {2, 3, 5, 6, 7, 9, 0xA, 0xD, 0xD, 0xE, 0x15, 0x16, 0x18, 0x18, 0x19, 0x19, 0x1A, 0x1C, 7, 7};
  int links = 0;
  for (int it = 0; it < 60000; it++) {
    int i = (int)(rnd() % 2);
    Con *k = &c[i];
    uint32_t q = rnd() % 8;
    if (q == 0) { run(&c[0], 1); run(&c[1], 1); continue; }
    if (q == 1) { uint8_t z[200]; for (size_t j = 0; j < sizeof z; j++) z[j] = (uint8_t)rnd(); air_send(n3ds_air(k->n), 1 - i, 64 + rnd() % 7, z, rnd() % 201); continue; }
    if (q == 2) { ir_begin(k, s[i], 0x2000, rnd() % 0x2100, rnd() % 9, h[i]); links += m[i][8] == 2; continue; }
    if (q == 3) { k->mem[IRM + rnd() % 64] = (uint8_t)rnd(); continue; }
    for (int j = 1; j < 66; j++) k->cmd[j] = rnd() % 3 == 0 ? MEM + rnd() % MEMN : rnd() % 3 == 0 ? rnd() << 16 | rnd() : rnd() % 700;
    ircall(k, s[i], IDS[rnd() % (sizeof IDS / sizeof IDS[0])] << 16);
    links += m[i][8] == 2;
  }
  CHECK(links > 100, "o fuzz chegou a ligar: %d", links);
  for (int i = 0; i < 2; i++) { if (--s[i]->refs == 0) free(s[i]); con_free(&c[i]); }
}
/* ---------- o StreetPass ---------- */
enum { BOX = 0x00055D00, BUF = MEM + 0x4000 };
static uint32_t cec_put(Con *c, KObj *s, uint32_t type, const void *d, uint32_t k, uint32_t flags) { /* OpenAndWrite */
  if (k) memcpy(c->mem + 0x4000, d, k);
  uint32_t a[8] = {k, BOX, type, flags, 0x20, 1, k << 4 | 0xA, BUF};
  memcpy(&c->cmd[1], a, sizeof a);
  return ircall(c, s, 0x110104)[1];
}
static uint32_t cec_get_(Con *c, KObj *s, uint32_t type, uint32_t k) { /* OpenAndRead; o tamanho lido, ou ~0 */
  uint32_t a[8] = {k, BOX, type, 2, 0x20, 1, k << 4 | 0xC, BUF};
  memset(c->mem + 0x4000, 0xEE, k);
  memcpy(&c->cmd[1], a, sizeof a);
  ircall(c, s, 0x120104);
  return c->cmd[1] ? ~0u : c->cmd[2];
}
static uint32_t cec_open(Con *c, KObj *s, uint32_t type, uint32_t flags, uint32_t *val) {
  c->cmd[1] = BOX; c->cmd[2] = type; c->cmd[3] = flags; c->cmd[4] = 0x20; c->cmd[5] = 1;
  ircall(c, s, 0x100C2); *val = c->cmd[2]; return c->cmd[1];
}
static KObj *cec_ses(Con *c) { KObj *s = NULL; if (service_connect(c->n, "cecd:u", &s)) { printf("sem cecd:u\n"); exit(2); } return s; }
static void cec_activate(Con *c, KObj *s) { /* o que o X e o Omega Ruby fazem ao ativar */
  uint8_t info[0x60] = {0x63, 0x63}, list[0x18C] = {0}, box[0x20] = {0x62, 0x62, 0, 0, 0x20, 0, 0, 0, 0, 0, 8, 0};
  uint32_t v;
  cec_open(c, s, 11, 8, &v); cec_open(c, s, 12, 8, &v);
  box[0x10] = 3; box[0x18] = 3; box[0x1D] = 0x90; box[0x1E] = 1;
  cec_put(c, s, 3, box, 0x20, 20);
  cec_open(c, s, 13, 8, &v);
  box[0x10] = box[0x18] = 1;
  cec_put(c, s, 4, box, 0x20, 20);
  cec_put(c, s, 2, info, 0x60, 20);
  cec_put(c, s, 1, list, 0x18C, 20);
}
static uint32_t cec_write(Con *c, KObj *s, uint32_t body, uint8_t seed) { /* WriteMessageWithHMAC de uma mensagem nova: devolve o tamanho */
  uint8_t *m = c->mem + 0x4000;
  uint32_t size = 0x70 + body + 32;
  memset(m, 0, size); m[0] = m[1] = 0x60;
  memcpy(m + 4, &size, 4); m[8] = 0x70; memcpy(m + 12, &body, 4);
  for (uint32_t i = 0; i < body; i++) m[0x70 + i] = (uint8_t)(i * 3 + seed);
  memset(c->mem + 0x3000, 'k', 32); memset(c->mem + 0x3100, 0, 8);
  uint32_t a[10] = {BOX, 1, 8, size, size << 4 | 0xA, BUF, 0x20A, MEM + 0x3000, 8 << 4 | 0xE, MEM + 0x3100};
  memcpy(&c->cmd[1], a, sizeof a);
  if (ircall(c, s, 0x70106)[1]) return 0;
  memcpy(c->mem + 0x4000, c->mem + 0x3100, 8);
  c->cmd[1] = BOX; c->cmd[2] = 8; c->cmd[3] = 2; c->cmd[4] = 0x8A; c->cmd[5] = BUF;
  ircall(c, s, 0x900C2);
  return size;
}
static uint32_t cec_read(Con *c, KObj *s, bool out, const uint8_t *id, uint32_t size) {
  memcpy(c->mem + 0x3100, id, 8);
  uint32_t a[8] = {BOX, out, 8, size, 0x8A, MEM + 0x3100, size << 4 | 0xC, BUF};
  memcpy(&c->cmd[1], a, sizeof a);
  ircall(c, s, 0x30104);
  return c->cmd[1] ? ~0u : c->cmd[2];
}
static void pass(Con *c, int k, int ms) { for (int t = 0; t < ms; t += 20) for (int i = 0; i < k; i++) run(&c[i], 20); }
static void test_cec(void) {
  new_tag();
  Con c[3]; KObj *s[3]; uint32_t v = 0;
  for (int i = 0; i < 3; i++) { char w[16]; snprintf(w, sizeof w, "S%d", i); c[i] = con_new(w, true); s[i] = cec_ses(&c[i]); }
  uint8_t *b = c[0].mem + 0x4000;
  CHECK(cec_get_(&c[0], s[0], 1, 0x18C) == 0x18C && b[0] == 0x68 && b[1] == 0x68 && b[8] == 0, "a lista começa vazia");
  CHECK(cec_get_(&c[0], s[0], 2, 0x60) == ~0u && c[0].cmd[1] == 0xC8810BEF, "sem caixa: não existe");
  CHECK(cec_open(&c[0], s[0], 11, 2, &v) && !cec_open(&c[0], s[0], 10, 2, &v) && v == 1, "pastas: %u", v);
  for (int i = 0; i < 2; i++) cec_activate(&c[i], s[i]);
  CHECK(cec_get_(&c[0], s[0], 1, 0x18C) == 0x18C && b[8] == 1 && !memcmp(b + 12, "00055d00\0", 9), "a caixa entrou na lista");
  cec_activate(&c[0], s[0]);
  CHECK(cec_get_(&c[0], s[0], 1, 0x18C) == 0x18C && b[8] == 1, "uma vez só");
  uint32_t size = cec_write(&c[0], s[0], 5000, 1);
  uint8_t id[8]; memcpy(id, c[0].mem + 0x3100, 8);
  CHECK(size && rd(id), "o sistema dá o número da mensagem");
  CHECK(cec_get_(&c[0], s[0], 5, 0x40) == 16 && b[0] == 0x67 && rd(b + 4) == 1 && !memcmp(b + 8, id, 8), "o índice da saída");
  CHECK(cec_put(&c[0], s[0], 4, "bb", 2, 20) == 0 && cec_get_(&c[0], s[0], 4, 0x200) == 0x90 && rd(b + 0x14) == 1 && rd(b + 0x0C) == size && !memcmp(b + 0x40, id, 8), "o resumo da saída");
  CHECK(cec_read(&c[0], s[0], true, id, size) == size && b[0x70] == 1 && b[0x71] == 4, "a mensagem lida de volta");
  { /* HMAC-SHA256 com a chave de 32 'k' sobre os 5000 bytes: calculado com o hashlib do Python */
    static const uint8_t WANT[8] = {0x31, 0x74, 0x59, 0x5F, 0xC6, 0x36, 0x68, 0xDA};
    CHECK(!memcmp(b + 0x70 + 5000, WANT, 8), "a assinatura: %02X%02X%02X%02X %02X%02X%02X%02X", b[5112], b[5113], b[5114], b[5115], b[5116], b[5117], b[5118], b[5119]);
  }
  /* a entrega: a segunda recebe; a terceira, que ainda não ativou, só depois de ativar */
  uint32_t h; ircall(&c[1], s[1], 0xF0000); h = c[1].cmd[3];
  pass(c, 3, 4000);
  uint8_t *b1 = c[1].mem + 0x4000, *b2 = c[2].mem + 0x4000;
  CHECK(signaled(&c[1], h) && cec_get_(&c[1], s[1], 3, 0x200) == 0x90 && rd(b1 + 0x14) == 1 && rd(b1 + 0x0C) == size && !memcmp(b1 + 0x40, id, 8), "chegou à segunda");
  CHECK(cec_read(&c[1], s[1], false, id, size) == size && b1[0x36] == 1 && b1[0x37] == 1 && rd(b1 + 0x54) > 2000 && b1[0x70 + 4999] == (uint8_t)(4999 * 3 + 1), "inteira, fechada, com a hora");
  CHECK(cec_get_(&c[2], s[2], 3, 0x200) == ~0u, "a terceira não tem caixa");
  cec_activate(&c[2], s[2]); pass(c, 3, 4000);
  CHECK(cec_get_(&c[2], s[2], 3, 0x200) == 0x90 && !memcmp(b2 + 0x40, id, 8), "ativada depois, recebe");
  for (int r = 0; r < 2; r++) { /* o que chega tem de ser o que foi anunciado */
    uint8_t f[0x90] = {0x60, 0x60, 0, 0, 0x90, 0, 0, 0, 0x70}; memset(f + 0x20, 9, 8);
    uint32_t news[4] = {BOX, sizeof f, 0, 0}; memset(news + 2, r ? 9 : 8, 8);
    air_send(n3ds_air(c[0].n), 2, 96, news, sizeof news); air_send(n3ds_air(c[0].n), 2, 97, f, sizeof f); run(&c[2], 5);
    CHECK(cec_get_(&c[2], s[2], 3, 0x400) == (r ? 0x100u : 0x90u), "uma mensagem %s", r ? "com o número anunciado entra" : "com outro número não entra");
  }
  /* a saída trocada: a anterior sai, a nova só vai à mesma pessoa depois de um tempo; a entrada tem limite */
  for (uint8_t r = 2; r < 7; r++) {
    c[0].cmd[1] = BOX; c[0].cmd[2] = 13; c[0].cmd[3] = 1; c[0].cmd[4] = 0; c[0].cmd[5] = 10; c[0].cmd[6] = 0;
    CHECK(!ircall(&c[0], s[0], 0x80102)[1] && !cec_open(&c[0], s[0], 13, 8, &v), "apaga e recria a saída");
    uint8_t box[0x20] = {0x62, 0x62}; box[0x0A] = 8; box[0x10] = 1; cec_put(&c[0], s[0], 4, box, 0x20, 20);
    cec_write(&c[0], s[0], 100u * r, r);
    if (r == 2) { pass(c, 2, 3000); CHECK(cec_get_(&c[1], s[1], 3, 0x400) == 0x90, "a mesma pessoa não conta de novo logo em seguida"); }
    for (int i = 0; i < 2; i++) c[i].n->now += 301 * (uint64_t)ARM11_HZ;
    pass(c, 2, 1000);
  }
  CHECK(cec_get_(&c[1], s[1], 3, 0x400) == 0x20 + 3 * 0x70 && rd(b1 + 0x14) == 3, "a entrada cheia para em 3: %u", (unsigned)rd(b1 + 0x14));
  { /* como o jogo limpa o que leu: apaga a pasta, recria e grava o cabeçalho com a contagem velha; o sistema reconta e a caixa volta a receber */
    uint8_t old[0x20]; memcpy(old, b1, sizeof old);
    c[1].cmd[1] = BOX; c[1].cmd[2] = 12; c[1].cmd[3] = 0x100; c[1].cmd[4] = 0; c[1].cmd[5] = 10; c[1].cmd[6] = 0;
    CHECK(!ircall(&c[1], s[1], 0x80102)[1] && !cec_open(&c[1], s[1], 12, 8, &v), "apaga e recria a entrada");
    CHECK(!cec_put(&c[1], s[1], 3, old, 0x20, 20) && cec_get_(&c[1], s[1], 3, 0x400) == 0x20 && rd(b1 + 4) == 0x20 && !rd(b1 + 0x0C) && !rd(b1 + 0x14) && rd(b1 + 0x10) == rd(old + 0x10), "a entrada vazia: %u de %u bytes", (unsigned)rd(b1 + 0x14), (unsigned)rd(b1 + 4));
    c[0].cmd[1] = BOX; c[0].cmd[2] = 13; c[0].cmd[3] = 1; c[0].cmd[4] = 0; c[0].cmd[5] = 10; c[0].cmd[6] = 0;
    ircall(&c[0], s[0], 0x80102); cec_open(&c[0], s[0], 13, 8, &v);
    uint8_t box[0x20] = {0x62, 0x62}; box[0x0A] = 8; box[0x10] = 1; cec_put(&c[0], s[0], 4, box, 0x20, 20);
    size = cec_write(&c[0], s[0], 900, 9);
    for (int i = 0; i < 2; i++) c[i].n->now += 301 * (uint64_t)ARM11_HZ;
    pass(c, 2, 3000);
    CHECK(cec_get_(&c[1], s[1], 3, 0x400) == 0x90 && rd(b1 + 0x14) == 1 && rd(b1 + 0x0C) == size, "depois de esvaziada, recebe de novo: %u", (unsigned)rd(b1 + 0x14));
  }
  /* informações do sistema */
  uint32_t a[7] = {1, 2, 0, 0xA, 0, 0x1C, BUF}; memcpy(&c[0].cmd[1], a, sizeof a); b[0] = 9;
  CHECK(!ircall(&c[0], s[0], 0xA00C4)[1] && b[0] == 1, "o contrato de uso foi aceito");
  /* lixo no serviço e no meio */
  static const uint32_t IDS[] = {1, 1, 2, 3, 4, 5, 5, 6, 7, 8, 9, 0xA, 0xD, 0xE, 0xF, 0x11, 0x11, 0x12, 0x13};
  static const uint32_t TYPES[] = {1, 2, 3, 4, 5, 6, 7, 10, 11, 12, 13, 100, 101, 150, 0xFFFFFFFF};
  for (int it = 0; it < 30000; it++) {
    Con *k = &c[rnd() % 3];
    int i = (int)(k - c);
    if (!(rnd() % 6)) { k->n->now += (rnd() % 400) * (uint64_t)ARM11_HZ; net_tick(k->n); continue; }
    if (!(rnd() % 6)) { uint32_t z[64]; for (int j = 0; j < 64; j++) z[j] = rnd() % 2 ? BOX : rnd() % 9000; z[2] = rnd(); uint32_t t = 96 + rnd() % 3; air_send(n3ds_air(k->n), (int)(rnd() % 4), t, z, t == 96 ? 16 : rnd() % 257); continue; }
    for (int j = 1; j < 66; j++) k->cmd[j] = rnd() % 3 == 0 ? MEM + rnd() % (MEMN + 64) : rnd() % 3 == 0 ? rnd() << 16 | rnd() : rnd() % 700;
    uint32_t q = IDS[rnd() % (sizeof IDS / sizeof IDS[0])], ty = TYPES[rnd() % (sizeof TYPES / sizeof TYPES[0])];
    if (rnd() % 4) k->cmd[q == 0x11 || q == 0x12 ? 2 : 1] = BOX;
    k->cmd[q == 0x11 || q == 0x12 ? 3 : 2] = ty;
    ircall(k, s[i], q << 16);
  }
  for (int i = 0; i < 3; i++) { if (--s[i]->refs == 0) free(s[i]); con_free(&c[i]); }
}

/* ---------- a lista de amigos ---------- */
static void frd_key(uint8_t *o, const Con *c) { uint32_t k[4] = {c->n->ident.principal, 0, c->n->ident.console_id[0], c->n->ident.console_id[1]}; memcpy(o, k, 16); }
static uint32_t *frd_ask(Con *c, KObj *s, uint32_t head, uint32_t count) { /* chaves em MEM + 0x3000, resposta em OUT */
  c->cmd[1] = count; c->cmd[2] = (count * 16) << 14 | 2; c->cmd[3] = MEM + 0x3000; c->cmd[4] = 0x7000 << 4 | 0xC; c->cmd[5] = OUT; c->cmd[64] = 0x7000 << 14 | 2; c->cmd[65] = OUT;
  return ircall(c, s, head);
}
static void test_frd(void) {
  new_tag();
  Con c[3] = {con_new("jogo/1", true), con_new("jogo/2", true), con_new("outro/1", true)};
  KObj *s[3];
  for (int i = 0; i < 3; i++) if (service_connect(c[i].n, "frd:u", &s[i])) { printf("sem frd:u\n"); exit(2); }
  uint8_t *out = c[0].mem + (OUT - MEM), *key = c[0].mem + 0x3000, want[16];
  c[0].cmd[65] = OUT; c[0].cmd[1] = 0; c[0].cmd[2] = 100;
  CHECK(!ircall(&c[0], s[0], 0x110080)[1] && !c[0].cmd[2], "sem janelas, sem amigos");
  pass(c, 2, 3000);
  c[0].cmd[65] = OUT; c[0].cmd[1] = 0; c[0].cmd[2] = 100;
  ircall(&c[0], s[0], 0x110080); frd_key(want, &c[1]);
  CHECK(c[0].cmd[2] == 1 && c[0].cmd[3] == (16 << 14 | 2) && c[0].cmd[4] == OUT && !memcmp(out, want, 16), "a outra janela vira amiga");
  pass(c, 3, 3000);
  CHECK(frd_count(c[0].n) == 2 && frd_count(c[1].n) == 2 && frd_count(c[2].n) == 2, "as três: %d %d %d", frd_count(c[0].n), frd_count(c[1].n), frd_count(c[2].n));
  c[0].cmd[65] = OUT; c[0].cmd[1] = 1; c[0].cmd[2] = 100;
  CHECK(ircall(&c[0], s[0], 0x110080)[2] == 1, "a partir do segundo");
  c[0].cmd[1] = 0xFFFFFFFF; c[0].cmd[2] = 0xFFFFFFFF;
  CHECK(ircall(&c[0], s[0], 0x110080)[2] == 0, "a partir de depois do fim");
  { /* rever a mesma pessoa não muda desde quando ela é amiga; e o mesmo jogo no mesmo perfil não é outra pessoa */
    uint32_t e, k = 0, since = 777; int f = fsstore_open_file(c[0].n, "frd:", "list", 0, &e);
    fsstore_write(c[0].n, f, 56, (const uint8_t *)&since, 4, &k); frd_free(c[0].n); pass(c, 3, 3000); since = 0;
    f = fsstore_open_file(c[0].n, "frd:", "list", 0, &e); fsstore_read(c[0].n, f, 56, (uint8_t *)&since, 4, &k);
    CHECK(frd_count(c[0].n) == 2 && since == 777, "a data da amizade: %u", (unsigned)since);
    Con z = con_new("jogo/1", true); for (int i = 0; i < 200; i++) { run(&z, 20); for (int j = 0; j < 3; j++) run(&c[j], 20); }
    CHECK(frd_count(z.n) == 2 && frd_count(c[0].n) == 2 && !frd_is_friend(z.n, z.n->ident.principal), "ninguém é amigo de si: %d", frd_count(z.n));
    con_free(&z);
  }
  /* perguntas sobre três chaves: uma amiga, uma desconhecida, outra amiga */
  frd_key(key, &c[1]); memset(key + 16, 7, 16); frd_key(key + 32, &c[2]);
  CHECK(!frd_ask(&c[0], s[0], 0x170042, 3)[1] && rd(out) == 3 && rd(out + 4) == 0 && rd(out + 8) == 3 && c[0].cmd[2] == (12 << 14 | 2), "atributos");
  CHECK(!frd_ask(&c[0], s[0], 0x160042, 3)[1] && out[0] == 1 && out[1] == 2 && out[2] == 1, "relação");
  memset(out, 0x5A, 0x400);
  CHECK(!frd_ask(&c[0], s[0], 0x140044, 3)[1] && !out[0] && !out[3 * 0x60 - 1] && out[3 * 0x60] == 0x5A, "rostos: só o tamanho certo");
  frd_key(key, &c[1]);
  memset(out, 0x5A, 0x400);
  c[0].cmd[1] = 1; c[0].cmd[2] = c[0].cmd[3] = 0; c[0].cmd[4] = 16 << 14 | 2; c[0].cmd[5] = MEM + 0x3000; c[0].cmd[6] = 0xE0 << 4 | 0xC; c[0].cmd[7] = OUT;
  CHECK(!ircall(&c[0], s[0], 0x1A00C4)[1] && !memcmp(out, key, 16) && out[24] == 1 && out[104] == 'P' && out[0xE0] == 0x5A, "ficha do amigo");
  c[0].cmd[1] = 101; CHECK(frd_ask(&c[0], s[0], 0x170042, 101)[1] != 0, "mais do que cabe na lista");
  /* o código que aparece no jogo, e o caminho de volta */
  c[0].cmd[1] = c[1].n->ident.principal; ircall(&c[0], s[0], 0x240040);
  uint64_t code = c[0].cmd[2] | (uint64_t)c[0].cmd[3] << 32;
  CHECK(code == c[1].n->ident.friend_code && code < 1000000000000ull, "código de 12 dígitos: %llu", (unsigned long long)code);
  c[0].cmd[1] = (uint32_t)code; c[0].cmd[2] = (uint32_t)(code >> 32);
  CHECK(ircall(&c[0], s[0], 0x250080)[2] == c[1].n->ident.principal, "e de volta");
  c[0].cmd[1] = (uint32_t)code; c[0].cmd[2] = (uint32_t)(code >> 32); CHECK(ircall(&c[0], s[0], 0x1B0080)[2] == 1, "é amigo");
  c[0].cmd[1] = (uint32_t)code ^ 1; c[0].cmd[2] = (uint32_t)(code >> 32); CHECK(ircall(&c[0], s[0], 0x1B0080)[2] == 0, "não é");
  c[0].cmd[1] = (uint32_t)code ^ 1; c[0].cmd[2] = (uint32_t)(code >> 32); CHECK(ircall(&c[0], s[0], 0x260080)[2] == 0, "código com a conferência errada");
  /* quem está por perto: o jogo embaralha o número do anúncio com uma chave de 16 bits (a conta foi lida no código do X) */
  for (int i = 0; i < 2; i++) {
    uint16_t w[6]; memcpy(w, c[1].n->ident.console_id, 8); w[4] = 2; w[5] = 0;
    if (i) w[0] ^= 1;
    for (int k = 0; k < 5; k++) w[k] ^= 0xBEEF;
    w[5] = 0xBEEF;
    memcpy(key + 12 * i, w, 12);
  }
  c[0].cmd[1] = 2; c[0].cmd[2] = 24 << 14 | 1 << 10 | 2; c[0].cmd[3] = MEM + 0x3000; c[0].cmd[65] = OUT; memset(out, 0x5A, 24);
  CHECK(!ircall(&c[0], s[0], 0x1C0042)[1] && !memcmp(out, c[1].n->ident.console_id, 8) && !rd(out + 8) && !rd(out + 12) && out[16] == 0x5A, "o amigo por perto é reconhecido, o estranho não");
  { /* o cartão de apresentação: o que uma janela pede, a outra lê e guarda; o jogo só segue quando o evento avisa */
    Con x = con_new("cartao/1", true); KObj *sx, *e = kobj_new(c[0].n, KT_EVENT); uint32_t h = kobj_handle(c[0].n, e), before = (uint32_t)frd_count(c[0].n);
    if (service_connect(x.n, "frd:u", &sx)) { printf("sem frd:u\n"); exit(2); }
    memset(x.mem + (OUT - MEM), 0x5A, 0x1C4); x.cmd[65] = OUT;
    CHECK(!ircall(&x, sx, 0x330000)[1] && x.cmd[2] == (0x1C0 << 14 | 2) && x.cmd[3] == OUT && x.mem[OUT - MEM + 0x1C0] == 0x5A, "o meu cartão, só do tamanho certo");
    memcpy(key, x.mem + (OUT - MEM), 0x1C0);
    c[0].cmd[1] = 1; c[0].cmd[2] = 0; c[0].cmd[3] = 0x1C0 << 14 | 3 << 10 | 2; c[0].cmd[4] = MEM + 0x3000; c[0].cmd[65] = OUT; frd_key(want, &x); memset(out, 0x5A, 0x1C4);
    CHECK(!ircall(&c[0], s[0], 0x350082)[1] && !memcmp(out + 8, want, 16) && out[128] == 'P' && out[0x1C0] == 0x5A, "o cartão aberto diz de quem é");
#define ADD (c[0].cmd[1] = 0, c[0].cmd[2] = 0, c[0].cmd[3] = h, c[0].cmd[4] = 0x1C0 << 14 | 3 << 10 | 2, c[0].cmd[5] = MEM + 0x3000, c[0].cmd[6] = 4 << 10 | 2, c[0].cmd[7] = 0, ircall(&c[0], s[0], 0x340046)[1])
    CHECK(!frd_is_friend(c[0].n, x.n->ident.principal) && !e->signaled, "antes do cartão, um estranho");
    CHECK(!ADD && e->signaled && frd_is_friend(c[0].n, x.n->ident.principal) && (uint32_t)frd_count(c[0].n) == before + 1, "o cartão vira amizade e o evento avisa");
    e->signaled = false; CHECK(!ADD && e->signaled && (uint32_t)frd_count(c[0].n) == before + 1, "o mesmo cartão de novo não repete o amigo, mas avisa");
    e->signaled = false; memset(key, 0xEE, 0x1C0); CHECK(!ADD && e->signaled && (uint32_t)frd_count(c[0].n) == before + 1, "cartão ilegível: ninguém novo, e o jogo não fica preso");
#undef ADD
    if (--sx->refs == 0) free(sx);
    e->refs--; con_free(&x);
  }
  /* guardada com o save: continua lá com as outras fechadas e o jogo reaberto */
  for (int i = 1; i < 3; i++) { if (--s[i]->refs == 0) free(s[i]); con_free(&c[i]); }
  frd_free(c[0].n); run(&c[0], 2000);
  CHECK(frd_count(c[0].n) == 3, "a lista volta do save: %d", frd_count(c[0].n));
  int at; uint32_t err, w; uint8_t junk[200]; memset(junk, 0xEE, sizeof junk);
  frd_free(c[0].n); at = fsstore_open_file(c[0].n, "frd:", "list", 0, &err); fsstore_write(c[0].n, at, 64, junk, 200, &w); run(&c[0], 2000);
  CHECK(frd_count(c[0].n) == 1, "lista estragada: fica o que presta (%d)", frd_count(c[0].n));
  for (int it = 0; it < 60000; it++) {
    for (int j = 1; j < 68; j++) c[0].cmd[j] = rnd() % 3 == 0 ? MEM + rnd() % (MEMN + 64) : rnd() % 3 == 0 ? rnd() << 16 | rnd() : rnd() % 110;
    ircall(&c[0], s[0], (rnd() % 0x37) << 16);
  }
  CHECK(1, "comandos ao acaso");
  if (--s[0]->refs == 0) free(s[0]);
  con_free(&c[0]);
}

/* ---------- sem ponto de encontro não há internet: o jogo espera o evento antes de ler o resultado ---------- */
static void test_ac(void) {
  new_tag();
  Con c = con_new("ac/1", true);
  c.n->ident.set = false; /* com a identidade, há ligação: server_test */
  KObj *s, *ev = kobj_new(c.n, KT_EVENT);
  if (service_connect(c.n, "ac:u", &s)) { printf("sem ac:u\n"); exit(2); }
  uint32_t h = kobj_handle(c.n, ev);
  ev->refs--; /* a tabela de handles é a dona */
  static const uint32_t ASK[] = {0x00040006, 0x00080004};
  for (int i = 0; i < 2; i++) {
    ev->signaled = 0;
    c.cmd[1] = 0x20; c.cmd[2] = 0; c.cmd[3] = 0; c.cmd[4] = h;
    CHECK(!ircall(&c, s, ASK[i])[1] && ev->signaled, "o pedido %d avisa que terminou", i);
  }
  CHECK(ircall(&c, s, 0x00050002)[1] >> 31, "e o resultado da ligação é uma recusa");
  c.cmd[2] = 7; CHECK(!ircall(&c, s, 0x000D0000)[1] && !c.cmd[2], "rede sem fio desligada");
  c.cmd[2] = 7; CHECK(!ircall(&c, s, 0x003E0042)[1] && !c.cmd[2], "sem ligação");
  for (int it = 0; it < 20000; it++) {
    for (int j = 1; j < 68; j++) c.cmd[j] = rnd() % 3 == 0 ? MEM + rnd() % (MEMN + 64) : rnd() % 3 == 0 ? rnd() << 16 | rnd() : rnd() % 110;
    ircall(&c, s, (rnd() % 0x44) << 16);
  }
  CHECK(1, "comandos ao acaso");
  if (--s->refs == 0) free(s);
  con_free(&c);
}

/* ---------- o cartão SD e as fotos ---------- */
static void test_sd(void) {
  new_tag();
  Con c = con_new("sd/1", false);
  KObj *s = NULL;
  if (service_connect(c.n, "fs:USER", &s)) { printf("sem fs:USER\n"); exit(2); }
  uint32_t a[5] = {9, 1, 1, 1 << 14 | 2, MEM}; memcpy(&c.cmd[1], a, sizeof a);
  CHECK(!ircall(&c, s, 0x80C00C2)[1], "abre o cartão");
  uint32_t lo = c.cmd[2], hi = c.cmd[3];
  const char *dir = "/DCIM";
  for (int i = 0; i < 6; i++) { c.mem[2 * i] = (uint8_t)dir[i]; c.mem[2 * i + 1] = 0; }
  uint32_t o[6] = {lo, hi, 4, 12, 12 << 14 | 2, MEM}; memcpy(&c.cmd[1], o, sizeof o);
  CHECK(ircall(&c, s, 0x80B0102)[1] == 0xC8804478u, "pasta que não existe é erro, para o jogo criá-la: %08X", (unsigned)c.cmd[1]); /* sem isso o Omega Ruby não salvava o QR Code */
  const char *name = NULL; size_t size = 0; uint32_t err, w;
  CHECK(!fsstore_create_dir(c.n, "9:", "/DCIM") && !fsstore_create_dir(c.n, "9:", "/DCIM/100NIN03") && !fsstore_create_file(c.n, "9:", "/DCIM/100NIN03/HNI_0001.JPG", 6), "cria");
  memcpy(&c.cmd[1], o, sizeof o); CHECK(!ircall(&c, s, 0x80B0102)[1], "agora abre");
  int at = fsstore_open_file(c.n, "9:", "/DCIM/100NIN03/HNI_0001.JPG", 2, &err);
  fsstore_write(c.n, at, 0, (const uint8_t *)"imagem", 6, &w);
  CHECK(!fsstore_photo(c.n, &name, &size), "ainda aberta, não sai");
  fsstore_flush(c.n);
  const uint8_t *d = fsstore_photo(c.n, &name, &size);
  CHECK(d && size == 6 && !memcmp(d, "imagem", 6) && !strcmp(name, "HNI_0001.JPG"), "a foto pronta");
  CHECK(!fsstore_photo(c.n, &name, &size), "uma vez só");
  fsstore_create_file(c.n, "9:", "/outro.bin", 4); at = fsstore_open_file(c.n, "9:", "/outro.bin", 2, &err); fsstore_write(c.n, at, 0, (const uint8_t *)"nada", 4, &w); fsstore_flush(c.n);
  CHECK(!fsstore_photo(c.n, &name, &size), "o resto do cartão não é foto");
  if (--s->refs == 0) free(s);
  con_free(&c);
}

static void test_nap(void) { CHECK(!g_nap_bad, "a consulta sem dados solta o processador, e só ela: %d", g_nap_bad); }
int main(void) {
  net_start();
  if (!g_net) test_air();
  test_uds();
  test_uds_edges();
  test_fuzz();
  test_nap();
  test_applet();
  test_ir();
  test_cec();
  test_frd();
  test_ac();
  test_sd();
  printf("net_test: %d verificações, %d falhas\n", checks, fails);
  return fails != 0;
}
