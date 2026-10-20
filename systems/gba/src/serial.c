#include <string.h>

#include "gba.h"

/* Porta serial do GBA (SIO) ligada a outra janela (link.h). Os jogos de Pokémon trocam e lutam pelo modo multijogador de 16 bits:
 * o pai (SI = 0) começa a transferência; no fim, SIOMULTI0 tem o valor do pai e SIOMULTI1 o do filho (0xFFFF onde ninguém respondeu).
 * O pai é a janela que abriu o ponto de encontro; a outra é o filho 1.
 *
 *  - O pai manda SIO_START{t0, SIOMLT_SEND, duração}. O filho olha o próprio estado em t0: se estava em modo multijogador, participa.
 *  - Cada lado manda SIO_STATE{t, SIOMLT_SEND, em-multijogador} quando um desses muda; o pai, ao terminar, usa o estado do filho em t0.
 *  - A duração é de pelo menos 2W (a janela do lockstep garante que o filho não passa de t0 + duração antes de saber da transferência).
 * Sem par, uma transferência como pai/relógio interno termina sozinha (ninguém responde: tudo 1) e como filho nunca termina. */

enum { SIO_STATE, SIO_START };
enum { SIOMULTI = 0x120, SIOCNT = 0x128, SIOSEND = 0x12A, RCNT = 0x134 };

static uint16_t rd16(const GBA *g, uint32_t o) { return (uint16_t)(g->io[o] | g->io[o + 1] << 8); }
static void wr16(GBA *g, uint32_t o, uint16_t v) { g->io[o] = (uint8_t)v; g->io[o + 1] = (uint8_t)(v >> 8); }

static bool multi_mode(const GBA *g) { return ((rd16(g, SIOCNT) >> 12) & 3) == 2 && !(rd16(g, RCNT) & 0x8000); }
static uint64_t unit_len(uint16_t cnt) { /* um byte-de-16-bits com início e fim: 18 bits na velocidade escolhida; o pai e um filho */
  static const uint32_t baud[4] = {9600, 38400, 57600, 115200};
  return 2 * (uint64_t)(18.0 * 16777216.0 / baud[cnt & 3]);
}

static void hist_add(SioState *h, int *n, uint64_t t, uint16_t send, bool multi) {
  h[*n % SIO_HIST] = (SioState){t, send, multi};
  (*n)++;
}

static SioState hist_at(const SioState *h, int n, uint64_t t) {
  SioState best = {0, 0xFFFF, false};
  bool found = false;
  int first = n > SIO_HIST ? n - SIO_HIST : 0;
  for (int i = first; i < n; i++) {
    const SioState *s = &h[i % SIO_HIST];
    if (s->t <= t && (!found || s->t >= best.t)) { best = *s; found = true; }
  }
  if (!found && n > first) best = h[first % SIO_HIST];
  return best;
}

static bool peer_multi(const GBA *g) {
  return g->sio_pn > 0 && g->sio_peer[(g->sio_pn - 1) % SIO_HIST].multi;
}

/* SIOCNT como o jogo lê: bit 2 = SI (filho), bit 3 = SD (todos prontos), bits 4-5 = o número do aparelho, bit 7 = em andamento. */
uint8_t sio_read_cnt(GBA *g) {
  uint8_t v = g->io[SIOCNT] & 0x83;
  if (multi_mode(g) && link_connected(&g->link)) {
    bool child = !g->link.host;
    if (child) v |= 4;
    if (peer_multi(g)) v |= 8;
    if (child && g->sio_had_xfer) v |= 1 << 4;
  }
  return v;
}

static void publish_state(GBA *g, uint64_t t) {
  uint16_t send = rd16(g, SIOSEND);
  bool multi = multi_mode(g);
  g->sio_last_send = send;
  g->sio_last_multi = multi;
  hist_add(g->sio_hist, &g->sio_hn, t, send, multi);
  link_send(&g->link, LINK_DATA + SIO_STATE, t, send, multi, 0);
}

static void finish_multi(GBA *g, uint16_t parent, uint16_t child) {
  wr16(g, SIOMULTI, parent);
  wr16(g, SIOMULTI + 2, child);
  wr16(g, SIOMULTI + 4, 0xFFFF);
  wr16(g, SIOMULTI + 6, 0xFFFF);
  g->io[SIOCNT] &= 0x7F; /* fim: o bit de em andamento cai */
  g->sio_had_xfer = true;
  if (rd16(g, SIOCNT) & 0x4000) gba_raise_irq(g, IRQ_SERIAL);
}

/* Sem par: o que o aparelho faria com o cabo sem ninguém no outro lado. */
void sio_nolink_done(GBA *g) {
  g->sio_nolink_end = 0;
  uint16_t cnt = rd16(g, SIOCNT);
  if (!(cnt & 0x80)) return;
  if (multi_mode(g)) finish_multi(g, rd16(g, SIOSEND), 0xFFFF);
  else { /* modo normal com relógio interno: os bits que entram são todos 1 */
    if (cnt & 0x1000) wr16(g, SIOMULTI, 0xFFFF), wr16(g, SIOMULTI + 2, 0xFFFF);
    else g->io[SIOSEND] = 0xFF;
    g->io[SIOCNT] &= 0x7F;
    if (cnt & 0x4000) gba_raise_irq(g, IRQ_SERIAL);
  }
}

/* Chamado depois de cada escrita nos registradores 0x120 a 0x135. */
void sio_written(GBA *g) {
  uint16_t cnt = rd16(g, SIOCNT);
  bool linked = link_connected(&g->link);
  if (linked && (rd16(g, SIOSEND) != g->sio_last_send || multi_mode(g) != g->sio_last_multi)) publish_state(g, link_time(&g->link, g->cycles));
  bool busy = g->sio_parent || g->sio_child || g->sio_nolink_end;
  if (!(cnt & 0x80) || busy) {
    if (!(cnt & 0x80) && busy) { g->sio_parent = g->sio_child = false; g->sio_nolink_end = 0; } /* o jogo cancelou */
    return;
  }
  if (multi_mode(g) && linked) {
    if (g->link.host) { /* pai: começa a transferência */
      uint64_t t = link_time(&g->link, g->cycles), len = unit_len(cnt);
      if (len < 2 * g->link.window) len = 2 * g->link.window;
      g->sio_parent = true;
      g->sio_t0 = t;
      g->sio_end = t + len;
      g->sio_parent_send = rd16(g, SIOSEND);
      link_send(&g->link, LINK_DATA + SIO_START, t, g->sio_parent_send, (uint32_t)len, 0);
    } else g->io[SIOCNT] &= 0x7F; /* filho: o bit 7 é só de leitura */
    return;
  }
  if (multi_mode(g) || (cnt & 1)) { /* sem par: pai ou relógio interno terminam sozinhos */
    uint64_t dur = multi_mode(g) ? unit_len(cnt) : ((cnt & 2) ? 8 : 64) * ((cnt & 0x1000) ? 32 : 8);
    g->sio_nolink_end = g->cycles + dur;
  }
  /* relógio externo sem par: nunca termina */
}

static void handle(GBA *g, const LinkMsg *m) {
  switch (m->type - LINK_DATA) {
  case SIO_STATE: hist_add(g->sio_peer, &g->sio_pn, m->t, (uint16_t)m->a, m->b != 0); break;
  case SIO_START: {
    SioState mine = hist_at(g->sio_hist, g->sio_hn, m->t);
    if (!g->link.host && mine.multi && !g->sio_child) {
      g->sio_child = true;
      g->sio_end = m->t + m->b;
      g->sio_parent_send = (uint16_t)m->a;
      g->sio_child_send = mine.send;
      g->io[SIOCNT] |= 0x80; /* o filho fica "em andamento" enquanto o pai transfere */
    }
    break;
  }
  default: break;
  }
}

static void unlink_now(GBA *g) {
  if (g->sio_parent) g->sio_nolink_end = g->cycles + 64; /* a transferência vira "sem par" */
  if (g->sio_child) g->io[SIOCNT] &= 0x7F;
  g->sio_parent = g->sio_child = false;
  g->sio_linked = false;
}

/* Chamado antes de cada instrução enquanto a conexão está ligada. true = esperar o par (janela do lockstep). */
bool sio_link_step(GBA *g) {
  Link *l = &g->link;
  g->link_waiting = false;
  if (l->state != LINK_CONNECTED) {
    if (g->sio_linked) unlink_now(g);
    return false;
  }
  if (!g->sio_linked) { /* acabou de conectar: o tempo do link começa agora */
    g->sio_linked = true;
    g->sio_parent = g->sio_child = false;
    g->sio_hn = g->sio_pn = 0;
    g->sio_polled = 0;
    g->sio_had_xfer = false;
    publish_state(g, 0);
  }
  uint64_t lt = link_time(l, g->cycles);
  link_publish(l, g->cycles, false);
  if (lt - g->sio_polled >= l->window / 4 || link_blocked(l, g->cycles)) { g->sio_polled = lt; link_poll(l, g->cycles); }
  LinkMsg m;
  while (l->state == LINK_CONNECTED && link_pop(l, &m)) handle(g, &m);
  if (l->state != LINK_CONNECTED) { unlink_now(g); return false; }
  if (g->sio_parent && lt >= g->sio_end) {
    SioState p = hist_at(g->sio_peer, g->sio_pn, g->sio_t0);
    g->sio_parent = false;
    finish_multi(g, g->sio_parent_send, p.multi ? p.send : 0xFFFF);
  }
  if (g->sio_child && lt >= g->sio_end) {
    g->sio_child = false;
    finish_multi(g, g->sio_parent_send, g->sio_child_send);
  }
  if (link_blocked(l, g->cycles)) {
    link_publish(l, g->cycles, true);
    g->link_waiting = true;
    return true;
  }
  return false;
}
