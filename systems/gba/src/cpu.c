#include <string.h>

#include "gba.h"

/* ARM7TDMI. g->pc é o endereço da instrução em execução: ler r15 dá pc+8 (ARM) ou pc+4 (Thumb). */

static inline uint32_t ror32(uint32_t v, unsigned n) { n &= 31; return n ? (v >> n) | (v << (32 - n)) : v; }
static inline bool thumb(const GBA *g) { return g->cpsr & F_T; }
static inline uint32_t reg(GBA *g, int i) { return i == 15 ? g->pc + (thumb(g) ? 4 : 8) : g->r[i]; }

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

void cpu_set_mode(GBA *g, uint32_t mode) {
  int ob = mode_bank(g->cpsr), nb = mode_bank(mode);
  if (ob != nb) {
    g->bank_sp[ob] = g->r[13]; g->bank_lr[ob] = g->r[14]; g->bank_spsr[ob] = g->spsr;
    if (nb == 1) { memcpy(g->usr_r8, &g->r[8], sizeof g->usr_r8); memcpy(&g->r[8], g->fiq_r8, sizeof g->fiq_r8); }
    else if (ob == 1) { memcpy(g->fiq_r8, &g->r[8], sizeof g->fiq_r8); memcpy(&g->r[8], g->usr_r8, sizeof g->usr_r8); }
    g->r[13] = g->bank_sp[nb]; g->r[14] = g->bank_lr[nb]; g->spsr = g->bank_spsr[nb];
  }
  g->cpsr = (g->cpsr & ~0x1Fu) | (mode & 0x1F);
}

void cpu_set_cpsr(GBA *g, uint32_t v) {
  cpu_set_mode(g, v & 0x1F);
  g->cpsr = (v & ~0x1Fu) | (g->cpsr & 0x1F);
}

void cpu_reset(GBA *g) {
  memset(g->r, 0, sizeof g->r);
  g->cpsr = MODE_SYS; /* o BIOS entrega o controle em modo sistema, com as pilhas dos modos já preparadas */
  g->spsr = 0;
  memset(g->bank_sp, 0, sizeof g->bank_sp); memset(g->bank_lr, 0, sizeof g->bank_lr); memset(g->bank_spsr, 0, sizeof g->bank_spsr);
  g->r[13] = 0x03007F00;
  g->bank_sp[2] = 0x03007FA0; /* irq */
  g->bank_sp[3] = 0x03007FE0; /* svc */
  g->pc = 0x08000000;
  g->last_prefetch_pc = 0;
  g->bios_n = 0; /* o SoftReset pode vir de um tratador: as chamadas que ele interrompeu não voltam */
  g->halted = false;
}

/* ---- tempo ----
 * Cada instrução custa 1 + a espera S da sua busca; o que ela acrescenta fica por conta de cada formato (desvio: recarregar o pipeline; acesso a dados e multiplicação: a busca seguinte deixa de ser sequencial, então + N - S).
 * Com o buffer de pré-busca ligado e o código na ROM, as esperas de dados fora da ROM e dos ciclos internos são em parte absorvidas pela busca adiantada. */
static inline int ws_of(const uint8_t *t, uint32_t a) { uint32_t r = a >> 24; return r < 16 ? t[r] : 0; }

int cpu_prefetch_stall(GBA *g, int wait) {
  uint32_t fr = g->pc >> 24;
  if (fr < 8 || fr > 15 || !g->prefetch) return wait;
  uint32_t pc = g->pc + (thumb(g) ? 4 : 8), dist = g->last_prefetch_pc - pc;
  int max_loads = 8, prev = 0;
  if (dist < 16) { prev = (int)(dist >> 1); max_loads -= prev; }
  int s = g->ws_s16[fr], stall = s + 1, loads = 1;
  while (stall < wait && loads < max_loads) { stall += s; loads++; }
  g->last_prefetch_pc = pc + 2 * (uint32_t)(loads + prev - 1);
  if (stall > wait) wait = stall;
  wait -= g->ws_n16[fr] - s; /* este acesso era N e virou S */
  return wait - stall;       /* as próximas buscas sequenciais já estão no buffer */
}
static inline int data_stall(GBA *g, uint32_t a, int w) { return (a >> 24) < 8 ? cpu_prefetch_stall(g, w) : w; }
/* CPU e vídeo na VRAM durante o desenho: quantos ciclos a mais até um encaixe livre (`wait` já cobrados; `extra` = encaixes livres a pular, 1 nos acessos de 32 bits). */
static int vram_stall(GBA *g, int wait, int extra) {
  enum { T4 = 0x011, T8 = 0x010, A2 = 0x100, A3 = 0x200, B = 0x400 };
  static const uint16_t lut[32] = {
      T4 | A3, T4 << 1 | A3, T4 << 2 | A2, T4 << 3 | A2 | B, T4 | A3, T4 << 1 | A3, T4 << 2 | A2, T4 << 3 | A2 | B,
      A3, A3, A2, A2 | B, T8 | A3, T8 << 1 | A3, T8 << 2 | A2, T8 << 3 | A2 | B,
      A3, A3, A2, A2 | B, T4 | A3, T4 << 1 | A3, T4 << 2 | A2, T4 << 3 | A2 | B,
      A3, A3, A2, A2 | B, T8 | A3, T8 << 1 | A3, T8 << 2 | A2, T8 << 3 | A2 | B};
  int until = HDRAW_CYCLES - g->ppu_cycle, period = -until & 0x1F, stall = until;
  for (int i = 0; i < 16; i++) {
    if (lut[(period + i) & 0x1F] & g->vstall_mask) continue;
    if (!extra) { stall = i; break; }
    extra--;
  }
  stall -= wait;
  return stall < 0 ? 0 : stall;
}
/* acessos de 16 e 32 bits só disputam a parte dos fundos (64 KB, ou 80 KB nos modos de bitmap); os de 8 bits, qualquer endereço de VRAM */
static inline int vram_extra(GBA *g, uint32_t a, int bytes, int wait) {
  if (!g->vstall_mask || (a >> 24) != 6) return 0;
  if (bytes > 1 && (a & 0x1FFFF) >= ((g->io[0] & 7) >= 3 ? 0x14000u : 0x10000u)) return 0;
  if (bytes == 1 && (g->io[0] & 7) >= 3 && (a & 0x1FFFF & 0x1C000) == 0x18000) return 0; /* o vão dos modos de bitmap lê zero sem esperar */
  return vram_stall(g, wait, bytes == 4);
}
/* a gravação de 8 bits na parte dos objetos da VRAM é ignorada e não disputa o barramento */
static inline bool obj_ignored8(const GBA *g, uint32_t a) { return (a >> 24) == 6 && (a & 0x1FFFF) >= ((g->io[0] & 7) >= 3 ? 0x14000u : 0x10000u); }
/* leitura: o acesso, o ciclo interno e a espera; escrita: o acesso e a espera */
static inline uint32_t ld8(GBA *g, uint32_t a) { int w = ws_of(g->ws_n16, a); g->cyc += data_stall(g, a, 2 + w + vram_extra(g, a, 1, w)); return bus_read8(g, a); }
static inline uint32_t ld16(GBA *g, uint32_t a) { int w = ws_of(g->ws_n16, a); g->cyc += data_stall(g, a, 2 + w + vram_extra(g, a, 2, w)); return bus_read16(g, a); }
static inline uint32_t ld32(GBA *g, uint32_t a) { int w = ws_of(g->ws_n32, a); g->cyc += data_stall(g, a, 2 + w + vram_extra(g, a, 4, w)); return bus_read32(g, a); }
static inline void st8(GBA *g, uint32_t a, uint32_t v) { int w = ws_of(g->ws_n16, a); g->cyc += data_stall(g, a, 1 + w + (obj_ignored8(g, a) ? 0 : vram_extra(g, a, 1, w))); bus_write8(g, a, v); }
static inline void st16(GBA *g, uint32_t a, uint32_t v) { int w = ws_of(g->ws_n16, a); g->cyc += data_stall(g, a, 1 + w + vram_extra(g, a, 2, w)); bus_write16(g, a, v); }
static inline void st32(GBA *g, uint32_t a, uint32_t v) { int w = ws_of(g->ws_n32, a); g->cyc += data_stall(g, a, 1 + w + vram_extra(g, a, 4, w)); bus_write32(g, a, v); }
static inline uint32_t ldr_word(GBA *g, uint32_t a) { return ror32(ld32(g, a), (a & 3) * 8); }
static inline uint32_t ldr_half(GBA *g, uint32_t a) { return ror32(ld16(g, a), (a & 1) * 8); }
/* LDRSH num endereço ímpar lê só o byte (com sinal), mas o acesso é de 16 bits */
static inline uint32_t ldr_shalf(GBA *g, uint32_t a) { uint32_t v = ld16(g, a); return (a & 1) ? (uint32_t)(int8_t)(v >> 8) : (uint32_t)(int16_t)v; }
/* depois de um acesso a dados ou de uma multiplicação a busca seguinte é N, não S */
static inline void seq_break(GBA *g) { g->cyc += g->fetch_n - g->fetch_s; }
/* ciclos internos (multiplicação): passam pelo buffer de pré-busca */
static inline void internal(GBA *g, int w) { g->cyc += cpu_prefetch_stall(g, w); }
/* LDM/STM/PUSH/POP: a primeira palavra custa N e as outras S (o primeiro acesso já está no 1 + S da busca); lista vazia transfere 16 palavras */
static void multi_cost(GBA *g, uint32_t a, int n, bool load, bool empty) {
  uint32_t r = a >> 24;
  int s = r < 16 ? g->ws_s32[r] : 0, w = s - (r < 16 ? g->ws_n32[r] : 0);
  if (r == 6 && g->vstall_mask && !empty) { /* VRAM em desenho: cada palavra pode esperar um encaixe livre (a espera acumulada já conta contra a do encaixe) */
    for (int i = 0; i < n; i++) { w++; w += vram_extra(g, a + 4 * (uint32_t)i, 4, w); w++; }
  } else {
    w += empty ? s + 16 : n * (1 + s);
  }
  if (load) w++;
  g->cyc += data_stall(g, a, w);
}

/* ---- flags e ALU ---- */
static inline void set_nz(GBA *g, uint32_t r) { g->cpsr = (g->cpsr & ~(F_N | F_Z)) | (r & F_N) | (r == 0 ? F_Z : 0); }
static inline void set_c(GBA *g, int c) { g->cpsr = (g->cpsr & ~F_C) | (c ? F_C : 0); }

static uint32_t add_cc(GBA *g, uint32_t a, uint32_t b, uint32_t cin, bool set) {
  uint64_t r = (uint64_t)a + b + cin;
  uint32_t res = (uint32_t)r;
  if (set) {
    set_nz(g, res);
    g->cpsr = (g->cpsr & ~(F_C | F_V)) | ((r >> 32) ? F_C : 0) | (((~(a ^ b) & (a ^ res)) >> 31) ? F_V : 0);
  }
  return res;
}

static bool cond_ok(GBA *g, uint32_t c) {
  uint32_t f = g->cpsr;
  bool n = f & F_N, z = f & F_Z, cc = f & F_C, v = f & F_V;
  switch (c) {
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

static uint32_t shift_imm(GBA *g, int type, uint32_t v, int amt, int *carry) {
  switch (type) {
  case 0: if (amt) { *carry = (v >> (32 - amt)) & 1; return v << amt; } return v;
  case 1: if (!amt) { *carry = v >> 31; return 0; } *carry = (v >> (amt - 1)) & 1; return v >> amt;
  case 2:
    if (!amt) amt = 32;
    if (amt >= 32) { *carry = v >> 31; return (uint32_t)((int32_t)v >> 31); }
    *carry = (v >> (amt - 1)) & 1;
    return (uint32_t)((int32_t)v >> amt);
  default:
    if (!amt) { uint32_t c = (g->cpsr & F_C) ? 1 : 0; *carry = v & 1; return (v >> 1) | (c << 31); }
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

/* Escrita no pc por instrução de dados: alinha conforme o estado e marca desvio. */
static inline void jump(GBA *g, uint32_t target) {
  g->pc = target & (thumb(g) ? ~1u : ~3u);
  g->cyc += 2 + ws_of(thumb(g) ? g->ws_n16 : g->ws_n32, g->pc) + ws_of(thumb(g) ? g->ws_s16 : g->ws_s32, g->pc); /* o pipeline se enche de novo: uma busca N e uma S */
  g->branched = true;
}

/* Operações de dados com o resultado de uma operação lógica ou aritmética (usado por ARM e Thumb) */
static uint32_t alu(GBA *g, int opc, uint32_t a, uint32_t b, bool s, int carry, bool *write) {
  uint32_t r;
  *write = true;
  uint32_t cin = (g->cpsr & F_C) ? 1 : 0;
  switch (opc) {
  case 0: r = a & b; goto logic;
  case 1: r = a ^ b; goto logic;
  case 2: return add_cc(g, a, ~b, 1, s);
  case 3: return add_cc(g, b, ~a, 1, s);
  case 4: return add_cc(g, a, b, 0, s);
  case 5: return add_cc(g, a, b, cin, s);
  case 6: return add_cc(g, a, ~b, cin, s);
  case 7: return add_cc(g, b, ~a, cin, s);
  case 8: r = a & b; *write = false; goto logic;
  case 9: r = a ^ b; *write = false; goto logic;
  case 10: *write = false; return add_cc(g, a, ~b, 1, true);
  case 11: *write = false; return add_cc(g, a, b, 0, true);
  case 12: r = a | b; goto logic;
  case 13: r = b; goto logic;
  case 14: r = a & ~b; goto logic;
  default: r = ~b; goto logic;
  }
logic:
  if (s) { set_nz(g, r); set_c(g, carry); }
  return r;
}

/* ---- exceções ---- */
void cpu_irq(GBA *g) {
  uint32_t old = g->cpsr, ret = g->pc + 4;
  cpu_set_mode(g, MODE_IRQ);
  g->spsr = old;
  g->r[14] = ret;
  g->cpsr = (g->cpsr & ~F_T) | F_I;
  g->pc = 0x18;
  g->halted = false;
  g->cyc += 2; /* o pipeline se enche de novo na BIOS, sem espera */
  g->branched = true;
}

/* =================== ARM =================== */

static uint32_t user_reg_read(GBA *g, int i) {
  uint32_t m = g->cpsr & 0x1F;
  if (i >= 8 && i <= 12 && m == MODE_FIQ) return g->usr_r8[i - 8];
  if (i == 13 && mode_bank(m)) return g->bank_sp[0];
  if (i == 14 && mode_bank(m)) return g->bank_lr[0];
  return g->r[i];
}
static void user_reg_write(GBA *g, int i, uint32_t v) {
  uint32_t m = g->cpsr & 0x1F;
  if (i >= 8 && i <= 12 && m == MODE_FIQ) g->usr_r8[i - 8] = v;
  else if (i == 13 && mode_bank(m)) g->bank_sp[0] = v;
  else if (i == 14 && mode_bank(m)) g->bank_lr[0] = v;
  else g->r[i] = v;
}

static int mul_cycles(uint32_t rs, bool is_signed) {
  uint32_t x = is_signed && (int32_t)rs < 0 ? ~rs : rs;
  if (!(x & 0xFFFFFF00)) return 1;
  if (!(x & 0xFFFF0000)) return 2;
  if (!(x & 0xFF000000)) return 3;
  return 4;
}

static void arm_psr(GBA *g, uint32_t op) {
  bool R = op & (1u << 22);
  if ((op & 0x0FBF0FFF) == 0x010F0000) { /* MRS */
    g->r[(op >> 12) & 15] = R ? g->spsr : g->cpsr;
    return;
  }
  uint32_t val;
  if (op & (1u << 25)) val = ror32(op & 0xFF, ((op >> 8) & 15) * 2);
  else val = reg(g, op & 15);
  uint32_t mask = 0;
  if (op & (1u << 19)) mask |= 0xFF000000;
  if (op & (1u << 18)) mask |= 0x00FF0000;
  if (op & (1u << 17)) mask |= 0x0000FF00;
  if (op & (1u << 16)) mask |= 0x000000FF;
  mask &= 0xF00000FF; /* os bits 8 a 27 do PSR não existem no ARM7TDMI */
  if (R) {
    if ((g->cpsr & 0x1F) != MODE_USR && (g->cpsr & 0x1F) != MODE_SYS) g->spsr = (g->spsr & ~mask) | (val & mask);
  } else {
    if ((g->cpsr & 0x1F) == MODE_USR) mask &= 0xF0000000;
    cpu_set_cpsr(g, (g->cpsr & ~mask) | (val & mask));
  }
}

static void arm_dataproc(GBA *g, uint32_t op) {
  int opc = (op >> 21) & 15, rn = (op >> 16) & 15, rd = (op >> 12) & 15;
  bool s = op & (1u << 20);
  int carry = (g->cpsr & F_C) ? 1 : 0;
  uint32_t b, a;
  if (op & (1u << 25)) {
    int rot = ((op >> 8) & 15) * 2;
    b = ror32(op & 0xFF, rot);
    if (rot) carry = b >> 31;
    a = reg(g, rn);
  } else {
    int rm = op & 15, type = (op >> 5) & 3;
    if (op & 0x10) { /* deslocamento por registro: um ciclo a mais, e pc lido adianta 4 */
      g->cyc += 1;
      uint32_t amt = g->r[(op >> 8) & 15] & 0xFF;
      uint32_t v = rm == 15 ? g->pc + 12 : g->r[rm];
      b = shift_reg(type, v, amt, &carry);
      a = rn == 15 ? g->pc + 12 : g->r[rn];
    } else {
      b = shift_imm(g, type, reg(g, rm), (op >> 7) & 31, &carry);
      a = reg(g, rn);
    }
  }
  bool write;
  bool restore = s && rd == 15;
  uint32_t r = alu(g, opc, a, b, s && !restore, carry, &write);
  if (!write) { /* TSTP, TEQP, CMPP, CMNP: comparação com destino r15 e S ligado também copia o SPSR para o CPSR */
    uint32_t m = g->cpsr & 0x1F;
    if (restore && m != MODE_USR && m != MODE_SYS) cpu_set_cpsr(g, g->spsr);
    return;
  }
  if (rd == 15) {
    if (restore) { cpu_set_cpsr(g, g->spsr); }
    jump(g, r);
  } else {
    g->r[rd] = r;
  }
}

static void arm_multiply(GBA *g, uint32_t op) {
  int rd = (op >> 16) & 15, rn = (op >> 12) & 15, rs = (op >> 8) & 15, rm = op & 15;
  bool s = op & (1u << 20);
  uint32_t vs = g->r[rs];
  if (!(op & (1u << 23))) { /* MUL / MLA */
    uint32_t r = g->r[rm] * vs;
    internal(g, mul_cycles(vs, true) + ((op & (1u << 21)) ? 1 : 0));
    if (op & (1u << 21)) r += g->r[rn];
    seq_break(g);
    g->r[rd] = r;
    if (s) set_nz(g, r);
    return;
  }
  bool sgn = op & (1u << 22), acc = op & (1u << 21);
  int rdhi = rd, rdlo = rn;
  uint64_t r;
  if (sgn) r = (uint64_t)((int64_t)(int32_t)g->r[rm] * (int64_t)(int32_t)vs);
  else r = (uint64_t)g->r[rm] * vs;
  if (acc) r += ((uint64_t)g->r[rdhi] << 32) | g->r[rdlo];
  internal(g, mul_cycles(vs, sgn) + 1 + (acc ? 1 : 0));
  seq_break(g);
  g->r[rdlo] = (uint32_t)r;
  g->r[rdhi] = (uint32_t)(r >> 32);
  if (s) { g->cpsr = (g->cpsr & ~(F_N | F_Z)) | ((r >> 63) ? F_N : 0) | (r == 0 ? F_Z : 0); }
}

static void arm_single(GBA *g, uint32_t op) {
  bool I = op & (1u << 25), P = op & (1u << 24), U = op & (1u << 23), B = op & (1u << 22), W = op & (1u << 21), L = op & (1u << 20);
  int rn = (op >> 16) & 15, rd = (op >> 12) & 15;
  uint32_t off;
  if (!I) off = op & 0xFFF;
  else { int c = 0; off = shift_imm(g, (op >> 5) & 3, reg(g, op & 15), (op >> 7) & 31, &c); }
  uint32_t base = reg(g, rn);
  uint32_t wb = U ? base + off : base - off;
  uint32_t addr = P ? wb : base;
  if (L) {
    uint32_t v = B ? ld8(g, addr) : ldr_word(g, addr);
    seq_break(g);
    if ((!P || W) && rn != rd) g->r[rn] = wb;
    if (rd == 15) jump(g, v);
    else g->r[rd] = v;
  } else {
    uint32_t v = rd == 15 ? g->pc + 12 : g->r[rd];
    if (B) st8(g, addr, v);
    else st32(g, addr, v);
    seq_break(g);
    if (!P || W) g->r[rn] = wb;
  }
}

static void arm_half(GBA *g, uint32_t op) {
  bool P = op & (1u << 24), U = op & (1u << 23), imm = op & (1u << 22), W = op & (1u << 21), L = op & (1u << 20);
  int rn = (op >> 16) & 15, rd = (op >> 12) & 15, sh = (op >> 5) & 3;
  uint32_t off = imm ? ((op >> 4) & 0xF0) | (op & 0xF) : g->r[op & 15];
  uint32_t base = reg(g, rn);
  uint32_t wb = U ? base + off : base - off;
  uint32_t addr = P ? wb : base;
  if (L) {
    uint32_t v;
    if (sh == 1) v = ldr_half(g, addr);
    else if (sh == 2) v = (uint32_t)(int8_t)ld8(g, addr);
    else v = ldr_shalf(g, addr);
    seq_break(g);
    if ((!P || W) && rn != rd) g->r[rn] = wb;
    if (rd == 15) jump(g, v);
    else g->r[rd] = v;
  } else {
    uint32_t v = rd == 15 ? g->pc + 12 : g->r[rd];
    st16(g, addr, v);
    seq_break(g);
    if (!P || W) g->r[rn] = wb;
  }
}

static void arm_block(GBA *g, uint32_t op) {
  bool P = op & (1u << 24), U = op & (1u << 23), S = op & (1u << 22), W = op & (1u << 21), L = op & (1u << 20);
  int rn = (op >> 16) & 15;
  uint32_t rlist = op & 0xFFFF, base = g->r[rn];
  bool empty = rlist == 0;
  int n = empty ? 16 : __builtin_popcount(rlist);
  uint32_t start, final;
  if (U) { start = base + (P ? 4 : 0); final = base + 4 * n; }
  else { start = base - 4 * n + (P ? 0 : 4); final = base - 4 * n; }
  if (empty) rlist = 1u << 15;
  bool pc_in = rlist & (1u << 15), user = S && !(L && pc_in);
  uint32_t addr = start;
  int lowest = __builtin_ctz(rlist);
  multi_cost(g, start, n, L, empty);
  for (int i = 0; i < 16; i++) {
    if (!(rlist & (1u << i))) continue;
    if (L) {
      uint32_t v = bus_read32(g, addr);
      if (i == 15) { if (S) cpu_set_cpsr(g, g->spsr); jump(g, v); }
      else if (user) user_reg_write(g, i, v);
      else g->r[i] = v;
    } else {
      uint32_t v;
      if (i == 15) v = g->pc + 12;
      else if (i == rn && W && i != lowest) v = final;
      else if (user) v = user_reg_read(g, i);
      else v = g->r[i];
      bus_write32(g, addr, v);
    }
    addr += 4;
  }
  seq_break(g);
  if (W && !(L && (rlist & (1u << rn)))) g->r[rn] = final;
}

static void arm_swap(GBA *g, uint32_t op) {
  bool B = op & (1u << 22);
  uint32_t addr = g->r[(op >> 16) & 15], src = g->r[op & 15], v;
  if (B) { v = ld8(g, addr); st8(g, addr, src); }
  else { v = ldr_word(g, addr); st32(g, addr, src); }
  g->r[(op >> 12) & 15] = v;
}

static void arm_exec(GBA *g, uint32_t op) {
  if ((op & 0x0FFFFFF0) == 0x012FFF10) { /* BX */
    uint32_t t = g->r[op & 15];
    if (t & 1) g->cpsr |= F_T; else g->cpsr &= ~F_T;
    jump(g, t);
    return;
  }
  switch ((op >> 25) & 7) {
  case 0:
    if ((op & 0x0FC000F0) == 0x00000090 || (op & 0x0F8000F0) == 0x00800090) { arm_multiply(g, op); return; }
    if ((op & 0x0FB00FF0) == 0x01000090) { arm_swap(g, op); return; }
    if ((op & 0x90) == 0x90) { arm_half(g, op); return; }
    __attribute__((fallthrough));
  case 1: {
    int opc = (op >> 21) & 15;
    if (opc >= 8 && opc <= 11 && !(op & (1u << 20))) { arm_psr(g, op); return; }
    arm_dataproc(g, op);
    return;
  }
  case 2: arm_single(g, op); return;
  case 3:
    if (op & 0x10) { g->undefined_count++; return; }
    arm_single(g, op);
    return;
  case 4: arm_block(g, op); return;
  case 5: {
    int32_t off = (int32_t)(op << 8) >> 6;
    if (op & (1u << 24)) g->r[14] = g->pc + 4;
    jump(g, g->pc + 8 + off);
    return;
  }
  case 6: g->undefined_count++; return; /* coprocessador: não existe no GBA */
  default:
    if (op & (1u << 24)) { /* SWI */
      if (!bios_swi(g, (op >> 16) & 0xFF)) g->retry = true; /* repetir esta instrução */
      return;
    }
    g->undefined_count++;
  }
}

/* =================== Thumb =================== */

static void thumb_alu(GBA *g, int opc, int rd, uint32_t rs) {
  uint32_t a = g->r[rd], r;
  int carry = (g->cpsr & F_C) ? 1 : 0;
  bool write = true;
  switch (opc) {
  case 0: r = a & rs; break;
  case 1: r = a ^ rs; break;
  case 2: g->cyc += 1; r = shift_reg(0, a, rs & 0xFF, &carry); set_c(g, carry); break;
  case 3: g->cyc += 1; r = shift_reg(1, a, rs & 0xFF, &carry); set_c(g, carry); break;
  case 4: g->cyc += 1; r = shift_reg(2, a, rs & 0xFF, &carry); set_c(g, carry); break;
  case 5: r = add_cc(g, a, rs, (g->cpsr & F_C) ? 1 : 0, true); goto store;
  case 6: r = add_cc(g, a, ~rs, (g->cpsr & F_C) ? 1 : 0, true); goto store;
  case 7: g->cyc += 1; r = shift_reg(3, a, rs & 0xFF, &carry); set_c(g, carry); break;
  case 8: r = a & rs; write = false; break;
  case 9: r = add_cc(g, 0, ~rs, 1, true); goto store;
  case 10: add_cc(g, a, ~rs, 1, true); return;
  case 11: add_cc(g, a, rs, 0, true); return;
  case 12: r = a | rs; break;
  case 13: r = a * rs; internal(g, mul_cycles(a, true)); seq_break(g); break;
  case 14: r = a & ~rs; break;
  default: r = ~rs; break;
  }
  set_nz(g, r);
store:
  if (write) g->r[rd] = r;
}

static void thumb_exec(GBA *g, uint32_t op) {
  switch (op >> 13) {
  case 0: {
    if (((op >> 11) & 3) == 3) { /* formato 2: soma e subtração */
      int rd = op & 7;
      uint32_t a = g->r[(op >> 3) & 7], b = (op & (1u << 10)) ? (op >> 6) & 7 : g->r[(op >> 6) & 7];
      g->r[rd] = (op & (1u << 9)) ? add_cc(g, a, ~b, 1, true) : add_cc(g, a, b, 0, true);
      return;
    }
    int c = (g->cpsr & F_C) ? 1 : 0;
    uint32_t r = shift_imm(g, (op >> 11) & 3, g->r[(op >> 3) & 7], (op >> 6) & 31, &c);
    g->r[op & 7] = r;
    set_nz(g, r);
    set_c(g, c);
    return;
  }
  case 1: { /* formato 3: imediato de 8 bits */
    int rd = (op >> 8) & 7;
    uint32_t imm = op & 0xFF, a = g->r[rd];
    switch ((op >> 11) & 3) {
    case 0: g->r[rd] = imm; set_nz(g, imm); break;
    case 1: add_cc(g, a, ~imm, 1, true); break;
    case 2: g->r[rd] = add_cc(g, a, imm, 0, true); break;
    default: g->r[rd] = add_cc(g, a, ~imm, 1, true); break;
    }
    return;
  }
  case 2:
    if ((op & 0xFC00) == 0x4000) { thumb_alu(g, (op >> 6) & 15, op & 7, g->r[(op >> 3) & 7]); return; }
    if ((op & 0xFC00) == 0x4400) { /* formato 5: registradores altos e BX */
      int rd = (op & 7) | ((op >> 4) & 8), rs = (op >> 3) & 15;
      uint32_t b = reg(g, rs), a = reg(g, rd);
      switch ((op >> 8) & 3) {
      case 0: { uint32_t r = a + b; if (rd == 15) jump(g, r); else g->r[rd] = r; return; }
      case 1: add_cc(g, a, ~b, 1, true); return;
      case 2: if (rd == 15) jump(g, b); else g->r[rd] = b; return;
      default:
        if (b & 1) g->cpsr |= F_T; else g->cpsr &= ~F_T;
        jump(g, b);
        return;
      }
    }
    if ((op & 0xF800) == 0x4800) { /* formato 6: ldr rd, [pc, #imm] */
      uint32_t addr = ((g->pc + 4) & ~2u) + ((op & 0xFF) << 2);
      g->r[(op >> 8) & 7] = ldr_word(g, addr);
      seq_break(g);
      return;
    }
    {
      uint32_t addr = g->r[(op >> 3) & 7] + g->r[(op >> 6) & 7];
      int rd = op & 7;
      if (!(op & (1u << 9))) { /* formato 7: carga e gravação com registrador */
        bool L = op & (1u << 11), B = op & (1u << 10);
        if (L) g->r[rd] = B ? ld8(g, addr) : ldr_word(g, addr);
        else if (B) st8(g, addr, g->r[rd]);
        else st32(g, addr, g->r[rd]);
      } else { /* formato 8: meia-palavra e bytes com sinal */
        switch ((op >> 10) & 3) {
        case 0: st16(g, addr, g->r[rd]); break;
        case 1: g->r[rd] = (uint32_t)(int8_t)ld8(g, addr); break;
        case 2: g->r[rd] = ldr_half(g, addr); break;
        default: g->r[rd] = ldr_shalf(g, addr); break;
        }
      }
      seq_break(g);
    }
    return;
  case 3: { /* formato 9: carga e gravação com deslocamento imediato */
    bool B = op & (1u << 12), L = op & (1u << 11);
    uint32_t off = (op >> 6) & 31, addr = g->r[(op >> 3) & 7] + (B ? off : off << 2);
    int rd = op & 7;
    if (L) g->r[rd] = B ? ld8(g, addr) : ldr_word(g, addr);
    else if (B) st8(g, addr, g->r[rd]);
    else st32(g, addr, g->r[rd]);
    seq_break(g);
    return;
  }
  case 4:
    if (!(op & (1u << 12))) { /* formato 10: meia-palavra com deslocamento */
      uint32_t addr = g->r[(op >> 3) & 7] + (((op >> 6) & 31) << 1);
      int rd = op & 7;
      if (op & (1u << 11)) g->r[rd] = ldr_half(g, addr);
      else st16(g, addr, g->r[rd]);
      seq_break(g);
    } else { /* formato 11: relativo ao SP */
      uint32_t addr = g->r[13] + ((op & 0xFF) << 2);
      int rd = (op >> 8) & 7;
      if (op & (1u << 11)) g->r[rd] = ldr_word(g, addr);
      else st32(g, addr, g->r[rd]);
      seq_break(g);
    }
    return;
  case 5:
    if (!(op & (1u << 12))) { /* formato 12: carregar endereço */
      uint32_t imm = (op & 0xFF) << 2;
      g->r[(op >> 8) & 7] = (op & (1u << 11)) ? g->r[13] + imm : ((g->pc + 4) & ~2u) + imm;
      return;
    }
    if ((op & 0xFF00) == 0xB000) { /* formato 13: somar ao SP */
      uint32_t imm = (op & 0x7F) << 2;
      g->r[13] = (op & 0x80) ? g->r[13] - imm : g->r[13] + imm;
      return;
    }
    if ((op & 0x0600) == 0x0400) { /* formato 14: PUSH e POP */
      bool L = op & (1u << 11), R = op & (1u << 8);
      uint32_t list = op & 0xFF;
      int n = __builtin_popcount(list) + (R ? 1 : 0);
      if (!L) {
        uint32_t addr = g->r[13] - 4 * n;
        g->r[13] = addr;
        multi_cost(g, addr, n, false, false);
        for (int i = 0; i < 8; i++) if (list & (1u << i)) { bus_write32(g, addr, g->r[i]); addr += 4; }
        if (R) bus_write32(g, addr, g->r[14]);
        seq_break(g);
      } else {
        uint32_t addr = g->r[13];
        multi_cost(g, addr, n, true, false);
        for (int i = 0; i < 8; i++) if (list & (1u << i)) { g->r[i] = bus_read32(g, addr); addr += 4; }
        seq_break(g);
        if (R) { uint32_t v = bus_read32(g, addr); addr += 4; g->r[13] = addr; jump(g, v); return; }
        g->r[13] = addr;
      }
      return;
    }
    g->undefined_count++;
    return;
  case 6:
    if (!(op & (1u << 12))) { /* formato 15: carga e gravação múltiplas */
      int rb = (op >> 8) & 7;
      uint32_t list = op & 0xFF, addr = g->r[rb];
      bool L = op & (1u << 11);
      if (list == 0) { /* lista vazia: transfere só o pc e soma 0x40 */
        multi_cost(g, addr, 0, L, true);
        seq_break(g);
        if (L) jump(g, bus_read32(g, addr));
        else bus_write32(g, addr, g->pc + 6);
        g->r[rb] = addr + 0x40;
        return;
      }
      int n = __builtin_popcount(list);
      uint32_t final = addr + 4 * n;
      int lowest = __builtin_ctz(list);
      multi_cost(g, addr, n, L, false);
      seq_break(g);
      for (int i = 0; i < 8; i++) {
        if (!(list & (1u << i))) continue;
        if (L) g->r[i] = bus_read32(g, addr);
        else bus_write32(g, addr, (i == rb && i != lowest) ? final : g->r[i]);
        addr += 4;
      }
      if (!(L && (list & (1u << rb)))) g->r[rb] = final;
      return;
    }
    { /* formatos 16 e 17: desvio condicional e SWI */
      uint32_t cond = (op >> 8) & 15;
      if (cond == 15) { if (!bios_swi(g, op & 0xFF)) g->retry = true; return; }
      if (cond == 14) { g->undefined_count++; return; }
      if (cond_ok(g, cond)) jump(g, g->pc + 4 + (uint32_t)((int32_t)(int8_t)(op & 0xFF) * 2)); /* sem deslocar um valor negativo: indefinido em C */
      return;
    }
  default:
    if ((op & 0xF800) == 0xE000) { /* formato 18: desvio incondicional */
      jump(g, g->pc + 4 + (uint32_t)(((int32_t)(op << 21)) >> 20));
      return;
    }
    if ((op & 0xF800) == 0xF000) { /* formato 19: BL, primeira metade */
      g->r[14] = g->pc + 4 + (uint32_t)(((int32_t)(op << 21)) >> 9);
      return;
    }
    if ((op & 0xF800) == 0xF800) { /* BL, segunda metade */
      uint32_t t = g->r[14] + ((op & 0x7FF) << 1);
      g->r[14] = (g->pc + 2) | 1;
      jump(g, t);
      return;
    }
    g->undefined_count++;
  }
}

/* =================== passo =================== */

static inline bool irq_pending(GBA *g) {
  uint16_t ie = g->io[0x200] | g->io[0x201] << 8, flags = g->io[0x202] | g->io[0x203] << 8;
  return !(g->cpsr & F_I) && (g->io[0x208] & 1) && (ie & flags);
}

bool cpu_irq_pending(GBA *g) { return irq_pending(g); }

int cpu_step(GBA *g) {
  g->cyc = 0;
  g->branched = false;
  if (irq_pending(g)) { cpu_irq(g); return g->cyc; }
  uint32_t pc = g->pc, size;
  if (pc < 0x3FF8) g->bios_open = bus_read32(g, pc + 8); /* executando dentro do BIOS: a pré-busca é o que se vê de fora */
  if (thumb(g)) {
    size = 2;
    g->fetch_s = ws_of(g->ws_s16, pc); g->fetch_n = ws_of(g->ws_n16, pc);
    g->cyc = 1 + g->fetch_s;
    thumb_exec(g, bus_read16(g, pc));
  } else {
    size = 4;
    g->fetch_s = ws_of(g->ws_s32, pc); g->fetch_n = ws_of(g->ws_n32, pc);
    g->cyc = 1 + g->fetch_s;
    uint32_t op = bus_read32(g, pc);
    if (cond_ok(g, op >> 28)) arm_exec(g, op);
  }
  if (g->retry) { g->retry = false; return g->cyc; } /* a instrução se repete (SWI esperando uma interrupção) */
  if (!g->branched) g->pc = pc + size;
  return g->cyc;
}
