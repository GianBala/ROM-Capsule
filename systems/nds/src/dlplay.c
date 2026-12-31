#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dlplay.h"
#include "nds.h"   /* ARM9_HZ */

/* Ver dlplay.h. Os formatos são os do GBATEK e os que o chip (wifi_mac.c) já usa do lado do filho:
 *   CMD do pai  : DA 03:09:BF:00:00:00, de dados "de" o DS (FromDS), a2 = BSSID; corpo a partir do byte 24: Tc (2), máscara dos filhos (2), tamanho em meias-palavras de comando + dados (1),
 *                 flags (1), comando (1: NameRequest, 3: RSA, 4: pacote, 5: final), carga; no pacote: 2 bytes zero, o número do pacote (2) e os dados.
 *   resposta    : FC 0118 (dados + CF-Ack, ToDS), a1 = BSSID, a2 = MAC do filho, a3 = 03:09:BF:00:00:10; corpo: tamanho em meias-palavras (1), flags (1), tipo (1), 7 bytes de carga.
 *   o instante  : o fim do CMD + 16 µs + (10 + Tc) µs por filho de AID menor que responde antes (a conta do chip, wifi_mac.c, mp_child_cmd). */

static int64_t us2cyc(uint64_t us) { return (int64_t)((us * (uint64_t)ARM9_HZ + 999999u) / 1000000u); }

static void dlog(const DlPlay *d, const char *fmt, ...) {
  static int on = -1;
  if (on < 0) { const char *e = getenv("POKE_DL_LOG"); on = e && *e && *e != '0'; }
  if (!on) return;
  va_list ap; va_start(ap, fmt);
  fprintf(stderr, "dlplay[%s] ", dlplay_state_name(d));
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
  va_end(ap);
}

uint32_t dlplay_crc32(const uint8_t *p, unsigned n) {
  uint32_t c = 0xFFFFFFFFu;
  for (unsigned i = 0; i < n; i++) {
    c ^= p[i];
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(c & 1));
  }
  return ~c;
}

uint16_t dlplay_snippet_sum(const uint8_t *v) {
  uint32_t s = 0;
  for (unsigned i = 0x22; i < 0x88; i += 2) s += (uint32_t)(v[i] | v[i + 1] << 8);
  return (uint16_t)~(s + (s >> 16));
}

void dlplay_init(DlPlay *d, const uint8_t mac[6], const uint8_t name_ucs2[20], unsigned name_len, unsigned color, WifiAirTx tx, void *tx_ctx) {
  memset(d, 0, sizeof *d);
  memcpy(d->mac, mac, 6);
  if (name_ucs2) memcpy(d->name, name_ucs2, 20);
  d->name_len = name_len > 10 ? 10 : name_len;
  d->color = color & 0xF;
  d->tx = tx; d->tx_ctx = tx_ctx;
  d->state = DL_SCAN;
}

void dlplay_free(DlPlay *d) {
  free(d->img9); free(d->img7); free(d->got);
  d->img9 = d->img7 = NULL; d->got = NULL;
}

const char *dlplay_state_name(const DlPlay *d) {
  static const char *n[] = {"escuta", "autenticando", "associando", "recebendo", "pronto", "falhou"};
  return n[d->state >= 0 && d->state <= DL_FAIL ? d->state : DL_FAIL];
}

bool dlplay_done(const DlPlay *d) { return d->state == DL_DONE; }
bool dlplay_failed(const DlPlay *d) { return d->state == DL_FAIL; }
const uint8_t *dlplay_header(const DlPlay *d) { return d->hdr; }
const uint8_t *dlplay_arm9(const DlPlay *d) { return d->img9; }
const uint8_t *dlplay_arm7(const DlPlay *d) { return d->img7; }

/* ---------------- quadros que saem ---------------- */

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static unsigned get16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* monta e entrega ao ar um quadro de `body_len` bytes de corpo; fc = controle de quadro; a1..a3 os três endereços; `at` o instante em que o preâmbulo começa */
static void send_frame(DlPlay *d, int64_t at, unsigned fc, const uint8_t *a1, const uint8_t *a2, const uint8_t *a3, const uint8_t *body, unsigned body_len, int kind) {
  static WifiAirFrame f;
  uint8_t *b = f.data;
  memset(b, 0, 24);
  put16(b, fc);
  memcpy(b + 4, a1, 6); memcpy(b + 10, a2, 6); memcpy(b + 16, a3, 6);
  put16(b + 22, d->seq << 4); d->seq = (d->seq + 1) & 0xFFF;
  if (body_len) memcpy(b + 24, body, body_len);
  unsigned len = 24 + body_len;
  uint32_t crc = dlplay_crc32(b, len);
  b[len] = (uint8_t)crc; b[len + 1] = (uint8_t)(crc >> 8); b[len + 2] = (uint8_t)(crc >> 16); b[len + 3] = (uint8_t)(crc >> 24);
  f.len = (uint16_t)(len + 4);
  f.t0 = at; f.channel = d->host.channel; f.rate = 2; f.kind = (uint8_t)kind;
  f.preamble_us = d->host.preamble_us == 96 ? 96 : 192;
  f.dur_us = f.preamble_us + (uint32_t)f.len * 4;
  if (d->tx) d->tx(d->tx_ctx, &f);
}

static void send_auth(DlPlay *d, int64_t at) {
  const uint8_t body[6] = {0, 0, 1, 0, 0, 0};   /* sistema aberto, passo 1, estado 0 */
  send_frame(d, at, 0x00B0, d->host.bssid, d->mac, d->host.bssid, body, sizeof body, AIR_COMMON);
}

static void send_assoc(DlPlay *d, int64_t at) {
  uint8_t body[4 + 34 + 4], *p = body;
  put16(p, d->host.capab ? d->host.capab : 0x21); put16(p + 2, d->host.listen ? d->host.listen : 2); p += 4;
  *p++ = 0; *p++ = 32;                            /* o SSID, derivado do beacon: o ID do jogo, o código de fluxo e zeros até 32 bytes */
  memset(p, 0, 32);
  p[0] = (uint8_t)d->host.ggid; p[1] = (uint8_t)(d->host.ggid >> 8); p[2] = (uint8_t)(d->host.ggid >> 16); p[3] = (uint8_t)(d->host.ggid >> 24);
  put16(p + 4, d->host.tgid); p += 32;
  *p++ = 1; *p++ = 2; *p++ = 0x82; *p++ = 0x84;   /* taxas de 1 e 2 Mbit/s */
  send_frame(d, at, 0x0000, d->host.bssid, d->mac, d->host.bssid, body, (unsigned)(p - body), AIR_COMMON);
}

static void send_deauth(DlPlay *d, int64_t at) {
  const uint8_t body[2] = {3, 0};                 /* razão 3: o cliente está saindo */
  send_frame(d, at, 0x00C0, d->host.bssid, d->mac, d->host.bssid, body, sizeof body, AIR_COMMON);
}

static const uint8_t REPLY_ADDR[6] = {0x03, 0x09, 0xBF, 0x00, 0x00, 0x10};

/* a resposta do filho: tipo (7 = nome, 8 = RSA, 9 = pacote, 10 = tudo recebido, 11 = final, 0 = vazia) e os 7 bytes de carga */
static void send_reply(DlPlay *d, int64_t at, unsigned type, const uint8_t payload[7]) {
  uint8_t body[10] = {0};
  body[0] = 4;                                    /* tamanho em meias-palavras do que vem depois dos dois primeiros bytes */
  body[1] = type ? 1 : 0;
  body[2] = (uint8_t)type;
  if (payload) memcpy(body + 3, payload, 7);
  send_frame(d, at, 0x0118, d->host.bssid, d->mac, REPLY_ADDR, body, sizeof body, AIR_REPLY);
  d->replies++;
}

/* ---------------- beacons ---------------- */

static bool parse_beacon(DlPlay *d, const WifiAirFrame *f, DlHost *h, const uint8_t **ad, unsigned *num, uint8_t *last) {
  const uint8_t *b = f->data;
  if (f->len < 24 + 12 + 4 || (b[0] | b[1] << 8) != 0x0080) return false;
  memset(h, 0, sizeof *h);
  memcpy(h->bssid, b + 16, 6);
  h->capab = (uint16_t)get16(b + 34);
  h->interval = (uint16_t)get16(b + 32);
  h->channel = f->channel;
  h->preamble_us = f->preamble_us;
  const uint8_t *vendor = NULL; unsigned vlen = 0;
  for (unsigned i = 36; i + 2 <= f->len - 4u;) {
    unsigned t = b[i], n = b[i + 1];
    if (i + 2 + n > f->len - 4u) return false;
    if (t == 3 && n == 1) h->channel = b[i + 2];
    else if (t == 5 && n >= 2) h->listen = b[i + 3];
    else if (t == 0xDD && n >= 0x18 && b[i + 2] == 0x00 && b[i + 3] == 0x09 && b[i + 4] == 0xBF && b[i + 5] == 0x00) { vendor = b + i + 2; vlen = n; }
    i += 2 + n;
  }
  if (!vendor) return false;
  h->ggid = get32(vendor + 12); h->tgid = (uint16_t)get16(vendor + 16);
  h->attr = vendor[19];
  h->cmd_size = (uint16_t)get16(vendor + 20); h->reply_size = (uint16_t)get16(vendor + 22);
  *ad = NULL;
  if (vendor[18] == 0x70 && (vendor[19] & 2) && vlen >= 0x88 && dlplay_snippet_sum(vendor) == get16(vendor + 32)) {   /* multiboot, com a soma certa */
    *ad = vendor + 38; *num = vendor[31]; *last = vendor[0x1C];
    if (vendor[0x22] != vendor[31] && *num < 9) *ad = NULL;   /* o número repetido dentro do trecho tem de bater */
  }
  return (vendor[19] & 2) != 0 && vendor[18] == 0x70;       /* só vale o beacon de multiboot com informação; os "vazios" (comprimento 0) são ignorados */
}

static void on_beacon(DlPlay *d, const WifiAirFrame *f, int64_t tf) {
  DlHost h; const uint8_t *ad = NULL; unsigned num = 0; uint8_t last = 0;
  if (!parse_beacon(d, f, &h, &ad, &num, &last)) return;
  if (!d->have_host) {
    d->host = h; d->have_host = true;
    dlog(d, "distribuidor %02X:%02X:%02X:%02X:%02X:%02X canal %u ggid %08X tgid %04X atributos %02X cmd %u resposta %u", h.bssid[0], h.bssid[1], h.bssid[2], h.bssid[3], h.bssid[4], h.bssid[5], h.channel, (unsigned)h.ggid, h.tgid, h.attr, h.cmd_size, h.reply_size);
  }
  if (memcmp(h.bssid, d->host.bssid, 6) || h.channel != d->host.channel) return;     /* um só distribuidor por vez: o primeiro que apareceu */
  if (h.tgid != d->host.tgid) { d->host = h; d->snippets = 0; d->beacons = 0; }       /* o distribuidor recomeçou o envio (novo código de fluxo) */
  d->beacons++; d->beacon_end = tf; d->step_beacons++;
  d->host.rssi = 0x82;
  if (ad && num < 9) {
    unsigned sz = num < 8 ? 0x62 : 0x48;
    memcpy(d->ad + num * 0x62, ad, sz);
    d->snippets |= (uint16_t)(1u << num);
  } else if (ad && num == 9) d->snippets |= 1u << 9;

  if (d->state == DL_SCAN) {
    /* o jogador "escolhe" o programa quando a lista está completa (os 10 trechos); sem a lista inteira depois de 40 beacons, segue assim mesmo */
    if (d->snippets == 0x3FF || d->beacons >= 40) {
      dlog(d, "propaganda completa (%04X, %u beacons): autenticando", d->snippets, d->beacons);
      d->state = DL_AUTH; d->step_beacons = 0; d->tries = 1;
      send_auth(d, tf + us2cyc(300));
    }
  } else if (d->state == DL_AUTH && d->step_beacons >= 6) {
    if (d->tries >= 5) { d->state = DL_FAIL; dlog(d, "sem resposta à autenticação"); return; }
    d->tries++; d->step_beacons = 0; send_auth(d, tf + us2cyc(300));
  } else if (d->state == DL_ASSOC) {
    if (d->step_beacons == 1 || d->step_beacons >= 6) {                      /* a associação sai logo depois do primeiro beacon que vem depois da autenticação */
      if (d->step_beacons >= 6 && d->tries >= 5) { d->state = DL_FAIL; dlog(d, "sem resposta à associação"); return; }
      if (d->step_beacons >= 6) { d->tries++; d->step_beacons = 1; }
      send_assoc(d, tf + us2cyc(300));
    }
  }
}

/* ---------------- gerência: respostas do distribuidor ---------------- */

static void on_mgmt(DlPlay *d, const WifiAirFrame *f) {
  const uint8_t *b = f->data;
  if (memcmp(b + 4, d->mac, 6) || memcmp(b + 16, d->host.bssid, 6)) return;       /* para este cliente, do distribuidor escolhido */
  unsigned fc = get16(b);
  if (fc == 0x00B0 && f->len >= 24 + 6 + 4 && d->state == DL_AUTH) {
    unsigned seq = get16(b + 26), st = get16(b + 28);
    dlog(d, "resposta da autenticação: passo %u estado %u", seq, st);
    if (seq == 2 && st == 0) { d->state = DL_ASSOC; d->step_beacons = 0; d->tries = 1; }
    else if (st != 0) { d->state = DL_FAIL; }
  } else if (fc == 0x0010 && f->len >= 24 + 6 + 4 && d->state == DL_ASSOC) {
    unsigned st = get16(b + 26), aid = get16(b + 28) & 0x3FFF;
    dlog(d, "resposta da associação: estado %u AID %u", st, aid);
    if (st == 0 && aid >= 1 && aid <= 15) { d->aid = (uint16_t)aid; d->state = DL_RUN; d->name_snip = 0; }
    else if (st != 0) d->state = DL_FAIL;
  } else if ((fc == 0x00C0 || fc == 0x00A0) && d->state == DL_RUN && !d->final_seen) {
    dlog(d, "o distribuidor desautenticou (razão %u) antes do fim (%u de %u pacotes, %u comandos, %u respostas)", f->len >= 28 + 4 ? get16(b + 24) : 0, d->n_got, d->n_packets, (unsigned)d->cmds, (unsigned)d->replies);
    d->state = DL_FAIL;
  }
}

/* ---------------- o programa: pacotes ---------------- */

static unsigned ceil_div(unsigned a, unsigned b) { return b ? (a + b - 1) / b : 0; }

static bool take_rsa(DlPlay *d, const uint8_t *r) {
  DlRsa n;                                                           /* lido para uma cópia: um quadro RSA que chega depois do primeiro nunca reescreve o mapa que já serviu para alocar os buffers */
  n.entry9 = get32(r + 0x00); n.entry7 = get32(r + 0x04);
  n.hdr_tmp = get32(r + 0x0C); n.hdr_dest = get32(r + 0x10); n.hdr_size = get32(r + 0x14);
  n.a9_tmp = get32(r + 0x1C); n.a9_dest = get32(r + 0x20); n.a9_size = get32(r + 0x24);
  n.a7_tmp = get32(r + 0x2C); n.a7_dest = get32(r + 0x30); n.a7_size = get32(r + 0x34);
  if (n.hdr_size == 0 || n.hdr_size > sizeof d->hdr || n.a9_size == 0 || n.a9_size > DL_MAX_BIN || n.a7_size == 0 || n.a7_size > DL_MAX_BIN) return false;
  if (d->have_rsa) return true;                                      /* o mesmo quadro de novo: o que já veio vale (ainda que o novo diga outra coisa) */
  d->rsa = n;
  DlRsa *s = &d->rsa;
  d->psize = d->host.cmd_size > 6 ? (unsigned)d->host.cmd_size - 6 : 0;
  if (d->psize == 0) return false;
  d->n_hdr = ceil_div(s->hdr_size, d->psize); d->n9 = ceil_div(s->a9_size, d->psize); d->n7 = ceil_div(s->a7_size, d->psize);
  d->n_packets = d->n_hdr + d->n9 + d->n7;
  d->img9 = calloc(1, (size_t)d->n9 * d->psize); d->img7 = calloc(1, (size_t)d->n7 * d->psize); d->got = calloc(1, d->n_packets);
  if (!d->img9 || !d->img7 || !d->got) { free(d->img9); free(d->img7); free(d->got); d->img9 = d->img7 = NULL; d->got = NULL; return false; }
  d->n_got = 0; d->next_wanted = 0; d->have_rsa = true;
  dlog(d, "RSA: ARM9 %08X <- %u bytes, ARM7 %08X <- %u bytes, cabeçalho %u; %u pacotes de %u bytes", s->a9_dest, s->a9_size, s->a7_dest, s->a7_size, s->hdr_size, d->n_packets, d->psize);
  return true;
}

static void take_packet(DlPlay *d, unsigned pkt, const uint8_t *data, unsigned avail) {
  if (!d->have_rsa || pkt >= d->n_packets) return;
  if (d->got[pkt]) { d->dup_packets++; return; }
  uint8_t *dst; unsigned off, room;
  if (pkt < d->n_hdr) { dst = d->hdr; off = pkt * d->psize; room = d->rsa.hdr_size - off; }
  else if (pkt < d->n_hdr + d->n9) { dst = d->img9; off = (pkt - d->n_hdr) * d->psize; room = d->rsa.a9_size - off; }
  else { dst = d->img7; off = (pkt - d->n_hdr - d->n9) * d->psize; room = d->rsa.a7_size - off; }
  unsigned n = room < d->psize ? room : d->psize;
  if (n > avail) n = avail;
  memcpy(dst + off, data, n);
  d->got[pkt] = 1; d->n_got++;
  if (d->n_got % 500 == 0) dlog(d, "%u de %u pacotes (%u repetidos, %u comandos)", d->n_got, d->n_packets, d->dup_packets, (unsigned)d->cmds);
  while (d->next_wanted < d->n_packets && d->got[d->next_wanted]) d->next_wanted++;
}

/* o pacote a pedir nesta resposta. O distribuidor manda o que o último pedido diz: no rádio o pedido chega no ciclo seguinte, então basta o primeiro que falta. Pela rede local ele leva vários ciclos,
 * e pedir só depois de receber custaria uma ida e volta por pacote (60 s em vez de 10): cada resposta pede um diferente, e no fim da volta recomeça pelos que ficaram faltando */
static unsigned a_pedir(DlPlay *d) {
  if (!d->adianta) return d->next_wanted;
  unsigned p = d->pedir > d->next_wanted ? d->pedir : d->next_wanted;
  while (p < d->n_packets && d->got[p]) p++;
  if (p >= d->n_packets) p = d->next_wanted;
  d->pedir = p + 1;
  return p;
}

/* o CMD do pai: pelo comando, a resposta dessa vez */
static void on_cmd(DlPlay *d, const WifiAirFrame *f, int64_t tf) {
  const uint8_t *b = f->data;
  if (f->len < 24 + 7 + 4 || d->state != DL_RUN) return;
  unsigned tc = get16(b + 24), mask = get16(b + 26) & 0xFFFE, size = b[28], cmd = b[30];
  d->cmds++;
  if (!(mask & (1u << d->aid))) return;                               /* esta vez não é nossa */
  unsigned below = (unsigned)__builtin_popcount(mask & ((1u << d->aid) - 2));
  int64_t at = tf + us2cyc(16 + (uint64_t)(10 + tc) * below);
  uint8_t pl[7] = {0};
  switch (cmd) {
  case 1: {                                                           /* NameRequest: o próximo trecho do nome */
    unsigned s = d->name_snip;
    pl[0] = (uint8_t)s;
    if (s == 0) { pl[1] = (uint8_t)d->host.ggid; pl[2] = (uint8_t)(d->host.ggid >> 8); pl[3] = (uint8_t)(d->host.ggid >> 16); pl[4] = (uint8_t)(d->host.ggid >> 24); pl[5] = (uint8_t)d->color; pl[6] = (uint8_t)d->name_len; }
    else if (s <= 3) memcpy(pl + 1, d->name + (s - 1) * 6, 6);
    else { memcpy(pl + 1, d->name + 18, 2); pl[3] = 1; pl[4] = 0; pl[5] = 0; pl[6] = 0; }
    d->name_snip = (s + 1) % 5;
    send_reply(d, at, 7, pl);
    break;
  }
  case 3:                                                             /* RSA: o mapa de destinos e tamanhos */
    if (f->len >= 24 + 7 + 0xE4 + 4 && take_rsa(d, b + 31)) send_reply(d, at, 8, NULL);
    else send_reply(d, at, 0, NULL);
    break;
  case 4: {                                                           /* pacote de dados */
    unsigned pkt = get16(b + 33);
    unsigned datalen = size * 2 > 6 ? size * 2 - 6 : 0;
    if (35 + datalen + 4 > f->len) datalen = f->len > 39 ? f->len - 39 : 0;
    take_packet(d, pkt, b + 35, datalen);
    if (d->have_rsa && d->n_got == d->n_packets) send_reply(d, at, 10, NULL);
    else { unsigned q = d->have_rsa ? a_pedir(d) : d->next_wanted; pl[0] = (uint8_t)q; pl[1] = (uint8_t)(q >> 8); pl[2] = (uint8_t)d->n_got; pl[3] = (uint8_t)(d->n_got >> 8); send_reply(d, at, 9, pl); }
    break;
  }
  case 5:                                                             /* Final */
    send_reply(d, at, 11, NULL);
    if (d->have_rsa && d->n_got == d->n_packets) {
      d->final_seen = true;
      send_deauth(d, at + us2cyc(400));
      d->state = DL_DONE;
      dlog(d, "programa inteiro recebido (%u pacotes, %u repetidos)", d->n_got, d->dup_packets);
    }
    break;
  default:                                                            /* comando vazio: o cliente responde o estado em que está: com o programa inteiro, "recebi tudo" de novo a cada vez */
    if (d->have_rsa && d->n_got == d->n_packets) send_reply(d, at, 10, NULL);
    else send_reply(d, at, 0, NULL);
    break;
  }
  d->last_cmd = (uint8_t)cmd;
}

void dlplay_rx(DlPlay *d, const WifiAirFrame *f) {
  if (d->state == DL_DONE || d->state == DL_FAIL || f->len < 24 + 4) return;
  const uint8_t *b = f->data;
  unsigned fc = get16(b);
  int64_t tf = f->t0 + us2cyc(f->dur_us);
  if (fc == 0x0080) { on_beacon(d, f, tf); return; }
  if (!d->have_host) return;
  if ((fc & 0x000C) == 0x0000) { on_mgmt(d, f); return; }                      /* gerência */
  if ((fc & 0x000C) == 0x0008 && (fc & 0x0200) && !memcmp(b + 10, d->host.bssid, 6)) {   /* dados do distribuidor (FromDS) */
    static const uint8_t cmd_addr[6] = {0x03, 0x09, 0xBF, 0x00, 0x00, 0x00};
    if (!memcmp(b + 4, cmd_addr, 6)) on_cmd(d, f, tf);
  }
}
