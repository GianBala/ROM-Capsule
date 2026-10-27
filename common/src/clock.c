#include "clock.h"

#include <time.h>
#include "compat.h"

/* Calendário gregoriano por aritmética de inteiros (sem fuso e sem depender do que a libc faz com datas fora de moda). */
static int64_t days_from_civil(int64_t y, int m, int d) {
  y -= m <= 2;
  int64_t era = (y >= 0 ? y : y - 399) / 400;
  int64_t yoe = y - era * 400;
  int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

static void civil_from_days(int64_t z, int64_t *y, int *m, int *d) {
  z += 719468;
  int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  int64_t doe = z - era * 146097;
  int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  int64_t mp = (5 * doy + 2) / 153;
  *d = (int)(doy - (153 * mp + 2) / 5 + 1);
  *m = (int)(mp < 10 ? mp + 3 : mp - 9);
  *y = yoe + era * 400 + (*m <= 2);
}

int64_t clock_naive(const ClockCfg *c, int64_t real) {
  if (c->set) return (int64_t)((uint64_t)real + (uint64_t)c->offset); /* um deslocamento absurdo do arquivo dá a volta em vez de estourar; clock_in_range recusa o resultado */
  time_t t = (time_t)real;
  long off;
  if (!pn_gmtoff(t, &off)) return real;
  return real + off; /* a hora de parede do computador, com fuso e horário de verão */
}

int64_t clock_offset_for(int64_t target_naive, int64_t real) { return target_naive - real; }

bool clock_in_range(int64_t naive) {
  static const int64_t lo = 946684800, hi = 4102444800 - 1; /* 2000-01-01 e 2100-01-01 (exclusivo), em segundos desde 1970 */
  return naive >= lo && naive <= hi;
}

bool clock_cfg_ok(const ClockCfg *c, int64_t real) { return clock_in_range(clock_naive(c, real)); }

int clock_days_in_month(int year, int month) {
  static const int d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) return 31;
  return month == 2 && year % 4 == 0 ? 29 : d[month - 1]; /* 2000-2099: bissexto a cada 4 anos (2000 é, 2100 ficaria fora da faixa) */
}

void clock_fields(int64_t naive, ClockFields *f) {
  int64_t days = naive >= 0 ? naive / 86400 : -((-naive + 86399) / 86400), rest = naive - days * 86400, y;
  civil_from_days(days, &y, &f->month, &f->day);
  f->year = (int)y;
  f->hour = (int)(rest / 3600);
  f->minute = (int)(rest / 60 % 60);
}

int64_t clock_from_fields(const ClockFields *f) {
  return days_from_civil(f->year, f->month, f->day) * 86400 + f->hour * 3600 + f->minute * 60;
}

static int wrap(int v, int lo, int hi) { return v < lo ? hi : v > hi ? lo : v; }

void clock_field_step(ClockFields *f, int field, int dir) {
  int d = dir < 0 ? -1 : 1;
  switch (field) {
  case CF_DAY: f->day = wrap(f->day + d, 1, clock_days_in_month(f->year, f->month)); return;
  case CF_MONTH: f->month = wrap(f->month + d, 1, 12); break;
  case CF_YEAR: f->year = wrap(f->year + d, CLOCK_MIN_YEAR, CLOCK_MAX_YEAR); break;
  case CF_HOUR: f->hour = wrap(f->hour + d, 0, 23); return;
  case CF_MINUTE: f->minute = wrap(f->minute + d, 0, 59); return;
  default: return;
  }
  int dim = clock_days_in_month(f->year, f->month); /* mês ou ano mudou: o dia cabe no novo mês */
  if (f->day > dim) f->day = dim;
}
