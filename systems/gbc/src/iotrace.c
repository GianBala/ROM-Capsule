/* Registro de acessos a registradores do DS para a validação contra a referência: ver iotrace.h. Só compila com -DPOKE_IOTRACE. */
#include "iotrace.h"

#ifdef POKE_IOTRACE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MODE_OFF, MODE_AUDIT, MODE_TRACE };
enum { MAXV = 64, HT = 1 << 16 };

typedef struct {
  uint32_t addr;
  uint8_t cpu, wr, size, used;
  uint64_t count;
  uint32_t toggle, first;
  int nv, saturated;
  uint32_t v[MAXV];
  uint64_t c[MAXV];
} Rec;

int g_iot_on;
static int mode, frame, f0, f1, nrange;
static uint32_t rlo[32], rhi[32];
static char path[1024];
static FILE *tf;
static Rec *tab;

static void audit_write(void) {
  FILE *f = fopen(path, "w");
  if (!f) return;
  fprintf(f, "# cpu\twr\taddr\tsize\tcount\tndist\ttoggle\tvalores (valor:vezes, os 8 mais comuns)\n");
  for (int i = 0; i < HT; i++) {
    Rec *r = &tab[i];
    if (!r->used) continue;
    fprintf(f, "%d\t%c\t%08X\t%d\t%llu\t%d%s\t%08X\t", r->cpu, r->wr ? 'W' : 'R', r->addr, r->size, (unsigned long long)r->count, r->nv, r->saturated ? "+" : "", r->toggle);
    int printed = 0;
    for (int k = 0; k < 8; k++) { /* os 8 mais comuns, por seleção */
      int best = -1;
      for (int j = 0; j < r->nv; j++) if (r->c[j] && (best < 0 || r->c[j] > r->c[best])) best = j;
      if (best < 0) break;
      fprintf(f, "%s%X:%llu", printed++ ? "," : "", r->v[best], (unsigned long long)r->c[best]);
      r->c[best] = 0;
    }
    fputc('\n', f);
  }
  fclose(f);
}

static void iot_close(void) {
  if (mode == MODE_AUDIT) audit_write();
  if (tf) fclose(tf);
  tf = NULL;
  g_iot_on = 0;
}

void iotrace_init(void) {
  if (mode) return; /* já iniciado (o construtor abaixo ou o main do DS) */
  const char *e = getenv("POKE_IOTRACE");
  if (!e || !*e) return;
  char buf[1200];
  snprintf(buf, sizeof buf, "%s", e);
  char *p = strchr(buf, '|');
  if (!p) return;
  *p++ = 0;
  if (!strcmp(buf, "audit")) {
    mode = MODE_AUDIT;
    snprintf(path, sizeof path, "%s", p);
    tab = calloc(HT, sizeof *tab);
    if (!tab) { mode = MODE_OFF; return; }
  } else if (!strcmp(buf, "trace")) {
    mode = MODE_TRACE;
    char *a = p;
    char *c = strchr(a, '|');
    if (!c) return;
    *c++ = 0;
    snprintf(path, sizeof path, "%s", a);
    f0 = atoi(c);
    char *d = strchr(c, '|');
    f1 = d ? atoi(d + 1) : 1 << 30;
    char *ranges = d ? strchr(d + 1, '|') : NULL;
    if (ranges) for (char *tok = strtok(ranges + 1, ","); tok && nrange < 32; tok = strtok(NULL, ",")) {
      unsigned lo, hi;
      if (sscanf(tok, "%x-%x", &lo, &hi) == 2) { rlo[nrange] = lo; rhi[nrange] = hi; nrange++; }
    }
    tf = fopen(path, "w");
    if (!tf) { mode = MODE_OFF; return; }
  } else return;
  g_iot_on = 1;
  atexit(iot_close);
}

void iotrace_frame(void) { frame++; }

/* os motores do Game Boy e do GBA usam o main comum (common/src/main_single.c): o registro começa sozinho, antes do main */
static void __attribute__((constructor)) iotrace_auto(void) { iotrace_init(); }

/* a retirada de uma entrada da FIFO de geometria (tempo da FIFO, gpu3d.c): `X cmd param instante`, o instante em ciclos do barramento (metade do ARM9), como o melonDS conta */
void iotrace_gx(int cmd, uint32_t param, int64_t pop_arm9) {
  if (mode != MODE_TRACE || frame < f0 || frame > f1) return;
  fprintf(tf, "X%d %02X %08X %lld\n", frame, cmd, param, (long long)(pop_arm9 >> 1));
}

void iotrace_io(int cpu, int wr, uint32_t addr, int size, uint32_t val, uint32_t pc) {
  if (mode == MODE_TRACE) {
    if (frame < f0 || frame > f1) return;
    if (nrange) {
      int in = 0;
      for (int i = 0; i < nrange; i++) if (addr >= rlo[i] && addr <= rhi[i]) { in = 1; break; }
      if (!in) return;
    }
    fprintf(tf, "F%d %d %c %08X %d %08X %08X\n", frame, cpu, wr ? 'W' : 'R', addr, size, val, pc);
    return;
  }
  uint32_t h = (addr * 2654435761u ^ (uint32_t)(cpu * 7 + wr * 3 + size)) >> 16;
  for (;;) {
    Rec *r = &tab[h & (HT - 1)];
    if (!r->used) { r->used = 1; r->addr = addr; r->cpu = (uint8_t)cpu; r->wr = (uint8_t)wr; r->size = (uint8_t)size; r->first = val; }
    if (r->addr == addr && r->cpu == cpu && r->wr == wr && r->size == size) {
      r->count++;
      r->toggle |= val ^ r->first;
      for (int i = 0; i < r->nv; i++) if (r->v[i] == val) { r->c[i]++; return; }
      if (r->nv < MAXV) { r->v[r->nv] = val; r->c[r->nv++] = 1; } else r->saturated = 1;
      return;
    }
    h++;
  }
}

#endif
