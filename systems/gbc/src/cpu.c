#include <stdio.h>

#include "gb.h"

/* Base M-cycles per opcode; taken branches add their extra cycles in exec(). */
static const uint8_t CYC[256] = {
    1, 3, 2, 2, 1, 1, 2, 1, 5, 2, 2, 2, 1, 1, 2, 1, /* 0x */
    1, 3, 2, 2, 1, 1, 2, 1, 3, 2, 2, 2, 1, 1, 2, 1, /* 1x */
    2, 3, 2, 2, 1, 1, 2, 1, 2, 2, 2, 2, 1, 1, 2, 1, /* 2x */
    2, 3, 2, 2, 3, 3, 3, 1, 2, 2, 2, 2, 1, 1, 2, 1, /* 3x */
    1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 1, /* 4x */
    1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 1, /* 5x */
    1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 1, /* 6x */
    2, 2, 2, 2, 2, 2, 1, 2, 1, 1, 1, 1, 1, 1, 2, 1, /* 7x */
    1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 1, /* 8x */
    1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 1, /* 9x */
    1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 1, /* Ax */
    1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 1, /* Bx */
    2, 3, 3, 4, 3, 4, 2, 4, 2, 4, 3, 1, 3, 6, 2, 4, /* Cx */
    2, 3, 3, 1, 3, 4, 2, 4, 2, 4, 3, 1, 3, 1, 2, 4, /* Dx */
    3, 3, 2, 1, 1, 4, 2, 4, 4, 1, 4, 1, 1, 1, 2, 4, /* Ex */
    3, 3, 2, 1, 1, 4, 2, 4, 3, 2, 4, 1, 1, 1, 2, 4, /* Fx */
};

#define HL ((g->r[4] << 8) | g->r[5])
#define A g->r[7]

static inline uint8_t fetch(GB *g) { return gb_read(g, g->pc++); }
static inline uint16_t fetch16(GB *g) {
  uint8_t lo = fetch(g);
  return lo | (fetch(g) << 8);
}
static inline uint8_t get_r(GB *g, int i) { return i == 6 ? gb_read(g, HL) : g->r[i]; }
static inline void set_r(GB *g, int i, uint8_t v) {
  if (i == 6) gb_write(g, HL, v);
  else g->r[i] = v;
}
static inline uint16_t rp_get(GB *g, int i) { return i == 3 ? g->sp : (uint16_t)((g->r[i * 2] << 8) | g->r[i * 2 + 1]); }
static inline void rp_set(GB *g, int i, uint16_t v) {
  if (i == 3) g->sp = v;
  else { g->r[i * 2] = v >> 8; g->r[i * 2 + 1] = v; }
}
static inline void set_hl(GB *g, uint16_t v) { g->r[4] = v >> 8; g->r[5] = v; }
static void push16(GB *g, uint16_t v) {
  gb_write(g, --g->sp, v >> 8);
  gb_write(g, --g->sp, v & 0xFF);
}
static uint16_t pop16(GB *g) {
  uint8_t lo = gb_read(g, g->sp++);
  return lo | (gb_read(g, g->sp++) << 8);
}
static bool cc(GB *g, int i) {
  switch (i) {
  case 0: return !(g->f & FZ);
  case 1: return g->f & FZ;
  case 2: return !(g->f & FC);
  default: return g->f & FC;
  }
}

static void alu(GB *g, int op, uint8_t v) {
  unsigned a = A, c = (g->f & FC) ? 1 : 0, cy;
  int r;
  switch (op) {
  case 0: case 1: /* ADD ADC */
    cy = op == 1 ? c : 0;
    r = a + v + cy;
    g->f = ((uint8_t)r ? 0 : FZ) | (((a & 0xF) + (v & 0xF) + cy) > 0xF ? FH : 0) | (r > 0xFF ? FC : 0);
    A = r;
    break;
  case 2: case 3: case 7: /* SUB SBC CP */
    cy = op == 3 ? c : 0;
    r = (int)a - v - (int)cy;
    g->f = FN | ((uint8_t)r ? 0 : FZ) | ((((int)a & 0xF) - (v & 0xF) - (int)cy) < 0 ? FH : 0) | (r < 0 ? FC : 0);
    if (op != 7) A = r;
    break;
  case 4: A = a & v; g->f = FH | (A ? 0 : FZ); break;
  case 5: A = a ^ v; g->f = A ? 0 : FZ; break;
  default: A = a | v; g->f = A ? 0 : FZ; break;
  }
}

static int cb_op(GB *g) {
  uint8_t op = fetch(g);
  int idx = op & 7, y = (op >> 3) & 7;
  uint8_t v = get_r(g, idx), c = 0, oc = (g->f & FC) ? 1 : 0;
  switch (op >> 6) {
  case 0:
    switch (y) {
    case 0: c = v >> 7; v = (v << 1) | c; break;        /* RLC */
    case 1: c = v & 1; v = (v >> 1) | (c << 7); break;  /* RRC */
    case 2: c = v >> 7; v = (v << 1) | oc; break;       /* RL */
    case 3: c = v & 1; v = (v >> 1) | (oc << 7); break; /* RR */
    case 4: c = v >> 7; v <<= 1; break;                 /* SLA */
    case 5: c = v & 1; v = (v >> 1) | (v & 0x80); break;/* SRA */
    case 6: v = (v >> 4) | (v << 4); break;             /* SWAP */
    default: c = v & 1; v >>= 1; break;                 /* SRL */
    }
    g->f = (v ? 0 : FZ) | (c ? FC : 0);
    set_r(g, idx, v);
    break;
  case 1: g->f = (g->f & FC) | FH | (((v >> y) & 1) ? 0 : FZ); break; /* BIT */
  case 2: set_r(g, idx, v & ~(1 << y)); break;                          /* RES */
  default: set_r(g, idx, v | (1 << y)); break;                          /* SET */
  }
  if (idx != 6) return 2;
  return (op >> 6) == 1 ? 3 : 4;
}

static int exec(GB *g) {
  uint8_t op = gb_read(g, g->pc);
  if (g->halt_bug) g->halt_bug = false; /* HALT com IME desligado e interrupção pendente: o byte seguinte é lido duas vezes */
  else g->pc++;
  int cyc = CYC[op];

  if (op >= 0x40 && op < 0x80) {
    if (op == 0x76) {
      if (!(g->ie & g->io[0x0F] & 0x1F)) g->halted = true;
      else if (!g->ime) g->halt_bug = true;
    } else {
      set_r(g, (op >> 3) & 7, get_r(g, op & 7));
    }
    return cyc;
  }
  if (op >= 0x80 && op < 0xC0) {
    alu(g, (op >> 3) & 7, get_r(g, op & 7));
    return cyc;
  }

  switch (op) {
  case 0x00: break;
  case 0x02: gb_write(g, rp_get(g, 0), A); break;
  case 0x12: gb_write(g, rp_get(g, 1), A); break;
  case 0x22: { uint16_t h = HL; gb_write(g, h, A); set_hl(g, h + 1); break; }
  case 0x32: { uint16_t h = HL; gb_write(g, h, A); set_hl(g, h - 1); break; }
  case 0x0A: A = gb_read(g, rp_get(g, 0)); break;
  case 0x1A: A = gb_read(g, rp_get(g, 1)); break;
  case 0x2A: { uint16_t h = HL; A = gb_read(g, h); set_hl(g, h + 1); break; }
  case 0x3A: { uint16_t h = HL; A = gb_read(g, h); set_hl(g, h - 1); break; }
  case 0x07: { uint8_t c = A >> 7; A = (A << 1) | c; g->f = c ? FC : 0; break; }
  case 0x0F: { uint8_t c = A & 1; A = (A >> 1) | (c << 7); g->f = c ? FC : 0; break; }
  case 0x17: { uint8_t c = A >> 7; A = (A << 1) | ((g->f & FC) ? 1 : 0); g->f = c ? FC : 0; break; }
  case 0x1F: { uint8_t c = A & 1; A = (A >> 1) | ((g->f & FC) ? 0x80 : 0); g->f = c ? FC : 0; break; }
  case 0x08: { uint16_t a = fetch16(g); gb_write(g, a, g->sp & 0xFF); gb_write(g, a + 1, g->sp >> 8); break; }
  case 0x10: /* STOP: sem troca de velocidade armada em KEY1 não faz nada; com ela, troca (leva 2050 ciclos de máquina) */
    fetch(g);
    if (g->cgb && (g->io[0x4D] & 1)) { g->dbl = !g->dbl; g->io[0x4D] = 0; g->sysclk = 0; cyc = 2050; }
    break;
  case 0x18: { int8_t e = fetch(g); g->pc += e; break; }
  case 0x27: { /* DAA */
    int a = A;
    if (!(g->f & FN)) {
      if ((g->f & FC) || a > 0x99) { a += 0x60; g->f |= FC; }
      if ((g->f & FH) || (a & 0xF) > 9) a += 6;
    } else {
      if (g->f & FC) a -= 0x60;
      if (g->f & FH) a -= 6;
    }
    A = a;
    g->f = (g->f & (FN | FC)) | (A ? 0 : FZ);
    break;
  }
  case 0x2F: A = ~A; g->f |= FN | FH; break;
  case 0x37: g->f = (g->f & FZ) | FC; break;
  case 0x3F: g->f = (g->f & FZ) | ((g->f & FC) ? 0 : FC); break;
  case 0xC3: g->pc = fetch16(g); break;
  case 0xC9: g->pc = pop16(g); break;
  case 0xD9: g->pc = pop16(g); g->ime = true; break;
  case 0xCB: cyc = cb_op(g); break;
  case 0xCD: { uint16_t a = fetch16(g); push16(g, g->pc); g->pc = a; break; }
  case 0xE0: gb_write(g, 0xFF00 + fetch(g), A); break;
  case 0xF0: A = gb_read(g, 0xFF00 + fetch(g)); break;
  case 0xE2: gb_write(g, 0xFF00 + g->r[1], A); break;
  case 0xF2: A = gb_read(g, 0xFF00 + g->r[1]); break;
  case 0xEA: gb_write(g, fetch16(g), A); break;
  case 0xFA: A = gb_read(g, fetch16(g)); break;
  case 0xE9: g->pc = HL; break;
  case 0xF9: g->sp = HL; break;
  case 0xE8: case 0xF8: { /* ADD SP,e / LD HL,SP+e */
    int8_t e = fetch(g);
    uint16_t r = g->sp + e;
    g->f = (((g->sp & 0xF) + (e & 0xF)) > 0xF ? FH : 0) | (((g->sp & 0xFF) + (e & 0xFF)) > 0xFF ? FC : 0);
    if (op == 0xE8) g->sp = r;
    else set_hl(g, r);
    break;
  }
  case 0xF3: g->ime = false; g->ei_delay = 0; break;
  case 0xFB: g->ei_delay = 2; break;
  default:
    if ((op & 0xCF) == 0x01) rp_set(g, op >> 4, fetch16(g));
    else if ((op & 0xCF) == 0x03) rp_set(g, op >> 4, rp_get(g, op >> 4) + 1);
    else if ((op & 0xCF) == 0x0B) rp_set(g, op >> 4, rp_get(g, op >> 4) - 1);
    else if ((op & 0xCF) == 0x09) { /* ADD HL,rp */
      unsigned h = HL, v = rp_get(g, op >> 4), s = h + v;
      g->f = (g->f & FZ) | (((h & 0xFFF) + (v & 0xFFF)) > 0xFFF ? FH : 0) | (s > 0xFFFF ? FC : 0);
      set_hl(g, s);
    }
    else if ((op & 0xC7) == 0x04) { /* INC r */
      int i = (op >> 3) & 7;
      uint8_t v = get_r(g, i) + 1;
      g->f = (g->f & FC) | (v ? 0 : FZ) | ((v & 0xF) == 0 ? FH : 0);
      set_r(g, i, v);
    }
    else if ((op & 0xC7) == 0x05) { /* DEC r */
      int i = (op >> 3) & 7;
      uint8_t v = get_r(g, i) - 1;
      g->f = (g->f & FC) | FN | (v ? 0 : FZ) | ((v & 0xF) == 0xF ? FH : 0);
      set_r(g, i, v);
    }
    else if ((op & 0xC7) == 0x06) set_r(g, (op >> 3) & 7, fetch(g));
    else if ((op & 0xE7) == 0x20) { int8_t e = fetch(g); if (cc(g, (op >> 3) & 3)) { g->pc += e; cyc++; } }
    else if ((op & 0xE7) == 0xC0) { if (cc(g, (op >> 3) & 3)) { g->pc = pop16(g); cyc += 3; } }
    else if ((op & 0xE7) == 0xC2) { uint16_t a = fetch16(g); if (cc(g, (op >> 3) & 3)) { g->pc = a; cyc++; } }
    else if ((op & 0xE7) == 0xC4) { uint16_t a = fetch16(g); if (cc(g, (op >> 3) & 3)) { push16(g, g->pc); g->pc = a; cyc += 3; } }
    else if ((op & 0xCF) == 0xC1) { /* POP */
      uint16_t v = pop16(g);
      int i = (op >> 4) & 3;
      if (i == 3) { A = v >> 8; g->f = v & 0xF0; }
      else rp_set(g, i, v);
    }
    else if ((op & 0xCF) == 0xC5) { /* PUSH */
      int i = (op >> 4) & 3;
      push16(g, i == 3 ? (uint16_t)((A << 8) | g->f) : rp_get(g, i));
    }
    else if ((op & 0xC7) == 0xC6) alu(g, (op >> 3) & 7, fetch(g));
    else if ((op & 0xC7) == 0xC7) { push16(g, g->pc); g->pc = op & 0x38; }
    else g->illegal_op = op; /* D3 DB DD E3 E4 EB EC ED F4 FC FD */
  }
  return cyc;
}

int cpu_step(GB *g) {
  uint8_t pend = g->ie & g->io[0x0F] & 0x1F;
  if (g->halted) {
    if (!pend) return 1;
    g->halted = false;
  }
  if (g->ime && pend) {
    int bit = __builtin_ctz(pend);
    g->ime = false;
    g->io[0x0F] &= ~(1 << bit);
    push16(g, g->pc);
    g->pc = 0x40 + bit * 8;
    return 5;
  }
  int cyc = exec(g);
  if (g->ei_delay && --g->ei_delay == 0) g->ime = true;
  return cyc;
}
