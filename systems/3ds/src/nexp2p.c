/* A conversa direta entre os jogos pela internet, quando um cifra as mensagens e o outro não.
 *
 * Omega Ruby e Alpha Sapphire cifram o que mandam ao outro console com a chave da sala. X e Y, como vieram no cartucho, mandam tudo aberto: no aparelho, só uma atualização os deixava
 * jogar com os outros dois. Aqui quem traduz é a janela que envia: decifra o que vai para X e Y e cifra o que vai para Omega Ruby e Alpha Sapphire. Os tamanhos não mudam.
 *
 * O pacote é o PRUDP versão 1 (página "PRUDP Protocol" da documentação pública do NEX), e a cifra é RC4:
 *  - mensagem com garantia de entrega: um fluxo contínuo por sentido, na ordem dos números. A chave é a da sala, com o byte 16 somado ao número da sessão de quem envia (medido na memória
 *    do Omega Ruby e conferido com as mensagens dele); nos outros canais, a primeira metade muda como na documentação;
 *  - mensagem sem garantia: cada pacote tem a sua chave, tirada da chave da sala, do número do pacote e da sessão.
 * Quem muda o conteúdo tem de assinar o pacote de novo. A assinatura da conversa direta é o MD5 do cabeçalho (a partir do byte 6), de quatro zeros, da assinatura que o outro lado deu à
 * conexão, das opções, do conteúdo e da chave da sala (medido no Omega Ruby e no Alpha Sapphire, vendo o que o jogo passa ao MD5). */
#include <stdlib.h>
#include <string.h>

#include "digest.h"
#include "nex.h"
#include "n3ds.h"
#include "soc.h"

enum { HEAD = 30, KEY = 32, FLOWS = 16, CHANNELS = 2, PAST = 32, QUIET = 600 /* quadros sem mensagem: confere se a sala ainda é a mesma */ };
enum { T_SYN = 0, T_CONNECT = 1, T_DATA = 2, T_USER = 5, O_CONNECTION = 1, SIG = 16, F_ACK = 1, F_RELIABLE = 2, F_MULTI_ACK = 0x200 };

/* um sentido de uma conversa. Um pacote repetido usa a mesma parte do fluxo de antes, por isso o estado de cada um dos últimos fica guardado */
typedef struct { bool ready; Rc4 now; struct { bool used; uint16_t seq; Rc4 at; } past[PAST]; uint32_t next; } Stream;
typedef struct { bool used, change, ready; int seat; uint16_t from, to; uint8_t session; uint8_t key[KEY]; uint32_t last; uint64_t frame; Stream ch[CHANNELS]; } Flow;
typedef struct { bool used; int seat; uint16_t mine, theirs; uint8_t src, dst, sig[SIG]; uint32_t last; } Link; /* a assinatura que o outro lado deu a uma conexão */
struct NexP2p { Flow f[FLOWS]; Link l[FLOWS]; uint32_t clock; };

static struct NexP2p *get(N3DS *n) { if (!n->nexp2p) n->nexp2p = calloc(1, sizeof *n->nexp2p); return n->nexp2p; }
/* o tamanho do pacote PRUDP versão 1 que começa aqui; 0 = não há um inteiro. O jogo às vezes junta vários no mesmo datagrama */
static uint32_t packet(const uint8_t *d, uint32_t len) {
  if (len < HEAD || len > SOC_DGRAM_MAX || d[0] != 0xEA || d[1] != 0xD0 || d[2] != 1) return 0;
  uint32_t size = HEAD + d[3] + (uint32_t)(d[4] | d[5] << 8);
  return size <= len ? size : 0;
}

static Link *link_of(struct NexP2p *p, int seat, uint16_t mine, uint16_t theirs, uint8_t src, uint8_t dst, bool make) {
  Link *old = &p->l[0];
  for (int i = 0; i < FLOWS; i++) {
    Link *q = &p->l[i];
    if (q->used && q->seat == seat && q->mine == mine && q->theirs == theirs && q->src == src && q->dst == dst) return q;
    if (!q->used || (old->used && q->last < old->last)) old = q;
  }
  if (!make) return NULL;
  *old = (Link){.used = true, .seat = seat, .mine = mine, .theirs = theirs, .src = src, .dst = dst};
  return old;
}
static void hear_one(N3DS *n, int seat, uint16_t from, uint16_t to, const uint8_t *d) {
  static const uint8_t NONE[SIG];
  if ((d[8] & 15) > T_CONNECT) return;
  struct NexP2p *p = get(n);
  if (!p) return;
  for (uint32_t i = HEAD, end = HEAD + d[3]; i + 2 <= end && i + 2 + d[i + 1] <= end; i += 2u + d[i + 1]) {
    if (d[i] != O_CONNECTION || d[i + 1] != SIG || !memcmp(d + i + 2, NONE, SIG)) continue;
    Link *q = link_of(p, seat, to, from, d[6], d[7], true);
    memcpy(q->sig, d + i + 2, SIG);
    q->last = ++p->clock;
  }
}
void nexp2p_heard(N3DS *n, int seat, uint16_t from, uint16_t to, const uint8_t *d, uint32_t len) {
  for (uint32_t k; (k = packet(d, len)) != 0; d += k, len -= k) hear_one(n, seat, from, to, d);
}
static void sign(const uint8_t *conn, const uint8_t key[KEY], uint8_t *d, uint32_t len) {
  uint8_t b[SOC_DGRAM_MAX + 64];
  uint32_t at = 0;
  memcpy(b, d + 6, 8); at = 8;
  memset(b + at, 0, 4); at += 4;
  memcpy(b + at, conn, SIG); at += SIG;
  memcpy(b + at, d + HEAD, len - HEAD); at += len - HEAD;
  memcpy(b + at, key, KEY); at += KEY;
  md5(b, at, d + 14);
}

static void stream_run(Flow *f, uint32_t channel, uint16_t seq, uint8_t *d, uint32_t len) {
  Stream *s = &f->ch[channel];
  if (!s->ready) {
    uint8_t k[KEY];
    memcpy(k, f->key, KEY);
    for (uint32_t c = 0; c < channel; c++) for (int i = 0; i < KEY / 2; i++) k[i] = (uint8_t)(k[i] + KEY / 2 + 1 - i);
    k[KEY / 2] = (uint8_t)(k[KEY / 2] + f->session);
    rc4_init(&s->now, k, KEY);
    s->ready = true;
  }
  for (int i = 0; i < PAST; i++) if (s->past[i].used && s->past[i].seq == seq) { Rc4 r = s->past[i].at; rc4_run(&r, d, len); return; }
  int i = (int)(s->next++ % PAST);
  s->past[i].used = true; s->past[i].seq = seq; s->past[i].at = s->now;
  rc4_run(&s->now, d, len);
}
static void packet_run(const Flow *f, uint16_t seq, uint8_t *d, uint32_t len) {
  static const uint8_t SALT[2][8] = {{0x18, 0xD8, 0x23, 0x34, 0x37, 0xE4, 0xE3, 0xFE}, {0x23, 0x3E, 0x60, 0x01, 0x23, 0xCD, 0xAB, 0x80}};
  uint8_t k[KEY], b[KEY + 8];
  Rc4 r;
  memcpy(b, f->key, KEY);
  for (int i = 0; i < 2; i++) { memcpy(b + KEY, SALT[i], 8); md5(b, sizeof b, k + 16 * i); }
  k[0] = (uint8_t)(k[0] + seq); k[1] = (uint8_t)(k[1] + (seq >> 8)); k[KEY - 1] = (uint8_t)(k[KEY - 1] + f->session);
  rc4_init(&r, k, KEY);
  rc4_run(&r, d, len);
}

static void send_one(N3DS *n, int seat, uint16_t from, uint16_t to, uint8_t *d, uint32_t len) {
  uint32_t opt = d[3], size = d[4] | (uint32_t)d[5] << 8, flags = (uint32_t)(d[8] | d[9] << 8) >> 4, type = d[8] & 15;
  uint16_t seq = (uint16_t)(d[12] | d[13] << 8);
  struct NexP2p *p = get(n);
  if (!p) return;
  if ((type != T_DATA && type != T_USER) || flags & (F_ACK | F_MULTI_ACK) || !size) return;
  Flow *f = NULL, *old = &p->f[0];
  for (int i = 0; i < FLOWS && !f; i++) {
    Flow *q = &p->f[i];
    if (q->used && q->seat == seat && q->from == from && q->to == to && q->session == d[10]) f = q;
    if (!q->used || (old->used && q->last < old->last)) old = q;
  }
  if (f && f->ready && n->frames - f->frame > QUIET) { /* o silêncio sozinho não diz nada: na sala de quatro os jogos passam minutos calados na mesma conversa, e a cifra dela continua de onde parou. Só outra sala é outra conversa */
    uint8_t key[KEY];
    bool known = false;
    nexgame_translate(n, seat, key, &known);
    if (known && memcmp(key, f->key, KEY)) { old = f; f = NULL; }
  }
  if (!f) {
    f = old;
    memset(f, 0, sizeof *f);
    f->used = true; f->seat = seat; f->from = from; f->to = to; f->session = d[10];
  }
  if (!f->ready) f->change = nexgame_translate(n, seat, f->key, &f->ready); /* enquanto os dois não estão na mesma sala, não há o que decidir */
  f->last = ++p->clock; f->frame = n->frames;
  const Link *to_them = link_of(p, seat, from, to, d[7], d[6], false);
  if (!f->change || !to_them) return;
  if (!(flags & F_RELIABLE)) packet_run(f, seq, d + HEAD + opt, size);
  else if (d[11] < CHANNELS) stream_run(f, d[11], seq, d + HEAD + opt, size);
  else return;
  sign(to_them->sig, f->key, d, len);
}
void nexp2p_send(N3DS *n, int seat, uint16_t from, uint16_t to, uint8_t *d, uint32_t len) {
  for (uint32_t k; (k = packet(d, len)) != 0; d += k, len -= k) send_one(n, seat, from, to, d, k);
}
void nexp2p_free(N3DS *n) { free(n->nexp2p); n->nexp2p = NULL; }
