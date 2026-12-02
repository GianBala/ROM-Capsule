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

/* o chip transmitiu um quadro (evento de saída): vai ao par, com o instante em tempo do link */
static void ar_tx(void *ctx, const WifiAirFrame *f) {
  NDS *n = ctx;
  DsLink *l = &n->link;
  if (!dslink_connected(l) || f->len == 0) return;
  AIR_LOG("TX", f->t0 - (int64_t)l->base, f);
  int64_t t = f->t0 - (int64_t)l->base;
  if (t < 0) t = 0;
  uint32_t a = (uint32_t)f->channel | (uint32_t)f->rate << 8 | (uint32_t)f->kind << 16 | (uint32_t)f->preamble_us << 24;
  dslink_send_payload(l, DSLINK_WIFI_TX, (uint64_t)t, a, f->dur_us, f->len, f->data, f->len);
}

static void own_mac(const NDS *n, uint8_t mac[6]) { memcpy(mac, n->fw + 0x36, 6); }

/* o jogo terminou de escrever um quadro no dispositivo de infravermelho: vai ao par, com o instante em tempo do link */
static void ar_ir_tx(void *ctx, const uint8_t *d, unsigned n_bytes, int64_t t0) {
  NDS *n = ctx;
  DsLink *l = &n->link;
  if (!dslink_connected(l) || n_bytes == 0 || n_bytes > IR_MAXLEN) return;
  int64_t t = t0 - (int64_t)l->base;
  if (t < 0) t = 0;
  dslink_send_payload(l, DSLINK_IR_TX, (uint64_t)t, 0, 0, n_bytes, d, n_bytes);
}

/* entrega ao chip o que o par mandou; ignora (sem derrubar a conexão) mensagem do aparelho que não faz sentido */
static void pump(NDS *n) {
  DsLink *l = &n->link;
  static uint8_t data[DSLINK_MAX_PAYLOAD];
  static WifiAirFrame f;
  DsLinkMsg m;
  while (dslink_pop(l, &m, data)) {
    if (m.type == DSLINK_WIFI_TX) {
      unsigned ch = m.a & 0xFF, rate = (m.a >> 8) & 0xFF, kind = (m.a >> 16) & 0xFF, pre = (m.a >> 24) & 0xFF;
      if (m.len != m.c || m.len == 0 || m.len > WIFI_AIR_MAXLEN || ch < 1 || ch > 14 || (rate != 1 && rate != 2) || kind > AIR_ACK || (pre != 96 && pre != 192)) continue;
      if (m.b != pre + m.len * (rate == 2 ? 4u : 8u)) continue;                     /* a duração tem de bater com o preâmbulo, a taxa e o comprimento */
      f.t0 = (int64_t)(m.t + l->base);
      f.channel = (uint8_t)ch; f.rate = (uint8_t)rate; f.kind = (uint8_t)kind; f.preamble_us = (uint16_t)pre; f.dur_us = m.b; f.len = (uint16_t)m.len;
      memcpy(f.data, data, m.len);
      AIR_LOG("RX", (int64_t)m.t, &f);
      if (n->dl_on) dlplay_rx(&n->dl, &f); else wifi_air_rx(n, &f);
    } else if (m.type == DSLINK_IR_TX) {
      if (m.len != m.c || m.len == 0 || m.len > IR_MAXLEN) continue;                  /* quadro sem sentido: ignorado, sem derrubar a conexão */
      uint64_t dur = (uint64_t)m.len * IR_CICLOS_BYTE;                                   /* o tempo no ar */
      if (dur < 2 * l->window) dur = 2 * l->window;                                      /* nunca menos que 2W: quem recebe ainda não passou do instante da chegada */
      nds_ir_rx(n, (int64_t)(m.t + l->base + dur), data, m.len);
    } else if (m.type == DSLINK_WIFI_MAC) {
      uint8_t mac[6], me[6];
      for (int i = 0; i < 4; i++) mac[i] = (uint8_t)(m.a >> (8 * i));
      mac[4] = (uint8_t)m.b; mac[5] = (uint8_t)(m.b >> 8);
      own_mac(n, me);
      if (!memcmp(mac, me, 6)) dslink_close(l, TR(l->lang, "The other game has the same address (the same profile): use different profiles", "O outro jogo tem o mesmo endereço (o mesmo perfil): use perfis diferentes"));
    }
  }
}

void nds_link_init(NDS *n, const char *gen, const char *game_name, uint64_t window, const char *sock, bool enable) {
  wifi_air_set(n, ar_tx, n);
  nds_ir_set(n, ar_ir_tx, n);
  dslink_init(&n->link, gen, game_name, n->profile > 0 ? n->profile : 1, window);
  if (sock && *sock) dslink_set_path(&n->link, sock);
  n->link_waiting = false;
  n->link_mac_sent = false;
  dslink_enable(&n->link, enable);
}

void nds_dl_start(NDS *n) {
  n->fw[0x3A] = 0x01; /* o receptor do Poké Transfer tem endereço próprio (00:09:BF:00:01:<perfil>): o distribuidor, de outro jogo, pode estar no mesmo perfil (00:09:BF:00:00:<perfil>) e dois aparelhos com o mesmo endereço se recusam */
  { uint16_t crc = nds_crc16(n->fw + 0x2C, 0x138, 0); n->fw[0x2A] = (uint8_t)crc; n->fw[0x2B] = (uint8_t)(crc >> 8); } /* o MAC está no bloco de Wi-Fi do firmware, cujo CRC16 a biblioteca WL do ARM7 confere: com ele errado o jogo mostra "erro de comunicação" */
  uint8_t mac[6];
  own_mac(n, mac);
  const uint8_t *u = n->fw + 0x3FE00;                  /* as configurações do usuário (cópia 0): cor favorita em 2, apelido (UCS-2) em 6, tamanho em 0x1A */
  dlplay_init(&n->dl, mac, u + 6, u[0x1A], u[2], ar_tx, n);
  n->dl_on = true;
  n->c9.halted = n->c7.halted = true;                 /* nenhum jogo roda: o tempo anda pelos eventos do vídeo e o ar é só do cliente */
}

void nds_link_close(NDS *n) {
  if (n->link.enabled || n->link.state != DSLINK_OFF) dslink_enable(&n->link, false);
}

/* O VCOUNT 0 mais recente: a ligação começa nele (dslink.h, `align`). Vale o contador de linhas que o jogo vê, então uma escrita em VCOUNT também vale. */
static void poll_aligned(NDS *n) {
  int64_t inicio = n->line_start - (int64_t)n->line * LINE_CYCLES;
  n->link.align = n->now > inicio ? (uint64_t)(n->now - inicio) : 0;
  dslink_poll(&n->link, (uint64_t)n->now);
}

void nds_link_poll(NDS *n) {
  DsLink *l = &n->link;
  poll_aligned(n);
  if (dslink_connected(l)) pump(n);
}

int64_t nds_link_limit(NDS *n, int64_t target) {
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
  DsLink *l = &n->link;
  uint64_t now = (uint64_t)n->now;
  dslink_publish(l, now, true);
  dslink_wait(l, 2);
  poll_aligned(n);
  if (dslink_connected(l)) pump(n);
}

bool nds_link_wait_peer(NDS *n, unsigned max_ms) {
  DsLink *l = &n->link;
  for (int64_t t0 = ticks_ms(); ticks_ms() - t0 < (int64_t)max_ms;) {
    poll_aligned(n);
    if (dslink_connected(l)) return true;
    dslink_wait(l, 1);
  }
  return dslink_connected(l);
}
