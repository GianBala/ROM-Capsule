/* A resolução automática da imagem em alta resolução (DS e 3DS) numa máquina que não a acompanha.
 *
 * O jogo só anda quando a imagem do quadro fica pronta. A cada quadro em velocidade normal, reslimit_step recebe quanto tempo o jogo ficou parado por ela (spent) e quanto o quadro levou ao todo
 * (frame), e diz em que resolução desenhar os próximos. O que cabe é o que sobra do período do quadro depois do resto do trabalho, até `limit`: num processador lento a mesma espera pesa mais.
 *
 * As médias são de blocos de BLOCK quadros sem o pior deles, para que um engasgo do sistema não conte. Passando muito do que cabe, bastam dois blocos, e a resolução vai direto para a que deve
 * caber (o custo cresce com o quadrado dela); passando pouco, cinco. E quatro quadros seguidos bem além do período, com espera demais em todos, não aguardam o bloco: a reserva de som não chega
 * a tanto. Com folga por bastante tempo ela sobe um degrau; se ele não se sustenta, a tentativa seguinte demora o dobro. */
#pragma once
#include <math.h>

typedef struct {
  int n;                    /* quadros no bloco atual */
  double spent, spent_max, rest, rest_max;
  int over, calm;           /* blocos seguidos acima do que cabe (os muito acima contam mais) e com folga */
  int hold, up;             /* blocos de folga para subir (0 = o valor inicial), e quantos faltam para a última subida contar como firme */
  int late;                 /* quadros seguidos bem além do período por causa da espera, e a soma deles */
  double late_spent, late_rest;
} ResLimit;

enum { RESLIMIT_BLOCK = 10, RESLIMIT_OVER = 5, RESLIMIT_HOLD = 60, RESLIMIT_HOLD_MAX = 60 * 32, RESLIMIT_LATE = 4 };

/* a resolução que deve caber, com `w` de espera e `r` de resto na atual */
static inline int reslimit_drop(ResLimit *l, int s, int lo, double w, double r, double room) {
  int to = (int)(s * sqrt((room + r) / (w + r)));
  if (l->up && l->hold < RESLIMIT_HOLD_MAX) l->hold *= 2; /* a subida não se sustentou */
  *l = (ResLimit){.hold = l->hold};
  return to < lo ? lo : to >= s ? s - 1 : to;
}
static inline double reslimit_room(double r, double period, double limit) {
  double room = period * 0.92 - r;
  return room > limit ? limit : room < 1 ? 1 : room;
}

/* s: a resolução atual, entre lo e top; period: a duração do quadro do aparelho em ms. Devolve a resolução a usar. */
static inline int reslimit_step(ResLimit *l, int s, int lo, int top, double spent, double frame, double period, double limit) {
  double rest = frame > spent ? frame - spent : 0;
  if (!l->hold) l->hold = RESLIMIT_HOLD;
  if (frame > period * 1.2 && spent > limit) { l->late++; l->late_spent += spent; l->late_rest += rest; } else l->late = 0, l->late_spent = l->late_rest = 0;
  if (l->late >= RESLIMIT_LATE && s > lo) {
    double w = l->late_spent / l->late, r = l->late_rest / l->late;
    return reslimit_drop(l, s, lo, w, r, reslimit_room(r, period, limit));
  }
  l->spent += spent; l->rest += rest;
  if (spent > l->spent_max) l->spent_max = spent;
  if (rest > l->rest_max) l->rest_max = rest;
  if (++l->n < RESLIMIT_BLOCK) return s;
  double w = (l->spent - l->spent_max) / (RESLIMIT_BLOCK - 1), r = (l->rest - l->rest_max) / (RESLIMIT_BLOCK - 1), room = reslimit_room(r, period, limit);
  l->n = 0; l->spent = l->spent_max = l->rest = l->rest_max = 0;
  if (l->up) l->up--;
  l->over = w > room ? l->over + (w > 2 * room ? 3 : 1) : 0;
  l->calm = w < room * 0.4 ? l->calm + 1 : 0;
  if (l->over >= RESLIMIT_OVER && s > lo) return reslimit_drop(l, s, lo, w, r, room);
  if (l->calm >= l->hold && s < top) { l->calm = 0; l->up = RESLIMIT_HOLD; return s + 1; }
  return s;
}
