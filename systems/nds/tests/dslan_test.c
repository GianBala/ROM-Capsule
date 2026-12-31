/* A conexão do DS pela rede local por dentro, sem jogo: o ciclo multijogador que não espera a rede (wifi_lan.c) e o tempo entre dois computadores (ds_net.c, por TCP em 127.0.0.1).
 * O que não pode acontecer: uma resposta trocada, repetida ou perdida sem o outro lado saber, dois ciclos colados depois de um soluço da rede, e um jogo parado à toa ou para sempre. */
#include "../src/ds_net.c"
#ifdef _WIN32
#include <process.h>
#endif
#define AIR_COMMON RADIO_COMMON /* air.h (a malha) e wifi_mac.h (o chip) usam os dois nomes */
#define AIR_BEACON RADIO_BEACON
#include "../src/nds.h"

static int g_ok, g_bad;
#define OK(c, ...) do { if (c) g_ok++; else { g_bad++; printf("FALHOU %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- o ciclo: o chip é de mentira e só guarda o que ouviria ---- */
static NDS N;
static WifiAirFrame g_f[16];
static int g_n;
void wifi_air_rx(NDS *n, const WifiAirFrame *f) { (void)n; if (g_n < 16) g_f[g_n++] = *f; }
uint8_t wifi_channel(const NDS *n) { (void)n; return 7; }

static const uint8_t PAI[6] = {0, 9, 0xBF, 1, 2, 3}, F1[6] = {0, 9, 0xBF, 4, 5, 6}, F2[6] = {0, 9, 0xBF, 7, 8, 9}, OUTRO[6] = {0, 9, 0xBF, 1, 2, 4};
static int64_t mili(int64_t v) { return v * (ARM9_HZ / 1000); }
static void comeca(void) { memset(&N, 0, sizeof N); memcpy((uint8_t *)N.wifi.io + 0x018, PAI, 6); wifi_lan_set(&N, true); g_n = 0; }
static void ouviu(unsigned aid, const uint8_t *eu, int64_t at) { uint8_t d[28] = {0x58, 1, 0xF0}; memcpy(d + 4, PAI, 6); memcpy(d + 10, eu, 6); N.now = at; wifi_lan_reply_rx(&N, aid, d, 28, 2, false, 0); }
static void responde(unsigned aid, const uint8_t *pai, const uint8_t *eu, uint8_t marca, unsigned len, int64_t at) {
  uint8_t d[WIFI_AIR_MAXLEN];
  memset(d, marca, sizeof d);
  d[0] = 0x18; d[1] = 1; memcpy(d + 4, pai, 6); memcpy(d + 10, eu, 6);
  N.now = at;
  wifi_lan_reply_rx(&N, aid, d, len, 2, false, 0);
}
static int ciclo(unsigned mask, int64_t t) { g_n = 0; wifi_lan_respostas(&N, mask, 0x200, t, t + mili(1) / 2); return 1; }
static unsigned seq(int i) { return (unsigned)(g_f[i].data[22] >> 4 | g_f[i].data[23] << 4); }

static void testa_ciclo(void) {
  puts("== respostas do ciclo");
  comeca();
  OK(ciclo(2, mili(10)) && g_n == 0, "ninguém com o AID: o pai fica sem resposta, como no rádio");
  responde(1, PAI, F1, 0xA1, 80, mili(11)); responde(1, PAI, F1, 0xA2, 80, mili(11));
  OK(ciclo(2, mili(12)) && g_n == 1 && g_f[0].data[30] == 0xA1 && g_f[0].len == 80 && g_f[0].kind == AIR_REPLY && g_f[0].channel == 7, "a primeira que chegou é a primeira ouvida");
  unsigned s = seq(0);
  OK(ciclo(2, mili(13)) && g_n == 1 && g_f[0].data[30] == 0xA2 && seq(0) == ((s + 1) & 0xFFF), "e a segunda no ciclo seguinte, com o número de sequência seguinte");
  OK(ciclo(2, mili(14)) && g_n == 1 && g_f[0].len == LAN_NULA && g_f[0].data[0] == 0x18 && !memcmp(g_f[0].data + 4, PAI, 6) && !memcmp(g_f[0].data + 10, F1, 6) && N.wlan.vazias == 1, "sem resposta a tempo: a vazia, e o pai não espera");
  OK(!g_f[0].data[24] && g_f[0].data[25] == 0x80, "e é a da biblioteca dele (li, e nada a dizer): com a do chip o programa do pai mandaria o mesmo pedaço de novo");
  responde(1, PAI, F1, 0x21, 80, mili(15));
  OK(ciclo(2, mili(16)) && g_f[0].len == 80 && ciclo(2, mili(17)) && g_f[0].len == LAN_NULA && !g_f[0].data[24] && !g_f[0].data[25], "com o bit de cima da última que ele escreveu");
  OK(ciclo(2, mili(500)) && g_f[0].len == LAN_NULA, "calado, mas com a rede boa: ele só não tem o que dizer");
  ouviu(1, F1, mili(1400));
  OK(!N.wlan.filho[1].n, "o aviso de que ele ouviu não entra na fila das respostas");
  OK(ciclo(2, mili(1600)) && g_n == 1 && g_f[0].len == 28 && g_f[0].data[0] == 0x58 && !N.wlan.filho[1].n, "o aviso de que ele ouviu não é uma resposta, mas diz que ele continua ali; o programa dele calou-se há mais de 1 s: a vazia do chip");
  OK(ciclo(2, mili(1400 + 999)) && g_n == 1 && ciclo(2, mili(1400 + 1001)) && g_n == 0, "um segundo sem nada: ele saiu");
  comeca();
  responde(1, PAI, F1, 1, 30, mili(5)); responde(1, PAI, F1, 2, 30, mili(5)); responde(1, PAI, F1, 3, 80, mili(5));
  OK(ciclo(2, mili(6)) && g_f[0].data[29] == 1 && ciclo(2, mili(6)) && g_f[0].data[29] == 2 && ciclo(2, mili(6)) && g_f[0].data[29] == 3 && !N.wlan.puladas, "as sem dados que chegam juntas também contam o tempo: a com dados, depois delas, é ouvida na vez dela");
  comeca();
  int pulos = 0, juntos = 0, n0 = 0, ult = -16;
  for (int k = 0; k < 5; k++) responde(1, PAI, F1, 2, 30, mili(5));
  for (int k = 0; k < 100; k++) {
    unsigned antes = N.wlan.puladas;
    responde(1, PAI, F1, 2, 30, mili(6)); ciclo(2, mili(6));
    if (N.wlan.puladas > antes) { if (k - ult < 16 || N.wlan.puladas - antes > 1) juntos++; ult = k; pulos++; }
    if (k < 30) n0 = N.wlan.filho[1].n;
  }
  OK(!juntos && pulos == 5 && n0 > 0 && !N.wlan.filho[1].n, "e o atraso não fica para sempre: uma vazia a menos a cada dezesseis ciclos (%d puladas, %d juntas)", pulos, juntos);
  responde(1, PAI, F1, 4, 80, mili(7)); responde(1, PAI, F1, 5, 30, mili(7));
  OK(ciclo(2, mili(8)) && g_f[0].data[29] == 4 && ciclo(2, mili(9)) && g_f[0].data[29] == 5, "a que tem dados nunca é pulada");
  responde(1, OUTRO, F1, 7, 80, mili(21));
  OK(ciclo(2, mili(22)) && g_f[0].len == LAN_NULA, "a resposta para outro pai não é minha");
  responde(1, PAI, F1, 8, 80, mili(23)); responde(1, PAI, F2, 9, 80, mili(23));
  OK(ciclo(2, mili(24)) && g_f[0].data[30] == 9, "outro aparelho no mesmo AID: o que era do antigo não vale");
  comeca();
  { /* Download Play: a rede atrasa as respostas de 12 ciclos, elas chegam juntas, e cada uma só diz o pacote que falta */
    for (int k = 0; k < 12; k++) { uint8_t d[38] = {0x18, 1}; memcpy(d + 4, PAI, 6); memcpy(d + 10, F1, 6); d[29] = (uint8_t)k; wifi_lan_reply_rx(&N, 1, d, 38, 2, true, 0); }
    OK(ciclo(2, mili(60)) && g_f[0].len == 38 && g_f[0].data[29] == 11 && ciclo(2, mili(62)) && g_f[0].len == LAN_NULA, "a resposta que só diz o estado: vale a última, sem fila");
  }
  comeca();
  { /* e o nome dele: cinco pedaços, um por ciclo, que também chegam juntos; se só valesse o último, com cinco ciclos por quadro seria sempre o mesmo */
    for (int k = 0; k < 5; k++) { uint8_t d[38] = {0x18, 1}; memcpy(d + 4, PAI, 6); memcpy(d + 10, F1, 6); d[26] = 7; d[27] = (uint8_t)k; wifi_lan_reply_rx(&N, 1, d, 38, 2, true, 0); }
    int certos = 0;
    for (int k = 0; k < 5; k++) certos += ciclo(2, mili(66 + k)) && g_f[0].len == 38 && g_f[0].data[27] == k;
    OK(certos == 5, "os cinco pedaços do nome no Download Play: nenhum se perde (%d)", certos);
  }
  comeca();
  { /* e os pedidos adiantados (dlplay.c, a_pedir): cada um é de um pacote diferente */
    for (int k = 0; k < 6; k++) { uint8_t d[38] = {0x18, 1}; memcpy(d + 4, PAI, 6); memcpy(d + 10, F1, 6); d[26] = 9; d[27] = (uint8_t)k; wifi_lan_reply_rx(&N, 1, d, 38, 2, true, 0); }
    int certos = 0;
    for (int k = 0; k < 6; k++) certos += ciclo(2, mili(66 + k)) && g_f[0].len == 38 && g_f[0].data[27] == k;
    OK(certos == 6, "seis pedidos de pacotes que chegam juntos: nenhum se perde (%d)", certos);
  }
  comeca();
  for (int k = 0; k < LAN_FILA; k++) responde(1, PAI, F1, (uint8_t)k, 80, mili(70));
  { int certas = 0; for (int k = 0; k < LAN_FILA; k++) certas += ciclo(2, mili(71 + k)) && g_f[0].data[30] == k; OK(certas == LAN_FILA && !N.wlan.estouros, "um soluço de %d ciclos: todas as respostas com dados são ouvidas, em ordem (%d)", LAN_FILA, certas); }
  comeca();
  responde(1, PAI, F1, 1, 80, mili(5)); responde(2, PAI, F2, 2, 80, mili(5));
  OK(ciclo(6, mili(6)) && g_n == 2 && g_f[0].data[30] == 1 && g_f[1].data[30] == 2 && llabs(g_f[1].t0 - g_f[0].t0 - (int64_t)(10 + 0x200) * ARM9_HZ / 1000000) <= 1, "dois filhos: cada um na sua vez da janela");
  responde(1, PAI, F1, 3, 80, mili(200));
  OK(ciclo(6, mili(201)) && g_n == 2 && g_f[0].data[30] == 3 && g_f[1].len == LAN_NULA, "a rede atrasa um dos dois: ele parece não ter o que dizer, o outro segue, e o ciclo é o mesmo para os dois");
  uint8_t adeus[32] = {0xA0};
  responde(1, PAI, F1, 4, 80, mili(202)); memcpy(adeus + 10, F1, 6);
  wifi_lan_gestao(&N, adeus, sizeof adeus, false);
  OK(ciclo(2, mili(203)) && g_n == 0, "quem se desassocia não deixa resposta para trás");
  comeca();
  responde(0, PAI, F1, 1, 80, 1); responde(LAN_AIDS, PAI, F1, 1, 80, 1); responde(1, PAI, F1, 1, 27, 1);
  OK(!N.wlan.filho[0].n && !N.wlan.filho[1].n, "AID ou tamanho sem sentido: ignorada");
  for (int i = 0; i < LAN_FILA + 3; i++) responde(1, PAI, F1, (uint8_t)i, 80, mili(1));
  OK(N.wlan.filho[1].n == LAN_FILA && ciclo(2, mili(2)) && g_f[0].data[30] == 3, "a fila cheia perde a mais velha, e a ordem continua");
  comeca();
  responde(1, PAI, F1, 0x77, 80, mili(1));
  for (int i = 0; i < LAN_FILA + 5; i++) responde(1, PAI, F1, 1, 30, mili(1));
  OK(!N.wlan.estouros && ciclo(2, mili(2)) && g_f[0].len == 80 && g_f[0].data[30] == 0x77, "mas não por causa das sem dados: a que tem dados continua lá");
}

/* k respostas seguidas em que a minha esperou la µs no pai e o ciclo dele esperou ca µs aqui */
static void ritmo(int k, unsigned la, unsigned ca) {
  for (; k > 0; k--) { wifi_lan_ouvi(&N, la); N.wlan.ouviu = dsnet_us() - ca; wifi_lan_escrevi(&N); }
}
static bool perto(double a, double b) { return a > b - 0.03 && a < b + 0.03; }

static void testa_ritmo(void) {
  puts("== o ritmo do filho");
  const double T = 1e6 * FRAME_CYCLES / ARM9_HZ;
  comeca(); ritmo(31, 10000, 4500);
  OK(N.wlan.fase == 0, "com poucas medidas não mexe");
  ritmo(1, 10000, 4500);
  OK(perto(N.wlan.fase, 4000 / T), "a resposta sobra no pai e o ciclo quase falta aqui: atrasa (%+.3f)", N.wlan.fase);
  double f = N.wlan.fase; ritmo(60, 10000, 4500);
  OK(N.wlan.fase == f, "enquanto o ritmo muda as medidas não valem");
  ritmo(32, 6000, 8500);
  OK(N.wlan.fase == f, "com as duas folgas iguais fica onde está");
  comeca(); ritmo(32, 2000, 12500);
  OK(perto(N.wlan.fase, -4000 / T), "a resposta quase falta no pai: adianta (%+.3f)", N.wlan.fase);
  comeca(); ritmo(32, 6700, 7800);
  OK(N.wlan.fase == 0, "uma diferença pequena não faz o ritmo tremer");
  comeca(); ritmo(32, 15500, 2000);
  OK(N.wlan.fase == 0, "a rede leva o quadro inteiro: mudar de ritmo não ajuda");
  comeca(); ritmo(32, LAN_SEM_FOLGA, 4500);
  OK(N.wlan.fase == 0, "sem notícia do pai não há o que comparar");
  comeca();
  for (int k = 0; k < 64; k++) ritmo(1, (unsigned)(k * 1046 % 16743), 4500);
  OK(N.wlan.fase == 0, "medidas espalhadas pelo quadro inteiro não dizem nada");
  comeca();
  int64_t u = dsnet_us();
  N.wlan.ouviu = u; N.wlan.hora = u + 20000; N.line = LAN_SONO;
  OK(wifi_lan_dorme(&N) && N.wlan.dormindo, "o quadro para em LAN_SONO até a hora");
  N.line = LAN_SONO - 1; OK(!wifi_lan_dorme(&N) && !N.wlan.dormindo, "antes dela não");
  N.line = SCREEN_H; OK(!wifi_lan_dorme(&N), "nem depois que o VBlank começou");
  N.line = LAN_SONO; N.wlan.hora = u - 1; OK(!wifi_lan_dorme(&N), "a hora passou: segue");
  N.wlan.hora = u + 90000; OK(!wifi_lan_dorme(&N), "uma hora longe demais não vale");
  N.wlan.hora = 0; OK(!wifi_lan_dorme(&N), "sem hora marcada não dorme");
  N.wlan.hora = dsnet_us() + 20000; N.wlan.ouviu = dsnet_us() - 300000; OK(!wifi_lan_dorme(&N), "a conversa parou: o jogo anda como sempre");
}

static void testa_quando(void) {
  puts("== a hora do que chega");
  comeca();
  N.now = mili(100);
  int64_t a = wifi_lan_quando(&N, 1, mili(74), mili(1), true), b = wifi_lan_quando(&N, 1, mili(91), mili(1), true), c = wifi_lan_quando(&N, 2, mili(91), mili(1), true);
  OK(a > N.now && a < N.now + mili(1) / 2, "vale assim que chega, nunca no passado");
  OK(b - a > mili(10) && b - a < mili(17), "ciclos que chegam juntos são ouvidos no compasso em que saíram, menos o crédito (%lld us)", (long long)((b - a) * 1000000 / ARM9_HZ));
  OK(c == a, "e cada aparelho tem a sua fila");
  int64_t d = wifi_lan_quando(&N, 3, mili(90), mili(1), false), e = wifi_lan_quando(&N, 3, mili(90), mili(1), false);
  OK(e > d + mili(1) && e < d + mili(1) + mili(1) / 2, "os outros quadros, só um respiro");
  comeca();
  int64_t q[12], T = FRAME_CYCLES, v[400];
  N.now = mili(100);
  for (int k = 0; k < 400; k++) { if (k < 200 || k > 205) N.now = mili(100) + (k < 200 ? k : k - 5) * T; v[k] = wifi_lan_quando(&N, 1, mili(50) + k * T, mili(1), true); }   /* o jogo daqui para, e cinco quadros do pai se acumulam */
  int64_t menor = 1000 * T;
  for (int k = 200; k + 22 < 400; k++) if (v[k + 22] - v[k] < menor) menor = v[k + 22] - v[k];
  OK(menor >= 22 * T - 2 * T, "um combinado para daí a 22 quadros, com o computador engasgando: nunca mais de dois quadros antes (%.2f)", 22 - (double)menor / T);
  OK(v[399] - v[200] <= 199 * T - 4 * T, "e o atraso se desfaz em alguns segundos (%.2f quadros)", 199 - (double)(v[399] - v[200]) / T);
  comeca();
  N.now = mili(100);
  for (int k = 0; k < 12; k++) q[k] = wifi_lan_quando(&N, 1, mili(100) + k * T, mili(1), true);
  OK(q[8] - q[0] > 7 * T && q[8] - q[0] < 8 * T, "oito quadros do pai de uma vez: o último é ouvido uns sete quadros depois, e não no mesmo (o jogo ainda não estava pronto: communication error)");
  int64_t p = wifi_lan_quando(&N, 1, mili(9000), mili(1), true);
  OK(p - q[11] > 5 * T && p - q[11] <= 6 * T, "uma pausa do pai não atrasa o ciclo seguinte além de seis quadros");
  comeca(); N.dl_on = true;
  for (int k = 0; k < 12; k++) q[k] = wifi_lan_quando(&N, 1, mili(100) + k * T, mili(1), true);
  OK(q[11] - q[0] == 11 * (int64_t)(2 * ARM9_HZ / 1000), "no Download Play o atraso se desfaz logo: ninguém conta quadros");
  comeca();
  int64_t fica = 0;
  for (int k = 0; k < 1000; k++) { int64_t t = mili(100) + k * mili(5) / 2; N.now = t + mili(3); fica = wifi_lan_quando(&N, 1, t, mili(1) * 3 / 2, true) - N.now; }
  OK(fica >= 0 && fica < mili(1), "ciclos a cada 2,5 ms (Download Play): o atraso não cresce (%lld us)", (long long)(fica * 1000000 / ARM9_HZ));
}

/* ---- dois computadores ---- */
static DsNet P[2];
static int64_t g_t[2], g_ini;
static double g_vel[2];
static int64_t g_buraco;                                             /* a maior pausa do próprio teste (µs) */
static bool g_para[2];
static uint32_t g_env[2], g_rec[2];
static bool g_ordem = true;
static int g_fila, g_cabe = 1 << 30, g_carga;                        /* a fila do chip de P[0]: quantos quadros esperam nela, quantos cabem; e quantos grandes o outro manda por quadro */
static uint8_t g_grande[2000];
static void poe(const char *k, const char *v) {
#ifdef _WIN32
  _putenv_s(k, v);
#else
  setenv(k, v, 1);
#endif
}
/* cada um anda no próprio relógio, um quadro de cada vez; `g_vel` = quantas vezes a velocidade do jogo */
static void anda(int ms_, bool fala) {
  static int64_t ult[2];
  int64_t fim = us() + (int64_t)ms_ * 1000;
  for (int64_t antes = us(), u0; (u0 = us()) < fim; antes = u0) {
    if (u0 - antes > g_buraco) g_buraco = u0 - antes;
    for (int i = 0; i < 2; i++) {
      int64_t u = us();
      if (!ult[i] || u - ult[i] > 34000) ult[i] = u;
      bool quadro = !g_para[i] && !P[i].paused && u - ult[i] >= (int64_t)(16715 / g_vel[i]);
      if (quadro && !dsnet_hold(&P[i], g_t[i], !i && g_fila >= g_cabe)) { g_t[i] += FRAME; if (!i) g_fila = g_fila > 2 ? g_fila - 2 : 0; for (int c = 0; i && c < g_carga; c++) dsnet_send(&P[i], 6, g_t[i], 0, 0, 0, g_grande, sizeof g_grande); ult[i] += (int64_t)(16715 / g_vel[i]); if (fala) { uint32_t v = ++g_env[i]; dsnet_send(&P[i], 5, g_t[i], v, 0, 0, &v, 4); } }
      if (g_para[i]) continue;
      dsnet_poll(&P[i], g_t[i], quadro);
      int s; DsNetMsg m; uint8_t b[DSNET_DATA];
      while ((i || g_fila < g_cabe) && dsnet_pop(&P[i], &s, &m, b)) { if (m.type == 6) { g_fila += !i; dsnet_talk(&P[i], s, g_t[i]); continue; } uint32_t v = 0; if (m.len == 4) memcpy(&v, b, 4); if (m.type != 5 || v != m.a || v != g_rec[i] + 1) g_ordem = false; g_rec[i] = v; dsnet_talk(&P[i], s, g_t[i]); }
    }
    dsnet_sleep(&P[0]);
  }
}
static int par(int i) { for (int k = 0; k < DSNET_SEATS; k++) if (P[i].peer[k].session) return k; return 0; }
static void abre(const uint8_t *m0, const uint8_t *m1) {
  static int base;
  char p[16];
  if (!base) base = 20000 + (int)((us() ^ (int64_t)getpid() * 7919) % 1500) * 8; /* abaixo das faixas que o Windows e o Linux reservam */
  base += 8;
  snprintf(p, sizeof p, "%d", base);
  poe("POKE_AIR_PORTS", p);
  memset(P, 0, sizeof P); memset(g_env, 0, sizeof g_env); memset(g_rec, 0, sizeof g_rec);
  g_ordem = true; g_vel[0] = g_vel[1] = 1; g_para[0] = g_para[1] = false; g_t[0] = 5 * (int64_t)ARM9_HZ; g_t[1] = 900 * (int64_t)ARM9_HZ; g_ini = us();
  dsnet_use(true, NULL);
  for (int i = 0; i < 2; i++) { P[i].lang = 1; dsnet_init(&P[i], "nds4", "teste", i ? "Pearl" : "Diamond", 1, i ? m1 : m0); dsnet_enable(&P[i], true); }
  for (int t = 0; t < 100 && !(dsnet_count(&P[0]) && dsnet_count(&P[1])); t++) anda(50, false);
}
static void fecha(void) { for (int i = 0; i < 2; i++) dsnet_enable(&P[i], false); }

static void testa_tempo(void) {
  puts("== dois computadores");
  abre(F1, F2);
  OK(dsnet_count(&P[0]) == 1 && dsnet_count(&P[1]) == 1, "os dois se acham");
  OK(strstr(P[0].notice, "Pearl") != NULL, "o aviso diz quem chegou (%s)", P[0].notice);
  anda(1500, true);
  int64_t real = g_t[0] - g_t[1], off = P[0].peer[par(0)].off;
  OK(llabs(off - real) < 80 * MS, "o relógio do outro convertido para o daqui: erro de %lld ms", (long long)((off - real) / MS));
  OK(g_rec[0] > 60 && g_rec[1] > 60 && g_ordem, "as mensagens chegam em ordem, sem faltar nem repetir (%u e %u)", g_rec[0], g_rec[1]);
  OK(!P[0].frozen_ms && !P[1].frozen_ms, "e ninguém parou");
  /* o outro some no meio da conversa: espera, e continua de onde parou */
  g_para[1] = true;
  int64_t t = g_t[0];
  anda(1500, true);
  int64_t andou = (g_t[0] - t) / MS;
  OK(P[0].frozen && andou > 300 && andou < 900, "o outro parou numa conversa: anda mais um pouco e espera (%lld ms)", (long long)andou);
  g_para[1] = false;
  anda(1500, true);
  OK(!P[0].frozen && !P[1].frozen && g_ordem && g_env[1] - g_rec[0] < 5, "ele voltou: os dois seguem, nada perdido (%d %d %d, na fila %d)", P[0].frozen, P[1].frozen, g_ordem, (int)(g_env[1] - g_rec[0]));
  /* cabo fora */
  t = g_t[0];
  air_lan_cut(2500);
  anda(2300, true);
  OK(P[0].frozen && P[1].frozen && (g_t[0] - t) / MS < 1000, "a rede caiu: os dois esperam");
  anda(2500, true);
  OK(!P[0].frozen && !P[1].frozen && dsnet_count(&P[0]) == 1 && g_ordem && g_env[1] - g_rec[0] < 8 && g_env[0] - g_rec[1] < 8, "voltou: a mesma conversa, sem perder nem repetir mensagem");
  /* sem conversa, a queda do outro não segura ninguém */
  anda(1300, false);
  g_para[1] = true; t = g_t[0];
  anda(1200, false);
  OK(!P[0].frozen && (g_t[0] - t) / MS > 1000, "fora de uma conversa ninguém espera ninguém");
  g_para[1] = false;
  anda(300, false);
  /* os dois erram a conta ao mesmo tempo (cada um acha que o outro ficou para trás): a espera em círculo se desfaz */
  anda(300, true);
  for (int i = 0; i < 2; i++) P[i].peer[par(i)].off -= 900 * (int64_t)MS;
  t = g_t[0];
  anda(1800, true);
  OK(!P[0].frozen && !P[1].frozen && P[0].knots + P[1].knots > 0 && (g_t[0] - t) / MS > 600 && g_ordem, "a espera em círculo se desfaz sozinha (%u e %u nós, andou %lld ms)", P[0].knots, P[1].knots, (long long)((g_t[0] - t) / MS));
  anda(1800, true);
  OK(llabs(P[0].peer[par(0)].off - (g_t[0] - g_t[1])) < 80 * MS, "e a conta volta a bater (erro de %lld ms)", (long long)((P[0].peer[par(0)].off - (g_t[0] - g_t[1])) / MS));
  /* menu aberto */
  anda(300, true);
  dsnet_pause(&P[1], true); t = g_t[0];
  anda(1200, true);
  bool pausa = false; char nomes[128];
  dsnet_status(&P[0], nomes, sizeof nomes, &pausa);
  OK(P[0].frozen && pausa && (g_t[0] - t) / MS < 900, "o menu do outro também segura a conversa, e a tela diz que é ele");
  dsnet_pause(&P[1], false);
  anda(1200, true);
  OK(!P[0].frozen && !P[1].frozen && g_ordem, "e ela segue quando ele fecha (%d %d %d; adiantado %lld ms)", P[0].frozen, P[1].frozen, g_ordem, (long long)((g_t[0] - g_t[1] - P[0].peer[par(0)].off) / MS));
  /* mais quadros do que o chip dá conta: com a fila dele cheia, a notícia do outro fica presa atrás dos quadros, e esperar por ela era esperar para sempre */
  g_cabe = 10; g_carga = 12; t = g_t[0];
  anda(3000, true);
  g_carga = 0; int64_t meio = (g_t[0] - t) / MS;
  anda(3000, true);
  OK(meio > 2400 && (g_t[0] - t) / MS - meio > 2000 && !P[0].frozen && !P[1].frozen, "com a fila do chip cheia ele não espera, e a conversa segue (andou %lld e %lld ms)", (long long)meio, (long long)((g_t[0] - t) / MS - meio));
  g_cabe = 1 << 30; g_fila = 0;
  dsnet_enable(&P[1], false);
  anda(800, false);
  OK(dsnet_count(&P[0]) == 0 && !P[0].frozen && strstr(P[0].notice, "saiu"), "quem desliga sai, e não segura ninguém (%s)", P[0].notice);
  fecha();
  abre(F1, F1);
  anda(300, false);
  OK(P[0].notice[0] && strstr(P[0].notice, "mesmo endereço"), "dois aparelhos com o mesmo endereço: o aviso diz o que fazer (%s)", P[0].notice);
  fecha();
  poe("POKE_LAN_MACHINE", "a"); uint32_t a = dsnet_machine(), a2 = dsnet_machine();
  poe("POKE_LAN_MACHINE", "b"); uint32_t b = dsnet_machine();
  OK(a == a2 && a != b, "o número do computador é sempre o mesmo, e outro em outro computador");
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  testa_ciclo();
  testa_ritmo();
  testa_quando();
  int ok = g_ok, bad = g_bad;                                        /* este mede tempo de verdade: se o computador parou o teste no meio (outros programas pesados), o resultado não vale e ele repete */
  for (int k = 0; k < 8; k++) {
    g_ok = ok; g_bad = bad; g_buraco = 0;
    testa_tempo();
    if (g_bad == bad || g_buraco < 20000) break;
    printf("(o computador parou o teste por %d ms: de novo)\n", (int)(g_buraco / 1000));
  }
  printf("dslan_test: %d ok, %d falhas\n", g_ok, g_bad);
  return g_bad ? 1 : 0;
}
