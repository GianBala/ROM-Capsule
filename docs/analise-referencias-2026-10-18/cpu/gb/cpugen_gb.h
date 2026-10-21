/* Programa aleatório de SM83 na WRAM: mesma semente, mesmo estado. Evita o que é indefinido (opcodes ilegais, STOP, HALT). */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static uint32_t cg_s;
static uint32_t cg_rnd(void) { cg_s ^= cg_s << 13; cg_s ^= cg_s >> 17; cg_s ^= cg_s << 5; return cg_s; }
static uint32_t cg_pick(uint32_t n) { return cg_rnd() % n; }
enum { PROG = 0xC100, STACK = 0xCFE0, SCR = 0xC200, NPROG = 48 };
typedef struct { uint8_t a, f, b, c, d, e, h, l; uint16_t sp; uint8_t prog[96]; uint8_t scratch[0x100]; uint8_t stackmem[0x20]; int ime; uint8_t hram[0x7F]; } GbCase;
static const uint8_t oplen[256] = {
  1,3,1,1,1,1,2,1,3,1,1,1,1,1,2,1, 2,3,1,1,1,1,2,1,2,1,1,1,1,1,2,1, 2,3,1,1,1,1,2,1,2,1,1,1,1,1,2,1, 2,3,1,1,1,1,2,1,2,1,1,1,1,1,2,1,
  1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
  1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
  1,1,3,3,3,1,2,1,1,1,3,2,3,3,2,1, 1,1,3,1,3,1,2,1,1,1,3,1,3,1,2,1, 2,1,1,1,1,1,2,1,2,1,3,1,1,1,2,1, 2,1,1,1,1,1,2,1,2,1,3,1,1,1,2,1 };
static int illegal(uint8_t op) { return op == 0xD3 || op == 0xDB || op == 0xDD || op == 0xE3 || op == 0xE4 || op == 0xEB || op == 0xEC || op == 0xED || op == 0xF4 || op == 0xFC || op == 0xFD; }
static void cg_make(GbCase *c, uint32_t seed) {
  cg_s = seed * 2654435761u ^ 0x9E3779B9u; if (!cg_s) cg_s = 1; for (int i = 0; i < 6; i++) cg_rnd();
  memset(c, 0, sizeof *c);
  static const uint8_t edge[] = {0x00, 0x01, 0x0F, 0x10, 0x7F, 0x80, 0xFE, 0xFF};
  uint8_t *r = &c->a; for (int i = 0; i < 6; i++) r[i] = cg_pick(3) ? (uint8_t)cg_rnd() : edge[cg_pick(8)];
  c->a = cg_pick(3) ? (uint8_t)cg_rnd() : edge[cg_pick(8)]; c->f = (uint8_t)cg_rnd() & 0xF0;
  /* HL, BC, DE apontam para o bloco de rascunho (ou algo perto, em outra região se GB_REGION) */
  uint16_t base = SCR; const char *e = getenv("GB_REGION"); if (e && *e) base = (uint16_t)strtoul(e, 0, 16);
  uint16_t rb = base + 0x20 + cg_pick(0x80), rd = base + 0x20 + cg_pick(0x80), rh = base + 0x20 + cg_pick(0x80);
  c->b = rb >> 8; c->c = rb; c->d = rd >> 8; c->e = rd; c->h = rh >> 8; c->l = rh;
  if (!e || !*e) { c->c = 0x80 + cg_pick(0x70); } /* LD (C),A cai na HRAM */
  c->sp = STACK;
  for (int i = 0; i < 0x100; i++) { uint8_t v = (uint8_t)cg_rnd(); c->scratch[i] = (illegal(v) || v == 0x10 || v == 0x76) ? 0x00 : v; } /* o programa pode saltar para cá */
  for (int i = 0; i < 0x20; i += 2) { uint16_t t = PROG + cg_pick(NPROG - 6); c->stackmem[i] = t; c->stackmem[i + 1] = t >> 8; }
  for (int i = 0; i < 0x7F; i++) c->hram[i] = (uint8_t)cg_rnd();
  c->ime = cg_pick(2);
  int p = 0;
  while (p < NPROG) {
    uint8_t op = (uint8_t)cg_rnd();
    if (cg_pick(4) == 0) op = 0xCB; /* mais instruções CB */
    if (illegal(op) || op == 0x10 || op == 0x76) op = 0x00;
    int n = oplen[op];
    if (p + n + 2 > NPROG) { c->prog[p++] = 0x00; continue; }
    c->prog[p++] = op;
    if (op == 0xCB) { c->prog[p++] = (uint8_t)cg_rnd(); continue; }
    for (int k = 1; k < n; k++) c->prog[p + k - 1] = (uint8_t)cg_rnd();
    if (op == 0xC3 || op == 0xCD || (op & 0xE7) == 0xC2 || (op & 0xE7) == 0xC4) { uint16_t t = PROG + cg_pick(NPROG - 4); c->prog[p] = t; c->prog[p + 1] = t >> 8; }
    else if (op == 0x18 || (op & 0xE7) == 0x20) c->prog[p] = (int8_t)(cg_pick(13) - 4);
    else if (op == 0xE0 || op == 0xF0) c->prog[p] = 0x80 + cg_pick(0x7F);
    else if (op == 0xEA || op == 0xFA) { uint16_t t = (cg_pick(8) ? SCR : 0xC000) + cg_pick(0x100); c->prog[p] = t; c->prog[p + 1] = t >> 8; }
    p += n - 1;
  }
  for (int i = p; i < 96; i++) c->prog[i] = 0x00;
  for (int i = 0; i < 96; i++) if (illegal(c->prog[i]) || c->prog[i] == 0x10 || c->prog[i] == 0x76) c->prog[i] = 0x00; /* um salto no meio de uma instrução pode cair em um operando */
}
