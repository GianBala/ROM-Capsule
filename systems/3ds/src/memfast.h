#pragma once
/* Acessos à memória do guest que o interpretador usa no caminho quente (inline). As versões completas, com falha, estão em mem.c. */
#include <string.h>

#include "n3ds.h"

uint32_t mem_rd32_slow(Cpu *c, uint32_t a);
uint16_t mem_rd16_slow(Cpu *c, uint32_t a);
void mem_wr32_slow(Cpu *c, uint32_t a, uint32_t v);
void mem_wr16_slow(Cpu *c, uint32_t a, uint16_t v);

static inline uint32_t fast_rd32(Cpu *c, uint32_t a) {
  const uint8_t *p = c->sys->rpg[a >> PAGE_BITS];
  uint32_t o = a & 0xFFF;
  if (p && o <= 0xFFC) { uint32_t v; memcpy(&v, p + o, 4); return v; }
  return mem_rd32_slow(c, a);
}
static inline uint16_t fast_rd16(Cpu *c, uint32_t a) {
  const uint8_t *p = c->sys->rpg[a >> PAGE_BITS];
  uint32_t o = a & 0xFFF;
  if (p && o <= 0xFFE) { uint16_t v; memcpy(&v, p + o, 2); return v; }
  return mem_rd16_slow(c, a);
}
static inline uint8_t fast_rd8(Cpu *c, uint32_t a) {
  const uint8_t *p = c->sys->rpg[a >> PAGE_BITS];
  if (p) return p[a & 0xFFF];
  return mem_rd8(c, a);
}
static inline void fast_wr32(Cpu *c, uint32_t a, uint32_t v) {
  uint8_t *p = c->sys->wpg[a >> PAGE_BITS];
  uint32_t o = a & 0xFFF;
  if (p && o <= 0xFFC) { memcpy(p + o, &v, 4); return; }
  mem_wr32_slow(c, a, v);
}
static inline void fast_wr16(Cpu *c, uint32_t a, uint16_t v) {
  uint8_t *p = c->sys->wpg[a >> PAGE_BITS];
  uint32_t o = a & 0xFFF;
  if (p && o <= 0xFFE) { memcpy(p + o, &v, 2); return; }
  mem_wr16_slow(c, a, v);
}
static inline void fast_wr8(Cpu *c, uint32_t a, uint8_t v) {
  uint8_t *p = c->sys->wpg[a >> PAGE_BITS];
  if (p) { p[a & 0xFFF] = v; return; }
  mem_wr8(c, a, v);
}
