/* PROTÓTIPO: o cabo do Game Boy pela rede local (link.h: lan). Vale para o gb e o gbc.
 *
 * O sincronismo de passos travados do link.c troca mensagens a cada fração de milissegundo, o que nenhuma rede acompanha. Aqui só se espera pelo outro jogo quando há um byte em curso:
 *
 *  - Quem começa (SC = 0x81) manda LSER_START{t0, byte, duração} e segue até o fim da transferência; ali espera a resposta (uma ida e volta). O outro responde com o SB dele, se estava à espera
 *    (SC = 0x80), ou "ninguém" (0xFF). Os jogos trocam cerca de um byte por quadro nos menus e nas batalhas, então a espera cabe no quadro; só os blocos grandes (o grupo de Pokémon) demoram mais.
 *  - Qualquer um dos dois jogos pode ser o que começa: isso se decide na conversa com a atendente. Quem começou a última transferência que valeu comanda, e o outro prende o tempo dele ao de quem
 *    comanda, sem nunca passar do último instante informado: assim o intervalo entre dois bytes é o mesmo nos dois lados, e ele está sempre acordado quando um byte chega.
 *  - Sem transferências por 6 s, cada um segue sozinho, mas por mais 2 min nenhum passa mais de 6 quadros à frente do outro: se um dos computadores engasga entre dois turnos de uma batalha, o jogo
 *    que chegasse antes ao próximo acerto acharia o outro ainda na animação, os bytes se perderiam e a batalha pararia. No cabo local um sempre espera o outro. Os jogos contam com os dois tempos juntos mesmo sem byte nenhum: ao fim de uma troca eles se acertam, esperam uns 2 s cada um por si
 *    e já mandam o grupo inteiro; quem estivesse 3 ms atrás perderia os 3 primeiros bytes. Por isso a diferença medida (off) continua valendo depois de solto. */

enum { LSER_START = 8, LSER_REPLY, LSER_NEAR };
enum { SER_LAN_QUANTUM = 4096, SER_LAN_FREE = 6 * 4194304, SER_LAN_FRAME = 70224, SER_LAN_SLACK = 64, SER_LAN_NEAR = 120 * 4194304, SER_LAN_AHEAD = 6 * SER_LAN_FRAME };

/* Em que ponto do quadro a tela está. As duas telas têm de andar juntas, como ficam no cabo local: no menu do COLOSSEUM2 (Yellow) quem comanda manda rajadas de bytes logo depois do VBlank dele,
 * e se o VBlank do outro caísse no meio delas o jogo perderia sempre os mesmos bytes e a escolha nunca chegaria. */
static uint32_t frame_pos(const GB *g) { return ((uint32_t)g->io[0x44] * 456 + (uint32_t)g->ppu_dot) % SER_LAN_FRAME; }

static void ser_lan_start(GB *g, uint64_t len) {
  LanSer *n = &g->lan;
  g->ser_master = true;
  g->ser_t0 = g->dots;
  g->ser_end = g->dots + len;
  n->seq++;
  n->have = n->armed = false;
  n->nx++;
  n->next = g->dots;
  link_send(&g->link, LINK_DATA + LSER_START, g->dots, g->io[1] | frame_pos(g) << 8, (uint32_t)len, n->seq);
}

static void ser_lan_handle(GB *g, const LinkMsg *m) {
  LanSer *n = &g->lan;
  switch (m->type - LINK_DATA) {
  case LSER_START:
    if (m->b == 0 || m->b > 100000) break;
    if (n->qn == SER_LAN_Q) { link_close(&g->link, TR(g->link.lang, "Connection lost (queue full)", "Conexão perdida (fila cheia)")); break; }
    n->q[n->qn].t0 = m->t; n->q[n->qn].len = m->b; n->q[n->qn].seq = m->c; TGUARDA(m->c, m->a >> 8); n->q[n->qn].pos = m->a >> 8; n->q[n->qn++].v = (uint8_t)m->a;
#ifdef LAN_TRACE
    if (n->aligned && (m->t < n->peer_t || g->dots > m->t + n->off)) fprintf(stderr, "ADIANTADO seq=%u t0=%llu peer_t=%llu (link %llu) agora=%lld desde=%llu pc=%04x\n", m->c, (unsigned long long)m->t, (unsigned long long)n->peer_t, (unsigned long long)g->link.peer_t, (long long)(g->dots - m->t - n->off), (unsigned long long)(g->dots - n->last), g->pc);
#endif
    if (m->t + m->b > n->peer_t) n->peer_t = m->t + m->b; /* com esta em curso, a próxima não começa antes do fim dela */
    break;
  case LSER_NEAR: /* o tempo dele e a diferença entre os dois que ele mediu */
    if (!n->lead) break;
    n->near_t = m->t - ((uint64_t)m->a | (uint64_t)m->b << 32);
    n->near_ok = true;
    break;
  case LSER_REPLY:
    if (!g->ser_master || m->c != n->seq || n->have) break;
    n->have = true;
    n->armed = m->b != 0;
    n->in = (uint8_t)m->a;
    break;
  default: break;
  }
}

/* false = pode seguir até n->next; true = espera o outro */
static bool ser_lan_try(GB *g) {
  LanSer *n = &g->lan;
  uint64_t now = g->dots;
  bool held = g->ser_master && now >= g->ser_end && !n->have; /* parado à espera da resposta */
  for (;;) { /* o que o outro começou */
    if (g->ser_slave) {
      if (now < g->ser_slave_end) break;
      g->ser_slave = false;
      if (g->io[2] & 0x80) complete(g, g->ser_slave_in, now); /* o jogo pode ter desarmado no meio: então não houve transferência */
      continue;
    }
    if (!n->qn) break;
    uint64_t t0 = n->q[0].t0, at = t0 + n->off;
    if (!n->had_off || at > now + 16 * (uint64_t)SER_LAN_FRAME || (now > at + SER_LAN_SLACK && (!n->aligned || now > at + 2 * (uint64_t)SER_LAN_FRAME))) {
      uint32_t d = (n->q[0].pos + SER_LAN_FRAME - frame_pos(g)) % SER_LAN_FRAME;
      n->off = now - t0 + (d < SER_LAN_FRAME - SER_LAN_SLACK ? d : 0); /* espera, no máximo um quadro, até as duas telas ficarem na mesma linha */
      n->had_off = true;
      at = t0 + n->off;
    }
    if (now < at && !held) break; /* parado, responde já: os dois começaram ao mesmo tempo, e um esperaria o outro para sempre */
    bool armed = is_armed(g);
    TMOSTRA(n->q[0].seq, armed);
    link_send(&g->link, LINK_DATA + LSER_REPLY, now, armed ? g->io[1] : 0xFF, armed, n->q[0].seq);
#ifdef LAN_TRACE
    if (!armed && n->nx > 20 && now - n->last < 4194304) fprintf(stderr, "PERDEU seq=%u nx=%llu now=%llu at=%lld desde_ultima=%llu sc=%02x sb=%02x if=%02x ie=%02x ime=%d pc=%04x held=%d mestre=%d alinhado=%d lead=%d\n", n->q[0].seq, (unsigned long long)n->nx, (unsigned long long)now, (long long)(at - now), (unsigned long long)(now - n->last), g->io[2], g->io[1], g->io[0x0F], g->ie, g->ime, g->pc, held, g->ser_master, n->aligned, n->lead);
#endif
    if (armed) {
      g->ser_slave = true;
      g->ser_slave_in = n->q[0].v;
      g->ser_slave_end = (at > now ? at : now) + n->q[0].len;
      n->aligned = n->used = true;
      n->lead = false;
      n->last = now;
      n->nx++;
    }
    n->qn--;
    memmove(&n->q[0], &n->q[1], (size_t)n->qn * sizeof n->q[0]);
  }
  if (g->ser_master && now >= g->ser_end) { /* o que este jogo começou */
    if (!n->have) return true;
    g->ser_master = false;
    if (n->armed) { if (!n->lead) n->near_ok = false; n->lead = n->used = true; n->aligned = n->had_off = false; n->last = now; }
    complete(g, n->armed ? n->in : 0xFF, now);
  }
  if (n->aligned && !g->ser_slave && now - n->last > SER_LAN_FREE) n->aligned = false;
  n->next = now + SER_LAN_QUANTUM;
  if (g->ser_master && g->ser_end < n->next) n->next = g->ser_end;
  if (g->ser_slave && g->ser_slave_end < n->next) n->next = g->ser_slave_end;
  if (n->qn && !g->ser_slave && n->q[0].t0 + n->off > now && n->q[0].t0 + n->off < n->next) n->next = n->q[0].t0 + n->off;
  if (n->aligned) {
    uint64_t lim = n->peer_t + n->off;
    if (n->qn) lim = n->q[0].t0 + n->off;
    if (g->ser_slave && g->ser_slave_end > lim) lim = g->ser_slave_end;
    if (now >= lim) { n->next = now; return true; } /* sem isto, a chamada seguinte o deixaria andar um pouco além do permitido */
    if (lim < n->next) n->next = lim;
  } else if (n->used && now - n->last < SER_LAN_NEAR && (n->lead ? n->near_ok : n->had_off) && !n->qn && !g->ser_master && !g->ser_slave) {
    uint64_t lim = (n->lead ? n->near_t : n->peer_t + n->off) + SER_LAN_AHEAD;
    if (now >= lim) { n->next = now; return true; }
    if (lim < n->next) n->next = lim;
  }
  return false;
}

/* Cada lado informa o próprio tempo ao fim de cada quadro e antes de parar para esperar: sem byte em curso, é o que deixa o outro andar. Só ao fim do quadro não basta: com a tela desligada
 * um quadro pode durar muito, e os dois parariam à espera de uma notícia que não viria. */
static void ser_lan_say(GB *g) {
  LanSer *n = &g->lan;
  if (!n->used || g->dots == n->said || g->dots - n->last > (uint64_t)SER_LAN_NEAR + SER_LAN_FREE) return; /* um pouco além do prazo do outro, para ele não ficar parado à espera */
  if (n->lead) link_send(&g->link, LINK_TIME, g->dots, 0, 0, 0);
  else if (n->had_off) link_send(&g->link, LINK_DATA + LSER_NEAR, g->dots, (uint32_t)n->off, (uint32_t)(n->off >> 32), 0);
  else return;
  n->said = g->dots;
}

static bool ser_lan_step(GB *g) {
  Link *l = &g->link;
  LanSer *n = &g->lan;
  if (l->state != LINK_CONNECTED) {
    if (g->ser_linked) unlink_now(g);
    return false;
  }
  if (!g->ser_linked) {
    memset(n, 0, sizeof *n);
    g->ser_linked = true;
    g->ser_master = g->ser_slave = false;
    g->ser_qn = 0;
  }
  if (g->dots < n->next) return false;
  uint64_t spin = 0;
  for (;;) {
    link_poll(l, g->dots);
    LinkMsg m;
    while (l->state == LINK_CONNECTED && link_pop(l, &m)) ser_lan_handle(g, &m);
    if (l->state != LINK_CONNECTED) { unlink_now(g); return false; }
    if (l->peer_t > n->peer_t) n->peer_t = l->peer_t; /* LINK_TIME: o tempo de quem comanda */
    if (!ser_lan_try(g)) break;
    if (!g->ser_master) ser_lan_say(g); /* com um byte em curso o outro já sabe onde estou */
    if (l->state != LINK_CONNECTED) { unlink_now(g); return false; }
    uint64_t t = link_us();
    if (!n->wait0) n->wait0 = t;
    if (!spin) spin = t;
    else if (t - spin > 400) { l->lan_held = g->link_waiting = true; return true; } /* a resposta costuma vir logo: gira um pouco aqui antes de devolver o controle à janela */
  }
  if (n->wait0) { n->frame_wait += link_us() - n->wait0; n->wait0 = 0; }
  l->lan_held = false;
  return false;
}

void serial_frame_end(GB *g) { if (g->ser_linked) ser_lan_say(g); }
