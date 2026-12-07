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

/* um quadro do chip vai a uma ligação, com o instante em tempo do link (a base é a da ligação; no grupo é a mesma em todas) */
static void tx_one(DsLink *l, const WifiAirFrame *f) {
  AIR_LOG("TX", f->t0 - (int64_t)l->base, f);
  int64_t t = f->t0 - (int64_t)l->base;
  if (t < 0) t = 0;
  uint32_t a = (uint32_t)f->channel | (uint32_t)f->rate << 8 | (uint32_t)f->kind << 16 | (uint32_t)f->preamble_us << 24;
  dslink_send_payload(l, DSLINK_WIFI_TX, (uint64_t)t, a, f->dur_us, f->len, f->data, f->len);
}

/* o chip transmitiu um quadro (evento de saída): vai ao par, ou a todos os que já entraram no grupo (o ar é só difusão: cada receptor decide se ouve) */
static void ar_tx(void *ctx, const WifiAirFrame *f) {
  NDS *n = ctx;
  if (f->len == 0) return;
  if (n->grp_on) {
    for (int j = 0; j < DSGROUP_SEATS; j++) if (j != n->grp.seat && n->grp.st[j] == GS_UP) tx_one(&n->grp.peer[j], f);
    return;
  }
  if (!dslink_connected(&n->link)) return;
  tx_one(&n->link, f);
}

static void own_mac(const NDS *n, uint8_t mac[6]) { memcpy(mac, n->fw + 0x36, 6); }

static void ir_one(DsLink *l, const uint8_t *d, unsigned n_bytes, int64_t t0) {
  int64_t t = t0 - (int64_t)l->base;
  if (t < 0) t = 0;
  dslink_send_payload(l, DSLINK_IR_TX, (uint64_t)t, 0, 0, n_bytes, d, n_bytes);
}

/* o jogo terminou de escrever um quadro no dispositivo de infravermelho: vai ao par (no grupo, a todos: quem não está com o infravermelho ligado não o ouve), com o instante em tempo do link */
static void ar_ir_tx(void *ctx, const uint8_t *d, unsigned n_bytes, int64_t t0) {
  NDS *n = ctx;
  if (n_bytes == 0 || n_bytes > IR_MAXLEN) return;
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
    AIR_LOG("RX", (int64_t)m.t, &f);
    if (n->dl_on) dlplay_rx(&n->dl, &f); else wifi_air_rx(n, &f);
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
  dsgroup_init(&n->grp, gen, game_name, profile, window, (uint64_t)FRAME_CYCLES, sock);
  n->link_waiting = false;
  n->link_mac_sent = false;
  nds_link_enable(n, enable);
}

void nds_dl_start(NDS *n) {
  n->fw[0x3A] = 0x01; /* o receptor do Poké Transfer tem endereço próprio (00:09:BF:<jogo>:01:<perfil>): o distribuidor, de outro jogo, pode estar no mesmo perfil (00:09:BF:<jogo>:00:<perfil>) e dois aparelhos com o mesmo endereço se recusam */
  { uint16_t crc = nds_crc16(n->fw + 0x2C, 0x138, 0); n->fw[0x2A] = (uint8_t)crc; n->fw[0x2B] = (uint8_t)(crc >> 8); } /* o MAC está no bloco de Wi-Fi do firmware, cujo CRC16 a biblioteca WL do ARM7 confere: com ele errado o jogo mostra "erro de comunicação" */
  uint8_t mac[6];
  own_mac(n, mac);
  const uint8_t *u = n->fw + 0x3FE00;                  /* as configurações do usuário (cópia 0): cor favorita em 2, apelido (UCS-2) em 6, tamanho em 0x1A */
  dlplay_init(&n->dl, mac, u + 6, u[0x1A], u[2], ar_tx, n);
  n->dl_on = true;
  n->c9.halted = n->c7.halted = true;                 /* nenhum jogo roda: o tempo anda pelos eventos do vídeo e o ar é só do cliente */
}

void nds_link_close(NDS *n) {
  if (n->grp_on) {
    dsgroup_close(&n->grp, NULL);
    n->link.enabled = false;
    n->link.state = DSLINK_OFF;
    return;
  }
  if (n->link.enabled || n->link.state != DSLINK_OFF) dslink_enable(&n->link, false);
}

void nds_link_enable(NDS *n, bool on) {
  if (!n->grp_on) { dslink_enable(&n->link, on); return; }
  dsgroup_enable(&n->grp, on);
  n->link.enabled = on;
  if (!on) n->link.state = DSLINK_OFF;
}

void nds_link_set_paused(NDS *n, bool paused) {
  if (!n->grp_on) { if (n->link.enabled) dslink_set_paused(&n->link, paused, (uint64_t)n->now); return; }
  if (n->grp.enabled) dsgroup_set_paused(&n->grp, paused, (uint64_t)n->now);
}

bool nds_link_up(const NDS *n) { return n->grp_on ? dsgroup_nup(&n->grp) > 0 : dslink_connected(&n->link); }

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
