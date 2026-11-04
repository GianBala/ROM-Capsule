/* Interpretador do ARM11 (ARMv6K, modo de usuário): conjunto ARM e Thumb, as extensões do ARMv6 (SIMD de 8/16 bits, saturação, empacotamento,
 * extensão, REV, LDREX/STREX), CP15 mínimo e o VFPv2 (vfp.c). Só o modo de usuário existe: o kernel é o HLE (kernel.c) e SVC chama direto o HLE.
 * Ciclos: 1 por instrução, mais um custo extra para multiplicação, carga e LDM/STM (aproximação; o 3DS não tem tabela pública exata). */
#include <string.h>

#include "memfast.h"
#include "n3ds.h"

void vfp_exec(Cpu *c, uint32_t insn); /* vfp.c: dados, transferências e LDC/STC dos coprocessadores 10 e 11 */

/* os bits do cpsr: macros e não enum, porque FN (1u << 31) passa do intervalo de int */
#define FN (1u << 31)
#define FZ (1u << 30)
#define FC (1u << 29)
#define FV (1u << 28)
#define FQ (1u << 27)
#define FT (1u << 5)
#define FE (1u << 9)

static uint16_t CONDM[16]; /* bit (cpsr >> 28) = a condição passa */
static bool cond_ready;

static void cond_init(void) {
  for (int cc = 0; cc < 15; cc++) {
    uint16_t m = 0;
    for (int f = 0; f < 16; f++) {
      bool n = f & 8, z = f & 4, cf = f & 2, v = f & 1, r = false;
      switch (cc >> 1) {
      case 0: r = z; break;
      case 1: r = cf; break;
      case 2: r = n; break;
      case 3: r = v; break;
      case 4: r = cf && !z; break;
      case 5: r = n == v; break;
      case 6: r = !z && n == v; break;
      case 7: r = true; break;
      }
      if ((cc & 1) && (cc >> 1) != 7) r = !r;
      if (r) m |= 1u << f;
    }
    CONDM[cc] = m;
  }
  CONDM[14] = 0xFFFF;
  cond_ready = true;
}

static void arm_table_init(void);

void cpu_reset(Cpu *c, N3DS *sys) {
  memset(c, 0, sizeof *c);
  c->sys = sys;
  c->rpg = sys->rpg;
  c->wpg = sys->wpg;
  c->fva = 1;
  if (!cond_ready) { cond_init(); arm_table_init(); }
}

uint32_t cpu_pc(const Cpu *c) { return c->r[15]; }

static inline uint32_t ror32(uint32_t v, unsigned n) { n &= 31; return n ? (v >> n) | (v << (32 - n)) : v; }
#define BIT(x, n) (((x) >> (n)) & 1u)
#define BITS(x, hi, lo) (((x) >> (lo)) & ((1u << ((hi) - (lo) + 1)) - 1u))

static void undef(Cpu *c) {
  if (!c->fault) { c->fault = FAULT_UNDEF; c->fault_pc = c->r[15] - ((c->cpsr & FT) ? 2 : 4); c->fault_addr = 0; c->budget = 0; }
}

static inline uint32_t rd(const Cpu *c, int n) { return n == 15 ? c->r[15] + ((c->cpsr & FT) ? 2 : 4) : c->r[n]; }

static inline void set_nz(Cpu *c, uint32_t v) { c->cpsr = (c->cpsr & ~(FN | FZ)) | (v & FN) | (v == 0 ? FZ : 0); }

/* escrita no PC por BX/LDR/LDM: o bit 0 escolhe Thumb (interworking) */
static inline void branch_ex(Cpu *c, uint32_t t) {
  if (t & 1) { c->cpsr |= FT; c->r[15] = t & ~1u; }
  else { c->cpsr &= ~FT; c->r[15] = t & ~3u; }
}

/* ---- deslocamentos ---- */
static inline uint32_t shift_imm(Cpu *c, uint32_t v, int type, unsigned amt, bool *carry) {
  switch (type) {
  case 0: if (!amt) return v; *carry = (v >> (32 - amt)) & 1; return v << amt;
  case 1: if (!amt) { *carry = v >> 31; return 0; } *carry = (v >> (amt - 1)) & 1; return v >> amt;
  case 2: if (!amt) { *carry = v >> 31; return (uint32_t)((int32_t)v >> 31); } *carry = (v >> (amt - 1)) & 1; return (uint32_t)((int32_t)v >> amt);
  default:
    if (!amt) { uint32_t r = (v >> 1) | (*carry ? 0x80000000u : 0); *carry = v & 1; return r; } /* RRX */
    *carry = (v >> (amt - 1)) & 1; return ror32(v, amt);
  }
}

static inline uint32_t shift_reg(uint32_t v, int type, uint32_t amt, bool *carry) {
  amt &= 0xFF;
  if (!amt) return v;
  switch (type) {
  case 0: if (amt < 32) { *carry = (v >> (32 - amt)) & 1; return v << amt; } *carry = amt == 32 ? (v & 1) : 0; return 0;
  case 1: if (amt < 32) { *carry = (v >> (amt - 1)) & 1; return v >> amt; } *carry = amt == 32 ? (v >> 31) : 0; return 0;
  case 2: if (amt < 32) { *carry = (v >> (amt - 1)) & 1; return (uint32_t)((int32_t)v >> amt); } *carry = v >> 31; return (uint32_t)((int32_t)v >> 31);
  default: amt &= 31; if (!amt) { *carry = v >> 31; return v; } *carry = (v >> (amt - 1)) & 1; return ror32(v, amt);
  }
}

/* ---- aritmética com flags ---- */
static inline uint32_t add_flags(Cpu *c, uint32_t a, uint32_t b, uint32_t cin, bool s) {
  uint64_t r = (uint64_t)a + b + cin;
  uint32_t res = (uint32_t)r;
  if (s) {
    uint32_t f = (res & FN) | (res == 0 ? FZ : 0) | ((r >> 32) ? FC : 0) | ((~(a ^ b) & (a ^ res)) & FN ? FV : 0);
    c->cpsr = (c->cpsr & ~(FN | FZ | FC | FV)) | f;
  }
  return res;
}
static inline uint32_t sub_flags(Cpu *c, uint32_t a, uint32_t b, uint32_t cin, bool s) { return add_flags(c, a, ~b, cin, s); }

/* ---- saturação ---- */
static inline int32_t sat_signed(Cpu *c, int64_t v, int bits) {
  int64_t hi = (1ll << (bits - 1)) - 1, lo = -(1ll << (bits - 1));
  if (v > hi) { c->cpsr |= FQ; return (int32_t)hi; }
  if (v < lo) { c->cpsr |= FQ; return (int32_t)lo; }
  return (int32_t)v;
}
static inline uint32_t sat_unsigned(Cpu *c, int64_t v, int bits) {
  int64_t hi = (1ll << bits) - 1;
  if (v > hi) { c->cpsr |= FQ; return (uint32_t)hi; }
  if (v < 0) { c->cpsr |= FQ; return 0; }
  return (uint32_t)v;
}

static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ---- SIMD de 16 e 8 bits (SADD16 e família): op1 = 1 S, 2 Q, 3 SH, 5 U, 6 UQ, 7 UH; op2 = 0 ADD16, 1 ASX, 2 SAX, 3 SUB16, 4 ADD8, 7 SUB8 ---- */
static uint32_t parallel(Cpu *c, int op1, int op2, uint32_t a, uint32_t b) {
  bool uns = op1 >= 5;
  int kind = op1 & 3; /* 1 = módulo (com GE), 2 = saturado, 3 = pela metade */
  uint32_t res = 0, ge = 0;
  if (op2 <= 3) {
    int32_t av[2], bv[2], r[2];
    for (int i = 0; i < 2; i++) {
      av[i] = uns ? (int32_t)((a >> (16 * i)) & 0xFFFF) : (int16_t)(a >> (16 * i));
      bv[i] = uns ? (int32_t)((b >> (16 * i)) & 0xFFFF) : (int16_t)(b >> (16 * i));
    }
    switch (op2) { /* [0] = meia palavra baixa, [1] = alta */
    case 0: r[0] = av[0] + bv[0]; r[1] = av[1] + bv[1]; break;
    case 1: r[0] = av[0] - bv[1]; r[1] = av[1] + bv[0]; break; /* ASX: baixa = a.lo - b.hi, alta = a.hi + b.lo */
    case 2: r[0] = av[0] + bv[1]; r[1] = av[1] - bv[0]; break; /* SAX */
    default: r[0] = av[0] - bv[0]; r[1] = av[1] - bv[1]; break;
    }
    for (int i = 0; i < 2; i++) {
      int32_t v = r[i];
      if (kind == 1) { bool sub = (op2 == 3) || (op2 == 1 && i == 0) || (op2 == 2 && i == 1); ge |= (uns ? (sub ? v >= 0 : v >= 0x10000) : v >= 0) ? (3u << (2 * i)) : 0; }
      else if (kind == 2) v = uns ? clampi(v, 0, 0xFFFF) : clampi(v, -32768, 32767); /* as versões saturadas em paralelo não mexem no Q */
      else v >>= 1;
      res |= ((uint32_t)v & 0xFFFF) << (16 * i);
    }
  } else {
    for (int i = 0; i < 4; i++) {
      int32_t x = uns ? (int32_t)((a >> (8 * i)) & 0xFF) : (int8_t)(a >> (8 * i));
      int32_t y = uns ? (int32_t)((b >> (8 * i)) & 0xFF) : (int8_t)(b >> (8 * i));
      int32_t v = op2 == 4 ? x + y : x - y;
      if (kind == 1) ge |= (uns ? (op2 == 4 ? v >= 0x100 : v >= 0) : v >= 0) ? (1u << i) : 0;
      else if (kind == 2) v = uns ? clampi(v, 0, 0xFF) : clampi(v, -128, 127);
      else v >>= 1;
      res |= ((uint32_t)v & 0xFF) << (8 * i);
    }
  }
  if (kind == 1) c->cpsr = (c->cpsr & ~0x000F0000u) | (ge << 16);
  return res;
}

static uint32_t extend(uint32_t v, int kind) { /* 0 SXTB16, 1 SXTB, 2 SXTH, 4 UXTB16, 5 UXTB, 6 UXTH */
  switch (kind) {
  case 0: return ((uint32_t)(int32_t)(int8_t)v & 0xFFFF) | ((uint32_t)(int32_t)(int8_t)(v >> 16) << 16);
  case 1: return (uint32_t)(int32_t)(int8_t)v;
  case 2: return (uint32_t)(int32_t)(int16_t)v;
  case 4: return (v & 0xFF) | (v & 0x00FF0000);
  case 5: return v & 0xFF;
  default: return v & 0xFFFF;
  }
}
static uint32_t extend_add(uint32_t a, uint32_t e, int kind) { /* SXTAB16/UXTAB16 somam por meia palavra; os outros, a palavra */
  if (kind == 0 || kind == 4) return ((a + e) & 0xFFFF) | ((((a >> 16) + (e >> 16)) & 0xFFFF) << 16);
  return a + e;
}

/* ---- carga e gravação ---- */
static inline void ldst_word(Cpu *c, uint32_t insn, uint32_t addr, uint32_t *wb_base, bool post, bool wb) {
  int rd_ = BITS(insn, 15, 12), rn = BITS(insn, 19, 16);
  bool load = BIT(insn, 20), byte = BIT(insn, 22);
  if (load) {
    uint32_t v = byte ? fast_rd8(c, addr) : fast_rd32(c, addr); /* o ARMv6 do 3DS aceita LDR desalinhado (bit U do CP15) */
    if (post || wb) c->r[rn] = *wb_base;
    if (rd_ == 15) branch_ex(c, v);
    else c->r[rd_] = v;
    c->budget -= 1;
  } else {
    uint32_t v = rd(c, rd_) + (rd_ == 15 ? 4 : 0); /* STR do PC grava endereço + 12 */
    if (byte) fast_wr8(c, addr, (uint8_t)v); else fast_wr32(c, addr, v);
    if (post || wb) c->r[rn] = *wb_base;
  }
}

static void exec_ldm(Cpu *c, uint32_t insn) {
  int rn = BITS(insn, 19, 16);
  uint32_t list = insn & 0xFFFF, base = rd(c, rn);
  bool P = BIT(insn, 24), U = BIT(insn, 23), W = BIT(insn, 21), L = BIT(insn, 20);
  int cnt = __builtin_popcount(list);
  uint32_t start = U ? (P ? base + 4 : base) : (P ? base - 4 * cnt : base - 4 * cnt + 4);
  uint32_t wbv = U ? base + 4 * cnt : base - 4 * cnt, a = start;
  if (!list) { undef(c); return; }
  c->budget -= cnt;
  if (L) {
    uint32_t pcv = 0;
    bool haspc = list & 0x8000;
    for (int i = 0; i < 15; i++) if (list & (1u << i)) { c->r[i] = fast_rd32(c, a); a += 4; }
    if (haspc) pcv = fast_rd32(c, a);
    if (W && !(list & (1u << rn))) c->r[rn] = wbv;
    if (haspc) branch_ex(c, pcv);
  } else {
    for (int i = 0; i < 16; i++) if (list & (1u << i)) {
      uint32_t v = i == 15 ? c->r[15] + 8 : c->r[i];
      if (i == rn && W && (list & ((1u << i) - 1))) v = wbv; /* base gravada depois de outro registrador: o valor novo */
      fast_wr32(c, a, v);
      a += 4;
    }
    if (W) c->r[rn] = wbv;
  }
}

static void exec_cp15(Cpu *c, uint32_t insn) { /* MRC/MCR p15 */
  int op1 = BITS(insn, 23, 21), crn = BITS(insn, 19, 16), rt = BITS(insn, 15, 12), op2 = BITS(insn, 7, 5), crm = BITS(insn, 3, 0);
  bool mrc = BIT(insn, 20);
  if (mrc) {
    uint32_t v = 0;
    if (op1 == 0 && crn == 13 && crm == 0 && op2 == 3) v = c->tls;                    /* TPIDRURO */
    else if (op1 == 0 && crn == 0 && crm == 0 && op2 == 0) v = 0x410FB024;           /* ID principal: ARM11 MPCore r0p4 */
    else if (op1 == 0 && crn == 0 && crm == 0 && op2 == 5) v = 0;                    /* MPIDR: este núcleo (o HLE decide o número do núcleo) */
    else if (crn == 7 || crn == 13) v = 0;
    else { undef(c); return; }
    if (rt == 15) { c->cpsr = (c->cpsr & 0x0FFFFFFF) | (v & 0xF0000000); } else c->r[rt] = v;
  } else {
    if (crn == 7 && (crm == 10 || crm == 5 || crm == 14 || crm == 11 || crm == 6 || crm == 1 || crm == 2)) return; /* cache e barreiras: sem efeito no HLE */
    if (crn == 7 && crm == 0 && op2 == 4) return;                                                                 /* WFI (legado) */
    if (crn == 13) return;
    undef(c);
  }
}

static void arm_media(Cpu *c, uint32_t insn) { /* bits 27:25 = 011 e bit 4 = 1 */
  uint32_t hi = BITS(insn, 27, 20), lo = BITS(insn, 7, 4);
  int rd_ = BITS(insn, 15, 12), rn = BITS(insn, 19, 16), rm = BITS(insn, 3, 0);
  if (hi >= 0x61 && hi <= 0x67 && hi != 0x64 && (lo & 1) && BITS(insn, 11, 8) == 15) { /* SADD16 e família */
    int op1 = hi & 7, op2 = BITS(insn, 7, 5);
    if (op2 == 5 || op2 == 6 || op1 == 0 || op1 == 4) { undef(c); return; }
    c->r[BITS(insn, 15, 12)] = parallel(c, op1, op2, rd(c, rn), rd(c, rm));
    return;
  }
  switch (hi) {
  case 0x68:
    if ((lo & 3) == 1) { /* PKHBT / PKHTB */
      uint32_t a = rd(c, rn), b = rd(c, rm);
      unsigned sh = BITS(insn, 11, 7);
      if (!BIT(insn, 6)) { b <<= sh; c->r[rd_] = (a & 0xFFFF) | (b & 0xFFFF0000); }
      else { b = sh ? (uint32_t)((int32_t)b >> sh) : (uint32_t)((int32_t)b >> 31); c->r[rd_] = (b & 0xFFFF) | (a & 0xFFFF0000); }
      return;
    }
    if (lo == 0xB && BITS(insn, 11, 8) == 15) { /* SEL */
      uint32_t ge = BITS(c->cpsr, 19, 16), m = 0, a = rd(c, rn), b = rd(c, rm);
      for (int i = 0; i < 4; i++) if (ge & (1u << i)) m |= 0xFFu << (8 * i);
      c->r[rd_] = (a & m) | (b & ~m);
      return;
    }
    if (lo == 7) { uint32_t e = extend(ror32(rd(c, rm), 8 * BITS(insn, 11, 10)), 0); c->r[rd_] = rn == 15 ? e : extend_add(rd(c, rn), e, 0); return; }
    break;
  case 0x6A: case 0x6B:
    if ((lo & 7) == 1 || (lo & 7) == 5) { /* SSAT */
      unsigned sh = BITS(insn, 11, 7);
      int32_t v = (int32_t)rd(c, rm);
      if (BIT(insn, 6)) v = sh ? v >> sh : v >> 31; else v = (int32_t)((uint32_t)v << sh);
      c->r[rd_] = (uint32_t)sat_signed(c, v, BITS(insn, 20, 16) + 1);
      return;
    }
    if (hi == 0x6A && lo == 3) { /* SSAT16 */
      uint32_t v = rd(c, rm);
      int bits = BITS(insn, 19, 16) + 1;
      c->r[rd_] = ((uint32_t)sat_signed(c, (int16_t)v, bits) & 0xFFFF) | ((uint32_t)sat_signed(c, (int16_t)(v >> 16), bits) << 16);
      return;
    }
    if (hi == 0x6B && lo == 3) { uint32_t v = rd(c, rm); c->r[rd_] = __builtin_bswap32(v); return; }      /* REV */
    if (hi == 0x6B && lo == 0xB) { uint32_t v = rd(c, rm); c->r[rd_] = ((v & 0x00FF00FF) << 8) | ((v >> 8) & 0x00FF00FF); return; } /* REV16 */
    if (lo == 7) { int k = hi == 0x6A ? 1 : 2; uint32_t e = extend(ror32(rd(c, rm), 8 * BITS(insn, 11, 10)), k); c->r[rd_] = rn == 15 ? e : extend_add(rd(c, rn), e, k); return; }
    break;
  case 0x6C:
    if (lo == 7) { uint32_t e = extend(ror32(rd(c, rm), 8 * BITS(insn, 11, 10)), 4); c->r[rd_] = rn == 15 ? e : extend_add(rd(c, rn), e, 4); return; }
    break;
  case 0x6E: case 0x6F:
    if ((lo & 7) == 1 || (lo & 7) == 5) { /* USAT */
      unsigned sh = BITS(insn, 11, 7);
      int32_t v = (int32_t)rd(c, rm);
      if (BIT(insn, 6)) v = sh ? v >> sh : v >> 31; else v = (int32_t)((uint32_t)v << sh);
      c->r[rd_] = sat_unsigned(c, v, BITS(insn, 20, 16));
      return;
    }
    if (hi == 0x6E && lo == 3) { /* USAT16 */
      uint32_t v = rd(c, rm);
      int bits = BITS(insn, 19, 16);
      c->r[rd_] = (sat_unsigned(c, (int16_t)v, bits) & 0xFFFF) | (sat_unsigned(c, (int16_t)(v >> 16), bits) << 16);
      return;
    }
    if (hi == 0x6F && lo == 0xB) { uint32_t v = rd(c, rm); c->r[rd_] = (uint32_t)(int32_t)(int16_t)(uint16_t)((v << 8) | ((v >> 8) & 0xFF)); return; } /* REVSH */
    if (lo == 7) { int k = hi == 0x6E ? 5 : 6; uint32_t e = extend(ror32(rd(c, rm), 8 * BITS(insn, 11, 10)), k); c->r[rd_] = rn == 15 ? e : extend_add(rd(c, rn), e, k); return; }
    break;
  case 0x70: { /* SMUAD, SMUSD, SMLAD, SMLSD: Rd em 19:16, Ra em 15:12, Rm em 11:8, Rn em 3:0 */
    int rdd = BITS(insn, 19, 16), ra = BITS(insn, 15, 12), rmm = BITS(insn, 11, 8), rnn = BITS(insn, 3, 0);
    uint32_t m = rd(c, rmm);
    if (BIT(insn, 5)) m = ror32(m, 16);
    uint32_t n = rd(c, rnn);
    int64_t p1 = (int64_t)(int16_t)n * (int16_t)m, p2 = (int64_t)(int16_t)(n >> 16) * (int16_t)(m >> 16);
    int64_t r;
    if ((lo & 0xC) == 0) { r = p1 + p2; if (r != (int32_t)r) c->cpsr |= FQ; } /* só a soma dos produtos pode estourar */
    else if ((lo & 0xC) == 4) r = p1 - p2;
    else { undef(c); return; }
    r = (int32_t)r;
    if (ra != 15) { r += (int32_t)rd(c, ra); if (r != (int32_t)r) c->cpsr |= FQ; }
    c->r[rdd] = (uint32_t)r;
    return;
  }
  case 0x74: { /* SMLALD, SMLSLD */
    int rh = BITS(insn, 19, 16), rl = BITS(insn, 15, 12), rmm = BITS(insn, 11, 8), rnn = BITS(insn, 3, 0);
    uint32_t m = rd(c, rmm);
    if (BIT(insn, 5)) m = ror32(m, 16);
    uint32_t n = rd(c, rnn);
    int64_t p1 = (int64_t)(int16_t)n * (int16_t)m, p2 = (int64_t)(int16_t)(n >> 16) * (int16_t)(m >> 16);
    int64_t acc = (int64_t)(((uint64_t)c->r[rh] << 32) | c->r[rl]);
    if ((lo & 0xC) == 0) acc += p1 + p2; else if ((lo & 0xC) == 4) acc += p1 - p2; else { undef(c); return; }
    c->r[rl] = (uint32_t)acc;
    c->r[rh] = (uint32_t)((uint64_t)acc >> 32);
    return;
  }
  case 0x75: { /* SMMLA, SMMUL, SMMLS */
    int rdd = BITS(insn, 19, 16), ra = BITS(insn, 15, 12), rmm = BITS(insn, 11, 8), rnn = BITS(insn, 3, 0);
    int64_t p = (int64_t)(int32_t)rd(c, rnn) * (int32_t)rd(c, rmm);
    int64_t acc = (int64_t)((uint64_t)(ra == 15 ? 0 : rd(c, ra)) << 32);
    if ((lo & 0xC) == 0) p = acc + p; else if ((lo & 0xC) == 0xC) p = acc - p; else { undef(c); return; }
    if (BIT(insn, 5)) p += 0x80000000ll;
    c->r[rdd] = (uint32_t)(p >> 32);
    return;
  }
  case 0x78: { /* USAD8, USADA8 */
    if (lo != 1) break;
    int rdd = BITS(insn, 19, 16), ra = BITS(insn, 15, 12), rmm = BITS(insn, 11, 8), rnn = BITS(insn, 3, 0);
    uint32_t a = rd(c, rnn), b = rd(c, rmm), s = 0;
    for (int i = 0; i < 4; i++) { int x = (a >> (8 * i)) & 0xFF, y = (b >> (8 * i)) & 0xFF; s += x > y ? x - y : y - x; }
    if (ra != 15) s += rd(c, ra);
    c->r[rdd] = s;
    return;
  }
  default: break;
  }
  undef(c);
}

/* multiplicações de meia palavra, saturadas e miscelânea (bits 27:23 = 00010, bit 20 = 0) */
static void arm_misc(Cpu *c, uint32_t insn) {
  uint32_t op = BITS(insn, 22, 21), lo = BITS(insn, 7, 4);
  int rm = BITS(insn, 3, 0), rd_ = BITS(insn, 15, 12);
  switch (lo) {
  case 0: /* MRS / MSR registrador */
    if (op == 0 || op == 2) { if (BIT(insn, 22)) { undef(c); return; } c->r[BITS(insn, 15, 12)] = c->cpsr; return; } /* MRS (SPSR não existe no modo de usuário) */
    if (op == 1 || op == 3) {
      if (BIT(insn, 22)) { undef(c); return; }
      uint32_t m = 0, v = rd(c, rm);
      if (BIT(insn, 19)) m |= 0xF8000000u;
      if (BIT(insn, 18)) m |= 0x000F0000u;
      c->cpsr = (c->cpsr & ~m) | (v & m);
      return;
    }
    break;
  case 1: /* BX, CLZ */
    if (op == 1) { branch_ex(c, rd(c, rm)); return; }
    if (op == 3) { uint32_t v = rd(c, rm); c->r[BITS(insn, 15, 12)] = v ? (uint32_t)__builtin_clz(v) : 32; return; }
    break;
  case 2: if (op == 1) { /* BXJ: sem Jazelle, vale como BX */ branch_ex(c, rd(c, rm)); return; } break;
  case 3: if (op == 1) { uint32_t t = rd(c, rm); c->r[14] = c->r[15]; branch_ex(c, t); return; } break; /* BLX registrador */
  case 5: { /* QADD, QSUB, QDADD, QDSUB */
    int64_t a = (int32_t)rd(c, rm), b = (int32_t)rd(c, BITS(insn, 19, 16));
    if (op >= 2) b = sat_signed(c, 2 * b, 32);
    int64_t r = (op & 1) ? a - b : a + b;
    c->r[rd_] = (uint32_t)sat_signed(c, r, 32);
    return;
  }
  case 7: if (op == 1) { if (!c->fault) { c->fault = FAULT_UNSUPPORTED; c->fault_pc = c->r[15] - 4; c->budget = 0; } return; } break; /* BKPT */
  default: /* SMLAxy, SMLAWy, SMULWy, SMLALxy, SMULxy: lo = 1xy0 */
    if ((lo & 9) == 8) {
      int rdd = BITS(insn, 19, 16), ra = BITS(insn, 15, 12), rmm = BITS(insn, 11, 8), rnn = BITS(insn, 3, 0);
      bool x = BIT(insn, 5), y = BIT(insn, 6);
      uint32_t n = rd(c, rnn), m = rd(c, rmm);
      int32_t nh = x ? (int16_t)(n >> 16) : (int16_t)n, mh = y ? (int16_t)(m >> 16) : (int16_t)m;
      if (op == 0) { int64_t r = (int64_t)nh * mh + (int32_t)rd(c, ra); if (r != (int32_t)r) c->cpsr |= FQ; c->r[rdd] = (uint32_t)r; return; } /* SMLAxy */
      if (op == 1) { /* SMLAWy (x = 0) e SMULWy (x = 1) */
        int64_t p = ((int64_t)(int32_t)n * mh) >> 16;
        if (!x) { p += (int32_t)rd(c, ra); if (p != (int32_t)p) c->cpsr |= FQ; }
        c->r[rdd] = (uint32_t)p;
        return;
      }
      if (op == 2) { /* SMLALxy */
        int64_t acc = (int64_t)(((uint64_t)c->r[rdd] << 32) | c->r[ra]) + (int64_t)nh * mh;
        c->r[ra] = (uint32_t)acc;
        c->r[rdd] = (uint32_t)((uint64_t)acc >> 32);
        return;
      }
      c->r[rdd] = (uint32_t)((int64_t)nh * mh); /* SMULxy */
      return;
    }
    break;
  }
  undef(c);
}

/* O miolo do processamento de dados: com op e s constantes (os tratadores especializados abaixo) o compilador dobra o switch inteiro. */
static inline __attribute__((always_inline)) void dp_do(Cpu *c, uint32_t insn, int op, bool s, uint32_t a, uint32_t b, bool carry) {
  int rd_ = BITS(insn, 15, 12);
  uint32_t r = 0;
  bool logical = false, write = true;
  uint32_t cin = (c->cpsr & FC) ? 1 : 0;
  switch (op) {
  case 0: r = a & b; logical = true; break;
  case 1: r = a ^ b; logical = true; break;
  case 2: r = sub_flags(c, a, b, 1, s); break;
  case 3: r = sub_flags(c, b, a, 1, s); break;
  case 4: r = add_flags(c, a, b, 0, s); break;
  case 5: r = add_flags(c, a, b, cin, s); break;
  case 6: r = sub_flags(c, a, b, cin, s); break;
  case 7: r = sub_flags(c, b, a, cin, s); break;
  case 8: r = a & b; logical = true; write = false; break;
  case 9: r = a ^ b; logical = true; write = false; break;
  case 10: sub_flags(c, a, b, 1, true); write = false; break;
  case 11: add_flags(c, a, b, 0, true); write = false; break;
  case 12: r = a | b; logical = true; break;
  case 13: r = b; logical = true; break;
  case 14: r = a & ~b; logical = true; break;
  default: r = ~b; logical = true; break;
  }
  if (logical && s) { set_nz(c, r); c->cpsr = (c->cpsr & ~FC) | (carry ? FC : 0); }
  if (write) { if (rd_ == 15) c->r[15] = r & ~3u; else c->r[rd_] = r; }
}

static void arm_dp(Cpu *c, uint32_t insn, bool imm) {
  int op = BITS(insn, 24, 21), rn = BITS(insn, 19, 16);
  bool s = BIT(insn, 20);
  bool carry = (c->cpsr & FC) != 0;
  uint32_t b, a;
  if (imm) {
    b = ror32(insn & 0xFF, 2 * BITS(insn, 11, 8));
    if (BITS(insn, 11, 8)) carry = b >> 31;
    a = rd(c, rn);
  } else {
    int rm = BITS(insn, 3, 0), type = BITS(insn, 6, 5);
    if (BIT(insn, 4)) { /* deslocamento por registrador: o PC lido vale endereço + 12 */
      a = rn == 15 ? c->r[15] + 8 : c->r[rn];
      uint32_t v = rm == 15 ? c->r[15] + 8 : c->r[rm];
      b = shift_reg(v, type, c->r[BITS(insn, 11, 8)], &carry);
    } else {
      a = rd(c, rn);
      b = shift_imm(c, rd(c, rm), type, BITS(insn, 11, 7), &carry);
    }
  }
  dp_do(c, insn, op, s, a, b, carry);
}

static void arm_mul(Cpu *c, uint32_t insn) { /* multiplicações de 32 e 64 bits e UMAAL */
  int rdh = BITS(insn, 19, 16), rl = BITS(insn, 15, 12), rs = BITS(insn, 11, 8), rm = BITS(insn, 3, 0);
  bool s = BIT(insn, 20);
  c->budget -= 2;
  if ((insn & 0x0FC000F0) == 0x00000090) { /* MUL, MLA */
    uint32_t r = rd(c, rm) * rd(c, rs);
    if (BIT(insn, 21)) r += rd(c, rl);
    c->r[rdh] = r;
    if (s) set_nz(c, r);
    return;
  }
  uint64_t a = rd(c, rm), b = rd(c, rs), r;
  switch (BITS(insn, 23, 21)) {
  case 2: r = a * b + c->r[rdh] + c->r[rl]; c->r[rl] = (uint32_t)r; c->r[rdh] = (uint32_t)(r >> 32); return; /* UMAAL */
  case 4: r = a * b; break;                                                                                    /* UMULL */
  case 5: r = a * b + (((uint64_t)c->r[rdh] << 32) | c->r[rl]); break;                                         /* UMLAL */
  case 6: r = (uint64_t)((int64_t)(int32_t)a * (int32_t)b); break;                                             /* SMULL */
  default: r = (uint64_t)((int64_t)(int32_t)a * (int32_t)b) + (((uint64_t)c->r[rdh] << 32) | c->r[rl]); break; /* SMLAL */
  }
  c->r[rl] = (uint32_t)r;
  c->r[rdh] = (uint32_t)(r >> 32);
  if (s) c->cpsr = (c->cpsr & ~(FN | FZ)) | ((r >> 63) ? FN : 0) | (r == 0 ? FZ : 0);
}

static void arm_extra_ldst(Cpu *c, uint32_t insn) { /* LDRH, STRH, LDRSB, LDRSH, LDRD, STRD */
  int rn = BITS(insn, 19, 16), rt = BITS(insn, 15, 12), sh = BITS(insn, 6, 5);
  bool P = BIT(insn, 24), U = BIT(insn, 23), I = BIT(insn, 22), W = BIT(insn, 21), L = BIT(insn, 20);
  uint32_t off = I ? (BITS(insn, 11, 8) << 4) | BITS(insn, 3, 0) : rd(c, BITS(insn, 3, 0));
  uint32_t base = rd(c, rn), ea = U ? base + off : base - off, addr = P ? ea : base;
  if (!P && W) { undef(c); return; }
  c->budget -= 1;
  if (!L && sh >= 2) { /* LDRD (sh = 2) e STRD (sh = 3) em bit 20 = 0 */
    if (rt & 1 || rt == 14) { undef(c); return; }
    if (sh == 2) { c->r[rt] = fast_rd32(c, addr); c->r[rt + 1] = fast_rd32(c, addr + 4); }
    else { fast_wr32(c, addr, c->r[rt]); fast_wr32(c, addr + 4, c->r[rt + 1]); }
  } else if (!L) { fast_wr16(c, addr, (uint16_t)c->r[rt]); }
  else if (sh == 1) { c->r[rt] = fast_rd16(c, addr); }
  else if (sh == 2) { c->r[rt] = (uint32_t)(int32_t)(int8_t)fast_rd8(c, addr); }
  else { c->r[rt] = (uint32_t)(int32_t)(int16_t)fast_rd16(c, addr); }
  if ((!P) || W) { if (!(L && rn == rt)) c->r[rn] = ea; }
}

static void arm_excl(Cpu *c, uint32_t insn) { /* LDREX*, STREX* */
  int rn = BITS(insn, 19, 16), rt = BITS(insn, 15, 12), rm = BITS(insn, 3, 0);
  uint32_t kind = BITS(insn, 22, 21), addr = c->r[rn];
  bool load = BIT(insn, 20);
  N3DS *n = c->sys;
  (void)n;
  if (load) {
    c->excl_addr = addr; c->excl_valid = true;
    switch (kind) {
    case 0: c->r[rt] = fast_rd32(c, addr); break;
    case 1: c->r[rt] = fast_rd32(c, addr); c->r[rt + 1] = fast_rd32(c, addr + 4); break;
    case 2: c->r[rt] = fast_rd8(c, addr); break;
    default: c->r[rt] = fast_rd16(c, addr); break;
    }
  } else {
    int rd_ = BITS(insn, 15, 12), rt2 = rm;
    if (c->excl_valid && c->excl_addr == addr) {
      switch (kind) {
      case 0: fast_wr32(c, addr, c->r[rt2]); break;
      case 1: fast_wr32(c, addr, c->r[rt2]); fast_wr32(c, addr + 4, c->r[rt2 + 1]); break;
      case 2: fast_wr8(c, addr, (uint8_t)c->r[rt2]); break;
      default: fast_wr16(c, addr, (uint16_t)c->r[rt2]); break;
      }
      c->r[rd_] = 0;
    } else c->r[rd_] = 1;
    c->excl_valid = false;
  }
}

static void arm_uncond(Cpu *c, uint32_t insn) { /* condição 0xF */
  if ((insn & 0x0E000000) == 0x0A000000) { /* BLX imediato */
    int32_t off = (int32_t)(insn << 8) >> 6;
    c->r[14] = c->r[15];
    c->r[15] = c->r[15] + 4 + off + (BIT(insn, 24) ? 2 : 0);
    c->cpsr |= FT;
    return;
  }
  if ((insn & 0xFD70F000) == 0xF550F000 || (insn & 0xFF70F000) == 0xF450F000) return; /* PLD */
  if ((insn & 0xFFFFFFF0) == 0xF57FF010) { c->excl_valid = false; return; }            /* CLREX */
  if ((insn & 0xFFFFFFF0) == 0xF57FF040 || (insn & 0xFFFFFFF0) == 0xF57FF050 || (insn & 0xFFFFFFF0) == 0xF57FF060) return; /* DSB, DMB, ISB */
  if ((insn & 0xFFFFFDFF) == 0xF1010000) { if (BIT(insn, 9)) c->cpsr |= FE; else c->cpsr &= ~FE; return; } /* SETEND */
  undef(c); /* CPS, SRS, RFE: só no modo privilegiado */
}

static void arm_step(Cpu *c, uint32_t insn) {
  switch ((insn >> 25) & 7) {
  case 0:
    if ((insn & 0x0FC000F0) == 0x00000090 || (insn & 0x0F8000F0) == 0x00800090 || (insn & 0x0FF000F0) == 0x00400090) { arm_mul(c, insn); return; }
    if ((insn & 0x0F800FF0) == 0x01800F90 || (insn & 0x0F800FFF) == 0x01800F9F) { arm_excl(c, insn); return; }
    if ((insn & 0x0FB000F0) == 0x01000090) { /* SWP, SWPB */
      int rn = BITS(insn, 19, 16), rt = BITS(insn, 15, 12), rm = BITS(insn, 3, 0);
      uint32_t addr = c->r[rn], src = c->r[rm], v;
      if (BIT(insn, 22)) { v = fast_rd8(c, addr); fast_wr8(c, addr, (uint8_t)src); } else { v = fast_rd32(c, addr); fast_wr32(c, addr, src); }
      c->r[rt] = v;
      return;
    }
    if ((insn & 0x90) == 0x90) { arm_extra_ldst(c, insn); return; }
    if ((insn & 0x01900000) == 0x01000000 && !BIT(insn, 20)) { arm_misc(c, insn); return; } /* TST..CMN sem S = espaço de instruções diversas */
    arm_dp(c, insn, false);
    return;
  case 1:
    if ((insn & 0x01900000) == 0x01000000) { /* sem S nos testes: MOVW/MOVT (v6T2, indefinidas aqui) ou MSR imediato */
      if ((insn & 0x0FB00000) == 0x03200000) { /* MSR imediato */
        if (BIT(insn, 22)) { undef(c); return; }
        uint32_t v = ror32(insn & 0xFF, 2 * BITS(insn, 11, 8)), m = 0;
        if (BIT(insn, 19)) m |= 0xF8000000u;
        if (BIT(insn, 18)) m |= 0x000F0000u;
        c->cpsr = (c->cpsr & ~m) | (v & m); /* com a máscara vazia é uma dica (NOP, YIELD, WFE, WFI, SEV) e não muda nada */
        return;
      }
      undef(c);
      return;
    }
    arm_dp(c, insn, true);
    return;
  case 2: case 3: {
    bool reg = BIT(insn, 25), P = BIT(insn, 24), U = BIT(insn, 23), W = BIT(insn, 21);
    if (reg && BIT(insn, 4)) { arm_media(c, insn); return; }
    int rn = BITS(insn, 19, 16);
    uint32_t off;
    if (reg) { bool carry = (c->cpsr & FC) != 0; off = shift_imm(c, rd(c, BITS(insn, 3, 0)), BITS(insn, 6, 5), BITS(insn, 11, 7), &carry); }
    else off = insn & 0xFFF;
    uint32_t base = rd(c, rn), ea = U ? base + off : base - off;
    ldst_word(c, insn, P ? ea : base, &ea, !P, P && W);
    return;
  }
  case 4: exec_ldm(c, insn); return;
  case 5: { /* B, BL */
    int32_t off = (int32_t)(insn << 8) >> 6;
    if (BIT(insn, 24)) c->r[14] = c->r[15];
    c->r[15] = c->r[15] + 4 + off;
    return;
  }
  case 6: vfp_exec(c, insn); return;
  default:
    if (BIT(insn, 24)) { kernel_svc(c, insn & 0xFFFFFF); return; } /* SVC */
    if (BIT(insn, 4) && BITS(insn, 11, 8) == 15) { exec_cp15(c, insn); return; }
    if (BITS(insn, 11, 8) == 10 || BITS(insn, 11, 8) == 11) { vfp_exec(c, insn); return; }
    undef(c);
    return;
  }
}

/* ---- despacho por tabela: 4096 entradas indexadas por (bits 27:20, bits 7:4). As classes quentes têm tratadores especializados (op, S, tipo de
 * deslocamento, P/U/B/L constantes: o compilador dobra o que sobra, e cada instrução custa uma chamada indireta); o resto cai em arm_step,
 * que decide pelos demais bits. A tabela só usa os bits que o índice já fixa: o que depende de outros bits (SWP, LDREX, mídia, VFP) fica no arm_step. ---- */
typedef void (*ArmFn)(Cpu *c, uint32_t insn);
static ArmFn ARMTAB[4096];

static void arm_generic(Cpu *c, uint32_t insn) { arm_step(c, insn); }
static void arm_ldm_fn(Cpu *c, uint32_t insn) { exec_ldm(c, insn); }
static void arm_mul_fn(Cpu *c, uint32_t insn) { arm_mul(c, insn); }
static void arm_extra_fn(Cpu *c, uint32_t insn) { arm_extra_ldst(c, insn); }
static void arm_b_fn(Cpu *c, uint32_t insn) { int32_t off = (int32_t)(insn << 8) >> 6; c->r[15] = c->r[15] + 4 + off; }
static void arm_bl_fn(Cpu *c, uint32_t insn) { int32_t off = (int32_t)(insn << 8) >> 6; c->r[14] = c->r[15]; c->r[15] = c->r[15] + 4 + off; }

#define DP_IMM_FN(OP, S) \
  static void dpi_##OP##_##S(Cpu *c, uint32_t insn) { \
    unsigned rot = (insn >> 8) & 15; \
    uint32_t b = ror32(insn & 0xFF, 2 * rot); \
    bool carry = rot ? (b >> 31) != 0 : (c->cpsr & FC) != 0; \
    dp_do(c, insn, OP, S, rd(c, (insn >> 16) & 15), b, carry); \
  }
#define DP_REG_FN(OP, S, T) \
  static void dpr_##OP##_##S##_##T(Cpu *c, uint32_t insn) { \
    bool carry = (c->cpsr & FC) != 0; \
    uint32_t b = shift_imm(c, rd(c, insn & 15), T, (insn >> 7) & 31, &carry); \
    dp_do(c, insn, OP, S, rd(c, (insn >> 16) & 15), b, carry); \
  }
#define DP_ALL(OP, S) DP_IMM_FN(OP, S) DP_REG_FN(OP, S, 0) DP_REG_FN(OP, S, 1) DP_REG_FN(OP, S, 2) DP_REG_FN(OP, S, 3)
#define DP_OP(OP) DP_ALL(OP, 0) DP_ALL(OP, 1)
DP_OP(0) DP_OP(1) DP_OP(2) DP_OP(3) DP_OP(4) DP_OP(5) DP_OP(6) DP_OP(7)
DP_OP(8) DP_OP(9) DP_OP(10) DP_OP(11) DP_OP(12) DP_OP(13) DP_OP(14) DP_OP(15)

#define DPI_ROW(OP) {dpi_##OP##_0, dpi_##OP##_1}
#define DPR_ROW(OP) {{dpr_##OP##_0_0, dpr_##OP##_0_1, dpr_##OP##_0_2, dpr_##OP##_0_3}, {dpr_##OP##_1_0, dpr_##OP##_1_1, dpr_##OP##_1_2, dpr_##OP##_1_3}}
static const ArmFn DPI[16][2] = {DPI_ROW(0), DPI_ROW(1), DPI_ROW(2), DPI_ROW(3), DPI_ROW(4), DPI_ROW(5), DPI_ROW(6), DPI_ROW(7),
                                 DPI_ROW(8), DPI_ROW(9), DPI_ROW(10), DPI_ROW(11), DPI_ROW(12), DPI_ROW(13), DPI_ROW(14), DPI_ROW(15)};
static const ArmFn DPR[16][2][4] = {DPR_ROW(0), DPR_ROW(1), DPR_ROW(2), DPR_ROW(3), DPR_ROW(4), DPR_ROW(5), DPR_ROW(6), DPR_ROW(7),
                                    DPR_ROW(8), DPR_ROW(9), DPR_ROW(10), DPR_ROW(11), DPR_ROW(12), DPR_ROW(13), DPR_ROW(14), DPR_ROW(15)};

/* LDR/STR/LDRB/STRB: deslocamento imediato ou por registrador, pré-indexado sem escrita de volta (LDP), e imediato pós-indexado (LDQ) */
#define LDST_PRE_FN(I, U, B, L) \
  static void ldp_##I##_##U##_##B##_##L(Cpu *c, uint32_t insn) { \
    uint32_t base = rd(c, (insn >> 16) & 15), off; \
    if (I) { bool carry = (c->cpsr & FC) != 0; off = shift_imm(c, rd(c, insn & 15), (insn >> 5) & 3, (insn >> 7) & 31, &carry); } \
    else off = insn & 0xFFF; \
    uint32_t addr = U ? base + off : base - off; \
    int rt = (insn >> 12) & 15; \
    if (L) { uint32_t v = B ? fast_rd8(c, addr) : fast_rd32(c, addr); if (rt == 15) branch_ex(c, v); else c->r[rt] = v; c->budget -= 1; } \
    else { uint32_t v = rd(c, rt) + (rt == 15 ? 4 : 0); if (B) fast_wr8(c, addr, (uint8_t)v); else fast_wr32(c, addr, v); } \
  }
#define LDST_POST_FN(U, B, L) \
  static void ldq_##U##_##B##_##L(Cpu *c, uint32_t insn) { \
    int rn = (insn >> 16) & 15, rt = (insn >> 12) & 15; \
    uint32_t base = rd(c, rn), off = insn & 0xFFF, ea = U ? base + off : base - off; \
    if (L) { uint32_t v = B ? fast_rd8(c, base) : fast_rd32(c, base); c->r[rn] = ea; if (rt == 15) branch_ex(c, v); else c->r[rt] = v; c->budget -= 1; } \
    else { uint32_t v = rd(c, rt) + (rt == 15 ? 4 : 0); if (B) fast_wr8(c, base, (uint8_t)v); else fast_wr32(c, base, v); c->r[rn] = ea; } \
  }
#define LDST_PRE_IU(I, U) LDST_PRE_FN(I, U, 0, 0) LDST_PRE_FN(I, U, 0, 1) LDST_PRE_FN(I, U, 1, 0) LDST_PRE_FN(I, U, 1, 1)
LDST_PRE_IU(0, 0) LDST_PRE_IU(0, 1) LDST_PRE_IU(1, 0) LDST_PRE_IU(1, 1)
#define LDST_POST_U(U) LDST_POST_FN(U, 0, 0) LDST_POST_FN(U, 0, 1) LDST_POST_FN(U, 1, 0) LDST_POST_FN(U, 1, 1)
LDST_POST_U(0) LDST_POST_U(1)

#define LP4(I, U) {{ldp_##I##_##U##_0_0, ldp_##I##_##U##_0_1}, {ldp_##I##_##U##_1_0, ldp_##I##_##U##_1_1}}
static const ArmFn LDP[2][2][2][2] = {{LP4(0, 0), LP4(0, 1)}, {LP4(1, 0), LP4(1, 1)}};
#define LQ2(U) {{ldq_##U##_0_0, ldq_##U##_0_1}, {ldq_##U##_1_0, ldq_##U##_1_1}}
static const ArmFn LDQ[2][2][2] = {LQ2(0), LQ2(1)};

static void arm_table_init(void) {
  for (int i = 0; i < 4096; i++) ARMTAB[i] = arm_generic;
  for (int hi = 0; hi < 256; hi++) {
    int top = hi >> 5, op = (hi >> 1) & 15, s = hi & 1;
    bool misc = op >= 8 && op <= 11 && !s; /* TST..CMN sem S: MRS, MSR, BX, CLZ, QADD, SMLAxy... (arm_step) */
    for (int lo = 0; lo < 16; lo++) {
      ArmFn f = arm_generic;
      if (top == 1) {
        if (!misc) f = DPI[op][s];
      } else if (top == 0) {
        if ((lo & 9) == 9) {
          if (lo == 9) { if (hi <= 0x04 || (hi >= 0x08 && hi <= 0x0F)) f = arm_mul_fn; } /* MUL, MLA, UMAAL e as de 64 bits */
          else f = arm_extra_fn;                                                          /* LDRH, STRH, LDRSB, LDRSH, LDRD, STRD */
        } else if (!misc && !(lo & 1)) f = DPR[op][s][(lo >> 1) & 3];                      /* deslocamento imediato */
      } else if (top == 2 || top == 3) {
        int I = top & 1, P = (hi >> 4) & 1, U = (hi >> 3) & 1, B = (hi >> 2) & 1, W = (hi >> 1) & 1, L = hi & 1;
        if (!(I && (lo & 1))) { /* com I e o bit 4 ligados é instrução de mídia */
          if (P && !W) f = LDP[I][U][B][L];
          else if (!P && !W && !I) f = LDQ[U][B][L];
        }
      } else if (top == 4) f = arm_ldm_fn;
      else if (top == 5) f = (hi & 0x10) ? arm_bl_fn : arm_b_fn;
      ARMTAB[(hi << 4) | lo] = f;
    }
  }
}

/* ---- Thumb ---- */
static inline void t_flags_logic(Cpu *c, uint32_t r, bool carry, bool setc) {
  set_nz(c, r);
  if (setc) c->cpsr = (c->cpsr & ~FC) | (carry ? FC : 0);
}

static void thumb_step(Cpu *c, uint32_t pc, uint32_t h) {
  /* c->r[15] já aponta para a próxima instrução (pc + 2); o PC lido vale pc + 4 */
  uint32_t pcv = pc + 4;
  switch (h >> 11) {
  case 0: case 1: case 2: { /* LSL, LSR, ASR imediato */
    int type = h >> 11, rm = BITS(h, 5, 3), rdd = BITS(h, 2, 0);
    unsigned amt = BITS(h, 10, 6);
    bool carry = (c->cpsr & FC) != 0;
    uint32_t r = shift_imm(c, c->r[rm], type, amt, &carry);
    c->r[rdd] = r;
    t_flags_logic(c, r, carry, true);
    return;
  }
  case 3: { /* ADD/SUB registrador ou imediato de 3 bits */
    int rm = BITS(h, 8, 6), rn = BITS(h, 5, 3), rdd = BITS(h, 2, 0);
    uint32_t b = BIT(h, 10) ? (uint32_t)rm : c->r[rm];
    c->r[rdd] = BIT(h, 9) ? sub_flags(c, c->r[rn], b, 1, true) : add_flags(c, c->r[rn], b, 0, true);
    return;
  }
  case 4: c->r[BITS(h, 10, 8)] = BITS(h, 7, 0); t_flags_logic(c, BITS(h, 7, 0), false, false); return; /* MOV imm */
  case 5: sub_flags(c, c->r[BITS(h, 10, 8)], BITS(h, 7, 0), 1, true); return;                         /* CMP imm */
  case 6: { int r = BITS(h, 10, 8); c->r[r] = add_flags(c, c->r[r], BITS(h, 7, 0), 0, true); return; } /* ADD imm */
  case 7: { int r = BITS(h, 10, 8); c->r[r] = sub_flags(c, c->r[r], BITS(h, 7, 0), 1, true); return; } /* SUB imm */
  case 8: {
    if (!BIT(h, 10)) { /* operações com registradores baixos */
      int op = BITS(h, 9, 6), rm = BITS(h, 5, 3), rdd = BITS(h, 2, 0);
      uint32_t a = c->r[rdd], b = c->r[rm], r = 0;
      bool carry = (c->cpsr & FC) != 0, cin = carry, logical = true, wr = true;
      switch (op) {
      case 0: r = a & b; break;
      case 1: r = a ^ b; break;
      case 2: r = shift_reg(a, 0, b, &carry); break;
      case 3: r = shift_reg(a, 1, b, &carry); break;
      case 4: r = shift_reg(a, 2, b, &carry); break;
      case 5: logical = false; r = add_flags(c, a, b, cin, true); break;
      case 6: logical = false; r = sub_flags(c, a, b, cin, true); break;
      case 7: r = shift_reg(a, 3, b, &carry); break;
      case 8: r = a & b; wr = false; break;
      case 9: logical = false; r = sub_flags(c, 0, b, 1, true); break; /* NEG */
      case 10: logical = false; sub_flags(c, a, b, 1, true); wr = false; break;
      case 11: logical = false; add_flags(c, a, b, 0, true); wr = false; break;
      case 12: r = a | b; break;
      case 13: r = a * b; c->budget -= 2; break;
      case 14: r = a & ~b; break;
      default: r = ~b; break;
      }
      if (logical) t_flags_logic(c, r, carry, op == 2 || op == 3 || op == 4 || op == 7);
      if (wr) c->r[rdd] = r;
      return;
    }
    int op = BITS(h, 9, 8), rm = BITS(h, 6, 3), rdd = BITS(h, 2, 0) | (BIT(h, 7) << 3);
    uint32_t b = rm == 15 ? pcv : c->r[rm], a = rdd == 15 ? pcv : c->r[rdd];
    switch (op) {
    case 0: { uint32_t r = a + b; if (rdd == 15) c->r[15] = r & ~1u; else c->r[rdd] = r; return; }
    case 1: sub_flags(c, a, b, 1, true); return;
    case 2: if (rdd == 15) c->r[15] = b & ~1u; else c->r[rdd] = b; return;
    default:
      if (BIT(h, 7)) { c->r[14] = c->r[15] | 1; }                                                  /* BLX registrador */
      branch_ex(c, b);
      return;
    }
  }
  case 9: { /* LDR relativo ao PC */
    uint32_t addr = (pcv & ~3u) + (BITS(h, 7, 0) << 2);
    c->r[BITS(h, 10, 8)] = fast_rd32(c, addr);
    c->budget -= 1;
    return;
  }
  case 10: case 11: { /* LDR/STR com registrador */
    int rm = BITS(h, 8, 6), rn = BITS(h, 5, 3), rt = BITS(h, 2, 0);
    uint32_t a = c->r[rn] + c->r[rm];
    switch (BITS(h, 11, 9)) {
    case 0: fast_wr32(c, a, c->r[rt]); break;
    case 1: fast_wr16(c, a, (uint16_t)c->r[rt]); break;
    case 2: fast_wr8(c, a, (uint8_t)c->r[rt]); break;
    case 3: c->r[rt] = (uint32_t)(int32_t)(int8_t)fast_rd8(c, a); break;
    case 4: c->r[rt] = fast_rd32(c, a); break;
    case 5: c->r[rt] = fast_rd16(c, a); break;
    case 6: c->r[rt] = fast_rd8(c, a); break;
    default: c->r[rt] = (uint32_t)(int32_t)(int16_t)fast_rd16(c, a); break;
    }
    c->budget -= 1;
    return;
  }
  case 12: case 13: case 14: case 15: case 16: case 17: { /* LDR/STR imediato (palavra, byte, meia palavra) */
    int rn = BITS(h, 5, 3), rt = BITS(h, 2, 0);
    unsigned imm = BITS(h, 10, 6);
    bool load = BIT(h, 11);
    switch (h >> 12) {
    case 6: { uint32_t a = c->r[rn] + (imm << 2); if (load) c->r[rt] = fast_rd32(c, a); else fast_wr32(c, a, c->r[rt]); break; }
    case 7: { uint32_t a = c->r[rn] + imm; if (load) c->r[rt] = fast_rd8(c, a); else fast_wr8(c, a, (uint8_t)c->r[rt]); break; }
    default: { uint32_t a = c->r[rn] + (imm << 1); if (load) c->r[rt] = fast_rd16(c, a); else fast_wr16(c, a, (uint16_t)c->r[rt]); break; }
    }
    c->budget -= 1;
    return;
  }
  case 18: case 19: { /* LDR/STR relativo ao SP */
    uint32_t a = c->r[13] + (BITS(h, 7, 0) << 2);
    int rt = BITS(h, 10, 8);
    if (BIT(h, 11)) c->r[rt] = fast_rd32(c, a); else fast_wr32(c, a, c->r[rt]);
    c->budget -= 1;
    return;
  }
  case 20: c->r[BITS(h, 10, 8)] = (pcv & ~3u) + (BITS(h, 7, 0) << 2); return; /* ADD Rd, PC, #imm */
  case 21: c->r[BITS(h, 10, 8)] = c->r[13] + (BITS(h, 7, 0) << 2); return;    /* ADD Rd, SP, #imm */
  case 22: case 23: { /* diversos */
    uint32_t op = BITS(h, 11, 8);
    if (op == 0) { c->r[13] = BIT(h, 7) ? c->r[13] - (BITS(h, 6, 0) << 2) : c->r[13] + (BITS(h, 6, 0) << 2); return; }
    if (op == 2) { /* SXTH, SXTB, UXTH, UXTB */
      uint32_t v = c->r[BITS(h, 5, 3)];
      int k = BITS(h, 7, 6);
      c->r[BITS(h, 2, 0)] = k == 0 ? extend(v, 2) : k == 1 ? extend(v, 1) : k == 2 ? extend(v, 6) : extend(v, 5);
      return;
    }
    if (op == 4 || op == 5 || op == 12 || op == 13) { /* PUSH, POP */
      uint32_t list = BITS(h, 7, 0);
      bool pc_lr = BIT(h, 8);
      int cnt = __builtin_popcount(list) + (pc_lr ? 1 : 0);
      c->budget -= cnt;
      if (op < 8) { /* PUSH */
        uint32_t a = c->r[13] - 4 * cnt;
        c->r[13] = a;
        for (int i = 0; i < 8; i++) if (list & (1u << i)) { fast_wr32(c, a, c->r[i]); a += 4; }
        if (pc_lr) fast_wr32(c, a, c->r[14]);
      } else { /* POP */
        uint32_t a = c->r[13];
        for (int i = 0; i < 8; i++) if (list & (1u << i)) { c->r[i] = fast_rd32(c, a); a += 4; }
        uint32_t pcv2 = 0;
        if (pc_lr) { pcv2 = fast_rd32(c, a); a += 4; }
        c->r[13] = a;
        if (pc_lr) branch_ex(c, pcv2);
      }
      return;
    }
    if (op == 6) { if (BITS(h, 7, 0) == 0x50 || BITS(h, 7, 0) == 0x58) { if (BIT(h, 3)) c->cpsr |= FE; else c->cpsr &= ~FE; } return; } /* SETEND; CPS não faz nada no modo de usuário */
    if (op == 10) { /* REV, REV16, REVSH */
      uint32_t v = c->r[BITS(h, 5, 3)];
      int k = BITS(h, 7, 6);
      if (k == 2) { undef(c); return; }
      uint32_t r = k == 0 ? __builtin_bswap32(v) : k == 1 ? (((v & 0x00FF00FF) << 8) | ((v >> 8) & 0x00FF00FF)) : (uint32_t)(int32_t)(int16_t)(uint16_t)((v << 8) | ((v >> 8) & 0xFF));
      c->r[BITS(h, 2, 0)] = r;
      return;
    }
    if (op == 14) { if (!c->fault) { c->fault = FAULT_UNSUPPORTED; c->fault_pc = pc; c->budget = 0; } return; } /* BKPT */
    if (op == 15) return;                                                                          /* dicas: NOP, YIELD... */
    undef(c);
    return;
  }
  case 24: case 25: { /* STMIA, LDMIA */
    int rn = BITS(h, 10, 8);
    uint32_t list = BITS(h, 7, 0), a = c->r[rn];
    int cnt = __builtin_popcount(list);
    c->budget -= cnt;
    if (BIT(h, 11)) {
      for (int i = 0; i < 8; i++) if (list & (1u << i)) { c->r[i] = fast_rd32(c, a); a += 4; }
      if (!(list & (1u << rn))) c->r[rn] = a;
    } else {
      uint32_t wbv = a + 4 * cnt;
      for (int i = 0; i < 8; i++) if (list & (1u << i)) { fast_wr32(c, a, (i == rn && (list & ((1u << i) - 1))) ? wbv : c->r[i]); a += 4; }
      c->r[rn] = wbv;
    }
    return;
  }
  case 26: case 27: { /* desvio condicional ou SVC */
    uint32_t cc = BITS(h, 11, 8);
    if (cc == 15) { kernel_svc(c, BITS(h, 7, 0)); return; }
    if (cc == 14) { undef(c); return; }
    if ((CONDM[cc] >> (c->cpsr >> 28)) & 1) c->r[15] = pcv + (uint32_t)((int32_t)(int8_t)h * 2);
    return;
  }
  case 28: c->r[15] = pcv + (uint32_t)(((int32_t)(h << 21)) >> 20); return; /* B incondicional */
  case 29: { /* segunda metade de BLX (Thumb): destino ARM */
    uint32_t t = c->r[14] + (BITS(h, 10, 0) << 1);
    c->r[14] = c->r[15] | 1;
    c->r[15] = t & ~3u;
    c->cpsr &= ~FT;
    return;
  }
  case 30: c->r[14] = pcv + (uint32_t)(((int32_t)(h << 21)) >> 9); return; /* BL/BLX: primeira metade */
  case 31: { /* BL: segunda metade */
    uint32_t t = c->r[14] + (BITS(h, 10, 0) << 1);
    c->r[14] = c->r[15] | 1;
    c->r[15] = t;
    return;
  }
  default: undef(c); return;
  }
}

void cpu_run(Cpu *c, int64_t cycles) {
  N3DS *n = c->sys;
  uint64_t cnt = 0;
  c->budget = cycles;
  while (c->budget > 0) { /* falha e yield zeram o orçamento (CPU_STOP) */
    uint32_t pc = c->r[15];
    uint32_t base = pc & ~0xFFFu;
    if (base != c->fva) {
      const uint8_t *p = n->rpg[pc >> PAGE_BITS];
      if (!p || !(n->perm[pc >> PAGE_BITS] & PERM_X)) { c->fault = FAULT_PREFETCH; c->fault_addr = pc; c->fault_pc = pc; break; }
      c->fva = base;
      c->fpage = p;
    }
    c->budget--;
    cnt++;
    uint32_t o = pc & 0xFFF;
    if (c->cpsr & FT) {
      uint16_t h;
      memcpy(&h, c->fpage + o, 2);
      c->r[15] = pc + 2;
      thumb_step(c, pc, h);
    } else {
      uint32_t insn;
      if (o > 0xFFC) { c->fault = FAULT_PREFETCH; c->fault_addr = pc; c->fault_pc = pc; break; } /* instrução ARM nunca cruza a página (alinhada em 4) */
      memcpy(&insn, c->fpage + o, 4);
      c->r[15] = pc + 4;
      uint32_t cond = insn >> 28;
      if (cond == 15) arm_uncond(c, insn);
      else if (cond == 14 || (CONDM[cond] >> (c->cpsr >> 28)) & 1) ARMTAB[((insn >> 16) & 0xFF0) | ((insn >> 4) & 15)](c, insn);
    }
  }
  c->instr += cnt;
}
