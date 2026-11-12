#include <stdio.h>

#include "gb.h"

/* O tempo anda dentro da instrução: cada acesso à memória e cada ciclo interno custa um ciclo de máquina (gb_tick(g, 1)), e o acesso
 * acontece no começo do seu ciclo. Os ciclos internos ficam onde o aparelho os tem (por exemplo, o PUSH espera um ciclo antes de
 * gravar e o CALL espera depois de ler o endereço), porque é a ordem entre eles e os acessos que as ROMs de temporização medem. */

#define HL ((g->r[4] << 8) | g->r[5])
#define A g->r[7]

static inline uint8_t rd(GB *g, uint16_t a) {
  if (g->stall) gb_stall(g);
  uint8_t v = gb_cpu_read(g, a);
  gb_tick(g, 1);
  return v;
}
static inline void wr(GB *g, uint16_t a, uint8_t v) {
  if (g->stall) gb_stall(g);
  gb_cpu_write(g, a, v);
  gb_tick(g, 1);
}
static inline void idle(GB *g) {
  if (g->stall) gb_stall(g);
  gb_tick(g, 1);
}

static inline uint8_t fetch(GB *g) { return rd(g, g->pc++); }
static inline uint16_t fetch16(GB *g) {
  uint8_t lo = fetch(g);
  return lo | (fetch(g) << 8);
}
static inline uint8_t get_r(GB *g, int i) { return i == 6 ? rd(g, HL) : g->r[i]; }
static inline void set_r(GB *g, int i, uint8_t v) {
  if (i == 6) wr(g, HL, v);
  else g->r[i] = v;
}
static inline uint16_t rp_get(GB *g, int i) { return i == 3 ? g->sp : (uint16_t)((g->r[i * 2] << 8) | g->r[i * 2 + 1]); }
static inline void rp_set(GB *g, int i, uint16_t v) {
  if (i == 3) g->sp = v;
  else { g->r[i * 2] = v >> 8; g->r[i * 2 + 1] = v; }
}
static inline void set_hl(GB *g, uint16_t v) { g->r[4] = v >> 8; g->r[5] = v; }
static void push16(GB *g, uint16_t v) {
  wr(g, --g->sp, v >> 8);
  wr(g, --g->sp, v & 0xFF);
}
static uint16_t pop16(GB *g) {
  uint8_t lo = rd(g, g->sp++);
  return lo | (rd(g, g->sp++) << 8);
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

static void cb_op(GB *g) {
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
}

static void exec(GB *g) {
  if (g->stall) gb_stall(g);
  uint8_t op = gb_cpu_read(g, g->pc);
  if (g->halt_bug) g->halt_bug = false; /* HALT com IME desligado e interrupção pendente: o byte seguinte é lido duas vezes */
  else g->pc++;
  gb_tick(g, 1);

  if (op >= 0x40 && op < 0x80) {
    if (op == 0x76) {
      if (!(g->ie & g->io[0x0F] & 0x1F)) g->halted = true;
      else if (!g->ime && !g->ei_delay) g->halt_bug = true; /* um EI logo antes já vale: a interrupção pendente é atendida depois do HALT, que não faz nada */
    } else {
      set_r(g, (op >> 3) & 7, get_r(g, op & 7));
    }
    return;
  }
  if (op >= 0x80 && op < 0xC0) {
    alu(g, (op >> 3) & 7, get_r(g, op & 7));
    return;
  }

  switch (op) {
  case 0x00: break;
  case 0x02: wr(g, rp_get(g, 0), A); break;
  case 0x12: wr(g, rp_get(g, 1), A); break;
  case 0x22: { uint16_t h = HL; wr(g, h, A); set_hl(g, h + 1); break; }
  case 0x32: { uint16_t h = HL; wr(g, h, A); set_hl(g, h - 1); break; }
  case 0x0A: A = rd(g, rp_get(g, 0)); break;
  case 0x1A: A = rd(g, rp_get(g, 1)); break;
  case 0x2A: { uint16_t h = HL; A = rd(g, h); set_hl(g, h + 1); break; }
  case 0x3A: { uint16_t h = HL; A = rd(g, h); set_hl(g, h - 1); break; }
  case 0x07: { uint8_t c = A >> 7; A = (A << 1) | c; g->f = c ? FC : 0; break; }
  case 0x0F: { uint8_t c = A & 1; A = (A >> 1) | (c << 7); g->f = c ? FC : 0; break; }
  case 0x17: { uint8_t c = A >> 7; A = (A << 1) | ((g->f & FC) ? 1 : 0); g->f = c ? FC : 0; break; }
  case 0x1F: { uint8_t c = A & 1; A = (A >> 1) | ((g->f & FC) ? 0x80 : 0); g->f = c ? FC : 0; break; }
  case 0x08: { uint16_t a = fetch16(g); wr(g, a, g->sp & 0xFF); wr(g, a + 1, g->sp >> 8); break; }
  case 0x10: /* STOP: sem troca de velocidade armada em KEY1 não faz nada; com ela, troca (a pausa leva 2050 ciclos de máquina depois do STOP, como nos testes speedchange do Gambatte) */
    g->pc++;
    if (g->cgb && (g->io[0x4D] & 1)) { g->dbl = !g->dbl; g->io[0x4D] = 0; g->sysclk = 0; gb_tick(g, 2050); }
    break;
  case 0x18: { int8_t e = fetch(g); idle(g); g->pc += e; break; }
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
  case 0xC3: { uint16_t a = fetch16(g); idle(g); g->pc = a; break; }
  case 0xC9: g->pc = pop16(g); idle(g); break;
  case 0xD9: g->pc = pop16(g); idle(g); g->ime = true; break;
  case 0xCB: cb_op(g); break;
  case 0xCD: { uint16_t a = fetch16(g); idle(g); push16(g, g->pc); g->pc = a; break; }
  case 0xE0: wr(g, 0xFF00 + fetch(g), A); break;
  case 0xF0: A = rd(g, 0xFF00 + fetch(g)); break;
  case 0xE2: wr(g, 0xFF00 + g->r[1], A); break;
  case 0xF2: A = rd(g, 0xFF00 + g->r[1]); break;
  case 0xEA: { uint16_t a = fetch16(g); wr(g, a, A); break; }
  case 0xFA: { uint16_t a = fetch16(g); A = rd(g, a); break; }
  case 0xE9: g->pc = HL; break;
  case 0xF9: idle(g); g->sp = HL; break;
  case 0xE8: case 0xF8: { /* ADD SP,e / LD HL,SP+e */
    int8_t e = fetch(g);
    uint16_t r = g->sp + e;
    g->f = (((g->sp & 0xF) + (e & 0xF)) > 0xF ? FH : 0) | (((g->sp & 0xFF) + (e & 0xFF)) > 0xFF ? FC : 0);
    idle(g);
    if (op == 0xE8) { idle(g); g->sp = r; }
    else set_hl(g, r);
    break;
  }
  case 0xF3: g->ime = false; g->ei_delay = 0; break;
  case 0xFB: if (!g->ei_delay) g->ei_delay = 2; break; /* um EI logo depois de outro não adia a habilitação */
  default:
    if ((op & 0xCF) == 0x01) rp_set(g, op >> 4, fetch16(g));
    else if ((op & 0xCF) == 0x03) { idle(g); rp_set(g, op >> 4, rp_get(g, op >> 4) + 1); }
    else if ((op & 0xCF) == 0x0B) { idle(g); rp_set(g, op >> 4, rp_get(g, op >> 4) - 1); }
    else if ((op & 0xCF) == 0x09) { /* ADD HL,rp */
      unsigned h = HL, v = rp_get(g, op >> 4), s = h + v;
      g->f = (g->f & FZ) | (((h & 0xFFF) + (v & 0xFFF)) > 0xFFF ? FH : 0) | (s > 0xFFFF ? FC : 0);
      idle(g);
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
    else if ((op & 0xC7) == 0x06) { uint8_t n = fetch(g); set_r(g, (op >> 3) & 7, n); }
    else if ((op & 0xE7) == 0x20) { int8_t e = fetch(g); if (cc(g, (op >> 3) & 3)) { idle(g); g->pc += e; } }
    else if ((op & 0xE7) == 0xC0) { idle(g); if (cc(g, (op >> 3) & 3)) { g->pc = pop16(g); idle(g); } }
    else if ((op & 0xE7) == 0xC2) { uint16_t a = fetch16(g); if (cc(g, (op >> 3) & 3)) { idle(g); g->pc = a; } }
    else if ((op & 0xE7) == 0xC4) { uint16_t a = fetch16(g); if (cc(g, (op >> 3) & 3)) { idle(g); push16(g, g->pc); g->pc = a; } }
    else if ((op & 0xCF) == 0xC1) { /* POP */
      uint16_t v = pop16(g);
      int i = (op >> 4) & 3;
      if (i == 3) { A = v >> 8; g->f = v & 0xF0; }
      else rp_set(g, i, v);
    }
    else if ((op & 0xCF) == 0xC5) { /* PUSH */
      int i = (op >> 4) & 3;
      uint16_t v = i == 3 ? (uint16_t)((A << 8) | g->f) : rp_get(g, i);
      idle(g);
      push16(g, v);
    }
    else if ((op & 0xC7) == 0xC6) { uint8_t n = fetch(g); alu(g, (op >> 3) & 7, n); }
    else if ((op & 0xC7) == 0xC7) { idle(g); push16(g, g->pc); g->pc = op & 0x38; }
    else { g->illegal_op = op; g->ime = false; g->pc--; } /* D3 DB DD E3 E4 EB EC ED F4 FC FD: o aparelho trava, repetindo o opcode sem atender interrupções */
  }
}

/* Despacho de interrupção: dois ciclos de espera, o byte alto do PC na pilha, a escolha do vetor (com o IE e o IF de agora: se o
 * próprio empilhamento apagou o pedido, o despacho é cancelado e o PC vai para 0), o byte baixo e um ciclo para carregar o PC. */
static void dispatch(GB *g) {
  g->ime = false;
  idle(g);
  idle(g);
  wr(g, --g->sp, g->pc >> 8);
  uint8_t pend = g->ie & g->io[0x0F] & 0x1F;
  uint16_t vec = 0;
  if (pend) {
    int bit = __builtin_ctz(pend);
    g->io[0x0F] &= ~(1 << bit);
    vec = 0x40 + bit * 8;
  }
  wr(g, --g->sp, g->pc & 0xFF);
  idle(g);
  g->pc = vec;
}

int cpu_step(GB *g) {
  int start = g->mc;
  uint8_t pend = g->ie & g->io[0x0F] & 0x1F;
  if (g->halted) {
    if (!pend) { idle(g); return g->mc - start; }
    g->halted = false;
    if ((pend & -pend) == 4) idle(g); /* a interrupção do timer leva um ciclo de máquina a mais para tirar o HALT (testes tima do Gambatte) */
    else if ((pend & -pend) == 2 && g->cgb && !g->ime && (g->ppu_mode0_dot & 3) == 3) idle(g); /* STAT sem IME: a linha do modo 0 que sobe no último ponto de um passo só vale no passo seguinte (late_m0int_halt e m0int_m0stat do Gambatte) */
  }
  if (g->ime && pend) {
    dispatch(g);
    return g->mc - start;
  }
  exec(g);
  if (g->ei_delay && --g->ei_delay == 0) g->ime = true;
  return g->mc - start;
}
