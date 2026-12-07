#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nds.h"
#include "timing.h"

/* ARM7TDMI (ARMv4T) e ARM946E-S (ARMv5TE). c->pc é o endereço da instrução em execução: ler r15 dá pc+8 (ARM) ou pc+4 (Thumb). */

static inline uint32_t ror32(uint32_t v, unsigned n) { n &= 31; return n ? (v >> n) | (v << (32 - n)) : v; }
static inline bool thumb(const Cpu *c) { return c->cpsr & F_T; }
static inline uint32_t reg(Cpu *c, int i) { return i == 15 ? c->pc + (thumb(c) ? 4 : 8) : c->r[i]; }

static int mode_bank(uint32_t mode) {
  switch (mode & 0x1F) {
  case MODE_FIQ: return 1;
  case MODE_IRQ: return 2;
  case MODE_SVC: return 3;
  case MODE_ABT: return 4;
  case MODE_UND: return 5;
  default: return 0;
  }
}

void cpu_set_mode(Cpu *c, uint32_t mode) {
  int ob = mode_bank(c->cpsr), nb = mode_bank(mode);
  if (ob != nb) {
    c->bank_sp[ob] = c->r[13]; c->bank_lr[ob] = c->r[14]; c->bank_spsr[ob] = c->spsr;
    if (nb == 1) { memcpy(c->usr_r8, &c->r[8], sizeof c->usr_r8); memcpy(&c->r[8], c->fiq_r8, sizeof c->fiq_r8); }
    else if (ob == 1) { memcpy(c->fiq_r8, &c->r[8], sizeof c->fiq_r8); memcpy(&c->r[8], c->usr_r8, sizeof c->usr_r8); }
    c->r[13] = c->bank_sp[nb]; c->r[14] = c->bank_lr[nb]; c->spsr = c->bank_spsr[nb];
  }
  c->cpsr = (c->cpsr & ~0x1Fu) | (mode & 0x1F);
}

void cpu_set_cpsr(Cpu *c, uint32_t v) {
  cpu_set_mode(c, v & 0x1F);
  c->cpsr = (v & ~0x1Fu) | (c->cpsr & 0x1F);
}

void cpu_reset(Cpu *c, NDS *n, bool is9) {
  memset(c, 0, sizeof *c);
  c->nds = n;
  c->is9 = is9;
  c->cpsr = MODE_SYS | F_I | F_F;
  if (is9) c->cp_ctrl = 0x78 | (1u << 13); /* como o BIOS deixa: sem caches nem MPU, vetores no alto */
  if (is9) cpu9_cp15_changed(c);
}

/* ---- acesso à memória (com um custo simples por região) ---- */
static inline int mem_cost(uint32_t a) { return (a >> 24) == 2 ? 2 : 0; } /* (sem a temporização do barramento; com ela, timing.h não usa c->cyc) */
/* com a temporização do barramento ligada (timing.h), cada acesso é anotado e o custo da instrução sai de tm_instr */
static inline void rec(Cpu *c, uint32_t a, int sz, int wr) { if (c->tmode && c->nacc < 17) { c->acc[c->nacc].a = a; c->acc[c->nacc].sz = (uint8_t)sz; c->acc[c->nacc].wr = (uint8_t)wr; c->nacc++; } }
static inline uint32_t rd8(Cpu *c, uint32_t a) { rec(c, a, 1, 0); c->cyc += mem_cost(a); return c->is9 ? bus9_rd8(c->nds, a) : bus7_rd8(c->nds, a); }
static inline uint32_t rd16(Cpu *c, uint32_t a) { rec(c, a, 2, 0); c->cyc += mem_cost(a); return c->is9 ? bus9_rd16(c->nds, a) : bus7_rd16(c->nds, a); }
static inline uint32_t rd32(Cpu *c, uint32_t a) { rec(c, a, 4, 0); c->cyc += mem_cost(a); return c->is9 ? bus9_rd32(c->nds, a) : bus7_rd32(c->nds, a); }
static inline void wr8(Cpu *c, uint32_t a, uint32_t v) { rec(c, a, 1, 1); c->cyc += mem_cost(a); if (c->is9) bus9_wr8(c->nds, a, v); else bus7_wr8(c->nds, a, v); }
static inline void wr16(Cpu *c, uint32_t a, uint32_t v) { rec(c, a, 2, 1); c->cyc += mem_cost(a); if (c->is9) bus9_wr16(c->nds, a, v); else bus7_wr16(c->nds, a, v); }
static inline void wr32(Cpu *c, uint32_t a, uint32_t v) { rec(c, a, 4, 1); c->cyc += mem_cost(a); if (c->is9) bus9_wr32(c->nds, a, v); else bus7_wr32(c->nds, a, v); }
static inline uint32_t ldr_word(Cpu *c, uint32_t a) { return ror32(rd32(c, a & ~3u), (a & 3) * 8); }
/* LDRH desalinhado: o ARM7 gira o byte, o ARM9 ignora o bit 0 */
static inline uint32_t ldr_half(Cpu *c, uint32_t a) { return c->is9 ? rd16(c, a & ~1u) : ror32(rd16(c, a & ~1u), (a & 1) * 8); }
static inline uint32_t ldr_shalf(Cpu *c, uint32_t a) {
  if (c->is9) return (uint32_t)(int16_t)rd16(c, a & ~1u);
  return (a & 1) ? (uint32_t)(int8_t)rd8(c, a) : (uint32_t)(int16_t)rd16(c, a);
}

/* ---- flags e ALU ---- */
static inline void set_nz(Cpu *c, uint32_t r) { c->cpsr = (c->cpsr & ~(F_N | F_Z)) | (r & F_N) | (r == 0 ? F_Z : 0); }
static inline void set_c(Cpu *c, int cf) { c->cpsr = (c->cpsr & ~F_C) | (cf ? F_C : 0); }

static uint32_t add_cc(Cpu *c, uint32_t a, uint32_t b, uint32_t cin, bool set) {
  uint64_t r = (uint64_t)a + b + cin;
  uint32_t res = (uint32_t)r;
  if (set) {
    set_nz(c, res);
    c->cpsr = (c->cpsr & ~(F_C | F_V)) | ((r >> 32) ? F_C : 0) | (((~(a ^ b) & (a ^ res)) >> 31) ? F_V : 0);
  }
  return res;
}

static bool cond_ok(Cpu *c, uint32_t cd) {
  uint32_t f = c->cpsr;
  bool n = f & F_N, z = f & F_Z, cc = f & F_C, v = f & F_V;
  switch (cd) {
  case 0: return z;
  case 1: return !z;
  case 2: return cc;
  case 3: return !cc;
  case 4: return n;
  case 5: return !n;
  case 6: return v;
  case 7: return !v;
  case 8: return cc && !z;
  case 9: return !cc || z;
  case 10: return n == v;
  case 11: return n != v;
  case 12: return !z && n == v;
  case 13: return z || n != v;
  case 14: return true;
  default: return false;
  }
}

static uint32_t shift_imm(Cpu *c, int type, uint32_t v, int amt, int *carry) {
  switch (type) {
  case 0: if (amt) { *carry = (v >> (32 - amt)) & 1; return v << amt; } return v;
  case 1: if (!amt) { *carry = v >> 31; return 0; } *carry = (v >> (amt - 1)) & 1; return v >> amt;
  case 2:
    if (!amt) amt = 32;
    if (amt >= 32) { *carry = v >> 31; return (uint32_t)((int32_t)v >> 31); }
    *carry = (v >> (amt - 1)) & 1;
    return (uint32_t)((int32_t)v >> amt);
  default:
    if (!amt) { uint32_t cf = (c->cpsr & F_C) ? 1 : 0; *carry = v & 1; return (v >> 1) | (cf << 31); }
    *carry = (v >> (amt - 1)) & 1;
    return ror32(v, amt);
  }
}

static uint32_t shift_reg(int type, uint32_t v, uint32_t amt, int *carry) {
  if (amt == 0) return v;
  switch (type) {
  case 0:
    if (amt < 32) { *carry = (v >> (32 - amt)) & 1; return v << amt; }
    *carry = amt == 32 ? v & 1 : 0;
    return 0;
  case 1:
    if (amt < 32) { *carry = (v >> (amt - 1)) & 1; return v >> amt; }
    *carry = amt == 32 ? v >> 31 : 0;
    return 0;
  case 2:
    if (amt < 32) { *carry = (v >> (amt - 1)) & 1; return (uint32_t)((int32_t)v >> amt); }
    *carry = v >> 31;
    return (uint32_t)((int32_t)v >> 31);
  default:
    amt &= 31;
    if (!amt) { *carry = v >> 31; return v; }
    *carry = (v >> (amt - 1)) & 1;
    return ror32(v, amt);
  }
}

static inline void jump(Cpu *c, uint32_t target) {
  c->pc = target & (thumb(c) ? ~1u : ~3u);
  c->cyc += 2;
  c->branched = true;
}

/* desvio com troca de estado (BX, BLX, e no ARMv5 também LDR/LDM/POP no pc) */
static inline void jump_x(Cpu *c, uint32_t target) {
  if (target & 1) c->cpsr |= F_T; else c->cpsr &= ~F_T;
  jump(c, target);
}

static uint32_t alu(Cpu *c, int opc, uint32_t a, uint32_t b, bool s, int carry, bool *write) {
  uint32_t r;
  *write = true;
  uint32_t cin = (c->cpsr & F_C) ? 1 : 0;
  switch (opc) {
  case 0: r = a & b; goto logic;
  case 1: r = a ^ b; goto logic;
  case 2: return add_cc(c, a, ~b, 1, s);
  case 3: return add_cc(c, b, ~a, 1, s);
  case 4: return add_cc(c, a, b, 0, s);
  case 5: return add_cc(c, a, b, cin, s);
  case 6: return add_cc(c, a, ~b, cin, s);
  case 7: return add_cc(c, b, ~a, cin, s);
  case 8: r = a & b; *write = false; goto logic;
  case 9: r = a ^ b; *write = false; goto logic;
  case 10: *write = false; return add_cc(c, a, ~b, 1, true);
  case 11: *write = false; return add_cc(c, a, b, 0, true);
  case 12: r = a | b; goto logic;
  case 13: r = b; goto logic;
  case 14: r = a & ~b; goto logic;
  default: r = ~b; goto logic;
  }
logic:
  if (s) { set_nz(c, r); set_c(c, carry); }
  return r;
}

/* ---- exceções ---- */
static void enter_exception(Cpu *c, uint32_t mode, uint32_t vec, uint32_t ret) {
  uint32_t old = c->cpsr;
  cpu_set_mode(c, mode);
  c->spsr = old;
  c->r[14] = ret;
  c->cpsr = (c->cpsr & ~F_T) | F_I;
  c->pc = c->vec_base + vec;
  c->cyc += 3;
  c->branched = true;
}

static void take_irq(Cpu *c) { enter_exception(c, MODE_IRQ, 0x18, c->pc + 4); }

static void undefined(Cpu *c, uint32_t op) {
  c->undefined_count++;
  c->last_undef_pc = c->pc;
  c->last_undef_op = op;
  enter_exception(c, MODE_UND, 0x04, c->pc + (thumb(c) ? 2 : 4));
}

/* =================== ARM =================== */

static uint32_t user_reg_read(Cpu *c, int i) {
  uint32_t m = c->cpsr & 0x1F;
  if (i >= 8 && i <= 12 && m == MODE_FIQ) return c->usr_r8[i - 8];
  if (i == 13 && mode_bank(m)) return c->bank_sp[0];
  if (i == 14 && mode_bank(m)) return c->bank_lr[0];
  return c->r[i];
}
static void user_reg_write(Cpu *c, int i, uint32_t v) {
  uint32_t m = c->cpsr & 0x1F;
  if (i >= 8 && i <= 12 && m == MODE_FIQ) c->usr_r8[i - 8] = v;
  else if (i == 13 && mode_bank(m)) c->bank_sp[0] = v;
  else if (i == 14 && mode_bank(m)) c->bank_lr[0] = v;
  else c->r[i] = v;
}

static int mul_cycles(uint32_t rs, bool is_signed) {
  uint32_t x = is_signed && (int32_t)rs < 0 ? ~rs : rs;
  if (!(x & 0xFFFFFF00)) return 1;
  if (!(x & 0xFFFF0000)) return 2;
  if (!(x & 0xFF000000)) return 3;
  return 4;
}

static void arm_psr(Cpu *c, uint32_t op) {
  bool R = op & (1u << 22);
  if ((op & 0x0FBF0FFF) == 0x010F0000) { /* MRS */
    c->r[(op >> 12) & 15] = R ? c->spsr : c->cpsr;
    return;
  }
  uint32_t val;
  if (op & (1u << 25)) val = ror32(op & 0xFF, ((op >> 8) & 15) * 2);
  else val = reg(c, op & 15);
  uint32_t mask = 0;
  if (op & (1u << 19)) mask |= 0xFF000000;
  if (op & (1u << 18)) mask |= 0x00FF0000;
  if (op & (1u << 17)) mask |= 0x0000FF00;
  if (op & (1u << 16)) mask |= 0x000000FF;
  if (R) {
    if ((c->cpsr & 0x1F) != MODE_USR && (c->cpsr & 0x1F) != MODE_SYS) c->spsr = (c->spsr & ~mask) | (val & mask);
  } else {
    if ((c->cpsr & 0x1F) == MODE_USR) mask &= 0xF0000000;
    cpu_set_cpsr(c, (c->cpsr & ~mask) | (val & mask));
  }
}

static void arm_dataproc(Cpu *c, uint32_t op) {
  int opc = (op >> 21) & 15, rn = (op >> 16) & 15, rd = (op >> 12) & 15;
  bool s = op & (1u << 20);
  int carry = (c->cpsr & F_C) ? 1 : 0;
  uint32_t b, a;
  if (op & (1u << 25)) {
    int rot = ((op >> 8) & 15) * 2;
    b = ror32(op & 0xFF, rot);
    if (rot) carry = b >> 31;
    a = reg(c, rn);
  } else {
    int rm = op & 15, type = (op >> 5) & 3;
    if (op & 0x10) { /* deslocamento por registrador: um ciclo a mais, e r15 lido adianta 4 */
      c->cyc += 1;
      uint32_t amt = c->r[(op >> 8) & 15] & 0xFF;
      uint32_t v = rm == 15 ? c->pc + 12 : c->r[rm];
      b = shift_reg(type, v, amt, &carry);
      a = rn == 15 ? c->pc + 12 : c->r[rn];
    } else {
      b = shift_imm(c, type, reg(c, rm), (op >> 7) & 31, &carry);
      a = reg(c, rn);
    }
  }
  bool write;
  bool restore = s && rd == 15;
  uint32_t r = alu(c, opc, a, b, s && !restore, carry, &write);
  if (!write) {
    uint32_t m = c->cpsr & 0x1F;
    if (restore && m != MODE_USR && m != MODE_SYS) cpu_set_cpsr(c, c->spsr);
    return;
  }
  if (rd == 15) {
    if (restore) cpu_set_cpsr(c, c->spsr);
    jump(c, r);
  } else {
    c->r[rd] = r;
  }
}

static void arm_multiply(Cpu *c, uint32_t op) {
  int rd = (op >> 16) & 15, rn = (op >> 12) & 15, rs = (op >> 8) & 15, rm = op & 15;
  bool s = op & (1u << 20);
  uint32_t vs = c->r[rs];
  if (!(op & (1u << 23))) { /* MUL / MLA */
    uint32_t r = c->r[rm] * vs;
    c->cyc += mul_cycles(vs, true);
    if (op & (1u << 21)) { r += c->r[rn]; c->cyc += 1; }
    c->r[rd] = r;
    if (s) set_nz(c, r);
    return;
  }
  bool sgn = op & (1u << 22), acc = op & (1u << 21);
  int rdhi = rd, rdlo = rn;
  uint64_t r;
  if (sgn) r = (uint64_t)((int64_t)(int32_t)c->r[rm] * (int64_t)(int32_t)vs);
  else r = (uint64_t)c->r[rm] * vs;
  if (acc) { r += ((uint64_t)c->r[rdhi] << 32) | c->r[rdlo]; c->cyc += 1; }
  c->cyc += mul_cycles(vs, sgn) + 1;
  c->r[rdlo] = (uint32_t)r;
  c->r[rdhi] = (uint32_t)(r >> 32);
  if (s) c->cpsr = (c->cpsr & ~(F_N | F_Z)) | ((r >> 63) ? F_N : 0) | (r == 0 ? F_Z : 0);
}

static void arm_single(Cpu *c, uint32_t op) {
  bool I = op & (1u << 25), P = op & (1u << 24), U = op & (1u << 23), B = op & (1u << 22), W = op & (1u << 21), L = op & (1u << 20);
  int rn = (op >> 16) & 15, rd = (op >> 12) & 15;
  uint32_t off;
  if (!I) off = op & 0xFFF;
  else { int cf = 0; off = shift_imm(c, (op >> 5) & 3, reg(c, op & 15), (op >> 7) & 31, &cf); }
  uint32_t base = reg(c, rn);
  uint32_t wb = U ? base + off : base - off;
  uint32_t addr = P ? wb : base;
  if (L) {
    uint32_t v = B ? rd8(c, addr) : ldr_word(c, addr);
    c->cyc += 1;
    if ((!P || W) && rn != rd) c->r[rn] = wb;
    if (rd == 15) { if (c->is9 && !B) jump_x(c, v); else jump(c, v); }
    else c->r[rd] = v;
  } else {
    uint32_t v = rd == 15 ? c->pc + 12 : c->r[rd];
    if (B) wr8(c, addr, v);
    else wr32(c, addr & ~3u, v);
    if (!P || W) c->r[rn] = wb;
  }
}

static void arm_half(Cpu *c, uint32_t op) {
  bool P = op & (1u << 24), U = op & (1u << 23), imm = op & (1u << 22), W = op & (1u << 21), L = op & (1u << 20);
  int rn = (op >> 16) & 15, rd = (op >> 12) & 15, sh = (op >> 5) & 3;
  uint32_t off = imm ? ((op >> 4) & 0xF0) | (op & 0xF) : c->r[op & 15];
  uint32_t base = reg(c, rn);
  uint32_t wb = U ? base + off : base - off;
  uint32_t addr = P ? wb : base;
  if (L) {
    uint32_t v;
    c->cyc += 1;
    if (sh == 1) v = ldr_half(c, addr);
    else if (sh == 2) v = (uint32_t)(int8_t)rd8(c, addr);
    else v = ldr_shalf(c, addr);
    if ((!P || W) && rn != rd) c->r[rn] = wb;
    if (rd == 15) jump(c, v);
    else c->r[rd] = v;
  } else {
    uint32_t v = rd == 15 ? c->pc + 12 : c->r[rd];
    wr16(c, addr & ~1u, v);
    if (!P || W) c->r[rn] = wb;
  }
}

/* LDRD / STRD (ARMv5TE) */
static void arm_dword(Cpu *c, uint32_t op) {
  bool P = op & (1u << 24), U = op & (1u << 23), imm = op & (1u << 22), W = op & (1u << 21), store = (op & 0x20) != 0;
  int rn = (op >> 16) & 15, rd = (op >> 12) & 15;
  if (rd & 1) { undefined(c, op); return; }
  uint32_t off = imm ? ((op >> 4) & 0xF0) | (op & 0xF) : c->r[op & 15];
  uint32_t base = reg(c, rn);
  uint32_t wb = U ? base + off : base - off;
  uint32_t addr = (P ? wb : base) & ~3u;
  if (store) {
    wr32(c, addr, c->r[rd]);
    wr32(c, addr + 4, rd + 1 == 15 ? c->pc + 12 : c->r[rd + 1]);
  } else {
    c->r[rd] = rd32(c, addr);
    c->r[rd + 1] = rd32(c, addr + 4);
    c->cyc += 1;
  }
  if (!P || W) c->r[rn] = wb;
}

static void arm_block(Cpu *c, uint32_t op) {
  bool P = op & (1u << 24), U = op & (1u << 23), S = op & (1u << 22), W = op & (1u << 21), L = op & (1u << 20);
  int rn = (op >> 16) & 15;
  uint32_t rlist = op & 0xFFFF, base = c->r[rn];
  bool empty = rlist == 0;
  int n = empty ? 16 : __builtin_popcount(rlist);
  uint32_t start, final;
  if (U) { start = base + (P ? 4 : 0); final = base + 4 * n; }
  else { start = base - 4 * n + (P ? 0 : 4); final = base - 4 * n; }
  if (empty && c->is9) { /* ARMv5: lista vazia não transfere nada, mas a base anda 0x40 (como o ARM946E-S é descrito e como outros emuladores o tratam; não conferido num aparelho); o ARM7 transfere o R15 */
    if (W) c->r[rn] = final;
    return;
  }
  if (empty) rlist = 1u << 15;
  bool pc_in = rlist & (1u << 15), user = S && !(L && pc_in);
  uint32_t addr = start & ~3u;
  int lowest = __builtin_ctz(rlist), highest = 31 - __builtin_clz(rlist);
  for (int i = 0; i < 16; i++) {
    if (!(rlist & (1u << i))) continue;
    if (L) {
      uint32_t v = rd32(c, addr);
      if (i == 15) {
        if (S) cpu_set_cpsr(c, c->spsr);
        if (c->is9 && !S) jump_x(c, v); else jump(c, v);
      } else if (user) user_reg_write(c, i, v);
      else c->r[i] = v;
    } else {
      uint32_t v;
      if (i == 15) v = c->pc + 12;
      else if (i == rn && W && !c->is9 && i != lowest) v = final;
      else if (user) v = user_reg_read(c, i);
      else v = c->r[i];
      wr32(c, addr, v);
    }
    addr += 4;
  }
  if (L) c->cyc += 1;
  if (W) {
    bool in = rlist & (1u << rn);
    if (!L || !in) c->r[rn] = final;
    else if (c->is9 && (rlist == (1u << rn) || rn != highest)) c->r[rn] = final; /* ARMv5: LDM com a base na lista só não escreve de volta se ela for a última */
  }
}

static void arm_swap(Cpu *c, uint32_t op) {
  bool B = op & (1u << 22);
  uint32_t addr = c->r[(op >> 16) & 15], src = c->r[op & 15], v;
  if (B) { v = rd8(c, addr); wr8(c, addr, src); }
  else { v = ldr_word(c, addr); wr32(c, addr & ~3u, src); }
  c->cyc += 1;
  c->r[(op >> 12) & 15] = v;
}

/* ---- ARMv5TE: saturação e multiplicações de 16 bits ---- */
static int32_t sat_add(Cpu *c, int32_t a, int32_t b) {
  int64_t r = (int64_t)a + b;
  if (r > INT32_MAX) { c->cpsr |= F_Q; return INT32_MAX; }
  if (r < INT32_MIN) { c->cpsr |= F_Q; return INT32_MIN; }
  return (int32_t)r;
}
static int32_t sat_sub(Cpu *c, int32_t a, int32_t b) {
  int64_t r = (int64_t)a - b;
  if (r > INT32_MAX) { c->cpsr |= F_Q; return INT32_MAX; }
  if (r < INT32_MIN) { c->cpsr |= F_Q; return INT32_MIN; }
  return (int32_t)r;
}

static void arm_qop(Cpu *c, uint32_t op) {
  int rd = (op >> 12) & 15, rn = (op >> 16) & 15, rm = op & 15;
  int32_t m = (int32_t)c->r[rm], nn = (int32_t)c->r[rn];
  switch ((op >> 21) & 3) {
  case 0: c->r[rd] = (uint32_t)sat_add(c, m, nn); break;
  case 1: c->r[rd] = (uint32_t)sat_sub(c, m, nn); break;
  case 2: c->r[rd] = (uint32_t)sat_add(c, m, sat_add(c, nn, nn)); break;
  default: c->r[rd] = (uint32_t)sat_sub(c, m, sat_add(c, nn, nn)); break;
  }
}

static void arm_smul(Cpu *c, uint32_t op) {
  int rd = (op >> 16) & 15, rn = (op >> 12) & 15, rs = (op >> 8) & 15, rm = op & 15;
  bool x = op & 0x20, y = op & 0x40;
  int32_t a = (int16_t)(x ? c->r[rm] >> 16 : c->r[rm]), b = (int16_t)(y ? c->r[rs] >> 16 : c->r[rs]);
  switch ((op >> 21) & 3) {
  case 0: { /* SMLAxy */
    int32_t p = a * b, acc = (int32_t)c->r[rn];
    int32_t r = (int32_t)((uint32_t)p + (uint32_t)acc);
    if (((~(p ^ acc)) & (p ^ r)) < 0) c->cpsr |= F_Q;
    c->r[rd] = (uint32_t)r;
    break;
  }
  case 1: { /* SMLAWy / SMULWy: 32 x 16 >> 16 */
    int32_t m = (int32_t)c->r[rm], yy = (int16_t)(y ? c->r[rs] >> 16 : c->r[rs]);
    int32_t p = (int32_t)(((int64_t)m * yy) >> 16);
    if (x) c->r[rd] = (uint32_t)p; /* SMULWy */
    else {
      int32_t acc = (int32_t)c->r[rn];
      int32_t r = (int32_t)((uint32_t)p + (uint32_t)acc);
      if (((~(p ^ acc)) & (p ^ r)) < 0) c->cpsr |= F_Q;
      c->r[rd] = (uint32_t)r;
    }
    break;
  }
  case 2: { /* SMLALxy: rdhi = bits 19-16, rdlo = bits 15-12 */
    uint64_t acc = (((uint64_t)c->r[rd] << 32) | c->r[rn]) + (uint64_t)((int64_t)a * b); /* a soma de 64 bits dá a volta, como no aparelho */
    c->r[rn] = (uint32_t)acc;
    c->r[rd] = (uint32_t)(acc >> 32);
    break;
  }
  default: c->r[rd] = (uint32_t)(a * b); break; /* SMULxy */
  }
  c->cyc += 1;
}

static void arm_mcr_mrc(Cpu *c, uint32_t op) {
  int cp = (op >> 8) & 15, opc1 = (op >> 21) & 7, crn = (op >> 16) & 15, rd = (op >> 12) & 15, opc2 = (op >> 5) & 7, crm = op & 15;
  if (!c->is9 || cp != 15 || (c->cpsr & 0x1F) == MODE_USR) { undefined(c, op); return; }
  if (op & (1u << 20)) { /* MRC */
    uint32_t v = cp15_read(c, opc1, crn, crm, opc2);
    if (rd == 15) c->cpsr = (c->cpsr & 0x0FFFFFFF) | (v & 0xF0000000);
    else c->r[rd] = v;
  } else {
    cp15_write(c, opc1, crn, crm, opc2, rd == 15 ? c->pc + 12 : c->r[rd]);
  }
  c->cyc += 2;
}

static void arm_exec(Cpu *c, uint32_t op) {
  /* Todos os padrões especiais daqui até o switch (BX, BLX, CLZ, QADD e afins, SMUL e afins, LDRD/STRD, BKPT) têm os bits 27 a 25 da instrução em 000; nas outras classes
   * (dados com imediato, load/store, bloco, desvio, coprocessador) nenhum deles pode valer, e as comparações são puladas. */
  if (((op >> 25) & 7) == 0) {
    if ((op & 0x0FFFFFF0) == 0x012FFF10) { jump_x(c, c->r[op & 15]); return; } /* BX */
    if (c->is9) {
      if ((op & 0x0FFFFFF0) == 0x012FFF30) { /* BLX registrador */
        uint32_t t = c->r[op & 15];
        c->r[14] = c->pc + 4;
        jump_x(c, t);
        return;
      }
      if ((op & 0x0FFF0FF0) == 0x016F0F10) { /* CLZ */
        uint32_t v = c->r[op & 15];
        c->r[(op >> 12) & 15] = v ? (uint32_t)__builtin_clz(v) : 32;
        return;
      }
      if ((op & 0x0F900FF0) == 0x01000050) { arm_qop(c, op); return; }
      if ((op & 0x0F900090) == 0x01000080) { arm_smul(c, op); return; }
      if ((op & 0x0E1000D0) == 0x000000D0) { arm_dword(c, op); return; }
      if ((op & 0xFFF000F0) == 0xE1200070) { undefined(c, op); return; } /* BKPT */
    }
  }
  switch ((op >> 25) & 7) {
  case 0:
    if ((op & 0x0FC000F0) == 0x00000090 || (op & 0x0F8000F0) == 0x00800090) { arm_multiply(c, op); return; }
    if ((op & 0x0FB00FF0) == 0x01000090) { arm_swap(c, op); return; }
    if ((op & 0x90) == 0x90) {
      if ((op & 0x60) == 0 || (!(op & (1u << 20)) && (op & 0x40))) undefined(c, op);
      else arm_half(c, op);
      return;
    }
    __attribute__((fallthrough));
  case 1: {
    int opc = (op >> 21) & 15;
    if (opc >= 8 && opc <= 11 && !(op & (1u << 20))) {
      if ((op & 0x0FBF0FFF) == 0x010F0000 || (op & 0x0DB0F000) == 0x0120F000) { arm_psr(c, op); return; }
      undefined(c, op);
      return;
    }
    arm_dataproc(c, op);
    return;
  }
  case 2: arm_single(c, op); return;
  case 3:
    if (op & 0x10) { undefined(c, op); return; }
    arm_single(c, op);
    return;
  case 4: arm_block(c, op); return;
  case 5: {
    int32_t off = (int32_t)(op << 8) >> 6;
    if (op & (1u << 24)) c->r[14] = c->pc + 4;
    jump(c, c->pc + 8 + off);
    return;
  }
  case 6: undefined(c, op); return;
  default:
    if (op & (1u << 24)) { /* SWI */
      if (!bios_swi(c, (op >> 16) & 0xFF)) c->retry = true;
      return;
    }
    if (op & 0x10) arm_mcr_mrc(c, op);
    else undefined(c, op);
  }
}

/* ARMv5: instruções que usam a condição 1111 (BLX imediato e PLD) */
static void arm_exec_nv(Cpu *c, uint32_t op) {
  if (!c->is9) return;
  if ((op & 0x0E000000) == 0x0A000000) { /* BLX imediato */
    int32_t off = (int32_t)(op << 8) >> 6;
    c->r[14] = c->pc + 4;
    c->cpsr |= F_T;
    jump(c, c->pc + 8 + off + ((op >> 23) & 2));
    return;
  }
  if ((op & 0x0D70F000) == 0x0550F000) { c->cyc += 1; return; } /* PLD */
  undefined(c, op);
}

/* =================== Thumb =================== */

static void thumb_alu(Cpu *c, int opc, int rd, uint32_t rs) {
  uint32_t a = c->r[rd], r;
  int carry = (c->cpsr & F_C) ? 1 : 0;
  bool write = true;
  switch (opc) {
  case 0: r = a & rs; break;
  case 1: r = a ^ rs; break;
  case 2: c->cyc += 1; r = shift_reg(0, a, rs & 0xFF, &carry); set_c(c, carry); break;
  case 3: c->cyc += 1; r = shift_reg(1, a, rs & 0xFF, &carry); set_c(c, carry); break;
  case 4: c->cyc += 1; r = shift_reg(2, a, rs & 0xFF, &carry); set_c(c, carry); break;
  case 5: r = add_cc(c, a, rs, (c->cpsr & F_C) ? 1 : 0, true); goto store;
  case 6: r = add_cc(c, a, ~rs, (c->cpsr & F_C) ? 1 : 0, true); goto store;
  case 7: c->cyc += 1; r = shift_reg(3, a, rs & 0xFF, &carry); set_c(c, carry); break;
  case 8: r = a & rs; write = false; break;
  case 9: r = add_cc(c, 0, ~rs, 1, true); goto store;
  case 10: add_cc(c, a, ~rs, 1, true); return;
  case 11: add_cc(c, a, rs, 0, true); return;
  case 12: r = a | rs; break;
  case 13: r = a * rs; c->cyc += mul_cycles(a, true); break;
  case 14: r = a & ~rs; break;
  default: r = ~rs; break;
  }
  set_nz(c, r);
store:
  if (write) c->r[rd] = r;
}

static void thumb_exec(Cpu *c, uint32_t op) {
  switch (op >> 13) {
  case 0: {
    if (((op >> 11) & 3) == 3) { /* formato 2: soma e subtração */
      int rd = op & 7;
      uint32_t a = c->r[(op >> 3) & 7], b = (op & (1u << 10)) ? (op >> 6) & 7 : c->r[(op >> 6) & 7];
      c->r[rd] = (op & (1u << 9)) ? add_cc(c, a, ~b, 1, true) : add_cc(c, a, b, 0, true);
      return;
    }
    int cf = (c->cpsr & F_C) ? 1 : 0;
    uint32_t r = shift_imm(c, (op >> 11) & 3, c->r[(op >> 3) & 7], (op >> 6) & 31, &cf);
    c->r[op & 7] = r;
    set_nz(c, r);
    set_c(c, cf);
    return;
  }
  case 1: { /* formato 3: imediato de 8 bits */
    int rd = (op >> 8) & 7;
    uint32_t imm = op & 0xFF, a = c->r[rd];
    switch ((op >> 11) & 3) {
    case 0: c->r[rd] = imm; set_nz(c, imm); break;
    case 1: add_cc(c, a, ~imm, 1, true); break;
    case 2: c->r[rd] = add_cc(c, a, imm, 0, true); break;
    default: c->r[rd] = add_cc(c, a, ~imm, 1, true); break;
    }
    return;
  }
  case 2:
    if ((op & 0xFC00) == 0x4000) { thumb_alu(c, (op >> 6) & 15, op & 7, c->r[(op >> 3) & 7]); return; }
    if ((op & 0xFC00) == 0x4400) { /* formato 5: registradores altos, BX e BLX */
      int rd = (op & 7) | ((op >> 4) & 8), rs = (op >> 3) & 15;
      uint32_t b = reg(c, rs), a = reg(c, rd);
      switch ((op >> 8) & 3) {
      case 0: { uint32_t r = a + b; if (rd == 15) jump(c, r); else c->r[rd] = r; return; }
      case 1: add_cc(c, a, ~b, 1, true); return;
      case 2: if (rd == 15) jump(c, b); else c->r[rd] = b; return;
      default:
        if (op & 0x80) { /* BLX registrador */
          if (!c->is9) { undefined(c, op); return; }
          c->r[14] = (c->pc + 2) | 1;
        }
        jump_x(c, b);
        return;
      }
    }
    if ((op & 0xF800) == 0x4800) { /* formato 6: ldr rd, [pc, #imm] */
      uint32_t addr = ((c->pc + 4) & ~2u) + ((op & 0xFF) << 2);
      c->r[(op >> 8) & 7] = ldr_word(c, addr);
      c->cyc += 1;
      return;
    }
    {
      uint32_t addr = c->r[(op >> 3) & 7] + c->r[(op >> 6) & 7];
      int rd = op & 7;
      if (!(op & (1u << 9))) { /* formato 7: carga e gravação com registrador */
        bool L = op & (1u << 11), B = op & (1u << 10);
        if (L) { c->r[rd] = B ? rd8(c, addr) : ldr_word(c, addr); c->cyc += 1; }
        else if (B) wr8(c, addr, c->r[rd]);
        else wr32(c, addr & ~3u, c->r[rd]);
      } else { /* formato 8: meia-palavra e bytes com sinal */
        switch ((op >> 10) & 3) {
        case 0: wr16(c, addr & ~1u, c->r[rd]); break;
        case 1: c->r[rd] = (uint32_t)(int8_t)rd8(c, addr); c->cyc += 1; break;
        case 2: c->r[rd] = ldr_half(c, addr); c->cyc += 1; break;
        default: c->r[rd] = ldr_shalf(c, addr); c->cyc += 1; break;
        }
      }
    }
    return;
  case 3: { /* formato 9: carga e gravação com deslocamento imediato */
    bool B = op & (1u << 12), L = op & (1u << 11);
    uint32_t off = (op >> 6) & 31, addr = c->r[(op >> 3) & 7] + (B ? off : off << 2);
    int rd = op & 7;
    if (L) { c->r[rd] = B ? rd8(c, addr) : ldr_word(c, addr); c->cyc += 1; }
    else if (B) wr8(c, addr, c->r[rd]);
    else wr32(c, addr & ~3u, c->r[rd]);
    return;
  }
  case 4:
    if (!(op & (1u << 12))) { /* formato 10: meia-palavra com deslocamento */
      uint32_t addr = c->r[(op >> 3) & 7] + (((op >> 6) & 31) << 1);
      int rd = op & 7;
      if (op & (1u << 11)) { c->r[rd] = ldr_half(c, addr); c->cyc += 1; }
      else wr16(c, addr & ~1u, c->r[rd]);
    } else { /* formato 11: relativo ao SP */
      uint32_t addr = c->r[13] + ((op & 0xFF) << 2);
      int rd = (op >> 8) & 7;
      if (op & (1u << 11)) { c->r[rd] = ldr_word(c, addr); c->cyc += 1; }
      else wr32(c, addr & ~3u, c->r[rd]);
    }
    return;
  case 5:
    if (!(op & (1u << 12))) { /* formato 12: carregar endereço */
      uint32_t imm = (op & 0xFF) << 2;
      c->r[(op >> 8) & 7] = (op & (1u << 11)) ? c->r[13] + imm : ((c->pc + 4) & ~2u) + imm;
      return;
    }
    if ((op & 0xFF00) == 0xB000) { /* formato 13: somar ao SP */
      uint32_t imm = (op & 0x7F) << 2;
      c->r[13] = (op & 0x80) ? c->r[13] - imm : c->r[13] + imm;
      return;
    }
    if ((op & 0x0600) == 0x0400) { /* formato 14: PUSH e POP */
      bool L = op & (1u << 11), R = op & (1u << 8);
      uint32_t list = op & 0xFF;
      int n = __builtin_popcount(list) + (R ? 1 : 0);
      if (!L) {
        uint32_t addr = c->r[13] - 4 * n;
        c->r[13] = addr;
        for (int i = 0; i < 8; i++) if (list & (1u << i)) { wr32(c, addr, c->r[i]); addr += 4; }
        if (R) wr32(c, addr, c->r[14]);
      } else {
        uint32_t addr = c->r[13];
        for (int i = 0; i < 8; i++) if (list & (1u << i)) { c->r[i] = rd32(c, addr); addr += 4; }
        c->cyc += 1;
        if (R) { uint32_t v = rd32(c, addr); addr += 4; c->r[13] = addr; if (c->is9) jump_x(c, v); else jump(c, v); return; }
        c->r[13] = addr;
      }
      return;
    }
    undefined(c, op); /* inclui BKPT */
    return;
  case 6:
    if (!(op & (1u << 12))) { /* formato 15: carga e gravação múltiplas */
      int rb = (op >> 8) & 7;
      uint32_t list = op & 0xFF, addr = c->r[rb];
      bool L = op & (1u << 11);
      if (list == 0) { /* lista vazia: transfere só o pc e soma 0x40 */
        if (L) jump(c, rd32(c, addr));
        else wr32(c, addr, c->pc + 6);
        c->r[rb] = addr + 0x40;
        return;
      }
      int n = __builtin_popcount(list);
      uint32_t final = addr + 4 * n;
      int lowest = __builtin_ctz(list);
      for (int i = 0; i < 8; i++) {
        if (!(list & (1u << i))) continue;
        if (L) c->r[i] = rd32(c, addr);
        else wr32(c, addr, (i == rb && i != lowest && !c->is9) ? final : c->r[i]);
        addr += 4;
      }
      if (L) c->cyc += 1;
      if (!(L && (list & (1u << rb)))) c->r[rb] = final;
      return;
    }
    { /* formatos 16 e 17: desvio condicional e SWI */
      uint32_t cd = (op >> 8) & 15;
      if (cd == 15) { if (!bios_swi(c, op & 0xFF)) c->retry = true; return; }
      if (cd == 14) { undefined(c, op); return; }
      if (cond_ok(c, cd)) jump(c, c->pc + 4 + (uint32_t)((int32_t)(int8_t)(op & 0xFF) * 2));
      return;
    }
  default:
    if ((op & 0xF800) == 0xE000) { /* formato 18: desvio incondicional */
      jump(c, c->pc + 4 + (uint32_t)(((int32_t)(op << 21)) >> 20));
      return;
    }
    if ((op & 0xF800) == 0xF000) { /* BL, primeira metade */
      c->r[14] = c->pc + 4 + (uint32_t)(((int32_t)(op << 21)) >> 9);
      return;
    }
    if ((op & 0xF800) == 0xF800) { /* BL, segunda metade */
      uint32_t t = c->r[14] + ((op & 0x7FF) << 1);
      c->r[14] = (c->pc + 2) | 1;
      jump(c, t);
      return;
    }
    if ((op & 0xF800) == 0xE800) { /* BLX imediato, segunda metade (ARMv5) */
      if (!c->is9 || (op & 1)) { undefined(c, op); return; }
      uint32_t t = (c->r[14] + ((op & 0x7FF) << 1)) & ~3u;
      c->r[14] = (c->pc + 2) | 1;
      c->cpsr &= ~F_T;
      jump(c, t);
      return;
    }
    undefined(c, op);
  }
}

/* =================== coprocessador 15 (ARM9) =================== */

static void tcm_decode(Cpu *c) {
  c->itcm_on = (c->cp_ctrl & (1u << 18)) != 0;
  c->dtcm_on = (c->cp_ctrl & (1u << 16)) != 0;
  unsigned isz = (c->cp_itcm >> 1) & 31, dsz = (c->cp_dtcm >> 1) & 31;
  uint64_t is = isz >= 3 ? 512ull << isz : 0, ds = dsz >= 3 ? 512ull << dsz : 0;
  c->itcm_size = is > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)is;
  c->dtcm_size = ds > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)ds;
  c->dtcm_base = c->cp_dtcm & 0xFFFFF000;
  if (!c->itcm_on) c->itcm_size = 0;
  if (!c->dtcm_on) c->dtcm_size = 0;
  c->itcm_rsize = (c->cp_ctrl & (1u << 19)) ? 0 : c->itcm_size;
  c->dtcm_rsize = (c->cp_ctrl & (1u << 17)) ? 0 : c->dtcm_size;
  c->vec_base = (c->cp_ctrl & (1u << 13)) ? 0xFFFF0000u : 0;
}

void cpu9_cp15_changed(Cpu *c) { tcm_decode(c); }

uint32_t cp15_read(Cpu *c, int opc1, int crn, int crm, int opc2) {
  switch (crn) {
  case 0:
    if (opc2 == 1) return 0x0F0D2112;
    if (opc2 == 2) return 0x00140180;
    return 0x41059461;
  case 1: return c->cp_ctrl;
  case 2: return opc2 ? c->cp_icache : c->cp_dcache;
  case 3: return c->cp_wbuf;
  case 5: return c->cp_perm[opc2 & 3];
  case 6: return c->cp_region[crm & 7];
  case 9:
    if (crm == 1) return opc2 ? c->cp_itcm : c->cp_dtcm;
    return 0;
  default: return 0;
  }
}

void cp15_write(Cpu *c, int opc1, int crn, int crm, int opc2, uint32_t v) {
  switch (crn) {
  case 1:
    c->cp_ctrl = (c->cp_ctrl & ~0x000FF085u) | (v & 0x000FF085u);
    tcm_decode(c);
    break;
  case 2: if (opc2) c->cp_icache = v & 0xFF; else c->cp_dcache = v & 0xFF; break;
  case 3: c->cp_wbuf = v & 0xFF; break;
  case 5: c->cp_perm[opc2 & 3] = v; break;
  case 6: c->cp_region[crm & 7] = v; break;
  case 7:
    if (crm == 0 && opc2 == 4) nds_halt(c->nds, 0); /* esperar por interrupção */
    break;
  case 9:
    if (crm == 1) {
      if (opc2) c->cp_itcm = v; else c->cp_dtcm = v;
      tcm_decode(c);
    }
    break;
  default: break;
  }
}

/* =================== passo =================== */


#ifdef POKE_TRACE
/* Rastro de instruções para achar esperas de software (só com -DPOKE_TRACE; comando `trace CPU N ARQUIVO` do modo remoto): grava pc, cpsr, r0 e r1 de cada instrução do núcleo escolhido */
FILE *g_tr_file; int g_tr_cpu; long g_tr_left;
/* POKE_PCLOG="cpu:pc[,pc...]:max:arquivo" (cpu 9 ou 7, até 16 pcs em hex separados por vírgula): registra os registradores cada vez que o núcleo chega num dos pcs */
static FILE *pl_fp; static int pl_tried, pl_cpu, pl_n; static uint32_t pl_pc[16]; static long pl_left;
/* POKE_TRTRIG="cpu:pc:n:t0:arquivo": começa o rastro de n instruções (o mesmo formato do comando `trace`) na primeira vez que o núcleo chega em pc depois do ciclo t0 do ARM9 */
static int tg_tried, tg_cpu, tg_done; static uint32_t tg_pc; static long tg_n; static long long tg_t0; static char tg_path[300];
static inline void pclog_hit(const Cpu *c) {
  if (!pl_tried) {
    pl_tried = 1; const char *e = getenv("POKE_PCLOG");
    char lista[300] = "", path[300] = ""; int cpu = 0; long mx = 0;
    if (e && *e && sscanf(e, "%d:%299[0-9a-fA-FxX,]:%ld:%299s", &cpu, lista, &mx, path) == 4) {
      for (char *s = lista; *s && pl_n < 16;) { char *f; unsigned long v = strtoul(s, &f, 16); if (f == s) break; pl_pc[pl_n++] = (uint32_t)v; s = *f == ',' ? f + 1 : f; }
      pl_fp = fopen(path, "w"); pl_cpu = cpu; pl_left = mx;
    }
  }
  if (!tg_tried) {
    tg_tried = 1; const char *e = getenv("POKE_TRTRIG"); unsigned pc = 0;
    if (!(e && *e && sscanf(e, "%d:%x:%ld:%lld:%299s", &tg_cpu, &pc, &tg_n, &tg_t0, tg_path) == 5)) tg_done = 1;
    tg_pc = pc;
  }
  if (!tg_done && c->pc == tg_pc && (c->is9 ? 9 : 7) == tg_cpu && !g_tr_file && (long long)c->time >= tg_t0) {
    tg_done = 1; g_tr_file = fopen(tg_path, "wb");
    if (g_tr_file) { g_tr_cpu = tg_cpu; g_tr_left = tg_n; fprintf(stderr, "rastro disparado em %08X t=%lld\n", tg_pc, (long long)c->time); }
  }
  if (!pl_fp || pl_left <= 0 || (c->is9 ? 9 : 7) != pl_cpu) return;
  int hit = 0;
  for (int k = 0; k < pl_n; k++) if (c->pc == pl_pc[k]) { hit = 1; break; }
  if (!hit) return;
  pl_left--;
  fprintf(pl_fp, "t=%lld pc=%08X cpsr=%08X", (long long)c->time, c->pc, c->cpsr);
  for (int k = 0; k < 15; k++) fprintf(pl_fp, " r%d=%08X", k, c->r[k]);
  fputc(10, pl_fp); fflush(pl_fp);
}
static inline void trace_hit(const Cpu *c) {
  pclog_hit(c);
  if (g_tr_left > 0 && (c->is9 ? 9 : 7) == g_tr_cpu) {
    uint32_t rec[4] = { c->pc, c->cpsr, c->r[0], c->r[1] };
    fwrite(rec, sizeof rec, 1, g_tr_file);
    if (--g_tr_left == 0) { fclose(g_tr_file); g_tr_file = NULL; }
  }
}
#define TRACE_HIT(c) trace_hit(c)
#else
#define TRACE_HIT(c) ((void)0)
#endif

void cpu_run(Cpu *c, int64_t until) {
  int sh = c->is9 ? 0 : 1;
  c->tmode = c->nds->bus_timing;
  while (c->time < until) {
    if (c->halted) { c->time = until; return; }
    c->cyc = 1;
    c->branched = false;
    c->nacc = 0;
    c->skipped = false;
    c->dma_stall = 0;
    c->bios_cyc = 0;
    if (c->irq_line && !(c->cpsr & F_I)) {
      take_irq(c);
      c->time += c->tmode ? tm_irq(c) : (int64_t)c->cyc << sh;
      continue;
    }
    uint32_t pc = c->pc;
    TRACE_HIT(c);
    uint32_t size, op;
    bool th = thumb(c);
    c->in_exec = true;
    if (th) {
      size = 2;
      if (!c->tmode && (pc >> 24) == 2) c->cyc += c->is9 ? 0 : 1;
      op = nds_fetch16(c, pc);
      thumb_exec(c, op);
    } else {
      size = 4;
      if (!c->tmode && (pc >> 24) == 2) c->cyc += c->is9 ? 0 : 2;
      op = nds_fetch32(c, pc);
      uint32_t cd = op >> 28;
      if (cd == 14 || cond_ok(c, cd)) arm_exec(c, op);
      else { c->skipped = true; if (cd == 15) arm_exec_nv(c, op); }
    }
    c->in_exec = false;
    if (c->retry) { c->retry = false; c->time += c->tmode ? tm_retry(c) + c->bios_cyc : (int64_t)(c->cyc + 2) << sh; continue; } /* a instrução se repete (SWI esperando) */
    if (!c->branched) c->pc = pc + size;
    c->time += c->tmode ? (c->dma_stall ? c->dma_stall : c->bios_cyc ? bios_total(c) : tm_instr(c, pc, op, th)) : (int64_t)c->cyc << sh;
  }
}
