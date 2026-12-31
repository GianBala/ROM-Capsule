#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wifi_ar.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

/* Ver wifi_ar.h. A ordem entre o quadro e o tempo vem do fio: o quadro é mandado antes do aviso de tempo que passa dele, e o receptor lê tudo em ordem, então quando o par informa um
 * tempo a mais, o quadro anterior já está na fila. Um evento do ar demora pelo menos o preâmbulo (96 µs = 6.435 ciclos, mais que 2W = 4.096) para valer do outro lado, então quem recebe
 * nunca já passou do começo da recepção quando a mensagem chega (plano 4.4). */

static int64_t ticks_ms(void) {
#ifdef _WIN32
  return (int64_t)GetTickCount64();
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
#endif
}

#ifdef POKE_TRACE
/* Registro dos quadros do ar (só com -DPOKE_TRACE; POKE_AIR_LOG=arquivo): sentido, instante do link, tipo, tamanho e os bytes do quadro (até 600) */
static void air_log(const char *dir, int64_t t, const WifiAirFrame *f) {
  static FILE *fp; static int tried;
  if (!tried) { tried = 1; const char *p = getenv("POKE_AIR_LOG"); if (p && *p) fp = fopen(p, "w"); }
  if (!fp) return;
  fprintf(fp, "%s t=%lld k=%u ch=%u rate=%u len=%u |", dir, (long long)t, (unsigned)f->kind, (unsigned)f->channel, (unsigned)f->rate, (unsigned)f->len);
  for (unsigned i = 0; i < f->len && i < 600; i++) fprintf(fp, " %02X", f->data[i]);
  fputc(10, fp); fflush(fp);
}
#define AIR_LOG(dir, t, f) air_log(dir, t, f)
#else
#define AIR_LOG(dir, t, f) ((void)0)
#endif

static uint32_t ar_a(const WifiAirFrame *f) { return (uint32_t)f->channel | (uint32_t)f->rate << 8 | (uint32_t)f->kind << 16 | (uint32_t)f->preamble_us << 24; }
/* um quadro do chip vai a uma ligação, com o instante em tempo do link (a base é a da ligação; no grupo é a mesma em todas) */
static void tx_one(DsLink *l, const WifiAirFrame *f) {
  AIR_LOG("TX", f->t0 - (int64_t)l->base, f);
  int64_t t = f->t0 - (int64_t)l->base;
  if (t < 0) t = 0;
  dslink_send_payload(l, DSLINK_WIFI_TX, (uint64_t)t, ar_a(f), f->dur_us, f->len, f->data, f->len);
}

/* a mesma mensagem a todos os que já entraram no grupo */
static void lan_todos(NDS *n, int type, int64_t t, uint32_t a, uint32_t b, uint32_t c, const uint8_t *d, unsigned len) {
  if (n->lan.on) { dsnet_send(&n->lan, type, t, a, b, c, d, len); return; }
  for (int j = 0; j < DSGROUP_SEATS; j++) if (j != n->grp.seat && n->grp.st[j] == GS_UP) {
    DsLink *l = &n->grp.peer[j];
    int64_t lt = t - (int64_t)l->base;
    dslink_send_payload(l, type, lt < 0 ? 0 : (uint64_t)lt, a, b, c, d, len);
  }
}

enum { LAN_MP_CAB = 8 + 2 * LAN_FOLGAS };   /* antes dos dois quadros do ciclo: a distância entre eles, o número do ciclo e quanto a resposta de cada filho esperou */

/* LAN (wifi_lan.h): o CMD espera o ACK e os dois vão juntos; a resposta do filho já foi, quando o programa a escreveu. false = o quadro segue o caminho comum */
static bool lan_tx(NDS *n, const WifiAirFrame *f) {
  WifiLan *w = &n->wlan;
  if (f->kind == AIR_REPLY) {                                                        /* a resposta do programa já foi; a vazia, que o chip põe sozinho, só avisa ao pai que este aparelho ouve. O cliente do Download Play não tem a resposta pronta antes: a que ele dá agora vale no próximo ciclo do pai */
    if (n->dl_on || f->len == 28) lan_todos(n, DSLINK_WIFI_REP, f->t0, (n->dl_on ? n->dl.aid : ((const uint8_t *)n->wifi.io)[0x02A] & 15u) | (uint32_t)f->rate << 8 | (uint32_t)n->wlan.ouvi << 16, n->dl_on, f->len, f->data, f->len);
    return true;
  }
  if (f->kind == AIR_CMD) { w->cmd = *f; w->cmd_ok = true; return true; }
  if (f->kind != AIR_ACK) { wifi_lan_gestao(n, f->data, f->len, true); return false; }
  if (!w->cmd_ok) return true;
  w->cmd_ok = false;
  static uint8_t d[LAN_MP_CAB + WIFI_AIR_MAXLEN + 64];
  const WifiAirFrame *c = &w->cmd;
  uint32_t cab[2] = {(uint32_t)(f->t0 - c->t0), w->ciclos};
  memcpy(d, cab, sizeof cab);
  for (int k = 0; k < LAN_FOLGAS; k++) memcpy(d + 8 + 2 * k, &w->filho[1 + k].folga, 2);
  memcpy(d + LAN_MP_CAB, c->data, c->len);
  memcpy(d + LAN_MP_CAB + c->len, f->data, f->len);
  lan_todos(n, DSLINK_WIFI_MP, c->t0, ar_a(c), c->dur_us, (uint32_t)c->len | (uint32_t)f->len << 16, d, (uint32_t)LAN_MP_CAB + c->len + f->len);
  return true;
}

void nds_lan_reply1(NDS *n, unsigned aid, const uint8_t *d, unsigned len, uint8_t rate, int64_t t) { wifi_lan_escrevi(n); lan_todos(n, DSLINK_WIFI_REP, t, aid | (uint32_t)rate << 8 | (uint32_t)n->wlan.ouvi << 16, 0, len, d, len); }

/* o chip transmitiu um quadro (evento de saída): vai ao par, ou a todos os que já entraram no grupo (o ar é só difusão: cada receptor decide se ouve) */
static void ar_tx(void *ctx, const WifiAirFrame *f) {
  NDS *n = ctx;
  if (f->len == 0) return;
  if (n->wlan.on && lan_tx(n, f)) return;
  if (n->lan.on) { dsnet_send(&n->lan, DSLINK_WIFI_TX, f->t0, ar_a(f), f->dur_us, f->len, f->data, f->len); return; }
  if (n->grp_on) {
    for (int j = 0; j < DSGROUP_SEATS; j++) if (j != n->grp.seat && n->grp.st[j] == GS_UP) tx_one(&n->grp.peer[j], f);
    return;
  }
  if (!dslink_connected(&n->link)) return;
  tx_one(&n->link, f);
}

static void own_mac(const NDS *n, uint8_t mac[6]) { memcpy(mac, n->fw + 0x36, 6); }
static void set_mac(NDS *n, int i, uint8_t v) { /* o MAC está no bloco de Wi-Fi do firmware, cujo CRC16 a biblioteca WL do ARM7 confere: com ele errado o jogo mostra "erro de comunicação" */
  n->fw[0x36 + i] = v;
  uint16_t crc = nds_crc16(n->fw + 0x2C, 0x138, 0);
  n->fw[0x2A] = (uint8_t)crc; n->fw[0x2B] = (uint8_t)(crc >> 8);
}

static void ir_one(DsLink *l, const uint8_t *d, unsigned n_bytes, int64_t t0) {
  int64_t t = t0 - (int64_t)l->base;
  if (t < 0) t = 0;
  dslink_send_payload(l, DSLINK_IR_TX, (uint64_t)t, 0, 0, n_bytes, d, n_bytes);
}

/* o jogo terminou de escrever um quadro no dispositivo de infravermelho: vai ao par (no grupo, a todos: quem não está com o infravermelho ligado não o ouve), com o instante em tempo do link */
static void ar_ir_tx(void *ctx, const uint8_t *d, unsigned n_bytes, int64_t t0) {
  NDS *n = ctx;
  if (n_bytes == 0 || n_bytes > IR_MAXLEN) return;
  if (n->lan.on) { dsnet_send(&n->lan, DSLINK_IR_TX, t0, 0, 0, n_bytes, d, n_bytes); return; }
  if (n->grp_on) {
    for (int j = 0; j < DSGROUP_SEATS; j++) if (j != n->grp.seat && n->grp.st[j] == GS_UP) ir_one(&n->grp.peer[j], d, n_bytes, t0);
    return;
  }
  if (!dslink_connected(&n->link)) return;
  ir_one(&n->link, d, n_bytes, t0);
}

/* entrega ao chip o que veio de uma ligação; ignora (sem derrubar a conexão) mensagem do aparelho que não faz sentido. seat: o lugar no grupo (-1 = o par de sempre); up: a ligação já entrou no
 * grupo (quadros de quem ainda está entrando não valem: o tempo dele ainda não é o do grupo); from: os 24 bits baixos do MAC do emissor, o desempate da ordem de entrega */
static void handle_msg(NDS *n, DsLink *l, int seat, bool up, uint32_t from, const DsLinkMsg *mp, const uint8_t *data) {
  static WifiAirFrame f;
  const DsLinkMsg m = *mp;
  if (m.type == DSLINK_WIFI_TX) {
    unsigned ch = m.a & 0xFF, rate = (m.a >> 8) & 0xFF, kind = (m.a >> 16) & 0xFF, pre = (m.a >> 24) & 0xFF;
    if (!up) return;
    if (m.len != m.c || m.len == 0 || m.len > WIFI_AIR_MAXLEN || ch < 1 || ch > 14 || (rate != 1 && rate != 2) || kind > AIR_ACK || (pre != 96 && pre != 192)) return;
    if (m.b != pre + m.len * (rate == 2 ? 4u : 8u)) return;                       /* a duração tem de bater com o preâmbulo, a taxa e o comprimento */
    f.t0 = (int64_t)(m.t + l->base);
    f.channel = (uint8_t)ch; f.rate = (uint8_t)rate; f.kind = (uint8_t)kind; f.preamble_us = (uint16_t)pre; f.dur_us = m.b; f.len = (uint16_t)m.len; f.from = from;
    memcpy(f.data, data, m.len);
    f.atraso = f.espera = 0;
    if (n->wlan.on) { int64_t t = f.t0; f.t0 = wifi_lan_quando(n, seat, t, (int64_t)f.dur_us * ARM9_HZ / 1000000, false); f.atraso = f.t0 - t; }
    AIR_LOG("RX", (int64_t)m.t, &f);
    if (n->dl_on) dlplay_rx(&n->dl, &f); else wifi_air_rx(n, &f);
  } else if (m.type == DSLINK_WIFI_MP && n->wlan.on) {
    unsigned ch = m.a & 0xFF, rate = (m.a >> 8) & 0xFF, pre = (m.a >> 24) & 0xFF, lc = m.c & 0xFFFF, la = m.c >> 16, tb = rate == 2 ? 4 : 8;
    if (!up) return;
    if (lc < 28 || lc > WIFI_AIR_MAXLEN || la != 32 || m.len != LAN_MP_CAB + lc + la || ch < 1 || ch > 14 || (rate != 1 && rate != 2) || (pre != 96 && pre != 192) || m.b != pre + lc * tb) return;
    uint32_t dist, ciclo;
    memcpy(&dist, data, 4); memcpy(&ciclo, data + 4, 4);
    unsigned eu = n->dl_on ? 0 : ((const uint8_t *)n->wifi.io)[0x02A] & 15u;
    uint16_t folga = LAN_SEM_FOLGA;
    if (eu >= 1 && eu <= LAN_FOLGAS) memcpy(&folga, data + 8 + 2 * (eu - 1), 2);
    data += LAN_MP_CAB;
    if (dist < (uint64_t)m.b * ARM9_HZ / 1000000 || dist > (uint32_t)ARM9_HZ / 20) return;             /* o ACK vem depois do CMD, e um ciclo não chega a 50 ms */
    if (!memcmp(data + 10, n->dl_on ? data + 10 : (const uint8_t *)n->wifi.io + 0x020, 6)) n->wlan.ouvi = (uint16_t)ciclo;   /* o meu pai */
    n->dl.adianta = true;
    if (eu && !memcmp(data + 10, (const uint8_t *)n->wifi.io + 0x020, 6)) wifi_lan_ouvi(n, folga);
    int64_t t = (int64_t)(m.t + l->base), q = wifi_lan_quando(n, seat, t, (int64_t)dist + (int64_t)(pre + la * tb) * ARM9_HZ / 1000000, true);
    memset(&f, 0, offsetof(WifiAirFrame, data));
    f.channel = (uint8_t)ch; f.rate = (uint8_t)rate; f.preamble_us = (uint16_t)pre; f.from = from; f.atraso = q - t; f.espera = 0;
    f.kind = AIR_CMD; f.t0 = q; f.dur_us = m.b; f.len = (uint16_t)lc; memcpy(f.data, data, lc);
    if (n->dl_on) dlplay_rx(&n->dl, &f); else wifi_air_rx(n, &f);
    f.kind = AIR_ACK; f.t0 = q + dist; f.dur_us = pre + la * tb; f.len = (uint16_t)la; memcpy(f.data, data + lc, la);
    if (n->dl_on) dlplay_rx(&n->dl, &f); else wifi_air_rx(n, &f);
  } else if (m.type == DSLINK_WIFI_REP && n->wlan.on) {
    if (!up || m.len != m.c) return;
    wifi_lan_reply_rx(n, m.a & 0xFF, data, m.len, (uint8_t)(m.a >> 8), m.b == 1, (uint16_t)(m.a >> 16));
  } else if (m.type == DSLINK_IR_TX) {
    if (!up) return;
    if (m.len != m.c || m.len == 0 || m.len > IR_MAXLEN) return;                    /* quadro sem sentido: ignorado, sem derrubar a conexão */
    uint64_t dur = (uint64_t)m.len * IR_CICLOS_BYTE;                                 /* o tempo no ar */
    if (dur < 2 * l->window) dur = 2 * l->window;                                    /* nunca menos que 2W: quem recebe ainda não passou do instante da chegada */
    nds_ir_rx(n, (int64_t)(m.t + l->base + dur), data, m.len);
  } else if (m.type == DSLINK_WIFI_MAC) {
    uint8_t mac[6], me[6];
    for (int i = 0; i < 4; i++) mac[i] = (uint8_t)(m.a >> (8 * i));
    mac[4] = (uint8_t)m.b; mac[5] = (uint8_t)(m.b >> 8);
    if (seat >= 0) n->grp.mac24[seat] = (uint32_t)(mac[3] << 16 | mac[4] << 8 | mac[5]);
    own_mac(n, me);
    if (!memcmp(mac, me, 6)) dslink_close(l, TR(l->lang, "The other game has the same address (the same game and profile): open one of them in another profile", "O outro jogo tem o mesmo endereço (o mesmo jogo e perfil): abra um deles em outro perfil"));
  }
}

static uint64_t cur_align(NDS *n) { /* o VCOUNT 0 mais recente: a ligação começa nele (dslink.h, `align`); vale o contador de linhas que o jogo vê, então uma escrita em VCOUNT também vale */
  int64_t inicio = n->line_start - (int64_t)n->line * LINE_CYCLES;
  return n->now > inicio ? (uint64_t)(n->now - inicio) : 0;
}

/* o mesmo, para o que veio de outro computador: o instante já está no relógio daqui */
static void handle_net(NDS *n, int seat, const DsNetMsg *m, const uint8_t *data) {
  static DsLink here;                                                                /* base 0: m->t é o tempo local */
  const uint8_t *io = (const uint8_t *)n->wifi.io, *mac = n->lan.peer[seat].mac;
  if (m->type == DSLINK_IR_TX) {
    if (m->len == m->c && m->len && m->len <= IR_MAXLEN) { nds_ir_rx(n, n->now + (int64_t)m->len * IR_CICLOS_BYTE, data, m->len); dsnet_talk(&n->lan, seat, n->now); }
    return;
  }
  if (m->type == DSLINK_WIFI_MP && m->len >= LAN_MP_CAB + 28 && (io[0x02A] & 15) && !memcmp(data + LAN_MP_CAB + 10, io + 0x020, 6)) dsnet_talk(&n->lan, seat, n->now);   /* o ciclo do meu pai */
  if (m->type == DSLINK_WIFI_REP && m->len >= 28 && !memcmp(data + 4, io + 0x018, 6)) dsnet_talk(&n->lan, seat, n->now);                                  /* a resposta de um filho meu */
  handle_msg(n, &here, seat, true, (uint32_t)(mac[3] << 16 | mac[4] << 8 | mac[5]), &(DsLinkMsg){.type = (uint8_t)m->type, .t = (uint64_t)m->t, .a = m->a, .b = m->b, .c = m->c, .len = m->len}, data);
}

enum { LAN_CABE = WIFI_RXQ - 16 };   /* uma mensagem pode pôr mais de um quadro na fila do chip */

static void lan_pump(NDS *n) {
  static uint8_t data[DSNET_DATA];
  DsNetMsg m;
  int seat;
  while (n->wifi.mac.rxq_n < LAN_CABE && dsnet_pop(&n->lan, &seat, &m, data)) handle_net(n, seat, &m, data);   /* o resto espera na da rede */
}

static void lan_poll(NDS *n, bool full) {
  dsnet_poll(&n->lan, n->now, full);
  lan_pump(n);
}

bool nds_lan_idle(NDS *n) {
  if (!n->lan.on || !n->wlan.falou || dsnet_us() - n->wlan.falou > 1000000) return false;
  lan_pump(n);
  return true;
}

/* o resumo que a casca lê, como no grupo de janelas */
static void lan_mirror(NDS *n) {
  DsLink *m = &n->link;
  n->lan.lang = m->lang;
  m->enabled = n->lan.air != NULL;
  bool paused;
  int c = dsnet_status(&n->lan, m->peer_name, sizeof m->peer_name, &paused);
  m->state = c ? DSLINK_CONNECTED : m->enabled ? DSLINK_LISTENING : DSLINK_OFF;
  m->peer_paused = paused;
  if (n->lan.notice_new) { snprintf(m->notice, sizeof m->notice, "%.95s", n->lan.notice); m->notice_new = true; n->lan.notice_new = false; }
}

static void pump(NDS *n) {
  static uint8_t data[DSLINK_MAX_PAYLOAD];
  DsLinkMsg m;
  if (n->grp_on) {
    int seat;
    bool up;
    while (dsgroup_pop(&n->grp, (uint64_t)n->now, cur_align(n), &seat, &up, &m, data)) handle_msg(n, &n->grp.peer[seat], seat, up, n->grp.mac24[seat], &m, data);
    return;
  }
  DsLink *l = &n->link;
  while (dslink_pop(l, &m, data)) handle_msg(n, l, -1, true, 0, &m, data);
}

/* Até onde o ar é conhecido (a decisão de transmitir do chip, wifi_mac.c): o menor tempo local publicado pelas outras janelas do grupo (ou pelo par). O tempo de uma janela só passa de t depois que
 * os quadros dela com t0 <= t foram lidos (o contador de eventos da página compartilhada, dslink.c), então todo quadro com t0 <= esse tempo já está na fila do chip. poll = pode ler o link agora
 * (fora da execução da CPU). Uma janela que ainda está entrando no grupo não conta (não transmite para o grupo antes de entrar). */
static int64_t ar_ate(NDS *n) {
  int64_t m = INT64_MAX;
  if (n->grp_on) {
    for (int j = 0; j < DSGROUP_SEATS; j++) {
      const DsLink *l = &n->grp.peer[j];
      if (j == n->grp.seat || n->grp.st[j] != GS_UP || !dslink_connected(l)) continue;
      int64_t x = (int64_t)(l->base + l->peer_t);
      if (x < m) m = x;
    }
  } else if (dslink_connected(&n->link)) m = (int64_t)(n->link.base + n->link.peer_t);
  return m;
}

/* o grupo está formado e parado nas ligações (todas as conectadas em GS_UP e ninguém entrando)? Só então a janela espera as outras para decidir: com alguém entrando, uma ligação segura a outra
 * no presente (GS_WAIT) ou o grupo para enquanto quem entra se alinha (GS_ALIGN), e esperar aí podia fechar um ciclo de esperas. Com o grupo estável a mais atrasada sempre avança: sem impasse. */
static bool grupo_estavel(const NDS *n) {
  if (!n->grp_on) return true;
  if (n->grp.join_seat >= 0) return false;
  for (int j = 0; j < DSGROUP_SEATS; j++)
    if (j != n->grp.seat && dslink_connected(&n->grp.peer[j]) && n->grp.st[j] != GS_UP) return false;
  return true;
}

static bool ar_known(void *ctx, int64_t t, bool poll) {
  NDS *n = ctx;
  if (n->lan.on) return true;                                                        /* pela rede não há como saber o que está no ar dos outros agora: cada um transmite quando quer, e quem ouve põe em ordem */
  if (!n->link.enabled || !grupo_estavel(n) || ar_ate(n) >= t) return true;
  if (!poll) return false;
  nds_link_poll(n);
  return !grupo_estavel(n) || ar_ate(n) >= t;
}

void nds_link_init(NDS *n, const char *gen, const char *game_name, uint64_t window, const char *sock, bool enable) {
  wifi_air_set(n, ar_tx, n);
  wifi_air_set_known(n, ar_known);
  nds_ir_set(n, ar_ir_tx, n);
  n->grp_on = false;
  dslink_init(&n->link, gen, game_name, n->profile > 0 ? n->profile : 1, window);
  if (sock && *sock) dslink_set_path(&n->link, sock);
  n->link_waiting = false;
  n->link_mac_sent = false;
  dslink_enable(&n->link, enable);
}

/* O modo grupo (até 4 janelas, dsgroup.h): n->link vira só o ESPELHO que a casca lê (estado, nomes, pausa, avisos); as ligações de verdade estão em n->grp. */
void nds_group_init(NDS *n, const char *gen, const char *game_name, uint64_t window, const char *sock, bool enable) {
  wifi_air_set(n, ar_tx, n);
  wifi_air_set_known(n, ar_known);
  nds_ir_set(n, ar_ir_tx, n);
  int profile = n->profile > 0 ? n->profile : 1;
  dslink_init(&n->link, gen, game_name, profile, window);
  n->grp_on = true;
  n->link_waiting = false;
  n->link_mac_sent = false;
  if (dsnet_wanted()) {
    uint32_t h = dsnet_machine();
    uint8_t mac[6];
    set_mac(n, 4, (uint8_t)(0x80 | (h & 0x7F)));                                       /* 00:09:BF:<jogo>:<computador>:<perfil>: na rede, o mesmo jogo no mesmo perfil é o caso comum */
    if (profile < 16) set_mac(n, 5, (uint8_t)(profile | (h >> 7 & 15) << 4));
    own_mac(n, mac);
    wifi_lan_set(n, true);
    dsnet_init(&n->lan, gen, sock, game_name, profile, mac);
    nds_link_enable(n, enable);
    return;
  }
  dsgroup_init(&n->grp, gen, game_name, profile, window, (uint64_t)FRAME_CYCLES, sock);
  nds_link_enable(n, enable);
}

void nds_dl_start(NDS *n) {
  set_mac(n, 4, 0x01); /* o receptor do Poké Transfer tem endereço próprio (00:09:BF:<jogo>:01:<perfil>): o distribuidor, de outro jogo, pode estar no mesmo perfil (00:09:BF:<jogo>:00:<perfil>) e dois aparelhos com o mesmo endereço se recusam */
  uint8_t mac[6];
  own_mac(n, mac);
  const uint8_t *u = n->fw + 0x3FE00;                  /* as configurações do usuário (cópia 0): cor favorita em 2, apelido (UCS-2) em 6, tamanho em 0x1A */
  dlplay_init(&n->dl, mac, u + 6, u[0x1A], u[2], ar_tx, n);
  n->dl_on = true;
  n->c9.halted = n->c7.halted = true;                 /* nenhum jogo roda: o tempo anda pelos eventos do vídeo e o ar é só do cliente */
}

void nds_link_close(NDS *n) {
  if (n->lan.on) {
    const WifiLan *w = &n->wlan;
    if (n->lan.got) fprintf(stderr, "rede: %u mensagens mandadas, %u recebidas, %u perdidas; ciclos %u, respostas que faltaram %u, quadros adiados %u, respostas perdidas %u; volta em %.1f ciclos (até %u); parado %u ms\n",
                            n->lan.sent, n->lan.got, n->lan.lost, w->ciclos, w->vazias, w->adiados, w->estouros, w->volta_n ? (double)w->volta_soma / w->volta_n : 0, w->volta_max, n->lan.frozen_ms);
    nds_link_enable(n, false);
    return;
  }
  if (n->grp_on) {
    dsgroup_close(&n->grp, NULL);
    n->link.enabled = false;
    n->link.state = DSLINK_OFF;
    return;
  }
  if (n->link.enabled || n->link.state != DSLINK_OFF) dslink_enable(&n->link, false);
}

void nds_link_enable(NDS *n, bool on) {
  if (n->lan.on) { dsnet_enable(&n->lan, on); lan_mirror(n); return; }
  if (!n->grp_on) { dslink_enable(&n->link, on); return; }
  dsgroup_enable(&n->grp, on);
  n->link.enabled = on;
  if (!on) n->link.state = DSLINK_OFF;
}

void nds_link_set_paused(NDS *n, bool paused) {
  if (n->lan.on) { dsnet_pause(&n->lan, paused); return; }
  if (!n->grp_on) { if (n->link.enabled) dslink_set_paused(&n->link, paused, (uint64_t)n->now); return; }
  if (n->grp.enabled) dsgroup_set_paused(&n->grp, paused, (uint64_t)n->now);
}

bool nds_link_up(const NDS *n) { return n->lan.on ? dsnet_count(&n->lan) > 0 : n->grp_on ? dsgroup_nup(&n->grp) > 0 : dslink_connected(&n->link); }

static void poll_aligned(NDS *n) {
  n->link.align = cur_align(n);
  dslink_poll(&n->link, (uint64_t)n->now);
}

static void grp_poll(NDS *n) {
  n->grp.lang = n->link.lang;
  dsgroup_poll(&n->grp, (uint64_t)n->now, cur_align(n));
  dsgroup_mirror(&n->grp, &n->link);
}

static void grp_macs(NDS *n) { /* o MAC, uma vez por ligação, logo depois de conectar */
  uint8_t mac[6];
  own_mac(n, mac);
  for (int j = 0; j < DSGROUP_SEATS; j++) {
    if (j == n->grp.seat || n->grp.mac_sent[j] || !dslink_connected(&n->grp.peer[j])) continue;
    dslink_send(&n->grp.peer[j], DSLINK_WIFI_MAC, 0, (uint32_t)(mac[0] | mac[1] << 8 | mac[2] << 16 | (uint32_t)mac[3] << 24), (uint32_t)(mac[4] | mac[5] << 8), 0);
    n->grp.mac_sent[j] = true;
  }
}

void nds_link_poll(NDS *n) {
  if (n->lan.on) { lan_poll(n, true); lan_mirror(n); return; }
  if (n->grp_on) {
    grp_poll(n);
    if (dsgroup_any(&n->grp)) { pump(n); dsgroup_mirror(&n->grp, &n->link); }
    return;
  }
  DsLink *l = &n->link;
  poll_aligned(n);
  if (dslink_connected(l)) pump(n);
}

static int64_t grp_limit(NDS *n, int64_t target) {
  DsGroup *g = &n->grp;
  uint64_t now = (uint64_t)n->now;
  if (!dsgroup_any(g)) {                                            /* sem ninguém (ainda ou já): anda sozinho e vai tentando, no máximo uma vez por quadro */
    if ((now >> 20) != n->link_poll_tick) { n->link_poll_tick = now >> 20; nds_link_poll(n); }
    if (!dsgroup_any(g)) return target;
  }
  grp_macs(n);
  dsgroup_publish(g, now, false);
  if ((uint64_t)target > dsgroup_limit(g, now)) {                   /* o alvo passaria do menor limite que se conhece: só agora vale ler os sockets */
    grp_poll(n);
    if (!dsgroup_any(g)) return target;
    pump(n);
    dsgroup_mirror(g, &n->link);
  }
  if (!dsgroup_any(g)) return target;
  if ((uint64_t)target > dsgroup_limit(g, now)) {                   /* só roda fatias inteiras (como no par): espera o vizinho mais atrasado */
    dsgroup_publish(g, now, true);
    n->link_waiting = true;
    return n->now;
  }
  return target;
}

int64_t nds_link_limit(NDS *n, int64_t target) {
  if (n->lan.on) {
    if ((uint64_t)n->now >> 15 != n->link_poll_tick) { n->link_poll_tick = (uint64_t)n->now >> 15; lan_poll(n, false); n->link_waiting = dsnet_hold(&n->lan, n->now, n->wifi.mac.rxq_n >= LAN_CABE); }   /* a cada meio milésimo do jogo */
    if (wifi_lan_dorme(n)) n->link_waiting = true;
    return n->link_waiting ? n->now : target;
  }
  if (n->grp_on) return grp_limit(n, target);
  DsLink *l = &n->link;
  uint64_t now = (uint64_t)n->now;
  if (!dslink_connected(l)) {                                       /* sem par (ainda ou já): anda sozinho e vai tentando conectar, no máximo uma vez por quadro */
    n->link_mac_sent = false;
    if ((now >> 20) != n->link_poll_tick) { n->link_poll_tick = now >> 20; nds_link_poll(n); }
    if (!dslink_connected(l)) return target;
  }
  if (!n->link_mac_sent) {                                          /* o MAC, uma vez, logo depois da conexão */
    uint8_t mac[6];
    own_mac(n, mac);
    dslink_send(l, DSLINK_WIFI_MAC, 0, (uint32_t)(mac[0] | mac[1] << 8 | mac[2] << 16 | (uint32_t)mac[3] << 24), (uint32_t)(mac[4] | mac[5] << 8), 0);
    n->link_mac_sent = true;
  }
  dslink_publish(l, now, false);
  if ((uint64_t)target > dslink_limit(l)) {                         /* o alvo passaria do limite que se conhece: só agora vale ler o socket */
    poll_aligned(n);
    if (!dslink_connected(l)) return target;                        /* o par saiu */
    pump(n);
  }
  /* Só roda fatias inteiras: se o alvo passa do que o par permite, espera (não encurta a fatia). Encurtar mudaria os cortes do intercalamento entre o ARM9 e o ARM7 conforme o tempo do
   * par, e duas rodadas iguais deixariam de dar o mesmo resultado. A fatia (128 ciclos) é bem menor que W, então não há impasse: os dois se alternam. */
  if ((uint64_t)target > dslink_limit(l)) {
    dslink_publish(l, now, true);                                   /* avisa o tempo na hora e pede ao laço que espere */
    n->link_waiting = true;
    return n->now;
  }
  return target;
}

void nds_link_wait(NDS *n) {
  uint64_t now = (uint64_t)n->now;
  if (n->lan.on) { dsnet_sleep(&n->lan); lan_poll(n, false); lan_mirror(n); n->link_poll_tick = ~0ull; return; }
  if (n->grp_on) {
    dsgroup_publish(&n->grp, now, true);
    dsgroup_wait(&n->grp, 2);
    nds_link_poll(n);
    return;
  }
  DsLink *l = &n->link;
  dslink_publish(l, now, true);
  dslink_wait(l, 2);
  poll_aligned(n);
  if (dslink_connected(l)) pump(n);
}

static void nap_1ms(void) {
#ifdef _WIN32
  Sleep(1);
#else
  struct timespec ts = {0, 1000000};
  nanosleep(&ts, NULL);
#endif
}

bool nds_link_wait_peers(NDS *n, int count, unsigned max_ms) {
  if (n->lan.on) {
    int64_t t0 = ticks_ms();
    while (dsnet_count(&n->lan) < count && ticks_ms() - t0 < (int64_t)max_ms) { dsnet_sleep(&n->lan); lan_poll(n, true); }
    lan_mirror(n);
    return dsnet_count(&n->lan) >= count;
  }
  if (n->grp_on) {
    for (int64_t t0 = ticks_ms(); ticks_ms() - t0 < (int64_t)max_ms;) {
      nds_link_poll(n);
      if (dsgroup_nup(&n->grp) >= count) return true;
      if (dsgroup_any(&n->grp)) dsgroup_wait(&n->grp, 1); else nap_1ms();
    }
    return dsgroup_nup(&n->grp) >= count;
  }
  DsLink *l = &n->link;
  for (int64_t t0 = ticks_ms(); ticks_ms() - t0 < (int64_t)max_ms;) {
    poll_aligned(n);
    if (dslink_connected(l)) return true;
    dslink_wait(l, 1);
  }
  return dslink_connected(l);
}

bool nds_link_wait_peer(NDS *n, unsigned max_ms) { return nds_link_wait_peers(n, 1, max_ms); }
