#include <stdlib.h>
#include <string.h>

#include "nds.h"

/* MAC do Wi-Fi do DS (F1 do plano da conexão do DS): a transmissão (ficha 3.d), a recepção (3.e), o ciclo multijogador (3.f) e o beacon (3.g). Escrito a partir da ficha
 * docs/analise-referencias-2026-10-18/ds-wifi/ficha-chip-wifi.md e do GBATEK ("DS Wifi ..."); nada de emulador foi aberto ou copiado.
 *
 * Um quadro de LOCn, do CMD, do beacon ou da resposta tem na RAM do chip, no endereço (em meias-palavras) da posição, o TXHDR de 12 bytes e logo depois o quadro IEEE (cabeçalho, corpo e FCS).
 * Cada transmissão tem três fases: F1 começa o preâmbulo (é o instante do quadro no ar, o evento de saída); F2, no fim do preâmbulo, dá a IRQ07 e põe o número de sequência; F3, no fim, grava o
 * resultado e libera o transceptor (ou, no CMD, abre a janela das respostas). O ACK do CMD e a resposta vazia são gerados pelo chip (em `synth`). */

enum {
  W_TXSTATCNT = 0x008, W_AID_LOW = 0x028, W_RXCNT = 0x030, W_WEP_CNT = 0x032, W_MACADDR_0 = 0x018, W_BSSID_0 = 0x020, W_RXBUF_BEGIN = 0x050, W_RXBUF_END = 0x052, W_RXBUF_WRCSR = 0x054, W_RXBUF_READCSR = 0x05A,
  W_TXBUF_BEACON = 0x080, W_TXBUF_CMD = 0x090, W_TXBUF_REPLY1 = 0x094, W_TXBUF_REPLY2 = 0x098, W_CMD_REPLYTIME = 0x0C4,
  W_RXFILTER = 0x0D0, W_RX_LEN_CROP = 0x0DA, W_RXFILTER2 = 0x0E0, W_RXTX_ADDR = 0x268, W_CMD_STAT = 0x1D0,
  W_TXBUF_LOC1 = 0x0A0, W_TXBUF_LOC2 = 0x0A4, W_TXBUF_LOC3 = 0x0A8, W_TXREQ_READ = 0x0B0, W_TXBUSY = 0x0B6, W_TXSTAT = 0x0B8, W_PREAMBLE = 0x0BC,
  W_TX_HDR_CNT = 0x194, W_RF_PINS = 0x19C, W_RF_STATUS = 0x214, W_TX_SEQNO = 0x210,
};
#define REG(o) w->io[(o) >> 1]
#define SYNTH 0xFFFFFFFFu

static const uint16_t LOC_REG[3] = {W_TXBUF_LOC1, W_TXBUF_LOC2, W_TXBUF_LOC3};
static const uint16_t LOC_BIT[3] = {1, 4, 8};   /* o bit da posição em W_TXREQ_READ e em W_TXBUSY: LOC1 b0, LOC2 b2, LOC3 b3 (o CMD é o b1 e o beacon o b4 do W_TXBUSY) */

static int64_t us2cyc(uint64_t us) { return (int64_t)((us * (uint64_t)ARM9_HZ + 999999u) / 1000000u); }

static uint8_t rb(const Wifi *w, uint32_t off) {
  uint16_t h = w->ram[(off >> 1) & 0xFFF];
  return (uint8_t)((off & 1) ? h >> 8 : h);
}
static void wb(Wifi *w, uint32_t off, uint8_t v) {
  uint16_t *h = &w->ram[(off >> 1) & 0xFFF];
  *h = (off & 1) ? (uint16_t)((*h & 0x00FF) | (uint16_t)v << 8) : (uint16_t)((*h & 0xFF00) | v);
}
static unsigned popcnt(unsigned v) { unsigned c = 0; for (; v; v &= v - 1) c++; return c; }

/* o canal em que o chip está: o que a WM programou no rádio (wifi_channel, ficha 3.h); 0 = desconhecido */
static uint8_t channel_of(const NDS *n) { return wifi_channel(n); }

void wifi_air_set(NDS *n, WifiAirTx tx, void *ctx) {
  n->wifi.mac.air_tx = tx;
  n->wifi.mac.air_ctx = ctx;
}

static bool loc_pending(const Wifi *w, int i) { return (REG(LOC_REG[i]) & 0x8000) && (REG(W_TXREQ_READ) & LOC_BIT[i]); }
static bool cmd_pending(const Wifi *w) { return (REG(W_TXBUF_CMD) & 0x8000) && (REG(W_TXREQ_READ) & 2) && !w->mac.cmd_wait && !w->mac.mp_parent; }

/* W_TXBUSY: a posição está pedida ou em transmissão ("ocupado ou ainda não começou"): LOC1 b0, CMD b1, LOC2 b2, LOC3 b3, beacon b4 */
static void busy_update(Wifi *w) {
  const WifiMac *m = &w->mac;
  uint16_t b = 0;
  for (int i = 0; i < 3; i++) if (loc_pending(w, i) || (m->tx_phase && m->tx_kind == TXK_LOC && m->tx_loc == i)) b |= LOC_BIT[i];
  if ((REG(W_TXBUF_CMD) & 0x8000) || m->mp_parent) b |= 0x02;
  if (m->beacon_pending || (m->tx_phase && m->tx_kind == TXK_BEACON)) b |= 0x10;
  REG(W_TXBUSY) = (uint16_t)((REG(W_TXBUSY) & ~0x001F) | b);
}

static void seq_next(Wifi *w) { w->mac.seqno = (uint16_t)((w->mac.seqno + 1) & 0x0FFF); REG(W_TX_SEQNO) = w->mac.seqno; }

/* começa a transmissão no instante t0 (F1): hdr = o TXHDR na RAM do chip, ou SYNTH se o quadro é o de m->synth; seq = o chip põe o seu número de sequência no quadro */
static void tx_go(NDS *n, int kind, int loc, int64_t t0, uint32_t hdr, bool two, unsigned len, bool seq) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  if (len > WIFI_AIR_MAXLEN) len = WIFI_AIR_MAXLEN;
  unsigned pre = (two && (REG(W_PREAMBLE) & 4)) ? 96 : 192, tb = two ? 4 : 8;     /* o curto só vale a 2 Mbit/s e com W_PREAMBLE.2 = 1 (ficha 3.h) */
  m->tx_phase = 1;
  m->tx_kind = kind;
  m->tx_loc = loc;
  m->tx_hdr = hdr;
  m->tx_ram = hdr != SYNTH;
  m->tx_len = (uint16_t)len;
  m->tx_t_data = t0 + us2cyc(pre);
  m->tx_t_end = t0 + us2cyc(pre + (uint64_t)len * tb);
  m->tx_seq = seq && len >= 24;
  m->tx_seq_val = (uint16_t)(m->seqno << 4);
  if (kind == TXK_BEACON) m->tx_stamp = wifi_us_get(n, m->tx_t_data);               /* o carimbo é o W_US_COUNT no fim do preâmbulo */
  wifi_tr_state(w, WS_E5);
  if (kind == TXK_ACK || kind == TXK_REPLY) REG(W_RF_STATUS) = 7;
  busy_update(w);
  uint8_t ch = channel_of(n);
  if (m->air_tx && ch && len) {                                                       /* o evento de saída: o quadro como sai no ar, sem o TXHDR */
    static WifiAirFrame f;
    static const uint8_t air_kind[] = {AIR_COMMON, AIR_BEACON, AIR_CMD, AIR_REPLY, AIR_ACK};
    f.t0 = t0; f.channel = ch; f.rate = two ? 2 : 1; f.kind = air_kind[kind]; f.preamble_us = (uint16_t)pre; f.dur_us = pre + (uint32_t)len * tb; f.len = (uint16_t)len;
    for (unsigned k = 0; k < len; k++) f.data[k] = m->tx_ram ? rb(w, hdr + 12 + k) : m->synth[k];
    if (m->tx_seq) { f.data[22] = (uint8_t)m->tx_seq_val; f.data[23] = (uint8_t)(m->tx_seq_val >> 8); }
    if (kind == TXK_BEACON && len >= 32) for (int k = 0; k < 8; k++) f.data[24 + k] = (uint8_t)(m->tx_stamp >> (8 * k));
    if (g_wifilog) wifi_log_air(n, 'T', t0, ch, f.rate, f.kind, f.data, len, -1);
    m->air_tx(m->air_ctx, &f);
  }
  wifi_resched(n, t0);
}

static void loc_start(NDS *n, int i, int64_t t0) {
  Wifi *w = &n->wifi;
  uint32_t hdr = (uint32_t)(REG(LOC_REG[i]) & 0x0FFF) * 2;
  bool two = rb(w, hdr + 8) == 0x14;                                                /* TXHDR[08h]: 14h = 2 Mbit/s; qualquer outro valor, 1 Mbit/s */
  unsigned len = (rb(w, hdr + 10) | rb(w, hdr + 11) << 8) & 0x3FFF;                /* TXHDR[0Ah]: cabeçalho + corpo + FCS */
  /* o chip põe o seu número de sequência no quadro, salvo com W_TX_HDR_CNT.2, TXHDR[04h] = 1 ou 2 ou o bit 13 da posição (usar o da RAM) */
  tx_go(n, TXK_LOC, i, t0, hdr, two, len, rb(w, hdr + 4) == 0 && !(REG(LOC_REG[i]) & 0x2000) && !(REG(W_TX_HDR_CNT) & 4));
}

void wifi_mac_beacon(NDS *n, int64_t t) {                                             /* a IRQ14 saiu em t */
  Wifi *w = &n->wifi;
  w->mac.beacon_pending = (REG(W_TXBUF_BEACON) & 0x8000) != 0;
  if (g_wifilog) wifi_logf(n, t, "IRQ14: beacon=%04X pend=%d E%d tx=%d rxcnt=%04X modo=%04X", REG(W_TXBUF_BEACON), w->mac.beacon_pending, w->tstate, w->mac.tx_phase, REG(W_RXCNT), REG(0x004));
  wifi_mac_kick(n, t);
}

static void beacon_start(NDS *n, int64_t t0) {
  Wifi *w = &n->wifi;
  uint32_t hdr = (uint32_t)(REG(W_TXBUF_BEACON) & 0x0FFF) * 2;
  bool two = rb(w, hdr + 8) == 0x14;
  unsigned len = (rb(w, hdr + 10) | rb(w, hdr + 11) << 8) & 0x3FFF;
  tx_go(n, TXK_BEACON, 0, t0, hdr, two, len, !(REG(W_TX_HDR_CNT) & 4));           /* o beacon usa sempre o número de sequência do chip (salvo W_TX_HDR_CNT.2) */
}

/* o ciclo do pai começa: confere se o CMD, a janela das respostas e o ACK cabem no que resta de W_CMD_COUNT; senão espera esgotar e falha (ficha 3.f, divergência V10) */
static void cmd_begin(NDS *n, int64_t t) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  uint32_t hdr = (uint32_t)(REG(W_TXBUF_CMD) & 0x0FFF) * 2;
  bool two = rb(w, hdr + 8) == 0x14;
  unsigned len = (rb(w, hdr + 10) | rb(w, hdr + 11) << 8) & 0x3FFF;
  unsigned pre = (two && (REG(W_PREAMBLE) & 4)) ? 96 : 192, tb = two ? 4 : 8;
  unsigned mask = (unsigned)(rb(w, hdr + 12 + 26) | rb(w, hdr + 12 + 27) << 8) & 0xFFFE;   /* bits dos filhos no corpo do CMD; o bit 0 é ignorado */
  unsigned T = REG(W_CMD_REPLYTIME);
  int64_t rem = (int64_t)wifi_cmd_count_at(n, t) * 10;
  int64_t need = (int64_t)pre + (int64_t)len * tb + 112 + (int64_t)(10 + T) * popcnt(mask) + 32 * tb + 100;
  m->mp_hdr = hdr;
  if (rem <= need) {
    m->cmd_wait = true; m->cmd_fail_on = true;
    m->cmd_fail_at = t + us2cyc(rem > 100 ? (uint64_t)(rem - 100) : 0);
    busy_update(w);
    wifi_resched(n, t);
    return;
  }
  m->mp_parent = true; m->mp_mask = (uint16_t)mask; m->mp_replied = 0; m->mp_T = (uint16_t)T; m->mp_two = two;
  tx_go(n, TXK_CMD, 0, t, hdr, two, len, rb(w, hdr + 4) == 0 && !(REG(W_TX_HDR_CNT) & 4));
  if (n->wlan.on) wifi_lan_respostas(n, mask, T, t, m->tx_t_end);
}

static void cmd_fail(NDS *n, int64_t t) {                                             /* o CMD não coube: TXHDR[00h] = 0005, W_TX_SEQNO + 1, IRQ12, nada no ar */
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  m->cmd_fail_on = false; m->cmd_wait = false;
  wb(w, m->mp_hdr + 0, 0x05); wb(w, m->mp_hdr + 1, 0x00);
  seq_next(w);
  REG(W_TXBUF_CMD) &= 0x7FFF;
  busy_update(w);
  wifi_raise(n, 1 << 12);
  wifi_mac_kick(n, t);
}

/* o ACK do CMD, gerado pelo chip do pai no fim da janela (ficha 3.f): 32 bytes, FC 0218, endereço 1 fixo, restante de W_CMD_COUNT e filhos que faltaram no corpo */
static void ack_begin(NDS *n, int64_t t) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  m->mp_ack_on = false;
  if (g_wifilog) wifi_logf(n, t, "ACK: T=%u mask=%04X respondeu=%04X recebendo=%d resta=%u", m->mp_T, m->mp_mask, m->mp_replied, m->rx_on, wifi_cmd_count_at(n, t));
  m->rx_on = false;                                                                  /* uma resposta atrasada ainda em curso se perde */
  uint8_t *s = m->synth;
  memset(s, 0, sizeof m->synth);
  s[0] = 0x18; s[1] = 0x02;                                                          /* FC = 0218: dados + CF-Ack, FromDS */
  static const uint8_t ack_addr[6] = {0x03, 0x09, 0xBF, 0x00, 0x00, 0x03};
  memcpy(s + 4, ack_addr, 6);
  for (int i = 0; i < 6; i++) { s[10 + i] = (uint8_t)(REG(W_BSSID_0 + (i & ~1)) >> (8 * (i & 1))); s[16 + i] = (uint8_t)(REG(W_MACADDR_0 + (i & ~1)) >> (8 * (i & 1))); }
  s[22] = (uint8_t)(m->seqno << 4); s[23] = (uint8_t)((m->seqno << 4) >> 8);         /* uma acima da do CMD */
  uint16_t resta = wifi_cmd_count_at(n, t), falta = (uint16_t)(m->mp_mask & ~m->mp_replied);
  s[24] = (uint8_t)resta; s[25] = (uint8_t)(resta >> 8); s[26] = (uint8_t)falta; s[27] = (uint8_t)(falta >> 8);
  tx_go(n, TXK_ACK, 0, t, SYNTH, m->mp_two, 32, false);
}

/* a resposta do filho, na sua vez (ficha 3.f, item 5): a preparada pelo programa (REPLY2) ou a vazia automática */
static void rep_begin(NDS *n, int64_t t) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  m->rep_on = false;
  if (w->tstate != WS_E6) return;                                                    /* algo mudou (desligou, por exemplo): a vez passou */
  n->wlan.respondi = true;
  if (!m->rep_empty) { tx_go(n, TXK_REPLY, 0, t, m->rep_hdr, true, m->rep_len, false); return; }
  uint8_t *s = m->synth;
  memset(s, 0, sizeof m->synth);
  s[0] = 0x58; s[1] = 0x01;                                                          /* FC = 0158: CF-Ack sem dados, ToDS */
  s[2] = 0xF0;                                                                       /* duração 00F0 */
  static const uint8_t rep_addr[6] = {0x03, 0x09, 0xBF, 0x00, 0x00, 0x10};
  for (int i = 0; i < 6; i++) { s[4 + i] = (uint8_t)(REG(W_BSSID_0 + (i & ~1)) >> (8 * (i & 1))); s[10 + i] = (uint8_t)(REG(W_MACADDR_0 + (i & ~1)) >> (8 * (i & 1))); }
  memcpy(s + 16, rep_addr, 6);
  s[22] = (uint8_t)(m->seqno << 4); s[23] = (uint8_t)((m->seqno << 4) >> 8);
  tx_go(n, TXK_REPLY, 0, t, SYNTH, true, 28, false);
}

/* Acesso ao meio dos quadros de LOC (aproximação nossa, 7/12/2026; a ficha, 3.d e 3.e, só tinha "uma transmissão pedida durante uma recepção espera o fim dela"). O rádio de verdade sente a
 * portadora poucos µs depois de outro quadro começar e respeita o NAV (o do CMD cobre as respostas e o ACK do ciclo MP: EAh..F0h + (T + 0Ah) x filhos µs, ficha 3.f). O nosso chip só "ouvia" no fim
 * do preâmbulo, então o pedido de autenticação de quem atendia uma chamada de Xtransceiver de 4 saía nos 96 µs do preâmbulo do CMD do pai, e o pai, transmitindo, o perdia ("Communication error").
 * Agora, para um quadro de LOC, o meio está ocupado: (a) por um quadro de outro aparelho no mesmo canal, de t0 + LAT (4 µs) até o fim dele; (b) por um quadro que o chip não ouviu, até o fim dele;
 * (c) pelo NAV. Ocupado, o quadro espera o fim, um DIFS (50 µs) e um recuo de 0 a 15 intervalos de 20 µs, sorteado por um gerador semeado pelo MAC. O beacon e o CMD continuam saindo na hora (adiar
 * o beacon atrasava a sincronia da arena do "Battles for four" da geração 5, que se apoia na hora dele). Sem ACK nem repetição (aproximação V5 da ficha).
 * Determinismo: com link, a decisão de um quadro de LOC pedido em t é sempre tomada no evento de t, depois da fatia, e só quando todos os quadros com t0 <= t - LAT já chegaram (air_known: o tempo
 * publicado de cada outra janela passou de t - LAT, e o tempo de uma janela só avança depois que os quadros dela foram lidos); se ainda não chegaram, o evento pede ao laço (sys.c) que espere as
 * outras janelas e é despachado na volta. Assim o resultado não depende de quando as mensagens chegam. Sem link (testes, janela sozinha), decide na hora. */
enum { CCA_LAT_US = 4 };
enum { PX_NADA, PX_BEACON, PX_CMD, PX_LOC };   /* o próximo a transmitir: a ordem é o beacon, LOC3, LOC2, CMD e LOC1 */

void wifi_air_set_known(NDS *n, WifiAirKnown fn) { n->wifi.mac.air_known = fn; }

static bool ar_conhecido(NDS *n, int64_t t, bool poll) {
  const WifiMac *m = &n->wifi.mac;
  return !m->air_known || m->air_known(m->air_ctx, t, poll);
}

static int64_t meio_ocupado_ate(NDS *n, int64_t agora) {                               /* até quando o meio está ocupado (<= agora: livre) */
  const WifiMac *m = &n->wifi.mac;
  int64_t ate = m->nav_until > m->ar_until ? m->nav_until : m->ar_until;
  uint8_t ch = channel_of(n);
  int64_t lat = us2cyc(CCA_LAT_US);
  for (int k = 0; k < m->rxq_n; k++)
    if (m->rxq[k].f.channel == ch && m->rxq[k].f.t0 <= agora - lat && m->rxq[k].tf > ate) ate = m->rxq[k].tf;
  return ate;
}

static unsigned recuo(Wifi *w) {                                                       /* 0 a 15 intervalos */
  WifiMac *m = &w->mac;
  if (!m->bo) m->bo = 0x9E3779B9u ^ (uint32_t)REG(W_MACADDR_0 + 2) << 16 ^ REG(W_MACADDR_0 + 4) ^ 1u;
  m->bo = m->bo * 1103515245u + 12345u;
  return (m->bo >> 16) & 15;
}

static int proxima(Wifi *w) {
  if (w->mac.beacon_pending) {
    if (REG(W_TXBUF_BEACON) & 0x8000) return PX_BEACON;
    w->mac.beacon_pending = false;                                                   /* o beacon foi desligado antes de sair */
    busy_update(w);
  }
  if (loc_pending(w, 2) || loc_pending(w, 1)) return PX_LOC;
  if (cmd_pending(w)) return PX_CMD;
  if (loc_pending(w, 0)) return PX_LOC;
  return PX_NADA;
}

static void decide(NDS *n, int64_t agora);

void wifi_mac_kick(NDS *n, int64_t agora) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  busy_update(w);
  if (m->tx_phase || w->tstate != WS_E3 || !(REG(W_RXCNT) & 0x8000)) return;
  int p = proxima(w);
  if (p == PX_LOC) {
    if (m->cca_on || m->dec_on) return;                                              /* já esperando o meio ou a decisão: o evento chama de novo */
    if (m->air_known) {                                                              /* com link: decide no evento de agora, depois da fatia e com o ar conhecido até agora - LAT */
      m->dec_on = true;
      m->dec_at = agora;
      wifi_resched(n, agora);
      return;
    }
  }
  decide(n, agora);
}

static void decide(NDS *n, int64_t agora) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  if (m->tx_phase || w->tstate != WS_E3 || !(REG(W_RXCNT) & 0x8000)) return;
  int p = proxima(w);
  if (p == PX_BEACON) { m->beacon_pending = false; beacon_start(n, agora); return; }   /* o beacon da IRQ14 tem a vez primeiro */
  if (p == PX_CMD) { cmd_begin(n, agora); return; }
  if (p != PX_LOC) return;
  int64_t ate = meio_ocupado_ate(n, agora);
  if (ate > agora) {                                                                   /* ocupado: tenta de novo no fim, mais um DIFS e o recuo */
    m->cca_on = true;
    m->cca_at = ate + us2cyc(50 + 20 * (uint64_t)recuo(w));
    if (g_wifilog) wifi_logf(n, agora, "meio ocupado até t=%lld: transmissão adiada para t=%lld", (long long)ate, (long long)m->cca_at);
    wifi_resched(n, agora);
    return;
  }
  for (int i = 2; i >= 1; i--) if (loc_pending(w, i)) { loc_start(n, i, agora); return; }   /* a ordem é LOC3, LOC2, CMD, LOC1 */
  loc_start(n, 0, agora);
}

static void tx_idle(NDS *n) {                                                         /* a transmissão acabou: volta a E3 (ou desliga, se pediram) */
  Wifi *w = &n->wifi;
  w->mac.tx_phase = 0;
  if (w->mac.off_pending) { w->mac.off_pending = false; wifi_tr_state(w, WS_E1); }
  else wifi_tr_state(w, WS_E3);
}

static void tx_f2(NDS *n) {                                                            /* F2: fim do preâmbulo */
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  m->tx_phase = 2;
  REG(W_RF_PINS) = 0x0046;                                                            /* dados */
  if (m->tx_kind == TXK_ACK || m->tx_kind == TXK_REPLY) REG(W_RF_STATUS) = 8;
  if (m->tx_ram) {
    if (m->tx_seq) {                                                                  /* o número de sequência vai também para a RAM, e o contador soma 1 */
      wb(w, m->tx_hdr + 12 + 22, (uint8_t)m->tx_seq_val);
      wb(w, m->tx_hdr + 12 + 23, (uint8_t)(m->tx_seq_val >> 8));
      seq_next(w);                                                                    /* só soma quando o chip usou o número */
    }
    if (m->tx_kind == TXK_BEACON && m->tx_len >= 32) for (int k = 0; k < 8; k++) wb(w, m->tx_hdr + 12 + 24 + k, (uint8_t)(m->tx_stamp >> (8 * k)));
  }
  wifi_raise(n, 1 << 7);                                                              /* IRQ07: começo dos dados */
}

static void tx_f3(NDS *n, int64_t quando) {                                           /* F3: fim do quadro */
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  uint16_t cnt = REG(W_TXSTATCNT);
  switch (m->tx_kind) {
  case TXK_LOC: {
    int i = m->tx_loc;
    wb(w, m->tx_hdr + 0, 0x01); wb(w, m->tx_hdr + 1, 0x00);                           /* TXHDR[00h] = 0001: enviado */
    wb(w, m->tx_hdr + 5, 0x00);
    REG(LOC_REG[i]) &= 0x7FFF;                                                        /* a posição foi atendida */
    REG(W_TXSTAT) = (uint16_t)(0x0001 | (i << 12) | ((REG(LOC_REG[i]) & 0x1000) ? 0x0700 : 0));
    tx_idle(n);
    busy_update(w);
    wifi_raise(n, 1 << 1);                                                            /* IRQ01: fim da transmissão de uma posição LOC (sempre) */
    break;
  }
  case TXK_BEACON:
    wb(w, m->tx_hdr + 0, 0x01); wb(w, m->tx_hdr + 1, 0x00);
    wb(w, m->tx_hdr + 5, 0x00);
    REG(W_TXSTAT) = 0x0301;                                                           /* o bit 15 da posição do beacon fica (ele se repete) */
    tx_idle(n);
    busy_update(w);
    if (cnt & 0x8000) wifi_raise(n, 1 << 1);
    break;
  case TXK_CMD: {
    unsigned N = popcnt(m->mp_mask);
    m->tx_phase = 0;
    REG(W_TXSTAT) = 0x0800;
    wifi_tr_state(w, WS_E6);                                                          /* W_RF_STATUS 5, W_RF_PINS 0084: o pai espera as respostas */
    m->mp_tc = quando;
    m->mp_ta = quando + us2cyc(16 + (uint64_t)(10 + m->mp_T) * N);                    /* o ACK começa quando a janela dos filhos acaba */
    m->mp_ack_on = true;
    busy_update(w);
    if (cnt & 0x4000) wifi_raise(n, 1 << 1);
    break;
  }
  case TXK_ACK: {
    unsigned falta = m->mp_mask & ~m->mp_replied;
    wb(w, m->mp_hdr + 0, falta ? 0x05 : 0x01); wb(w, m->mp_hdr + 1, 0x00);           /* TXHDR do CMD: 0001 se todos responderam, senão 0005 */
    wb(w, m->mp_hdr + 2, (uint8_t)falta); wb(w, m->mp_hdr + 3, (uint8_t)(falta >> 8));   /* e os filhos que faltaram */
    if (!falta) { uint8_t c = rb(w, m->mp_hdr + 4); if (c != 0xFF) wb(w, m->mp_hdr + 4, (uint8_t)(c + 1)); }
    seq_next(w);
    for (int a = 1; a <= 15; a++) if (falta & (1u << a)) { uint8_t *b = (uint8_t *)&REG(W_CMD_STAT) + a; if (*b != 0xFF) (*b)++; }   /* W_CMD_STAT: um byte por filho */
    m->mp_parent = false;
    REG(W_TXBUF_CMD) &= 0x7FFF;
    REG(W_TXSTAT) = 0x0B01;
    tx_idle(n);
    busy_update(w);
    if (cnt & 0x2000) wifi_raise(n, 1 << 1);
    wifi_raise(n, 1 << 12);                                                           /* IRQ12 logo depois da IRQ01: o ciclo do pai acabou */
    break;
  }
  case TXK_REPLY:
    if (m->rep_empty) seq_next(w);                                                    /* a resposta vazia gasta o número de sequência aqui */
    REG(W_TXSTAT) = 0x0401;
    tx_idle(n);
    busy_update(w);
    if (cnt & 0x1000) wifi_raise(n, 1 << 1);
    break;
  }
  wifi_mac_kick(n, quando);                                                           /* a próxima pendente */
}

/* ---- recepção (ficha 3.e e seção 4.2) ---- */

/* o ar entrega um quadro de outro aparelho: o chip o ouve a partir de tr = t0 + preâmbulo (decide então, olhando o próprio estado) e o recebe até t0 + duração */
void wifi_air_rx(NDS *n, const WifiAirFrame *f) {
  WifiMac *m = &n->wifi.mac;
  if (m->rxq_n >= WIFI_RXQ) { m->rxq_lost++; return; }                  /* fila cheia: o quadro some, mas agora conta (não deveria acontecer no lockstep) */
  int64_t tr = f->t0 + us2cyc(f->preamble_us), tf = f->t0 + us2cyc(f->dur_us);
  int k = m->rxq_n++;
  while (k > 0 && (m->rxq[k - 1].tr > tr || (m->rxq[k - 1].tr == tr && m->rxq[k - 1].f.from > f->from))) { m->rxq[k] = m->rxq[k - 1]; k--; } /* ordenado por início; os de mesmo início, pelo emissor (no par, todos com 0: a ordem de chegada) */
  m->rxq[k].f = *f; m->rxq[k].tr = tr; m->rxq[k].tf = tf;
  if ((unsigned)m->rxq_n > m->rxq_max) m->rxq_max = (unsigned)m->rxq_n;
  wifi_resched(n, n->now);
}

static bool addr_is(const uint8_t *a, uint8_t last) { static const uint8_t p[5] = {0x03, 0x09, 0xBF, 0x00, 0x00}; return !memcmp(a, p, 5) && a[5] == last; }

/* Na LAN, um quadro que chega com o chip ocupado (transmitindo, ouvindo outro ou no meio do ciclo do pai) espera e tenta de novo, com os seguintes do mesmo emissor: quem mandou não tinha como sentir
 * o meio daqui. As respostas do ciclo são do próprio pai (wifi_lan.c) e já vêm na hora certa. */
/* o quadro cabe entre o que o programa ainda não leu? (a mesma conta de rx_end) */
static bool lan_cabe(const Wifi *w, unsigned len) {
  unsigned beg = (REG(W_RXBUF_BEGIN) & 0x1FFE) >> 1, end = (REG(W_RXBUF_END) & 0x1FFE) >> 1;
  unsigned wr = REG(W_RXBUF_WRCSR) & 0x0FFF, rd = REG(W_RXBUF_READCSR) & 0x0FFF, total = (12 + len + 3) / 4 * 2;
  if (end <= beg || wr < beg || wr >= end || total >= end - beg) return true;       /* anel desligado ou pequeno demais: esperar não ajuda */
  return wr == rd || total < (rd + (end - beg) - wr) % (end - beg);
}
static bool lan_adia(NDS *n) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  bool ocupado = m->tx_phase || m->rx_on || w->tstate == WS_E6 || m->mp_parent || !lan_cabe(w, m->rxq[0].f.len);
  if (!ocupado || m->rxq[0].f.kind == AIR_REPLY || m->rxq[0].f.espera > us2cyc(200000)) return false;
  int64_t d = us2cyc(100);
  uint32_t de = m->rxq[0].f.from;
  for (int k = 0; k < m->rxq_n; k++) if (m->rxq[k].f.from == de && m->rxq[k].f.kind != AIR_REPLY) { m->rxq[k].f.t0 += d; m->rxq[k].f.atraso += d; m->rxq[k].f.espera += d; m->rxq[k].tr += d; m->rxq[k].tf += d; }
  for (int k = 1; k < m->rxq_n; k++)                                                  /* volta a ordenar pelo início */
    for (int i = k; i > 0 && m->rxq[i - 1].tr > m->rxq[i].tr; i--) { WifiAirFrame f = m->rxq[i].f; int64_t tr = m->rxq[i].tr, tf = m->rxq[i].tf; m->rxq[i] = m->rxq[i - 1]; m->rxq[i - 1].f = f; m->rxq[i - 1].tr = tr; m->rxq[i - 1].tf = tf; }
  n->wlan.adiados++;
  return true;
}

/* R1: no instante tr o chip decide se ouve; só ouve parado em E3 (o pai do MP também, esperando as respostas em E6), com a recepção habilitada, o anel válido e no mesmo canal */
static void rx_start(NDS *n) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  if (n->wlan.on && lan_adia(n)) return;
  uint8_t ch = channel_of(n);
  bool livre = w->tstate == WS_E3 || (w->tstate == WS_E6 && m->mp_parent);
  bool ouve = livre && (REG(W_RXCNT) & 0x8000) && (REG(W_RXBUF_BEGIN) & 0x1FFE) != (REG(W_RXBUF_END) & 0x1FFE) && ch && m->rxq[0].f.channel == ch;
  if (ouve) {
    unsigned beg = (REG(W_RXBUF_BEGIN) & 0x1FFE) >> 1, end = (REG(W_RXBUF_END) & 0x1FFE) >> 1, p = (REG(W_RXBUF_WRCSR) & 0x0FFF) + 6;
    if (p >= end) p = beg + (p - end);                              /* a volta do anel */
    m->rx_f = m->rxq[0].f;
    m->rx_tf = m->rxq[0].tf;
    m->rx_on = true;
    m->rx_back = w->tstate;
    REG(W_RXTX_ADDR) = (uint16_t)p;
    wifi_tr_state(w, WS_E4);
    wifi_raise(n, 1 << 6);                                         /* IRQ06: começa a receber */
  } else if (ch && m->rxq[0].f.channel == ch && m->rxq[0].tf > m->ar_until) m->ar_until = m->rxq[0].tf;   /* não ouviu, mas o quadro ocupa o meio até o fim */
  for (int k = 0; k + 1 < m->rxq_n; k++) m->rxq[k] = m->rxq[k + 1];
  m->rxq_n--;
}

/* os filtros (ficha 3.e): devolve o código do tipo do RXHDR (0 gestão, 1 beacon, 5 PS-Poll, 8 dados, C CMD, D ACK, E REPLY, F REPLY vazia) ou -1 se o quadro é recusado */
static int rx_filter(const Wifi *w, const WifiAirFrame *f, bool *bssid_igual) {
  const uint8_t *d = f->data;
  *bssid_igual = false;
  if (f->len < 24) return -1;
  unsigned fc = d[0] | d[1] << 8, type = (fc >> 2) & 3, sub = (fc >> 4) & 15;
  bool to_ds = (fc >> 8) & 1, from_ds = (fc >> 9) & 1, wep = (fc >> 14) & 1, retry = (fc >> 11) & 1;
  uint8_t mac[6], bssid[6];
  for (int i = 0; i < 6; i++) { mac[i] = (uint8_t)(w->io[(W_MACADDR_0 >> 1) + i / 2] >> (8 * (i & 1))); bssid[i] = (uint8_t)(w->io[(W_BSSID_0 >> 1) + i / 2] >> (8 * (i & 1))); }
  const uint8_t *a1 = d + 4, *a2 = d + 10, *a3 = d + 16;
  uint16_t flt = REG(W_RXFILTER), flt2 = REG(W_RXFILTER2);
  if (!(a1[0] & 1) && memcmp(a1, mac, 6)) return -1;                                 /* endereço 1 individual: tem de ser o do aparelho; o de grupo passa */
  if (wep && !(REG(W_WEP_CNT) & 0x8000)) return -1;
  if (type == 0) {                                                                   /* gestão: o BSSID é o endereço 3 */
    bool igual = !memcmp(a3, bssid, 6);
    *bssid_igual = igual;
    if (sub == 8) { if (!igual && !(flt & 0x0001)) return -1; return 1; }            /* beacon */
    if (sub <= 5 || (sub >= 10 && sub <= 12)) { if (!igual && !(flt & 0x0600)) return -1; }
    return 0;
  }
  if (type == 1) {                                                                   /* controle: só o PS-Poll chega ao anel; o BSSID é o endereço 1 */
    if (sub != 10) return -1;
    bool igual = !memcmp(a1, bssid, 6);
    if (!igual && !(flt & 0x0800)) return -1;
    *bssid_igual = igual;
    return 5;
  }
  if (type != 2) return -1;
  if (flt2 & (1u << (to_ds + 2 * from_ds))) return -1;                               /* dados: o bit do filtro 2 de índice ToDS + 2·FromDS recusa */
  const uint8_t *b = (to_ds && from_ds) ? NULL : to_ds ? a1 : from_ds ? a2 : a3;
  bool igual = b && !memcmp(b, bssid, 6);
  if (b && !igual && !(flt & 0x0800)) return -1;
  if (retry && !(flt & 0x0001)) return -1;
  bool reply = addr_is(a3, 0x10), cmd = addr_is(a1, 0x00), ack = addr_is(a1, 0x03);
  switch (sub) {                                                                     /* o filtro por subtipo de dados */
  case 0: case 4: break;
  case 1: if (ack) { if (!(flt & 0x0080)) return -1; } else if (!reply && !(flt & 0x0002)) return -1; break;
  case 2: if (!cmd && !(flt & 0x0004)) return -1; break;
  case 3: if (!(flt & 0x0008)) return -1; break;
  case 5: if (reply ? !(flt & 0x0100) : !(flt & 0x0010)) return -1; break;
  case 6: if (!(flt & 0x0020)) return -1; break;
  case 7: if (!(flt & 0x0040)) return -1; break;
  default: return -1;
  }
  *bssid_igual = igual;
  return reply ? (sub == 5 ? 0xF : 0xE) : cmd ? 0xC : ack ? 0xD : 8;
}

/* LAN: o programa do filho deixou pronta a resposta do próximo ciclo: ela sai já pela rede (wifi_lan.h) */
void wifi_mac_reply1(NDS *n, int64_t t) {
  Wifi *w = &n->wifi;
  static uint8_t d[WIFI_AIR_MAXLEN];
  uint32_t hdr = (uint32_t)(REG(W_TXBUF_REPLY1) & 0x0FFF) * 2;
  unsigned aid = REG(W_AID_LOW) & 0x000F, len = (rb(w, hdr + 10) | rb(w, hdr + 11) << 8) & 0x3FFF;
  if (!aid || len < 28 || len > WIFI_AIR_MAXLEN) return;
  for (unsigned k = 0; k < len; k++) d[k] = rb(w, hdr + 12 + k);
  nds_lan_reply1(n, aid, d, len, 2, t);
}

/* o filho recebeu um CMD do seu pai (ficha 3.f, "O filho"): passa a resposta preparada de REPLY1 para REPLY2 e agenda a sua vez na janela */
static void mp_child_cmd(NDS *n, const WifiAirFrame *f, int64_t tf) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  unsigned aid = REG(W_AID_LOW) & 0x000F;
  if (!aid || f->len < 28) return;
  unsigned Tc = (unsigned)(f->data[24] | f->data[25] << 8), mask = (unsigned)(f->data[26] | f->data[27] << 8) & 0xFFFE;
  if (!(mask & (1u << aid))) return;                                                  /* o pai repete o ciclo só para quem faltou: quem não foi chamado guarda a resposta preparada para a sua vez */
  if (REG(W_TXBUF_REPLY2) & 0x8000) { uint32_t old = (uint32_t)(REG(W_TXBUF_REPLY2) & 0x0FFF) * 2; wb(w, old + 0, 0x01); }   /* a resposta antiga fica marcada como feita */
  REG(W_TXBUF_REPLY2) = REG(W_TXBUF_REPLY1);
  REG(W_TXBUF_REPLY1) = 0;
  bool vazia = true;
  if (REG(W_TXBUF_REPLY2) & 0x8000) {
    uint32_t hdr = (uint32_t)(REG(W_TXBUF_REPLY2) & 0x0FFF) * 2;
    unsigned len = (rb(w, hdr + 10) | rb(w, hdr + 11) << 8) & 0x3FFF;
    uint8_t c = rb(w, hdr + 4);
    if (c != 0xFF) wb(w, hdr + 4, (uint8_t)(c + 1));                                  /* TXHDR[04h]: quantas vezes foi enviada */
    wb(w, hdr + 5, 0x00);
    if (!(REG(W_TX_HDR_CNT) & 4)) {                                                   /* o número de sequência entra agora na RAM, e o contador soma 1 */
      wb(w, hdr + 12 + 22, (uint8_t)(m->seqno << 4)); wb(w, hdr + 12 + 23, (uint8_t)((m->seqno << 4) >> 8));
      seq_next(w);
    }
    if (96 + (uint64_t)len * 4 <= Tc) { vazia = false; m->rep_hdr = hdr; m->rep_len = (uint16_t)len; }   /* resposta que não cabe no tempo do filho: sai a vazia */
  }
  if (g_wifilog) wifi_logf(n, tf, "filho: aid=%u Tc=%u mask=%04X resposta=%s len=%u cmd_len=%u", aid, Tc, mask, vazia ? "vazia" : "dados", vazia ? 0u : (unsigned)m->rep_len, (unsigned)f->len);
  unsigned k = popcnt(mask & ((1u << aid) - 2));                                    /* quantos filhos de AID menor vão responder antes */
  m->rep_on = true; m->rep_empty = vazia;
  m->rep_at = tf + us2cyc(16 + (uint64_t)(10 + Tc) * k);
  wifi_tr_state(w, WS_E6);                                                          /* W_RF_STATUS 5: esperando a sua vez */
}

/* o pai ouviu uma resposta na janela: o k-ésimo intervalo conta para o k-ésimo filho da máscara (recomendação [H] da ficha) */
static void mp_parent_reply(Wifi *w, const WifiAirFrame *f) {
  WifiMac *m = &w->mac;
  int64_t slot = us2cyc(10 + m->mp_T), rel = f->t0 - m->mp_tc - us2cyc(16);
  if (rel + slot / 2 < 0) return;
  unsigned k = (unsigned)((rel + slot / 2) / slot);
  for (unsigned a = 1; a <= 15; a++) if (m->mp_mask & (1u << a)) { if (k-- == 0) { m->mp_replied |= (uint16_t)(1u << a); return; } }
}

/* R3: o fim da recepção: filtros, RXHDR e quadro no anel, WRCSR, IRQ00 */
static void rx_end(NDS *n, int64_t tf) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  const WifiAirFrame *f = &m->rx_f;
  m->rx_on = false;
  bool igual;
  int code = rx_filter(w, f, &igual);
  if (g_wifilog) wifi_log_air(n, code >= 0 ? 'R' : 'r', tf, f->channel, f->rate, f->kind, f->data, f->len, code);
  bool cmd_para_mim = code == 0xC && igual;
  bool resposta_do_ciclo = m->mp_parent && m->mp_ack_on && f->len >= 24 && ((f->data[0] >> 2) & 3) == 2 && addr_is(f->data + 16, 0x10);
  if (resposta_do_ciclo) mp_parent_reply(w, f);                                       /* uma REPLY na janela do pai */
  /* O NAV só vem do CMD do ciclo MP (dados, subtipo 2, endereço 1 = 03:09:BF:00:00:00): a duração dele cobre as respostas e o ACK (EAh..F0h + (T + 0Ah) x filhos µs, ficha 3.f). Os outros quadros
   * não servem: o chip de verdade reescreve o campo ao transmitir (o ajuste automático que W_TX_HDR_CNT.0 desliga) e o nosso manda o que está na RAM (as respostas do Black 2 e do White 2 saem com
   * 5A5Ah, que viraria um NAV de 23 ms). */
  if (f->len >= 10 && !resposta_do_ciclo && ((f->data[0] >> 2) & 3) == 2 && ((f->data[0] >> 4) & 0xF) == 2 && addr_is(f->data + 4, 0x00)) {
    unsigned dur = f->data[2] | f->data[3] << 8;
    if (dur && !(dur & 0x8000) && tf + us2cyc(dur) > m->nav_until) {
      m->nav_until = tf + us2cyc(dur);
      if (g_wifilog) wifi_logf(n, tf, "NAV do CMD: len=%u dur=%u µs (até t=%lld)", f->len, dur, (long long)m->nav_until);
    }
  }
  if (code == 1 && igual && f->len >= 32) {                                           /* beacon do próprio BSSID: acerta o contador de µs (ficha 3.g) */
    uint64_t stamp = 0;
    for (int k = 0; k < 8; k++) stamp |= (uint64_t)f->data[24 + k] << (8 * k);
#ifdef POKE_TRACE
    { static long off = -1; if (off == -1) { const char *e = getenv("POKE_US_OFFSET"); off = e && *e ? atol(e) : 0; } stamp += (uint64_t)off; }   /* experimento (só -DPOKE_TRACE): soma uma defasagem fixa, em µs, ao contador que o filho copia do beacon do pai */
#endif
    if (n->wlan.on) stamp += (uint64_t)(f->atraso * 1000000 / ARM9_HZ);                 /* o tempo que a rede levou também passou no relógio do pai */
    wifi_us_set(n, stamp + (f->dur_us - f->preamble_us), tf);
  }
  unsigned wep = (f->data[1] >> 6) & 1;                                              /* FC.14, o bit WEP */
  unsigned crop = wep ? (REG(W_RX_LEN_CROP) >> 8) & 0xFF : REG(W_RX_LEN_CROP) & 0xFF; /* meias-palavras tiradas do comprimento: 0602 tira 4 bytes (o FCS) */
  unsigned vis = f->len > 2 * crop ? f->len - 2 * crop : 0;                           /* comprimento do quadro IEEE sem o FCS */
  if (code == 0xC) {                                                                  /* um CMD repetido (mesmo controle de sequência) não é guardado, mas é respondido (ficha 3.e, item 4) */
    unsigned seq = f->data[22] | f->data[23] << 8;
    if (m->cmd_seen && m->cmd_seq == seq) { code = -1; if (g_wifilog) wifi_logf(n, tf, "CMD repetido ignorado: seq=%04X fc=%02X%02X len=%u", seq, f->data[1], f->data[0], f->len); }
    m->cmd_seen = true; m->cmd_seq = (uint16_t)seq;
  }
  if (n->wlan.on) {
    unsigned aid = REG(W_AID_LOW) & 0x000F;
    if (cmd_para_mim) n->wlan.respondi = false;
    if (code == 0xD && igual && aid && n->wlan.respondi && f->len >= 28) { m->rx_f.data[26 + aid / 8] &= (uint8_t)~(1u << (aid & 7)); }   /* a minha resposta já foi, pela rede, e não se perde: o ACK não manda repetir */
    wifi_lan_gestao(n, f->data, f->len, false);
  }
  if (code >= 0) {
    unsigned beg = (REG(W_RXBUF_BEGIN) & 0x1FFE) >> 1, end = (REG(W_RXBUF_END) & 0x1FFE) >> 1, size = end - beg;
    unsigned wr = REG(W_RXBUF_WRCSR) & 0x0FFF, rd = REG(W_RXBUF_READCSR) & 0x0FFF;
    unsigned total = (12 + vis + 3) / 4 * 2;                                          /* o RXHDR de 12 bytes mais o quadro, arredondado a 4 bytes, em meias-palavras */
    unsigned livre = wr == rd ? size : ((rd + size - wr) % size);                     /* meias-palavras livres até o READCSR (iguais = anel vazio) */
    if (end > beg && wr >= beg && wr < end && total < livre) {
      uint16_t hdr[6];
      hdr[0] = (uint16_t)(code | 0x10 | (((f->data[1] >> 2) & 1) ? 0x100 : 0) | ((f->data[22] & 0x0F) ? 0x200 : 0) | (igual ? 0x8000 : 0));   /* tipo, bit 4, mais fragmentos, fragmento ≠ 0, BSSID igual */
      hdr[1] = 0x0040;
      hdr[3] = f->rate == 2 ? 0x0014 : 0x000A;                                        /* taxa em 100 kbit/s */
      hdr[4] = (uint16_t)vis;
      hdr[5] = 0x4080;                                                                /* RSSI máximo 80h e mínimo 40h */
      unsigned p = wr;
      for (int k = 0; k < 6; k++) { if (k != 2) w->ram[p & 0xFFF] = hdr[k]; if (++p == end) p = beg; }   /* os bytes 4 e 5 do RXHDR ficam como estavam */
      for (unsigned k = 0; k < vis; k += 2) {
        w->ram[p & 0xFFF] = (uint16_t)(f->data[k] | (k + 1 < vis ? f->data[k + 1] << 8 : 0));
        if (++p == end) p = beg;
      }
      unsigned novo = wr + total;
      if (novo >= end) novo = beg + (novo - end);
      REG(W_RXBUF_WRCSR) = (uint16_t)novo;
      wifi_raise(n, 1 << 0);                                                          /* IRQ00: recepção completa */
    } else if (g_wifilog) wifi_logf(n, tf, "quadro perdido (anel): cod=%d vis=%u total=%u livre=%u wr=%u rd=%u beg=%u end=%u", code, vis, total, livre, wr, rd, beg, end);   /* sem espaço até o READCSR: o quadro é perdido, sem IRQ00 */
  }
  if (m->off_pending) { m->off_pending = false; wifi_tr_state(w, WS_E1); } else wifi_tr_state(w, m->rx_back);
  if (cmd_para_mim && w->tstate == WS_E3) mp_child_cmd(n, f, tf);                      /* o filho com AID responde ao CMD do seu BSSID (também ao repetido) */
  wifi_mac_kick(n, tf);
}

int64_t wifi_mac_next(const Wifi *w) {
  const WifiMac *m = &w->mac;
  int64_t t = m->tx_phase == 1 ? m->tx_t_data : m->tx_phase == 2 ? m->tx_t_end : INT64_MAX;
  if (m->rx_on && m->rx_tf < t) t = m->rx_tf;
  if (m->rxq_n && m->rxq[0].tr < t) t = m->rxq[0].tr;
  if (m->mp_ack_on && m->mp_ta < t) t = m->mp_ta;
  if (m->rep_on && m->rep_at < t) t = m->rep_at;
  if (m->cmd_fail_on && m->cmd_fail_at < t) t = m->cmd_fail_at;
  if (m->cca_on && m->cca_at < t) t = m->cca_at;
  if (m->dec_on && m->dec_at < t) t = m->dec_at;
  return t;
}

/* trata, em ordem de tempo, tudo o que venceu até `quando` */
void wifi_mac_event(NDS *n, int64_t quando) {
  Wifi *w = &n->wifi;
  WifiMac *m = &w->mac;
  for (int guard = 0; guard < 64; guard++) {
    int64_t t = wifi_mac_next(w);
    if (t > quando) return;
    if (m->tx_phase == 1 && t == m->tx_t_data) { tx_f2(n); continue; }
    if (m->tx_phase == 2 && t == m->tx_t_end) { tx_f3(n, t); continue; }
    if (m->rx_on && t == m->rx_tf) { rx_end(n, t); continue; }
    if (m->rxq_n && t == m->rxq[0].tr) { rx_start(n); continue; }
    if (m->mp_ack_on && t == m->mp_ta) { ack_begin(n, t); continue; }
    if (m->rep_on && t == m->rep_at) { rep_begin(n, t); continue; }
    if (m->cmd_fail_on && t == m->cmd_fail_at) { cmd_fail(n, t); continue; }
    if (m->cca_on && t == m->cca_at) { m->cca_on = false; wifi_mac_kick(n, t); continue; }
    if (m->dec_on && t == m->dec_at) {                                                 /* a decisão espera o ar conhecido até t - LAT; sem isso, o laço espera as outras janelas e volta */
      if (!ar_conhecido(n, t - us2cyc(CCA_LAT_US), true)) { n->link_waiting = true; return; }
      m->dec_on = false; decide(n, t); continue;
    }
    return;
  }
}
