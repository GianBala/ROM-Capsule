#include <stdio.h>
#include <string.h>

#include "gb.h"

/* Porta serial do Game Boy ligada a outra janela (link.h): o cabo link. Um lado é o mestre (relógio interno, SC = 0x81) e o outro o escravo
 * (relógio externo, SC = 0x80); cada transferência troca um byte nos dois sentidos e termina com a interrupção serial.
 *
 *  - O mestre manda SER_START{t0, byte, duração}. O escravo olha o próprio estado em t0: se estava armado (SC = 0x80), recebe o byte e
 *    completa em t0 + duração. Se não estava, nada acontece.
 *  - Cada lado manda SER_STATE{t, SB, armado} sempre que escreve em SB ou SC. Quando o mestre completa, usa o que o par tinha em t0: armado,
 *    devolve o SB dele; senão, 0xFF (a linha fica no nível alto, como no aparelho sem cabo).
 *  - A duração é de pelo menos 2W: a janela do lockstep garante que o escravo nunca já passou de t0 + duração quando recebe o SER_START. */

enum { SER_STATE, SER_START };

static void hist_add(SerState *h, int *n, uint64_t t, uint8_t sb, bool armed) {
  h[*n % SER_HIST] = (SerState){t, sb, armed};
  (*n)++;
}

/* o estado em t: o último registrado até t (ou o mais antigo guardado, se t for mais velho que o histórico) */
static SerState hist_at(const SerState *h, int n, uint64_t t) {
  SerState best = {0, 0xFF, false};
  bool found = false;
  int first = n > SER_HIST ? n - SER_HIST : 0;
  for (int i = first; i < n; i++) {
    const SerState *s = &h[i % SER_HIST];
    if (s->t <= t && (!found || s->t >= best.t)) { best = *s; found = true; }
  }
  if (!found && n > first) best = h[first % SER_HIST];
  return best;
}

#ifdef LAN_TRACE
#include <stdlib.h>
static uint32_t tfase[256];
#define TFASE(g) (uint32_t)((g)->io[0x44] * 456 + (g)->ppu_dot)
#define TGUARDA(s, v) tfase[(s) & 255] = (v)
#define TMOSTRA(s, ok) fprintf(stderr, "FASE %u quadro %llu dif %d %s\n", (unsigned)(s), (unsigned long long)(g->dots / 70224), (int)((TFASE(g) + 70224 - tfase[(s) & 255]) % 70224), (ok) ? "ok" : "perdeu")
#else
#define TFASE(g) 0u
#define TGUARDA(s, v) (void)0
#define TMOSTRA(s, ok) (void)0
#endif
static void ser_lan_start(GB *g, uint64_t len);
static bool is_armed(const GB *g) { return (g->io[2] & 0x81) == 0x80; }
static uint64_t xfer_len(const GB *g, uint8_t sc) {
  uint64_t len = (sc & 2) && g->cgb ? 128 : 4096; /* o Color tem o relógio rápido (262144 Hz) */
  if (len < 2 * g->link.window) len = 2 * g->link.window;
  return len;
}

static void publish_state(GB *g, uint64_t t) {
  if (g->link.lan) return; /* pela rede local o outro só pergunta quando começa uma transferência */
  hist_add(g->ser_hist, &g->ser_hn, t, g->io[1], is_armed(g));
  link_send(&g->link, LINK_DATA + SER_STATE, t, g->io[1], is_armed(g), 0);
}

void serial_sb_write(GB *g, uint8_t v) {
  (void)v;
  if (link_connected(&g->link)) publish_state(g, link_time(&g->link, g->dots));
}

void serial_sc_write(GB *g, uint8_t v) {
  bool master = (v & 0x81) == 0x81;
  if (!link_connected(&g->link)) {
    if (master) g->serial_cnt = 4096 / 4; /* sem par: 8 bits a 8192 Hz, depois o SB lê 0xFF */
    return;
  }
  uint64_t t = link_time(&g->link, g->dots);
  publish_state(g, t);
  if (!master) return;
  uint64_t len = xfer_len(g, v);
  if (g->link.lan) { ser_lan_start(g, len); return; }
  g->ser_master = true;
  g->ser_t0 = t;
  g->ser_end = t + len;
  link_send(&g->link, LINK_DATA + SER_START, t, g->io[1], (uint32_t)len, TFASE(g));
}

static void complete(GB *g, uint8_t in, uint64_t t) {
  g->io[1] = in;
  g->io[2] &= 0x7F;
  g->io[0x0F] |= 8; /* interrupção serial */
  publish_state(g, t);
}

static void handle(GB *g, const LinkMsg *m) {
  switch (m->type - LINK_DATA) {
  case SER_STATE: hist_add(g->ser_peer, &g->ser_pn, m->t, (uint8_t)m->a, m->b != 0); break;
  case SER_START: /* o escravo só decide se estava armado quando chegar ao instante t0 (serial_link_step): antes disso o estado dele em t0 ainda não é o final */
    if (g->ser_qn < SER_QN) g->ser_q[g->ser_qn++] = (SerPending){m->t, m->b, (uint8_t)m->a};
    TGUARDA(m->t / 64, m->c);
    break;
  default: break;
  }
}

/* A conexão acabou (ou nunca existiu): transferências pendentes viram "sem par". */
static void unlink_now(GB *g) {
  if (g->ser_master) g->serial_cnt = 4096 / 4 / 2;
  g->ser_master = g->ser_slave = false;
  g->ser_qn = 0;
  g->ser_linked = false;
}

#include "gb_lan.inc"

/* Chamado antes de cada instrução enquanto a conexão está ligada. true = o par ainda não chegou ao tempo que a janela permite: parar. */
bool serial_link_step(GB *g) {
  Link *l = &g->link;
  g->link_waiting = false;
  if (l->lan) return ser_lan_step(g);
  if (l->state != LINK_CONNECTED) {
    if (g->ser_linked) unlink_now(g);
    if (l->state == LINK_OFF && !l->enabled) return false;
    return false;
  }
  if (!g->ser_linked) { /* acabou de conectar: o tempo do link começa agora */
#ifdef LAN_TRACE
    if (getenv("POKE_FASE") && l->host) l->base += (uint64_t)atoi(getenv("POKE_FASE"));
#endif
    g->ser_linked = true;
    g->ser_master = g->ser_slave = false;
    g->ser_qn = 0;
    g->ser_hn = g->ser_pn = 0;
    g->ser_polled = 0;
    publish_state(g, 0);
  }
  uint64_t lt = link_time(l, g->dots);
  link_publish(l, g->dots, false);
  if (lt - g->ser_polled >= l->window / 4 || link_blocked(l, g->dots)) { g->ser_polled = lt; link_poll(l, g->dots); } /* parado na janela, lê sempre: é por aí que o par destrava */
  LinkMsg m;
  while (l->state == LINK_CONNECTED && link_pop(l, &m)) handle(g, &m);
  if (l->state != LINK_CONNECTED) { unlink_now(g); return false; }
  if (g->ser_master && lt >= g->ser_end) {
    SerState p = hist_at(g->ser_peer, g->ser_pn, g->ser_t0);
    g->ser_master = false;
    complete(g, p.armed ? p.sb : 0xFF, lt);
  }
  /* O escravo trata as partidas do mestre na ordem: quando o tempo dele chega a t0 ele vê se estava armado (o mesmo estado em t0 que o mestre consultou) e, se estava, completa em t0 + duração, se
   * ainda armado. Uma partida que chega com a anterior em curso espera na fila: antes ela era descartada, e o byte sumia (o grupo trocado na primeira geração saía com os bytes deslocados). */
  for (;;) {
    if (g->ser_slave) {
      if (lt < g->ser_slave_end) break;
      g->ser_slave = false;
      if (g->io[2] & 0x80) complete(g, g->ser_slave_in, lt); /* o jogo pode ter desarmado no meio: então não houve transferência */
      continue;
    }
    if (!g->ser_qn || lt < g->ser_q[0].t0) break;
    SerPending p = g->ser_q[0];
    memmove(g->ser_q, g->ser_q + 1, (size_t)(--g->ser_qn) * sizeof g->ser_q[0]);
    TMOSTRA(p.t0 / 64, hist_at(g->ser_hist, g->ser_hn, p.t0).armed);
    if (hist_at(g->ser_hist, g->ser_hn, p.t0).armed) { g->ser_slave = true; g->ser_slave_end = p.t0 + p.len; g->ser_slave_in = p.in; }
  }
  if (link_blocked(l, g->dots)) {
    link_publish(l, g->dots, true);
    g->link_waiting = true;
    return true;
  }
  return false;
}
