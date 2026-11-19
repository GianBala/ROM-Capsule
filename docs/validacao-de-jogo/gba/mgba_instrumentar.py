#!/usr/bin/env python3
"""mgba_instrumentar.py MGBA_SRC SAIDA

Gera, numa pasta de trabalho FORA do clone do mGBA, cópias instrumentadas de src/gba/io.c e src/gb/io.c para a estratégia E1 (docs/validacao-de-jogo/README.md): cada
leitura de registrador (GBAIORead e GBIORead) é registrada no formato de systems/gba/src/iotrace.c e de systems/gb/src/iotrace.c do nosso motor (POKE_IOTRACE=audit|ARQ.tsv),
para audit_compare.py comparar os dois lados. A função original vira a `*_orig`, e a de mesmo nome passa a chamá-la e registrar o valor.

O clone é só leitura; os arquivos gerados contêm código do mGBA (MPL-2.0) e NÃO devem ir para o repositório. Compile com build_oracle_gba.sh (liga os objetos antes da libmgba.a).
No mGBA a leitura de E/S do GBA é sempre de 16 bits (GBAIORead; o de 8 e o de 32 bits vêm dele) e a do Game Boy de 8: o audit_compare.py junta as larguras por palavra."""
import os, re, sys

if len(sys.argv) < 3:
    sys.exit(__doc__)
src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
aqui = os.path.dirname(os.path.abspath(__file__))

HDR = r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* registro de acessos de E/S: o mesmo formato de systems/SISTEMA/src/iotrace.c (audit|ARQ.tsv) */
enum { IOT_MAXV = 64, IOT_HT = 1 << 14 };
typedef struct { uint32_t addr; uint8_t cpu, wr, size, used; uint64_t count; uint32_t toggle, first; int nv, sat; uint32_t v[IOT_MAXV]; uint64_t c[IOT_MAXV]; } IotRec;
static IotRec *iot_tab; static char iot_path[1100]; static int iot_inited, iot_on;
static void iot_close(void) {
  if (!iot_on) return;
  FILE *f = fopen(iot_path, "w"); if (!f) return;
  fprintf(f, "# cpu\twr\taddr\tsize\tcount\tndist\ttoggle\tvalores (valor:vezes, os 8 mais comuns)\n");
  for (int i = 0; i < IOT_HT; i++) { IotRec *r = &iot_tab[i]; if (!r->used) continue;
    fprintf(f, "%d\t%c\t%08X\t%d\t%llu\t%d%s\t%08X\t", r->cpu, r->wr ? 'W' : 'R', r->addr, r->size, (unsigned long long)r->count, r->nv, r->sat ? "+" : "", r->toggle);
    int printed = 0;
    for (int k = 0; k < 8; k++) { int best = -1; for (int j = 0; j < r->nv; j++) if (r->c[j] && (best < 0 || r->c[j] > r->c[best])) best = j; if (best < 0) break;
      fprintf(f, "%s%X:%llu", printed++ ? "," : "", r->v[best], (unsigned long long)r->c[best]); r->c[best] = 0; }
    fputc('\n', f); }
  fclose(f);
}
static void iot_init(void) {
  iot_inited = 1; const char *e = getenv("POKE_IOTRACE"); if (!e || strncmp(e, "audit|", 6)) return;
  snprintf(iot_path, sizeof iot_path, "%s", e + 6); iot_tab = calloc(IOT_HT, sizeof *iot_tab); if (!iot_tab) return; iot_on = 1; atexit(iot_close);
}
static void iot_rd(uint32_t addr, int size, uint32_t val) {
  if (!iot_inited) iot_init(); if (!iot_on) return;
  uint32_t h = (addr * 2654435761u ^ (uint32_t)size) >> 18;
  for (;;) { IotRec *r = &iot_tab[h & (IOT_HT - 1)];
    if (!r->used) { r->used = 1; r->addr = addr; r->size = (uint8_t)size; r->first = val; }
    if (r->addr == addr && r->size == size) { r->count++; r->toggle |= val ^ r->first;
      for (int i = 0; i < r->nv; i++) if (r->v[i] == val) { r->c[i]++; return; }
      if (r->nv < IOT_MAXV) { r->v[r->nv] = val; r->c[r->nv++] = 1; } else r->sat = 1; return; }
    h++; }
}
'''

def gerar(arq_in, nome_out, antiga, nova, wrapper):
    s = open(os.path.join(src, "src", arq_in), encoding="utf-8").read()
    assert s.count(antiga) == 1, (arq_in, "a assinatura mudou: " + antiga)
    s = s.replace(antiga, nova, 1)
    i = s.index("#include")
    s = s[:i] + HDR + s[i:]
    s += "\n" + wrapper + "\n"
    open(os.path.join(out, nome_out), "w", encoding="utf-8").write(s)

gerar("gba/io.c", "io_gba_instr.c", "uint16_t GBAIORead(struct GBA* gba, uint32_t address) {", "static uint16_t GBAIORead_orig(struct GBA* gba, uint32_t address) {",
      "uint16_t GBAIORead(struct GBA* gba, uint32_t address);\nuint16_t GBAIORead(struct GBA* gba, uint32_t address) { uint16_t v = GBAIORead_orig(gba, address); iot_rd(0x04000000u | address, 2, v); return v; }")
gerar("gb/io.c", "io_gb_instr.c", "uint8_t GBIORead(struct GB* gb, unsigned address) {", "static uint8_t GBIORead_orig(struct GB* gb, unsigned address) {",
      "uint8_t GBIORead(struct GB* gb, unsigned address);\nuint8_t GBIORead(struct GB* gb, unsigned address) { uint8_t v = GBIORead_orig(gb, address); iot_rd(0xFF00u | (address & 0xFF), 1, v); return v; }")
print("gerado em", out)
