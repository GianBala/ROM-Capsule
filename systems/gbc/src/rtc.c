/* Relógio do MBC3 (S-3511A no cartucho). Os registradores são contadores crus: valores fora de faixa (hora 28, minuto 63)
 * contam como o chip conta, e só o 59 de segundos/minutos e o 23 de horas fazem "vai um". */
#define _POSIX_C_SOURCE 200809L
#include <string.h>
#include <time.h>

#include "gb.h"

static void tick(RTC *r) {
  uint8_t s = r->reg[0] & 63, m = r->reg[1] & 63, h = r->reg[2] & 31;
  r->reg[0] = (s + 1) & 63;
  if (s != 59) return;
  r->reg[0] = 0;
  r->reg[1] = (m + 1) & 63;
  if (m != 59) return;
  r->reg[1] = 0;
  r->reg[2] = (h + 1) & 31;
  if (h != 23) return;
  r->reg[2] = 0;
  int d = ((r->reg[4] & 1) << 8 | r->reg[3]) + 1;
  if (d == 512) { d = 0; r->reg[4] |= 0x80; } /* o estouro do contador de dias fica ligado até o jogo apagar */
  r->reg[3] = d;
  r->reg[4] = (r->reg[4] & 0xFE) | (d >> 8);
}

static void add_seconds(RTC *r, int64_t n) {
  uint8_t s = r->reg[0], m = r->reg[1], h = r->reg[2];
  if (n > 2 * 86400 && s < 60 && m < 60 && h < 24) { /* salto grande com a hora válida: aritmética direta */
    int64_t days = (r->reg[4] & 1) << 8 | r->reg[3], t = days * 86400 + h * 3600 + m * 60 + s + n;
    days = t / 86400;
    t %= 86400;
    if (days >= 512) { r->reg[4] |= 0x80; days %= 512; }
    r->reg[0] = t % 60; r->reg[1] = t / 60 % 60; r->reg[2] = t / 3600;
    r->reg[3] = days; r->reg[4] = (r->reg[4] & 0xFE) | (days >> 8);
    return;
  }
  if (n > 10000000) n = 10000000; /* ponytail: hora inválida + mais de 115 dias parado = só conta os primeiros */
  while (n-- > 0) tick(r);
}

/* Traz o relógio até o instante atual. Parado (bit 6 de DH), o tempo que passa não conta. */
static void sync(GB *g) {
  RTC *r = &g->rtc;
  bool halt = r->reg[4] & 0x40;
  if (r->wall) {
    int64_t now = time(NULL), d = now - r->last;
    r->last = now;
    if (d > 0 && !halt) add_seconds(r, d);
  } else {
    int64_t d = (int64_t)g->dots - r->last;
    r->last = g->dots;
    if (halt) return;
    r->sub += d;
    if (r->sub >= DOTS_PER_SEC) { add_seconds(r, r->sub / DOTS_PER_SEC); r->sub %= DOTS_PER_SEC; }
  }
}

/* O jogo guarda o próprio relógio no contador (ele mesmo pergunta a hora na primeira vez), então mudar a data e a hora no menu soma a
 * diferença ao contador, como se o tempo tivesse andado (ou voltado) esse tanto. O contador não volta antes de 0. */
void rtc_shift(GB *g, int64_t n) {
  RTC *r = &g->rtc;
  if (!r->present || n == 0) return;
  sync(g);
  if (r->reg[4] & 0x40) return; /* parado: o tempo não anda, a diferença também não vale */
  if (n > 0) add_seconds(r, n);
  else {
    int64_t t = (int64_t)((r->reg[4] & 1) << 8 | r->reg[3]) * 86400 + (r->reg[2] & 31) * 3600 + (r->reg[1] & 63) * 60 + (r->reg[0] & 63) + n;
    if (t < 0) t = 0;
    int64_t days = t / 86400;
    t %= 86400;
    r->reg[0] = t % 60; r->reg[1] = t / 60 % 60; r->reg[2] = t / 3600;
    r->reg[3] = days & 255; r->reg[4] = (r->reg[4] & 0xFE) | (days >> 8);
  }
  r->dirty = true;
}

/* ---- alinhamento com o relógio do console ----
 * O jogo de 2ª geração não lê a hora do cartucho: ele soma ao contador (hRTC*) um "início" (wStart*, na WRAM e no save) que calculou quando
 * o jogador acertou o relógio na primeira vez, e é essa soma que ele mostra (FixTime, no banco 0). Então "seguir o PC" só aparece certo se o
 * contador for corrigido de modo que contador + início = hora do console. Achamos onde fica o início lendo o próprio código do jogo (o
 * padrão de bytes do FixTime), o que serve para Gold, Silver e Crystal sem tabela de endereços. */
static const int16_t FIXTIME[] = {
  0xF0, -1, 0x4F, 0xFA, -1, -1, 0x81, 0xD6, 0x3C, 0x30, 0x02, 0xC6, 0x3C, 0xE0, -1, 0x3F, /* segundos: hRTCSeconds + wStartSecond -> hSeconds */
  0xF0, -1, 0x4F, 0xFA, -1, -1, 0x89, 0xD6, 0x3C, 0x30, 0x02, 0xC6, 0x3C, 0xE0, -1, 0x3F, /* minutos */
  0xF0, -1, 0x4F, 0xFA, -1, -1, 0x89, 0xD6, 0x18, 0x30, 0x02, 0xC6, 0x18, 0xE0, -1, 0x3F, /* horas */
  0xF0, -1, 0x4F, 0xFA, -1, -1, 0x89, 0xEA, -1, -1, 0xC9,                                 /* dia: hRTCDayLo + wStartDay -> wCurDay */
};

static void scan_fixtime(GB *g) {
  RTC *r = &g->rtc;
  r->scanned = true;
  r->found = false;
  size_t n = g->rom_size < 0x4000 ? g->rom_size : 0x4000, m = sizeof FIXTIME / sizeof *FIXTIME;
  for (size_t i = 0; i + m <= n && !r->found; i++) {
    size_t k = 0;
    while (k < m && (FIXTIME[k] < 0 || g->rom[i + k] == FIXTIME[k])) k++;
    if (k < m) continue;
    const uint8_t *p = g->rom + i;
    uint16_t a[4] = {(uint16_t)(p[52] | p[53] << 8), (uint16_t)(p[36] | p[37] << 8), (uint16_t)(p[20] | p[21] << 8), (uint16_t)(p[4] | p[5] << 8)}; /* dia, hora, minuto, segundo */
    bool ok = true;
    for (int j = 0; j < 4; j++) ok = ok && a[j] >= 0xC000 && a[j] < 0xE000;
    if (!ok) continue;
    memcpy(r->start_addr, a, sizeof a);
    r->found = true;
  }
}

bool rtc_can_align(GB *g) {
  if (!g->rtc.present || !g->rom) return false;
  if (!g->rtc.scanned) scan_fixtime(g);
  return g->rtc.found;
}

static int wram_byte(const GB *g, uint16_t a) { return g->wram[a - 0xC000]; } /* WRAM fixa (C000) seguida do banco 1 (D000): é onde o jogo guarda o início */

/* O que o jogo mostra agora: o dia da semana (0 = domingo) e o segundo do dia, pela mesma conta do FixTime (com o "vai um" entre os campos). */
static bool game_time(GB *g, int *dow, int *sod) {
  RTC *r = &g->rtc;
  int d0 = wram_byte(g, r->start_addr[0]), h0 = wram_byte(g, r->start_addr[1]), m0 = wram_byte(g, r->start_addr[2]), s0 = wram_byte(g, r->start_addr[3]);
  if (!(d0 | h0 | m0 | s0)) return false; /* o jogo ainda não guardou o início (antes de acertar o relógio): não há o que alinhar */
  int t = s0 + (r->reg[0] & 63), c = t >= 60;
  int sec = c ? t - 60 : t;
  t = m0 + (r->reg[1] & 63) + c; c = t >= 60;
  int min = c ? t - 60 : t;
  t = h0 + (r->reg[2] & 31) + c; c = t >= 24;
  int hour = c ? t - 24 : t;
  int day = (d0 + r->reg[3] + c) & 255;
  *dow = day % 7;
  *sod = hour * 3600 + min * 60 + sec;
  return true;
}

void rtc_align(GB *g) {
  RTC *r = &g->rtc;
  if (!r->present) return;
  int64_t now = g->clock_now ? g->clock_now : (int64_t)time(NULL);
  if (now == r->align_t) return; /* uma conferência por segundo basta */
  r->align_t = now;
  if (!rtc_can_align(g)) return;
  sync(g);
  int gdow, gsod;
  if (!game_time(g, &gdow, &gsod)) return;
  int64_t naive = clock_naive(&g->clock, now), days = naive >= 0 ? naive / 86400 : -((-naive + 86399) / 86400);
  int tdow = (int)((days % 7 + 7 + 4) % 7), tsod = (int)(naive - days * 86400); /* 1970-01-01 foi uma quinta (4) */
  int64_t diff = (int64_t)(tdow - gdow) * 86400 + (tsod - gsod); /* quanto falta para o jogo mostrar o horário do console, dentro da semana */
  diff = ((diff % 604800) + 604800) % 604800;
  if (diff > 302400) diff -= 604800; /* o caminho mais curto: de -3,5 a +3,5 dias */
  if (diff > -2 && diff < 2) return; /* o segundo que a conferência perde não é diferença */
  int64_t have = ((int64_t)((r->reg[4] & 1) << 8 | r->reg[3])) * 86400 + (r->reg[2] & 31) * 3600 + (r->reg[1] & 63) * 60 + (r->reg[0] & 63);
  if (diff < 0 && have + diff < 0) diff += 604800; /* o contador não volta antes de 0: dá a volta pela semana */
  rtc_shift(g, diff);
}

uint8_t rtc_read(GB *g, int reg) { return g->rtc.latch[reg]; }

void rtc_latch_write(GB *g, uint8_t v) {
  RTC *r = &g->rtc;
  if (r->latch_sel == 0 && v == 1) {
    rtc_align(g); /* o jogo vai ler a hora agora: antes, deixa o contador de modo que o relógio dele mostre o do console */
    sync(g);
    memcpy(r->latch, r->reg, sizeof r->latch);
  }
  r->latch_sel = v;
}

void rtc_write(GB *g, int reg, uint8_t v) {
  RTC *r = &g->rtc;
  static const uint8_t mask[5] = {63, 63, 31, 255, 0xC1};
  sync(g);
  r->reg[reg] = v & mask[reg];
  if (reg == 0) r->sub = 0; /* escrever os segundos zera a fração do segundo; os outros registradores não */
  r->dirty = true;
}

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = v >> (8 * i); }
static uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* 5 registradores + 5 travados (4 bytes cada, little-endian) + time() de 64 bits = 48 bytes, como BGB, VBA-M e SameBoy. */
void rtc_footer(GB *g, uint8_t out[48]) {
  RTC *r = &g->rtc;
  sync(g);
  for (int i = 0; i < 5; i++) { put32(out + 4 * i, r->reg[i]); put32(out + 20 + 4 * i, r->latch[i]); }
  uint64_t ts = r->wall ? (uint64_t)time(NULL) : 0;
  put32(out + 40, ts);
  put32(out + 44, ts >> 32);
}

/* n = 44 (time() de 32 bits) ou 48. A hora que passou entre o save e agora entra na próxima sincronização. */
void rtc_load_footer(GB *g, const uint8_t *in, size_t n) {
  RTC *r = &g->rtc;
  if (n != 44 && n != 48) return;
  static const uint8_t mask[5] = {63, 63, 31, 255, 0xC1};
  for (int i = 0; i < 5; i++) { r->reg[i] = get32(in + 4 * i) & mask[i]; r->latch[i] = get32(in + 20 + 4 * i) & mask[i]; }
  if (r->wall) {
    uint64_t raw = get32(in + 40) | (n == 48 ? (uint64_t)get32(in + 44) << 32 : 0); /* sem sinal: o deslocamento de um int64_t com o bit alto ligado é indefinido */
    int64_t ts = raw > (uint64_t)INT64_MAX ? 0 : (int64_t)raw, now = time(NULL);
    r->last = ts > 0 && ts <= now ? ts : now;
  }
}
