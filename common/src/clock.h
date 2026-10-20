#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Relógio do console. O que o jogo lê é o "relógio virtual":
 *  - modo PC (set = false): a data e a hora locais do computador;
 *  - horário específico (set = true): o tempo real mais um deslocamento fixo, então o relógio anda normalmente a partir do horário
 *    escolhido (e não congela). O deslocamento não acompanha o horário de verão, como um aparelho de verdade.
 * Os valores são "segundos de calendário": um número de segundos desde 1970-01-01 00:00 lido como data e hora sem fuso (gmtime). */
typedef struct {
  bool set;
  int64_t offset; /* segundos somados ao tempo real; só vale com set */
} ClockCfg;

typedef struct { int year, month, day, hour, minute; } ClockFields; /* ano 2000-2099, mês 1-12 */
enum { CF_DAY, CF_MONTH, CF_YEAR, CF_HOUR, CF_MINUTE, CF_COUNT };

enum { CLOCK_MIN_YEAR = 2000, CLOCK_MAX_YEAR = 2099 }; /* a faixa do chip de relógio (ano em BCD de 2 dígitos) */

int64_t clock_naive(const ClockCfg *c, int64_t real);           /* o que o console mostra no instante real `real` (time()) */
int64_t clock_offset_for(int64_t target_naive, int64_t real);   /* o deslocamento que faz o relógio mostrar target agora */
bool clock_in_range(int64_t naive);                             /* de 2000-01-01 00:00:00 a 2099-12-31 23:59:59 */
bool clock_cfg_ok(const ClockCfg *c, int64_t real);             /* o relógio mostraria uma data dentro da faixa agora? */
int clock_days_in_month(int year, int month);                   /* 28 a 31; ano bissexto a cada 4 anos (vale em 2000-2099) */
void clock_fields(int64_t naive, ClockFields *f);               /* separa em campos (os segundos são descartados) */
int64_t clock_from_fields(const ClockFields *f);                /* junta os campos, com segundos = 0 */
void clock_field_step(ClockFields *f, int field, int dir);      /* dir = +1/-1: o campo dá a volta (23 -> 0, dez -> jan, 2099 -> 2000) e o dia se ajusta ao mês */
