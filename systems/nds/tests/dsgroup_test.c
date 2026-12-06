/* Testes do grupo de até 4 janelas (dsgroup.c; plano de até 4 janelas, F2): formação, entrada, a linha do tempo única em todas as ordens, grupo cheio, reunião por sockets de verdade,
 * conflito entre dois grupos e fuzz das mensagens de controle. Cada "janela" é um DsGroup com o relógio local próprio; os pares são socketpairs ligados com dsgroup_attach. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#define rmdir _rmdir
#else
#include <unistd.h>
#endif
#include "testcompat.h"
#include "dsgroup.h"

static int fails;
static char TD[96]; /* a pasta dos pontos de encontro e das travas dos testes com sockets de verdade */
static void nap(void) {
#ifdef _WIN32
  Sleep(1);
#else
  struct timespec ts = {0, 1000000};
  nanosleep(&ts, NULL);
#endif
}
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)

enum { W = 2048, FR = 4260 * 263, PREAMBULO = 6435 };

typedef struct {
  DsGroup g;
  uint64_t now, align, fase, tprev;
  uint64_t arm_t; /* só os quadros mandados depois de armar contam (os do começo estão na fila do socket, do tempo da defasagem) */
  bool armed; /* o tempo dele já está a no máximo 2W do dos vizinhos (a defasagem do começo, de até um quadro, é a de sempre do par: ver armar) */
  uint32_t gprev;
  unsigned late, back, rx, tx;
  int id;
} Node;

static Node N[4];
static uint64_t rs = 88172645463325252ull;
static uint64_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs; }

static long long tms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }

static void node_init(Node *x, int seat, int profile, uint64_t now, uint64_t align) {
  memset(x, 0, sizeof *x);
  static const char *const nomes[4] = {"Jogo A", "Jogo B", "Jogo C", "Jogo D"};
  dsgroup_init(&x->g, "teste", nomes[seat], profile, W, FR, "dsgroup-teste-sem-uso");
  dsgroup_set_seat(&x->g, seat);
  for (int j = 0; j < DSGROUP_SEATS; j++) if (j != seat) dslink_enable(&x->g.peer[j], false); /* só os pares ligados à mão: nada de procurar ponto de encontro */
  x->g.enabled = true;
  x->now = now; x->fase = align; x->align = (now + align) % FR; x->id = seat; /* `align` do argumento é a fase inicial do quadro dele */
}

static void ligar(Node *a, Node *b) { /* a abre o ponto de encontro (host), b conecta */
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  dsgroup_attach(&a->g, b->id, sv[0], true);
  dsgroup_attach(&b->g, a->id, sv[1], false);
}

static uint64_t tempo(const Node *x) { return x->g.gid ? x->now - x->g.base : 0; }

static void servir(Node *x) {
  x->align = (x->now + x->fase) % FR;
  dsgroup_poll(&x->g, x->now, x->align);
  int seat; bool up; DsLinkMsg m; static uint8_t data[DSLINK_MAX_PAYLOAD];
  while (dsgroup_pop(&x->g, x->now, x->align, &seat, &up, &m, data)) {
    if (m.type != DSLINK_DATA || !up) continue;
    x->rx++;
    if (x->armed && m.t >= x->arm_t && tempo(x) >= m.t + PREAMBULO) {
      if (getenv("DSG_DEBUG") && x->late < 2) printf("  atraso em N%d: de N%d, m.t=%llu T=%llu (adiantado %lld) base=%llu base_link=%llu\n", x->id, seat, (unsigned long long)m.t, (unsigned long long)tempo(x), (long long)(tempo(x) - m.t), (unsigned long long)x->g.base, (unsigned long long)x->g.peer[seat].base);
      x->late++;
    } /* o quadro começa (t + preâmbulo) depois de quem recebe já ter passado: a invariante do plano 4.4 quebrou */
  }
  if (x->g.gid) {
    uint64_t t = tempo(x);
    if (x->g.gid == x->gprev && t < x->tprev) x->back++;
    x->tprev = t; x->gprev = x->g.gid;
  } else x->gprev = 0;
}

static void avancar(Node *x, uint64_t passo) {
  uint64_t lim = dsgroup_limit(&x->g, x->now);
  if (lim != UINT64_MAX && lim > x->now && lim - x->now > 100000) passo = 30000; /* sem ninguém por perto no caminho (entrando, rodando sozinha até a fase do quadro): passos largos, como o motor rodaria */
  uint64_t alvo = x->now + passo;
  if (alvo > lim) alvo = lim > x->now ? lim : x->now;
  x->now = alvo;
  dsgroup_publish(&x->g, x->now, false);
}

static void enviar_quadro(Node *x) { /* um quadro de teste a quem já entrou: t = o tempo do grupo agora */
  uint8_t d[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  uint64_t t = tempo(x);
  for (int j = 0; j < DSGROUP_SEATS; j++)
    if (j != x->g.seat && x->g.st[j] == GS_UP) { dslink_send_payload(&x->g.peer[j], DSLINK_DATA, t, 0, 0, 8, d, 8); x->tx++; }
}

/* A ligação de dois sozinhos começa no VCOUNT 0 mais recente de cada um, então no começo os dois tempos podem diferir de até um quadro (o par de sempre: o que está adiantado espera o outro, e os quadros
 * que o atrasado manda nesse intervalo chegam "no passado" do outro; nenhum jogo transmite nos primeiros milissegundos). A invariante vale depois: o nó "arma" quando está a no máximo 2W dos vizinhos. */
static void armar(Node **v, int n) {
  for (int a = 0; a < n; a++) {
    if (v[a]->armed || !v[a]->g.gid) continue;
    uint64_t ta = tempo(v[a]);
    bool ok = true;
    for (int b = 0; b < n; b++) {
      if (a == b || v[b]->g.gid != v[a]->g.gid || v[a]->g.st[v[b]->id] != GS_UP) continue;
      uint64_t tb = tempo(v[b]);
      if ((ta > tb ? ta - tb : tb - ta) > 2 * W) ok = false;
    }
    if (ok) { v[a]->armed = true; v[a]->arm_t = ta > 2 * W ? ta - 2 * W : 0; }
  }
}

static void rodar(Node **v, int n, int voltas) {
  for (int it = 0; it < voltas; it++) {
    armar(v, n);
    for (int k = 0; k < n; k++) {
      Node *x = v[(it + k) % n];
      servir(x);
      uint64_t antes = x->now;
      avancar(x, 64 + rnd() % 700);
      if (x->now != antes && rnd() % 4 == 0) enviar_quadro(x); /* só quem anda transmite (quem espera o vizinho não roda o jogo): sem isso a fila de uma janela pausada, que não lê, encheria */
      if (rnd() % 16 == 0) dsgroup_publish(&x->g, x->now, true);
    }
  }
}

static void dump(const char *tag, int n) {
  if (!getenv("DSG_DEBUG")) return;
  printf("  dump %s:", tag);
  for (int i = 0; i < n; i++) printf(" | N%d gid=%08x nup=%d st=%d%d%d%d con=%d%d%d%d T=%llu [%s]", i, N[i].g.gid, dsgroup_nup(&N[i].g), N[i].g.st[0], N[i].g.st[1], N[i].g.st[2], N[i].g.st[3],
         dslink_connected(&N[i].g.peer[0]), dslink_connected(&N[i].g.peer[1]), dslink_connected(&N[i].g.peer[2]), dslink_connected(&N[i].g.peer[3]), (unsigned long long)tempo(&N[i]), N[i].g.notice);
  putchar(10);
}

static void fechar(Node *v, int n) {
  for (int i = 0; i < n; i++) for (int j = 0; j < DSGROUP_SEATS; j++) if (j != v[i].g.seat && v[i].g.peer[j].fd >= 0) dslink_close(&v[i].g.peer[j], NULL);
}

static int perm[24][4], nperm;
static void permuta(int *a, int k) {
  if (k == 4) { memcpy(perm[nperm++], a, 4 * sizeof(int)); return; }
  for (int i = k; i < 4; i++) { int t = a[k]; a[k] = a[i]; a[i] = t; permuta(a, k + 1); t = a[k]; a[k] = a[i]; a[i] = t; }
}

int main(void) {
  const char *tmp = getenv("TMPDIR"); /* os sockets Unix não nascem em qualquer sistema de arquivos (no WSL, o /mnt/e não deixa): com TMPDIR (/tmp) o teste roda lá; sem ele, em build/tmp */
  if (!tmp || !*tmp) { tmp = "build/tmp"; mkdir(tmp, 0755); }
  snprintf(TD, sizeof TD, "%s/dsgroup-test-%ld-%ld", tmp, (long)time(NULL) % 1000000, (long)getpid()); /* o pid separa execuções que começam no mesmo segundo (a mutação roda várias em paralelo) */
  mkdir(TD, 0755);
  puts("== dois sozinhos formam o grupo (como o par de sempre)");
  {
    node_init(&N[0], 0, 1, 5000000, 1234);
    node_init(&N[1], 1, 2, 90000000, 777);
    ligar(&N[0], &N[1]);
    Node *v[2] = {&N[0], &N[1]};
    for (int i = 0; i < 20; i++) { servir(v[0]); servir(v[1]); }
    CHECK(N[0].g.gid != 0 && N[0].g.gid == N[1].g.gid, "os dois têm o mesmo identificador de grupo (dado pelo que abriu o ponto de encontro)");
    CHECK(dsgroup_nup(&N[0].g) == 1 && dsgroup_nup(&N[1].g) == 1, "cada um tem uma ligação no grupo");
    CHECK(N[0].g.base == N[0].g.peer[1].base && N[1].g.base == N[1].g.peer[0].base, "a base do grupo é a da ligação: o tempo 0 é o instante da conexão, como no par de sempre");
    CHECK(dsgroup_limit(&N[0].g, N[0].now) == N[0].g.peer[1].base + N[0].g.peer[1].peer_t + W, "o limite com um vizinho é o do par: base + peer_t + W");
    rodar(v, 2, 400);
    if (getenv("DSG_DEBUG")) for (int i = 0; i < 2; i++) printf("  P%d: late=%u back=%u rx=%u tx=%u T=%llu now=%llu base=%llu peer_t=%llu\n", i, N[i].late, N[i].back, N[i].rx, N[i].tx, (unsigned long long)tempo(&N[i]), (unsigned long long)N[i].now, (unsigned long long)N[i].g.base, (unsigned long long)N[i].g.peer[1 - i].peer_t);
    CHECK(N[0].late == 0 && N[1].late == 0 && N[0].back == 0 && N[1].back == 0 && N[0].rx > 10 && N[1].rx > 10, "quadros trocados sem nenhum chegar atrasado e sem o tempo recuar");
    fechar(N, 2);
  }

  puts("== a terceira entra num grupo formado");
  {
    node_init(&N[0], 0, 1, 5000000, 1234);
    node_init(&N[1], 1, 2, 90000000, 777);
    ligar(&N[0], &N[1]);
    Node *v2[2] = {&N[0], &N[1]};
    rodar(v2, 2, 5000); /* mais de um quadro de vídeo (1,12 milhão de ciclos) antes de a terceira chegar: senão a base provisória da ligação nova cai no mesmo quadro que a do grupo e o teste não vê se ela é trocada */
    uint64_t t_antes = tempo(&N[0]);
    node_init(&N[2], 2, 3, 3000000, 4000);              /* a janela nova tem o relógio local bem diferente */
    ligar(&N[0], &N[2]); ligar(&N[1], &N[2]);
    Node *v[3] = {&N[0], &N[1], &N[2]};
    if (getenv("DSG_DEBUG2")) {
      char prev[200] = "", sig[200];
      for (int r = 0; r < 160; r++) {
        rodar(v, 3, r < 20 ? 1 : 10);
        int l = 0;
        for (int i = 0; i < 3; i++) l += snprintf(sig + l, sizeof sig - (size_t)l, "%d%d%d%d%d,", N[i].g.st[0], N[i].g.st[1], N[i].g.st[2], N[i].g.st[3], N[i].g.join_seat);
        if (!strcmp(sig, prev) && r % 25) continue;
        snprintf(prev, sizeof prev, "%s", sig);
        printf("  r%03d:", r);
        for (int i = 0; i < 3; i++)
          printf(" | N%d T=%llu st=%d%d%d%d jn=%d late=%u lim=%llu", i, (unsigned long long)tempo(&N[i]), N[i].g.st[0], N[i].g.st[1], N[i].g.st[2], N[i].g.st[3], N[i].g.join_seat, N[i].late,
                 (unsigned long long)(dsgroup_limit(&N[i].g, N[i].now) - N[i].now));
        putchar(10);
      }
    }
    rodar(v, 3, 800);
    if (getenv("DSG_DEBUG")) for (int i = 0; i < 3; i++) printf("  N%d: gid=%08x nup=%d late=%u back=%u rx=%u tx=%u T=%llu now=%llu base=%llu\n", i, N[i].g.gid, dsgroup_nup(&N[i].g), N[i].late, N[i].back, N[i].rx, N[i].tx, (unsigned long long)tempo(&N[i]), (unsigned long long)N[i].now, (unsigned long long)N[i].g.base);
    CHECK(N[2].g.gid == N[0].g.gid && dsgroup_nup(&N[2].g) == 2 && dsgroup_nup(&N[0].g) == 2 && dsgroup_nup(&N[1].g) == 2, "as três ficam no mesmo grupo, cada uma com duas ligações");
    CHECK(tempo(&N[2]) >= t_antes, "quem entrou adotou o tempo do grupo (não começou do zero)");
    CHECK(N[2].g.peer[0].base == N[2].g.base && N[2].g.peer[1].base == N[2].g.base && N[0].g.peer[2].base == N[0].g.base && N[1].g.peer[2].base == N[1].g.base, "todas as ligações usam a base única da janela (a de quem entrou, adotada na entrada)");
    CHECK(N[0].late + N[1].late + N[2].late == 0 && N[0].back + N[1].back + N[2].back == 0, "nenhum quadro atrasado e o tempo nunca recua, com a entrada no meio");
    CHECK(N[2].rx > 10, "a que entrou recebe quadros dos dois vizinhos");
    fechar(N, 3);
  }

  puts("== a terceira entra com o relogio local ATRASADO em relacao ao tempo do grupo (base negativa: quem abre depois de o grupo rodar um tempo)");
  {
    node_init(&N[0], 0, 1, 5000000, 1234);
    node_init(&N[1], 1, 2, 90000000, 777);
    ligar(&N[0], &N[1]);
    Node *v2[2] = {&N[0], &N[1]};
    rodar(v2, 2, 5000);
    node_init(&N[2], 2, 3, 100000, 4000);  /* acabou de abrir: o relogio local dela esta bem atras do tempo do grupo */
    CHECK(N[2].now + 1000000 < tempo(&N[0]), "(a janela nova esta bem atras do tempo do grupo)");
    ligar(&N[0], &N[2]); ligar(&N[1], &N[2]);
    Node *v[3] = {&N[0], &N[1], &N[2]};
    rodar(v, 3, 800);
    CHECK(N[2].g.gid == N[0].g.gid && dsgroup_nup(&N[2].g) == 2 && dsgroup_nup(&N[0].g) == 2 && dsgroup_nup(&N[1].g) == 2, "as tres ficam no mesmo grupo");
    CHECK(N[2].g.base > N[2].now, "a base de quem entrou tarde e negativa (maior que o relogio local, em modulo 2^64)");
    CHECK(dslink_time(&N[2].g.peer[0], N[2].now) == tempo(&N[2]) && dslink_time(&N[2].g.peer[1], N[2].now) == tempo(&N[2]), "o tempo que a janela nova publica e o do grupo, nao 0");
    uint64_t t2 = tempo(&N[2]);
    CHECK(N[0].g.peer[2].peer_t + 4 * W >= t2 && N[1].g.peer[2].peer_t + 4 * W >= t2, "os membros veem o tempo dela perto do tempo real dela");
    uint64_t antes = tempo(&N[0]);
    rodar(v, 3, 800);
    CHECK(tempo(&N[0]) > antes + 50000 && tempo(&N[1]) > antes + 50000 && tempo(&N[2]) > antes + 50000, "o grupo anda depois da entrada (nao fica parado esperando o tempo de quem entrou)");
    fechar(N, 3);
  }

  puts("== a linha do tempo única, em todas as ordens de entrada de 4 janelas");
  {
    int a[4] = {0, 1, 2, 3};
    permuta(a, 0);
    int ordens_ok = 0, tempo_ok = 1, spread_ok = 1, atrasos = 0, recuos = 0;
    for (int p = 0; p < nperm; p++) {
      for (int i = 0; i < 4; i++) node_init(&N[i], i, i + 1, 1000000 + rnd() % 400000000, rnd() % FR);
      Node *v[4];
      int nv = 0;
      for (int k = 0; k < 4; k++) {
        Node *novo = &N[perm[p][k]];
        for (int q = 0; q < nv; q++) ligar(v[q], novo);
        v[nv++] = novo;
        rodar(v, nv, 150 + (int)(rnd() % 200));
      }
      rodar(v, 4, 1500);
      if (getenv("DSG_DEBUG") && p < 2) for (int i = 0; i < 4; i++) printf("  perm %d N%d: gid=%08x nup=%d late=%u back=%u rx=%u T=%llu\n", p, i, N[i].g.gid, dsgroup_nup(&N[i].g), N[i].late, N[i].back, N[i].rx, (unsigned long long)tempo(&N[i]));
      int todos = 1;
      for (int i = 0; i < 4; i++) { todos &= dsgroup_nup(&N[i].g) == 3 && N[i].g.gid == N[0].g.gid && N[i].g.gid != 0; atrasos += (int)N[i].late; recuos += (int)N[i].back; }
      ordens_ok += todos;
      if (!todos && getenv("DSG_DEBUG")) {
        printf("  perm falhou %d (ordem %d%d%d%d):", p, perm[p][0], perm[p][1], perm[p][2], perm[p][3]);
        for (int i = 0; i < 4; i++) printf(" | N%d gid=%08x nup=%d st=%d%d%d%d jn=%d con=%d%d%d%d fd=%d,%d,%d,%d", i, N[i].g.gid, dsgroup_nup(&N[i].g), N[i].g.st[0], N[i].g.st[1], N[i].g.st[2], N[i].g.st[3], N[i].g.join_seat,
                                         dslink_connected(&N[i].g.peer[0]), dslink_connected(&N[i].g.peer[1]), dslink_connected(&N[i].g.peer[2]), dslink_connected(&N[i].g.peer[3]), N[i].g.peer[0].fd, N[i].g.peer[1].fd, N[i].g.peer[2].fd, N[i].g.peer[3].fd);
        putchar(10);
      }
      uint64_t lo = UINT64_MAX, hi = 0;
      for (int i = 0; i < 4; i++) { uint64_t t = tempo(&N[i]); if (t < lo) lo = t; if (t > hi) hi = t; }
      if (hi - lo > 4 * W) spread_ok = 0;
      for (int i = 0; i < 4; i++) if (N[i].rx < 5) tempo_ok = 0;
      fechar(N, 4);
    }
    char msg[160];
    snprintf(msg, sizeof msg, "as %d ordens de entrada: as 4 janelas acabam no mesmo grupo, cada uma com 3 ligações (%d de %d)", nperm, ordens_ok, nperm);
    CHECK(nperm == 24 && ordens_ok == 24, msg);
    CHECK(atrasos == 0, "em nenhuma ordem um quadro chegou depois de quem recebe já ter passado do começo dele (a invariante do plano 4.4)");
    CHECK(recuos == 0, "em nenhuma ordem o tempo de uma janela recuou");
    CHECK(spread_ok, "no fim as 4 janelas estão a no máximo 4W umas das outras");
    CHECK(tempo_ok, "todas receberam quadros de todas as ordens");
  }

  puts("== dois grupos formados que se encontram: o de identificador maior se desfaz");
  {
    for (int i = 0; i < 4; i++) node_init(&N[i], i, i + 1, 1000000 + 7000000ull * i, 100 * (uint64_t)i);
    ligar(&N[0], &N[1]); ligar(&N[2], &N[3]);
    Node *v[4] = {&N[0], &N[1], &N[2], &N[3]};
    rodar(v, 4, 300);
    uint32_t g1 = N[0].g.gid, g2 = N[2].g.gid;
    CHECK(g1 != 0 && g2 != 0 && g1 != g2 && N[1].g.gid == g1 && N[3].g.gid == g2, "dois grupos de dois, com identificadores diferentes");
    dump("antes do encontro", 4);
    ligar(&N[1], &N[2]);                                 /* os dois grupos se encontram pela ligação 1-2 */
    rodar(v, 4, 200);
    dump("depois do encontro", 4);
    int a = g1 < g2 ? 0 : 2, b = g1 < g2 ? 2 : 0;       /* a: o do grupo vencedor; b: o do perdedor */
    CHECK(N[a].g.gid == (g1 < g2 ? g1 : g2), "o grupo de identificador menor continua");
    CHECK(N[b].g.gid == 0 && N[b + 1].g.gid == 0, "o de identificador maior se desfaz (as duas janelas dele ficam sozinhas, prontas para entrar no outro)");
    CHECK(dsgroup_nup(&N[b].g) == 0 && dsgroup_nup(&N[b + 1].g) == 0, "e sem nenhuma ligação ativa");
    CHECK(dsgroup_nup(&N[a].g) == 1 && dsgroup_nup(&N[a + 1].g) == 1, "o grupo vencedor segue com o par dele");
    fechar(N, 4);
  }

  puts("== o menu aberto de uma segura as outras (D4) e o aviso diz quem");
  {
    for (int i = 0; i < 3; i++) node_init(&N[i], i, i + 1, 2000000 + 3000000ull * i, 50 * (uint64_t)i);
    ligar(&N[0], &N[1]);
    Node *v2[2] = {&N[0], &N[1]};
    rodar(v2, 2, 400);
    ligar(&N[0], &N[2]); ligar(&N[1], &N[2]);           /* o grupo se forma aos poucos (os três sozinhos de uma vez disputariam o grupo: no programa as ligações refazem; aqui não há reconexão) */
    Node *v[3] = {&N[0], &N[1], &N[2]};
    rodar(v, 3, 500);
    dsgroup_set_paused(&N[1].g, true, N[1].now);
    dump("antes da pausa", 3);
    uint64_t t0 = tempo(&N[0]), tp = tempo(&N[1]);
    Node *so[2] = {&N[0], &N[2]};
    for (int i = 0; i < 3; i++) { servir(&N[1]); rodar(so, 2, 600); }
    dump("pausada", 3);
    if (getenv("DSG_DEBUG")) printf("  tp=%llu t0=%llu t2=%llu\n", (unsigned long long)tp, (unsigned long long)tempo(&N[0]), (unsigned long long)tempo(&N[2]));
    CHECK(tempo(&N[0]) <= tp + W && tempo(&N[2]) <= tp + W, "com uma pausada, as outras duas param no máximo W adiante do último tempo dela");
    DsLink espelho; memset(&espelho, 0, sizeof espelho);
    dsgroup_mirror(&N[0].g, &espelho);
    CHECK(espelho.peer_paused && strstr(espelho.peer_name, "Jogo B") && strstr(espelho.peer_name, "P2"), "o espelho nomeia quem pausou, com o jogo e o perfil (Jogo B P2)");
    char buf[96];
    dslink_status(&espelho, buf, sizeof buf);
    CHECK(strstr(buf, "menu open") != NULL, "e o título da janela diz que há um menu aberto");
    dsgroup_set_paused(&N[1].g, false, N[1].now);
    for (int i = 0; i < 3; i++) rodar(v, 3, 400);
    CHECK(tempo(&N[0]) > t0 + 10 * W, "retomada, as três voltam a andar");
    CHECK(N[0].late + N[1].late + N[2].late == 0, "sem quadro atrasado na pausa e na retomada");
    fechar(N, 3);
  }

  puts("== o lugar: quatro janelas pegam os lugares 0 a 3 e a quinta vê o grupo cheio");
  {
    static DsGroup G[5];
    char base[160];
    snprintf(base, sizeof base, "%s/lugar", TD);
    for (int i = 0; i < 5; i++) { dsgroup_init(&G[i], "teste", "Jogo", 1, W, FR, base); dsgroup_enable(&G[i], true); dsgroup_poll(&G[i], 0, 0); }
    int seats = 0, vazios = 0;
    for (int i = 0; i < 4; i++) { seats |= 1 << G[i].seat; vazios += G[i].seat < 0; }
    CHECK(seats == 15 && vazios == 0, "as quatro primeiras ficam com lugares diferentes (0 a 3)");
    CHECK(G[4].seat < 0 && G[4].notice_new && strstr(G[4].notice, "Group full"), "a quinta não tem lugar e o aviso é \"Group full (4 windows)\"");
    dsgroup_close(&G[0], NULL);
    G[4].retry_ms = 0;
    dsgroup_poll(&G[4], 0, 0);
    CHECK(G[4].seat >= 0, "quando um lugar se solta, a quinta pega");
    for (int i = 1; i < 5; i++) dsgroup_close(&G[i], NULL);
    for (int k = 0; k < 4; k++) { char p[200]; snprintf(p, sizeof p, "%s-seat%d.lock", base, k); remove(p); }
  }

  puts("== reunião por sockets de verdade: 4 janelas, abertas em ordens e com atrasos diferentes, se acham sozinhas");
  {
    static DsGroup G[4];
    int todas = 1, tentativas = 0;
    long long pior = 0;
    for (int rodada = 0; rodada < 6; rodada++) {
      char base[160];
      snprintf(base, sizeof base, "%s/reuniao%d", TD, rodada);
      int ordem[4] = {0, 1, 2, 3};
      for (int i = 3; i > 0; i--) { int j = (int)(rnd() % (uint64_t)(i + 1)); int t = ordem[i]; ordem[i] = ordem[j]; ordem[j] = t; }
      long long t0 = tms();
      uint64_t now[4] = {1000000, 22000000, 300000000, 4000000};
      int abertas = 0;
      int ok = 0;
      while (tms() - t0 < 25000) {
        if (abertas < 4 && tms() - t0 >= (long long)abertas * (rodada % 3) * 400) { /* atrasos: 0, 400 ms e 800 ms entre uma abertura e a seguinte */
          int i = ordem[abertas++];
          dsgroup_init(&G[i], "teste", "Jogo", i + 1, W, FR, base);
          dsgroup_enable(&G[i], true);
        }
        for (int i = 0; i < abertas; i++) {
          int k = ordem[i];
          dsgroup_poll(&G[k], now[k], 0);
          int seat; bool up; DsLinkMsg m; static uint8_t data[DSLINK_MAX_PAYLOAD];
          while (dsgroup_pop(&G[k], now[k], 0, &seat, &up, &m, data)) {}
          dsgroup_publish(&G[k], now[k], false);
          uint64_t lim = dsgroup_limit(&G[k], now[k]);
          uint64_t alvo = now[k] + 300; /* o motor anda em fatias pequenas e pára no limite (a menos de uma fatia dele) */
          if (alvo > lim) alvo = lim > now[k] ? lim : now[k];
          now[k] = alvo;
        }
        ok = abertas == 4;
        for (int i = 0; i < 4 && ok; i++) ok &= dsgroup_nup(&G[i]) == 3;
        if (ok) break;
        nap();
      }
      if (!ok && getenv("DSG_DEBUG")) {
        printf("  reuniao falhou rodada %d ordem %d%d%d%d:", rodada, ordem[0], ordem[1], ordem[2], ordem[3]);
        for (int i = 0; i < abertas; i++) {
          int k = ordem[i];
          printf(" | G%d seat=%d gid=%08x nup=%d st=%d%d%d%d lk=%d%d%d%d [%s]", k, G[k].seat, G[k].gid, dsgroup_nup(&G[k]), G[k].st[0], G[k].st[1], G[k].st[2], G[k].st[3],
                 G[k].peer[0].state, G[k].peer[1].state, G[k].peer[2].state, G[k].peer[3].state, G[k].notice);
        }
        putchar(10);
      }
      tentativas++;
      long long gasto = tms() - t0;
      if (gasto > pior) pior = gasto;
      todas &= ok;
      for (int i = 0; i < abertas; i++) dsgroup_close(&G[i], NULL);
      for (int k = 0; k < 4; k++) { char p[200]; snprintf(p, sizeof p, "%s-seat%d.lock", base, k); remove(p); for (int j = k + 1; j < 4; j++) { snprintf(p, sizeof p, "%s-%d%d.sock", base, k, j); remove(p); } }
    }
    char msg[200];
    snprintf(msg, sizeof msg, "em %d rodadas de abertura (ordens sorteadas, atrasos de 0, 400 e 800 ms) as 4 janelas acabam com 3 ligações cada; a pior levou %lld ms", tentativas, pior);
    CHECK(todas, msg);
    CHECK(pior < 15000, "e a pior reunião leva menos de 15 s (a meta do plano é 10 s; a rodada com abertura ao mesmo tempo pode refazer o grupo)");
  }

  puts("== fuzz das mensagens de controle do grupo (HELLO, FORM, JOINED com campos soltos), em ordem qualquer");
  {
    int sobrou = 1;
    for (int rodada = 0; rodada < 200; rodada++) {
      node_init(&N[0], 0, 1, 1000000 + rnd() % 1000000, rnd() % FR);
      int sv[2];
      if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
      dsgroup_attach(&N[0].g, 1, sv[0], rnd() % 2);
      DsLinkMsg m;
      memset(&m, 0, sizeof m);
      m.magic = DSLINK_MAGIC; m.version = DSLINK_VERSION; m.type = DSLINK_HELLO; snprintf(m.text, sizeof m.text, "Cru");
      send(sv[1], (const char *)&m, sizeof m, MSG_NOSIGNAL);
      for (int i = 0; i < 12; i++) {
        memset(&m, 0, sizeof m);
        m.magic = DSLINK_MAGIC; m.version = DSLINK_VERSION;
        m.type = (uint8_t)(DSGROUP_MSG_HELLO + rnd() % 4);   /* três mensagens do grupo e uma que não é (DSLINK_DATA + 11) */
        m.t = rnd() % 4 ? rnd() % 1000000000ull : ~0ull; m.a = rnd() % 3 ? (uint32_t)rnd() : 0; m.b = (uint32_t)rnd(); m.c = (uint32_t)rnd();
        send(sv[1], (const char *)&m, sizeof m, MSG_NOSIGNAL);
        servir(&N[0]);
        if (rnd() % 5 == 0) avancar(&N[0], 500);
        for (int j = 0; j < DSGROUP_SEATS; j++) if (j != 0 && N[0].g.st[j] == GS_UP && N[0].g.gid == 0) sobrou = 0; /* UP sem grupo: estado impossível */
      }
      fechar(N, 1);
      close(sv[1]);
    }
    CHECK(sobrou, "200 rodadas com mensagens soltas: nenhuma queda e nunca \"na ligação, sem grupo\"");
  }

  rmdir(TD);
  printf(fails ? "\n%d FALHA(S)\n" : "\ntodos os testes passaram\n", fails);
  return fails != 0;
}
