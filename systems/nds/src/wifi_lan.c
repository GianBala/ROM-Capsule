#include <math.h>
#include <stdio.h>
#include <string.h>

#include "nds.h"

/* Ver wifi_lan.h. */

enum { LAN_VIVO_MS = 1000, LAN_PASSO_MAX = 6 };   /* um filho sem resposta há 1 s saiu do ciclo */

static int64_t ms2cyc(int64_t ms) { return ms * (ARM9_HZ / 1000); }

static void fila_zera(LanFilho *f) { f->h = f->n = 0; f->ult = f->disse = 0; }

void wifi_lan_set(NDS *n, bool on) {
  memset(&n->wlan, 0, sizeof n->wlan);
  n->wlan.on = on;
}

/* ---- o pai ---- */

/* chegou a resposta que o programa do filho deixou pronta (aid = o dele; f = o quadro como o chip dele vai transmiti-lo) */
void wifi_lan_reply_rx(NDS *n, unsigned aid, const uint8_t *d, unsigned len, uint8_t rate, bool estado, uint16_t ciclo) {
  WifiLan *l = &n->wlan;
  if (!aid || aid >= LAN_AIDS || len < 24 + 4 || len > LAN_REP_MAX) return;
  const uint8_t *eu = (const uint8_t *)n->wifi.io + 0x018;          /* W_MACADDR: a resposta vai ao pai dela (endereço 1 = o BSSID), que pode ser outro aparelho do grupo */
  if (memcmp(d + 4, eu, 6)) return;
  LanFilho *f = &l->filho[aid];
  if (memcmp(f->mac, d + 10, 6)) { fila_zera(f); memcpy(f->mac, d + 10, 6); }
  f->ult = n->now > 1 ? n->now : 1;
  if (len == 28 && d[0] == 0x58) return;                            /* só o aviso: o chip dele ouviu e não tinha o que responder (o pai já pôs a vazia no lugar) */
  /* depois de um soluço da rede o filho ouve vários ciclos seguidos e responde a todos, e as respostas chegam juntas. Entre duas soltas seguidas só a última vale. Com dados, nenhuma se perde (o jogo
   * já a deu por entregue): cabem muito mais do que os ciclos que podem estar a caminho */
  /* estado: o cliente do Download Play só diz em que ponto está. Mas o nome dele (tipo 7, no 27º byte) vai em cinco pedaços, um por ciclo, e cada pedido (tipo 9) é de um pacote diferente
   * (dlplay.c, a_pedir): com seis ciclos por quadro eles chegam em levas, e se só o último valesse o distribuidor nunca teria o nome inteiro e mandaria cada pacote seis vezes */
  if (len >= LAN_NULA) { f->disse = f->ult; memcpy(f->nula, d, LAN_NULA); f->nula[24] = 0; f->nula[25] &= 0x80; }   /* o bit de cima vem igual nas com dados e nas sem */
  bool solta = (estado && d[26] != 7 && d[26] != 9) || len <= LAN_NULA;
  LanRep *r = f->n ? &f->q[(f->h + f->n - 1) % LAN_FILA] : NULL;
  if (r && solta && r->solta && (estado || f->n == LAN_FILA)) l->puladas++;
  else {
    if (f->n == LAN_FILA) { f->h = (f->h + 1) % LAN_FILA; f->n--; l->estouros++; }
    r = &f->q[(f->h + f->n++) % LAN_FILA];
  }
  r->chegou = dsnet_us();
  r->len = (uint16_t)len; r->rate = rate; r->solta = solta; r->estado = estado; r->ciclo = ciclo;
  memcpy(r->d, d, len);
}

/* a resposta que vale agora para este filho; NULL = ainda não chegou */
static LanRep *da_vez(NDS *n, LanFilho *f) {
  /* sem dados e já há outra: pula, senão um atraso da rede ficaria para sempre. Mas uma a cada dezesseis ciclos, pela mesma razão do compasso dos ciclos (wifi_lan_quando): o que vem depois dela não pode
   * chegar ao jogo do pai muito antes do que o filho quis */
  while (f->n > 1 && f->q[f->h].solta && (f->q[f->h].estado || (uint16_t)(n->wlan.ciclos - f->pulou) >= 16)) {
    if (!f->q[f->h].estado) f->pulou = (uint16_t)n->wlan.ciclos;
    f->h = (f->h + 1) % LAN_FILA; f->n--; n->wlan.puladas++;
  }
  return f->n ? &f->q[f->h] : NULL;
}

static bool vivo_em(int64_t ult, int64_t t) { return ult && t - ult < ms2cyc(LAN_VIVO_MS); }
static bool vivo(const LanFilho *f, int64_t t) { return vivo_em(f->ult, t); }

/* o CMD do ciclo está saindo e acaba em tc: põe na fila do chip as respostas, cada uma na sua vez */
void wifi_lan_respostas(NDS *n, unsigned mask, unsigned T, int64_t t0, int64_t tc) {
  WifiLan *l = &n->wlan;
  static WifiAirFrame f;
  unsigned k = 0;
  int64_t agora = dsnet_us();
  l->ciclos++;
  l->falou = agora;
  for (unsigned a = 1; a < LAN_AIDS; a++) l->filho[a].folga = LAN_SEM_FOLGA;
  for (unsigned a = 1; a < LAN_AIDS; a++) {
    if (!(mask & (1u << a))) continue;
    LanFilho *c = &l->filho[a];
    LanRep *r = da_vez(n, c);
    int64_t vez = tc + (int64_t)(16 + (10 + T) * k++) * ARM9_HZ / 1000000;
    if (!r && !vivo(c, t0)) { fila_zera(c); continue; }             /* ninguém com este AID: o pai fica sem resposta, como no rádio */
    memset(&f, 0, sizeof f);
    f.channel = wifi_channel(n); f.rate = 2; f.kind = AIR_REPLY; f.preamble_us = 96;
    if (r && 96u + r->len * 4u <= T + 32u) {
      f.len = r->len;
      memcpy(f.data, r->d, r->len);
      c->folga = (uint16_t)(agora - r->chegou < LAN_SEM_FOLGA ? agora - r->chegou : LAN_SEM_FOLGA - 1);
      if (!r->solta) {
        unsigned v = (uint16_t)(l->ciclos - r->ciclo);
        l->volta_n++; l->volta_soma += v;
        if (v > l->volta_max) l->volta_max = v;
      }
      c->h = (c->h + 1) % LAN_FILA; c->n--;
    } else if (!r && vivo_em(c->disse, t0) && 96u + LAN_NULA * 4u <= T + 32u) {
      /* a resposta não chegou a tempo, mas o ciclo chega ao filho de qualquer jeito. A vazia do chip diria ao programa do pai que o do filho não o leu, e ele mandaria o mesmo pedaço de novo, a cada
       * vez. Com muitas faltas, o cartão de treinador (48 pedaços) levava o dobro do tempo, e o jogo, que o abre sem conferir, achava um cartão incompleto e parava em "communication error".
       * Então a vazia é a que a biblioteca do filho escreve quando não tem dados: li, e nada a dizer */
      f.len = LAN_NULA;
      memcpy(f.data, c->nula, LAN_NULA);
      l->vazias++;
    } else {                                                         /* a biblioteca dele ainda não disse nada, ou calou-se: o mesmo quadro que o chip do filho gera (wifi_mac.c, rep_begin) */
      static const uint8_t rep_addr[6] = {0x03, 0x09, 0xBF, 0x00, 0x00, 0x10};
      f.len = 28;
      f.data[0] = 0x58; f.data[1] = 0x01; f.data[2] = 0xF0;
      memcpy(f.data + 4, (const uint8_t *)n->wifi.io + 0x018, 6);
      memcpy(f.data + 10, c->mac, 6);
      memcpy(f.data + 16, rep_addr, 6);
      l->vazias++;
    }
    c->seq = (uint16_t)((c->seq + 1) & 0x0FFF);                      /* o número de sequência que o chip do filho poria: um a mais por resposta */
    f.data[22] = (uint8_t)(c->seq << 4); f.data[23] = (uint8_t)(c->seq >> 4);
    f.dur_us = f.preamble_us + f.len * 4u;
    f.t0 = vez;
    wifi_air_rx(n, &f);
  }
}

/* o ar mudou de mãos: quem se associa de novo começa com a fila vazia, e quem sai não deixa resposta para trás */
void wifi_lan_gestao(NDS *n, const uint8_t *d, unsigned len, bool saindo) {
  WifiLan *l = &n->wlan;
  if (len < 24 || (d[0] & 0x0C)) return;                             /* só os quadros de gestão */
  unsigned sub = d[0] >> 4;
  if (saindo && (sub == 1 || sub == 3) && len >= 30) fila_zera(&l->filho[d[28] & 15]);   /* a minha resposta de associação: o AID que dei */
  if (sub == 10 || sub == 12) {                                      /* desassociação e desautenticação */
    const uint8_t *quem = saindo ? d + 4 : d + 10;
    for (int a = 1; a < LAN_AIDS; a++) if ((quem[0] & 1) || !memcmp(l->filho[a].mac, quem, 6)) fila_zera(&l->filho[a]);
  }
}

/* ---- quem ouve ---- */

static const double LAN_QUADRO_US = 1e6 * FRAME_CYCLES / ARM9_HZ, LAN_PI = 3.14159265358979323846;
enum { LAN_MEDIDAS = 32, LAN_DESCANSO = 60, LAN_PREPARO_US = 2500 };   /* o preparo: de quando o filho acorda (LAN_SONO) até ele escrever a resposta (linha 240) */

static void gira(LanGiro *g, double us) { double x = 2 * LAN_PI * us / LAN_QUADRO_US; g->c += cos(x); g->s += sin(x); g->n++; }
static bool media(const LanGiro *g, double *us) {                     /* false = espalhadas demais para dizer alguma coisa */
  double r = sqrt(g->c * g->c + g->s * g->s) / g->n, x = atan2(g->s, g->c);
  *us = (x < 0 ? x + 2 * LAN_PI : x) / (2 * LAN_PI) * LAN_QUADRO_US;
  return r > 0.3;
}

/* o filho espera aqui a hora do quadro seguinte? */
bool wifi_lan_dorme(NDS *n) {
  WifiLan *l = &n->wlan;
  if (n->line < LAN_SONO || n->line >= SCREEN_H || !l->hora || !l->ouviu) return l->dormindo = false;
  int64_t u = dsnet_us();
  return l->dormindo = u < l->hora && l->hora - u < 40000 && u - l->ouviu < 200000;
}

/* chegou um ciclo do meu pai; folga = quanto a minha resposta esperou por ele lá */
void wifi_lan_ouvi(NDS *n, unsigned folga) {
  WifiLan *l = &n->wlan;
  l->falou = l->ouviu = dsnet_us();
  if (folga != LAN_SEM_FOLGA && !l->descanso) gira(&l->no_pai, folga);
}

/* o programa escreveu a resposta: quanto fazia que o ciclo tinha chegado. Com medidas bastantes dos dois lados, acerta o ritmo */
void wifi_lan_escrevi(NDS *n) {
  WifiLan *l = &n->wlan;
  int64_t faz = dsnet_us() - l->ouviu;
  if (!l->ouviu || faz > 100000) return;
  if (l->descanso) { l->descanso--; return; }
  gira(&l->aqui, (double)faz);
  if (l->aqui.n < LAN_MEDIDAS || l->no_pai.n < LAN_MEDIDAS) return;
  double la, ca;
  bool ok = media(&l->no_pai, &la) & media(&l->aqui, &ca);
  memset(&l->no_pai, 0, sizeof l->no_pai); memset(&l->aqui, 0, sizeof l->aqui);
  if (!ok) return;
  /* as duas folgas somam um quadro menos a ida e a volta da rede e o preparo, seja qual for o ritmo; repartida ao meio, a rede pode oscilar o máximo possível dos dois lados */
  double T = LAN_QUADRO_US, soma = fmod(la + ca - LAN_PREPARO_US + 2 * T, T);
  if (soma < T / 8 || soma > T * 7 / 8) return;                                           /* a rede leva quase o quadro inteiro: nenhum ritmo dá folga, e mudar só tiraria os dois do lugar */
  double x = remainder(la - soma / 2, T);
#ifdef POKE_LANLOG
  if (fabs(x) > 1500) fprintf(stderr, "ritmo: a resposta espera %.1f ms no pai, o ciclo espera %.1f ms aqui: %+.1f ms (estava em %+.2f quadro)\n", la / 1000, ca / 1000, x / 1000, l->fase);
#endif
  if (fabs(x) < 1500) return;
  l->fase += x / T;
  if (l->fase > 0.6) l->fase -= 1; else if (l->fase < -0.6) l->fase += 1;   /* um quadro inteiro de diferença é o mesmo ritmo */
  l->descanso = LAN_DESCANSO;
}

/* em que instante desta máquina vale um quadro que acaba de chegar: já, mas depois do anterior do mesmo aparelho. t = quando saiu, dur = quanto dura (ciclos), seat = o lugar de quem mandou */
int64_t wifi_lan_quando(NDS *n, int seat, int64_t t, int64_t dur, bool ciclo) {
  WifiLan *l = &n->wlan;
  int64_t q = n->now + 4096;                                         /* a fatia em curso ainda pode andar um pouco */
  if (seat >= 0 && seat < 4) {
    if (q < l->fim[seat] + ARM9_HZ / 10000) q = l->fim[seat] + ARM9_HZ / 10000;   /* um respiro depois do anterior */
    if (ciclo) {
      /* Depois de um soluço da rede, ou deste computador, os ciclos chegam todos juntos, mas o jogo tem de ouvi-los no compasso em que o pai os mandou: os dois combinam um passo e contam quadros até o
       * seguinte. Ouvidos de uma vez, o primeiro pedaço do cartão de treinador chegava antes de o jogo limpar o lugar dele; o começo do cartão se apagava, e era "communication error". Ali o combinado
       * vem 22 quadros antes, e a folga é de 2,8. Então o que se adianta para o atraso não ficar sai de um crédito: até um quadro de uma vez (a oscilação comum da rede some na hora), e ele volta a
       * 1/32 do tempo. O Download Play não conta quadros (dlplay.c responde por ele): lá basta um ciclo não atropelar o outro */
      int64_t passo = t - l->veio[seat], teto = LAN_PASSO_MAX * (int64_t)FRAME_CYCLES;
      if (n->dl_on) { passo = passo * 3 / 4; teto = 2 * ARM9_HZ / 1000; }
      if (passo > teto) passo = teto;
      if (passo < 0) passo = 0;
      l->credito[seat] += passo / 32;
      if (l->credito[seat] > FRAME_CYCLES) l->credito[seat] = FRAME_CYCLES;
      int64_t falta = l->ouvido[seat] + passo - q;                    /* quanto ele teria de esperar para manter o compasso */
      if (falta > 0) {
        int64_t usa = n->dl_on ? 0 : falta < l->credito[seat] ? falta : l->credito[seat];
        l->credito[seat] -= usa;
        q += falta - usa;
      }
      l->veio[seat] = t; l->ouvido[seat] = q;
    }
    l->fim[seat] = q + dur;
  }
  return q;
}
