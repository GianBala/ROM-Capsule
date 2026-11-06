/* Fuzz do relógio e do arquivo de configurações: invariantes sob ASan/UBSan. Uso: fuzz_clock SEMENTE N */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "testcompat.h"
#include "settings.h" /* compilado com -Isrc */
static uint64_t rs;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)(rs >> 16); }
int main(int argc, char **argv) {
  uint64_t seed = strtoull(argv[1], 0, 10), n = strtoull(argv[2], 0, 10);
  char path[64]; snprintf(path, sizeof path, PN_TMP "fuzzclock_%d.cfg", (int)getpid());
  static const char *const words[] = {"clock=set", "clock=pc", "clock=", "clock_offset=", "clock_offset=-1", "clock_offset=99999999999999999999", "clock_offset=0",
    "clock_offset=0x10", "volume=50", "turbo_speed=max", "clock_offset=-9223372036854775808", "clock_offset=9223372036854775807", "key.a=Z", "\r", "#c"};
  for (uint64_t i = 0; i < n; i++) {
    rs = (seed + i) * 0x9E3779B97F4A7C15ull | 1;
    FILE *f = fopen(path, "wb");
    int lines = rnd() % 12;
    for (int k = 0; k < lines; k++) {
      if (rnd() % 3) fputs(words[rnd() % (sizeof words / sizeof *words)], f);
      else { int len = rnd() % 40; for (int j = 0; j < len; j++) fputc((int)(rnd() & 0xFF), f); }
      if (rnd() % 8) fputc('\n', f);
    }
    fclose(f);
    Settings s; settings_defaults(&s);
    settings_load(&s, path);
    int64_t now = (int64_t)time(NULL);
    assert(!s.clock.set || clock_cfg_ok(&s.clock, now)); /* um relógio fora de 2000-2099 nunca fica ligado */
    /* fields/from_fields */
    int64_t v = 946684800 + (int64_t)(((uint64_t)rnd() << 16 ^ rnd()) % 3155760000ull);
    ClockFields cf; clock_fields(v, &cf);
    assert(cf.year >= 2000 && cf.year <= 2099 && cf.month >= 1 && cf.month <= 12 && cf.day >= 1 && cf.day <= clock_days_in_month(cf.year, cf.month) && cf.hour < 24 && cf.minute < 60);
    assert(clock_from_fields(&cf) == v - v % 60);
    for (int k = 0; k < 50; k++) {
      clock_field_step(&cf, (int)(rnd() % CF_COUNT), (rnd() & 1) ? 1 : -1);
      assert(cf.year >= 2000 && cf.year <= 2099 && cf.month >= 1 && cf.month <= 12 && cf.day >= 1 && cf.day <= clock_days_in_month(cf.year, cf.month) && cf.hour >= 0 && cf.hour < 24 && cf.minute >= 0 && cf.minute < 60);
      assert(clock_in_range(clock_from_fields(&cf)));
    }
    /* offset arbitrário: nada de overflow, e clock_cfg_ok responde */
    ClockCfg c = {true, (int64_t)(((uint64_t)rnd() << 32) | rnd())};
    (void)clock_cfg_ok(&c, now);
  }
  remove(path);
  printf("ok %llu casos a partir de %llu\n", (unsigned long long)n, (unsigned long long)seed);
  return 0;
}
