#include <stdio.h>
#include <stdlib.h>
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

enum { SIO_STATE, SIO_START, SIO_REPLY };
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
  if (g->sio_linked && (rd16(g, 0x202) & 0x80)) g->lan.lost++; /* a interrupção da palavra anterior ainda não foi atendida: esta se perde */
#ifdef LAN_TRACE
  static FILE *tf; static int tried;
  if (!tried) { tried = 1; const char *e = getenv("LAN_TRACE"); if (e) { char b[600]; snprintf(b, sizeof b, "%s-%c.txt", e, g->link.host ? 'h' : 'c'); tf = fopen(b, "w"); } }
  if (tf) fprintf(tf, "%u %u %u %04x %04x %04x %llu %d %d\n", g->lan.seq, g->lan.src & 3, g->lan.src >> 2, parent, child, rd16(g, SIOSEND), (unsigned long long)(g->cycles - g->lan.off), (rd16(g, 0x202) >> 7) & 1, g->link.host ? g->lan.blk_i : 0);
#endif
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

/* ---- PROTÓTIPO: o cabo pela rede local ----
 *
 * Os passos travados (abaixo) exigem que o tempo de cada lado chegue ao outro a cada 30 µs, o que uma rede não faz. Aqui cada lado só espera quando precisa do outro:
 *  - o pai manda SIO_START{t0, valor, duração, número} e segue; só ao completar (t0 + duração, 0,3 ms do jogo) é que precisa da resposta, e aí para até ela chegar: uma ida e volta por transferência;
 *  - o filho prende o tempo dele ao do pai na primeira partida e anda logo atrás: nunca passa do último tempo que o pai informou, então uma partida nunca chega tarde. No instante t0 ele lê
 *    o próprio SIOMLT_SEND, responde SIO_REPLY e completa em t0 + duração, como no aparelho;
 *  - fora do modo multijogador (o jogo fora da sala de conexão) ninguém espera por uma palavra; mas, até 2 min depois da última, nenhum passa muito à frente do outro: os jogos fecham e reabrem o cabo
 *    ao trocar de tela, e se um dos computadores engasga nessa hora o outro chegaria segundos antes e desistiria ("Communication error"). */
enum { LAN_QUANTUM = 8192 };

/* A folga. O protocolo dos jogos (os cinco têm o mesmo) manda por quadro um bloco de 9 palavras: a 0 é a soma do que se recebeu no bloco anterior, que cada lado compara com a sua, e as
 * outras 8 são um comando de cada jogador. Cada jogo lê de volta até o que ele mesmo mandou, e só age com o que volta. Então entregar aos dois lados o bloco de `d` quadros atrás (o mesmo par de
 * palavras nos dois, na mesma transferência) só acrescenta `d` quadros entre o botão e a resposta, e a resposta do outro tem `d` quadros para atravessar a rede: ninguém para.
 * O pai decide e diz ao filho de onde sai cada transferência:
 *   LAN_NOW   as duas palavras de agora (espera a rede: é o que vale até o protocolo ser reconhecido)
 *   LAN_ECHO  a palavra 0: cada um recebe a sua de volta; as duas são a soma do mesmo bloco entregue
 *   LAN_ZERO  um bloco vazio, que os jogos ignoram; cada um aumenta a folga em 1
 *   LAN_PAST  a transferência de k atrás
 * O reconhecimento é pelo próprio fio: blocos de exatas 9 palavras cuja palavra 0 é a soma do bloco anterior. Qualquer coisa fora disso volta para LAN_NOW. */
enum { LAN_NOW, LAN_ECHO, LAN_ZERO, LAN_PAST };
enum { LAN_REST = 8000 };
enum { LAN_CONF = 4, LAN_GAP = 40000 };
enum { SIO_NEAR = 8 };
static const uint64_t LAN_NEAR = 120ull * CPU_HZ, LAN_AHEAD_CHILD = 6ull * FRAME_CYCLES, LAN_AHEAD_PARENT = 12ull * FRAME_CYCLES; /* o pai conta com a folga: até 6 quadros o filho já anda atrás */

static void lan_reset(GBA *g) {
  LanSio *n = &g->lan;
  if (n->d) n->resets++;
  n->d = n->conf = 0;
  n->blk_good = false;
  n->conf_us = 0;
}

/* O filho: quando a próxima palavra da fila pode começar. No instante dela; mas se ele ficou para trás (o mesmo DMA longo), uma de cada vez, com tempo para o jogo atender a interrupção da
 * anterior e escrever a resposta: juntas, uma se perderia ("Communication error"). O cabo local já faz assim. */
static uint64_t lan_due(GBA *g) {
  LanSio *n = &g->lan;
  uint64_t at = n->q[0].t0 + n->off;
  if (n->last_end && at < n->last_end + LAN_REST) at = n->last_end + LAN_REST;
  if (at <= g->cycles && n->last_end && (rd16(g, 0x202) & 0x80) && g->cycles - n->last_end < 60000) at = g->cycles + 256;
  return at;
}

static uint32_t lan_plan(GBA *g, uint16_t v) {
  LanSio *n = &g->lan;
  bool first = g->cycles - n->blk_t > LAN_GAP;
  /* reconhecido o protocolo, vale a contagem: o jogo do pai pode parar no meio de um bloco (limpar a VRAM por DMA leva 98 mil ciclos, o tempo de 5 palavras) */
  if (n->conf >= LAN_CONF) first = n->blk_i == 8;
  n->blk_t = g->cycles;
  if (first) {
    if (n->blk_i != 8) lan_reset(g); /* o bloco anterior não teve 9 palavras */
    if (n->blk_good && v == n->blk_sum && v != 0xB9A0) n->conf++; /* 0xB9A0: a saudação do começo da conexão */
    else lan_reset(g);
    n->blk_good = true;
    n->blk_i = 0;
    n->blk_sum = 0;
    n->blk_zero = false;
    if (n->conf >= LAN_CONF) {
      if (!n->want) { double w = n->conf_us / (9.0 * n->conf); n->want = w > 2500 ? 2 : 1; } /* a ida e volta medida enquanto se esperava */
      if (n->d < n->want) { n->blk_zero = true; n->d++; }
    }
    return n->d ? LAN_ECHO : LAN_NOW;
  }
  if (++n->blk_i > 8) { lan_reset(g); n->blk_i = 100; }
  if (!n->d) return LAN_NOW;
  return n->blk_zero ? LAN_ZERO : LAN_PAST | (uint32_t)(9 * n->d) << 2;
}

/* as palavras que a transferência `seq` entrega; false = a do outro ainda não chegou */
static bool lan_words(LanSio *n, uint32_t seq, uint32_t src, bool host, uint16_t *m, uint16_t *c) {
  uint32_t s = (src & 3) == LAN_PAST ? seq - (src >> 2) : seq;
  int i = (int)(s % LAN_RING);
  bool ok = n->ring[i].seq == s;
  *m = ok ? n->ring[i].m : 0xFFFF;
  *c = ok && n->ring[i].have ? n->ring[i].c : 0xFFFF;
  if ((src & 3) == LAN_ZERO) { *m = *c = 0; return true; }
  if ((src & 3) == LAN_ECHO) { if (host) *c = *m; else *m = *c; return true; }
  return !ok || n->ring[i].have;
}

static void lan_start(GBA *g, uint64_t len) {
  LanSio *n = &g->lan;
  g->sio_parent = true;
  g->sio_t0 = g->cycles;
  g->sio_end = g->cycles + len;
  g->sio_parent_send = rd16(g, SIOSEND);
  n->need = peer_multi(g) || n->d; /* com folga, o que já foi mandado antes de o outro fechar o cabo ainda é entregue: este jogo o fecha no mesmo bloco, uns quadros depois */
  n->next = g->sio_end;
  n->seq++;
  n->nx++;
  if (!n->need) { lan_reset(g); n->blk_i = 100; g->link.cork = false; link_flush(&g->link); return; }
  n->src = lan_plan(g, g->sio_parent_send);
  int i = (int)(n->seq % LAN_RING);
  n->ring[i].seq = n->seq; n->ring[i].m = g->sio_parent_send; n->ring[i].c = 0xFFFF; n->ring[i].have = false;
  g->link.cork = n->d > 0;
  link_send(&g->link, LINK_DATA + SIO_START, g->cycles, g->sio_parent_send | n->src << 16, (uint32_t)len, n->seq);
  n->pub = g->cycles;
}

static void lan_handle(GBA *g, const LinkMsg *m) {
  LanSio *n = &g->lan;
  int i = (int)(m->c % LAN_RING);
  switch (m->type - LINK_DATA) {
  case SIO_STATE: hist_add(g->sio_peer, &g->sio_pn, m->t, (uint16_t)m->a, m->b != 0); break;
  case SIO_START:
    if (g->link.host || m->b == 0 || m->b > 1000000) break;
    if (n->qn == LAN_SIO_Q) { link_close(&g->link, TR(g->link.lang, "Connection lost (queue full)", "Conexão perdida (fila cheia)")); break; }
    n->q[n->qn].t0 = m->t; n->q[n->qn].seq = m->c; n->q[n->qn].len = m->b; n->q[n->qn].src = m->a >> 16; n->q[n->qn++].send = (uint16_t)m->a;
    if (m->t + m->b > n->peer_t) n->peer_t = m->t + m->b; /* com esta em curso, a próxima não começa antes do fim dela */
    break;
  case SIO_NEAR:
    if (!g->link.host) break;
    n->near_t = m->t - ((uint64_t)m->a | (uint64_t)m->b << 32);
    n->near_ok = true;
    break;
  case SIO_REPLY:
    if (!g->link.host || n->ring[i].seq != m->c || n->ring[i].have) break;
    n->ring[i].have = true;
    n->ring[i].c = m->b ? (uint16_t)m->a : 0xFFFF;
    if (!m->b) { if (!n->d) { lan_reset(g); n->blk_i = 100; } } /* o outro jogo saiu do modo multijogador */
    else if (n->d && n->ring[i].m != n->ring[i].c && m->b == 2) n->echo_bad++;
    break;
  default: break;
  }
}

static void lan_unlink(GBA *g) {
  if (g->sio_child) g->io[SIOCNT] &= 0x7F;
  if (g->sio_parent) g->sio_nolink_end = g->cycles + 64;
  g->sio_parent = g->sio_child = g->sio_linked = false;
  g->lan.qn = 0;
  g->lan.aligned = g->lan.need = false;
}

/* how: 0 = fora do modo multijogador, 1 = a palavra, 2 = a palavra de conferência de um bloco com folga */
static void lan_reply(GBA *g, uint32_t seq, uint16_t v, int how) { link_send(&g->link, LINK_DATA + SIO_REPLY, g->cycles, v, (uint32_t)how, seq); }

/* o filho: false = pode seguir até n->next */
static bool lan_child(GBA *g) {
  LanSio *n = &g->lan;
  uint64_t now = g->cycles;
  bool multi = multi_mode(g);
  for (;;) {
    if (g->sio_child) {
      if (now < g->sio_end) break;
      g->sio_child = false;
      uint16_t m, c;
      lan_words(n, n->seq, n->src, false, &m, &c);
      finish_multi(g, m, c);
      n->last_end = n->last = now;
      continue;
    }
    if (!n->qn) break;
    uint64_t t0 = n->q[0].t0, lt = now - n->off; /* sem had_off ainda não vale */
    if (multi) {
      /* a primeira prende o tempo; depois, só se um dos dois ficou muito para trás (menu aberto, por exemplo): um cabo que fecha e reabre continua no mesmo tempo */
      if (!n->had_off || t0 > lt + 16 * (uint64_t)FRAME_CYCLES || lt > t0 + n->q[0].len + 8 * (uint64_t)FRAME_CYCLES || (!n->aligned && lt > t0)) { n->off = now - t0; n->had_off = true; lt = t0; }
      n->aligned = true;
      if (now < lan_due(g)) break;
      if (lt > t0 && lt - t0 > n->late_max) n->late_max = lt - t0;
      g->sio_child = true;
      uint64_t from = t0 + n->off;
      if (n->last_end && from < n->last_end + LAN_REST) from = n->last_end + LAN_REST;
      g->sio_end = from + n->q[0].len;
      g->sio_parent_send = n->q[0].send;
      g->sio_child_send = rd16(g, SIOSEND);
      g->io[SIOCNT] |= 0x80;
      n->nx++;
      n->seq = n->q[0].seq;
      n->src = n->q[0].src;
      int i = (int)(n->seq % LAN_RING);
      n->ring[i].seq = n->seq; n->ring[i].m = g->sio_parent_send; n->ring[i].c = g->sio_child_send; n->ring[i].have = true;
      n->d = (n->src & 3) == LAN_PAST ? (int)(n->src >> 2) / 9 : (n->src & 3) == LAN_NOW ? 0 : n->d;
      if (g->link.cork != ((n->src & 3) != LAN_NOW)) { link_flush(&g->link); g->link.cork = (n->src & 3) != LAN_NOW; }
      lan_reply(g, n->seq, g->sio_child_send, (n->src & 3) == LAN_ECHO ? 2 : 1);
    } else { lan_reply(g, n->q[0].seq, 0xFFFF, 0); n->aligned = false; }
    memmove(&n->q[0], &n->q[1], (size_t)(--n->qn) * sizeof n->q[0]);
  }
  /* o pai saiu do modo multijogador: só vale quando o filho chega àquele instante, depois das palavras que ainda estão na fila (soltá-lo antes as entregava todas juntas) */
  if (!multi || (!peer_multi(g) && !n->qn && !g->sio_child && (!n->aligned || now - n->off >= g->sio_peer[(g->sio_pn - 1) % SIO_HIST].t))) n->aligned = false;
  n->next = now + LAN_QUANTUM;
  if (g->sio_child && g->sio_end < n->next) n->next = g->sio_end;
  if (n->aligned) {
    uint64_t lim = n->peer_t + n->off; /* nem um ciclo além: uma partida que chegasse tarde encurtaria o intervalo até a palavra seguinte, e o jogo perderia uma ("Communication error") */
    if (n->qn) lim = g->sio_child ? g->sio_end : lan_due(g); /* o que já chegou pode ser cumprido: nada disto depende do pai */
    else if (g->sio_child) lim = g->sio_end;
    if (now >= lim) { n->next = now; return true; } /* sem isto, a chamada seguinte o deixaria andar um pouco além do permitido */
    if (lim < n->next) n->next = lim;
  } else if (n->last && n->had_off && now - n->last < LAN_NEAR && !n->qn && !g->sio_child) {
    uint64_t lim = n->peer_t + n->off + LAN_AHEAD_CHILD;
    if (now >= lim) { n->next = now; return true; }
    if (lim < n->next) n->next = lim;
  }
  return false;
}

/* o pai */
static bool lan_parent(GBA *g) {
  LanSio *n = &g->lan;
  uint64_t now = g->cycles;
  if (g->sio_parent && now >= g->sio_end) {
    uint16_t m = g->sio_parent_send, c = 0xFFFF;
    if (n->need && !lan_words(n, n->seq, n->src, true, &m, &c) && peer_multi(g)) { if (!n->t_wait) n->t_wait = link_us(); return true; }
    if (n->t_wait) {
      double w = (double)(link_us() - n->t_wait);
      n->t_wait = 0;
      if (!n->d) n->conf_us += w;
      else if (w > 3000) { /* a folga não cobriu a rede: duas vezes em 4 s, mais um quadro */
        if (now - n->bad_t > 4ull * CPU_HZ) n->bad = 0;
        n->bad_t = now;
        if (++n->bad >= 2 && n->want < LAN_DMAX && n->want == n->d) { n->want++; n->bad = 0; }
      }
    }
    g->sio_parent = false;
    if (n->blk_i == 0 && n->src == LAN_NOW && m != c) n->blk_good = false; /* a soma dos dois tem de ser a mesma */
    if (n->blk_i > 0) n->blk_sum = (uint16_t)(n->blk_sum + m + c);
    if (n->need) n->last = now;
    finish_multi(g, m, c);
  }
  if (multi_mode(g) && peer_multi(g) && now - n->pub >= LAN_QUANTUM && !g->sio_parent && !g->link.cork) { n->pub = now; link_send(&g->link, LINK_TIME, now, 0, 0, 0); }
  n->next = now + LAN_QUANTUM;
  if (g->sio_parent && g->sio_end < n->next) n->next = g->sio_end;
  if (n->last && n->near_ok && now - n->last < LAN_NEAR && !g->sio_parent) {
    uint64_t lim = n->near_t + LAN_AHEAD_PARENT;
    if (now >= lim) { n->next = now; return true; }
    if (lim < n->next) n->next = lim;
  }
  return false;
}

/* com folga, o tempo do pai e as palavras saem juntos: ao fim do quadro ou ao parar para esperar */
static void lan_push(GBA *g) {
  if (!g->link.cork || g->link.state != LINK_CONNECTED) return;
  if (g->link.host && g->cycles > g->lan.pub) {
    if (g->cycles - g->lan.blk_t > 2 * (uint64_t)FRAME_CYCLES) { g->link.cork = false; } /* as transferências pararam */
    if (multi_mode(g) && peer_multi(g)) { g->lan.pub = g->cycles; link_send(&g->link, LINK_TIME, g->cycles, 0, 0, 0); }
  }
  link_flush(&g->link);
}

/* ao fim de cada quadro, e antes de parar para esperar, cada lado diz onde está; o filho manda junto a diferença entre os dois tempos, que só ele conhece */
static void lan_near(GBA *g) {
  LanSio *n = &g->lan;
  if (!g->link.lan || !n->last || g->cycles - n->last > LAN_NEAR + 6ull * CPU_HZ) return; /* um pouco além do prazo do outro, para ele não ficar parado à espera */
  if (!g->link.host) { if (n->had_off && n->pub != g->cycles) { n->pub = g->cycles; link_send(&g->link, LINK_DATA + SIO_NEAR, g->cycles, (uint32_t)n->off, (uint32_t)(n->off >> 32), 0); } }
  else if (!g->link.cork && g->cycles > n->pub) { n->pub = g->cycles; link_send(&g->link, LINK_TIME, g->cycles, 0, 0, 0); }
}

void sio_frame_end(GBA *g) {
  if (!g->sio_linked) return;
  lan_near(g);
  lan_push(g);
}

static bool lan_step(GBA *g) {
  Link *l = &g->link;
  LanSio *n = &g->lan;
  g->link_waiting = false;
  if (l->state != LINK_CONNECTED) {
    if (g->sio_linked) lan_unlink(g);
    return false;
  }
  if (!g->sio_linked) {
    memset(n, 0, sizeof *n);
    g->sio_linked = true;
    g->sio_parent = g->sio_child = false;
    g->sio_hn = g->sio_pn = 0;
    g->sio_had_xfer = false;
    publish_state(g, g->cycles);
  }
  if (g->cycles < n->next) return false;
  uint64_t spin = 0;
  for (;;) {
    link_poll(l, g->cycles);
    LinkMsg m;
    while (l->state == LINK_CONNECTED && link_pop(l, &m)) lan_handle(g, &m);
    if (l->state != LINK_CONNECTED) { lan_unlink(g); return false; }
    if (l->peer_t > n->peer_t) n->peer_t = l->peer_t; /* LINK_TIME: o tempo do pai */
    if (!(l->host ? lan_parent(g) : lan_child(g))) break;
    if (!g->sio_parent) lan_near(g);
    lan_push(g);
    if (l->state != LINK_CONNECTED) { lan_unlink(g); return false; }
    uint64_t t = link_us();
    if (!n->wait0) n->wait0 = t;
    if (!spin) spin = t;
    else if (t - spin > 400) { l->lan_held = g->link_waiting = true; return true; } /* a resposta costuma vir logo: gira um pouco aqui antes de devolver o controle à janela */
  }
  if (n->wait0) { n->frame_wait += link_us() - n->wait0; n->wait0 = 0; }
  l->lan_held = false;
  return false;
}

/* Chamado depois de cada escrita nos registradores 0x120 a 0x135. */
void sio_written(GBA *g) {
  uint16_t cnt = rd16(g, SIOCNT);
  bool linked = link_connected(&g->link);
  if (linked && g->link.lan) {
    bool armed = multi_mode(g) && (cnt & 0x4000);
    if (g->link.host && !armed && g->lan.armed) { lan_reset(g); g->lan.blk_i = 100; } /* o jogo fechou o cabo: Ruby e Sapphire saem do modo multijogador; os outros só desligam a interrupção */
    g->lan.armed = armed;
    if (multi_mode(g) != g->sio_last_multi) { publish_state(g, g->cycles); g->lan.next = 0; link_flush(&g->link); } /* pela rede só o modo: o valor vai na resposta */
  }
  else if (linked && (rd16(g, SIOSEND) != g->sio_last_send || multi_mode(g) != g->sio_last_multi)) publish_state(g, link_time(&g->link, g->cycles));
  bool busy = g->sio_parent || g->sio_child || g->sio_nolink_end;
  if (!(cnt & 0x80) || busy) {
    if (!(cnt & 0x80) && busy) { g->sio_parent = g->sio_child = false; g->sio_nolink_end = 0; } /* o jogo cancelou */
    return;
  }
  if (multi_mode(g) && linked) {
    if (g->link.host) { /* pai: começa a transferência */
      if (g->link.lan) { lan_start(g, unit_len(cnt)); return; }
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
  if (l->lan) return lan_step(g);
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
