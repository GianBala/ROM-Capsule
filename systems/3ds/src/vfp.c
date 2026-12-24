/* VFPv2 do ARM11: precisão simples e dupla, modo vetorial (LEN/STRIDE do FPSCR), comparações, conversões, transferências e carga/gravação.
 * Arredondamento (RMode), "flush to zero" e "NaN padrão" seguem o FPSCR. Os bits de exceção acumulados do FPSCR (IOC, DZC...) não são
 * mantidos: nenhum jogo deste projeto os lê (a verificar nos 8 jogos de 3DS). Os resultados vêm da FPU do computador (IEEE 754), com os NaN
 * novos trocados pelo NaN padrão do ARM (0x7FC00000), diferente do "indefinido" do x86. */
#include <fenv.h>
#include <math.h>
#include <string.h>

#include "memfast.h"
#include "n3ds.h"

#define BIT(x, n) (((x) >> (n)) & 1u)
#define BITS(x, hi, lo) (((x) >> (lo)) & ((1u << ((hi) - (lo) + 1)) - 1u))

#define FPSCR_DN (1u << 25) /* macros e não enum, porque FPSCR_MASK passa do intervalo de int */
#define FPSCR_FZ (1u << 24)
#define FPSCR_MASK 0xF3F79F9Fu
#define DEFAULT_NAN32 0x7FC00000u
#define DEFAULT_NAN64 0x7FF8000000000000ull

static inline float getf(const Cpu *c, int i) { float f; memcpy(&f, &c->vfp.s[i], 4); return f; }
static inline void setf(Cpu *c, int i, float f) { memcpy(&c->vfp.s[i], &f, 4); }
static inline double getd(const Cpu *c, int i) { double d; memcpy(&d, &c->vfp.d[i], 8); return d; }
static inline void setd(Cpu *c, int i, double d) { memcpy(&c->vfp.d[i], &d, 8); }

static void fault_undef(Cpu *c) {
  if (!c->fault) { c->fault = FAULT_UNDEF; c->fault_pc = c->r[15] - 4; c->fault_addr = 0; c->budget = 0; }
}

static bool is_sub32(float f) { uint32_t u; memcpy(&u, &f, 4); return (u & 0x7F800000u) == 0 && (u & 0x007FFFFFu); }
static bool is_sub64(double d) { uint64_t u; memcpy(&u, &d, 8); return (u & 0x7FF0000000000000ull) == 0 && (u & 0x000FFFFFFFFFFFFFull); }

static float fz32(const Cpu *c, float f) { return (c->fpscr & FPSCR_FZ) && is_sub32(f) ? copysignf(0.0f, f) : f; }
static double fz64(const Cpu *c, double d) { return (c->fpscr & FPSCR_FZ) && is_sub64(d) ? copysign(0.0, d) : d; }

static float nan32(const Cpu *c, float r, float a, float b) { /* NaN novo (nenhum operando era NaN) = NaN padrão; DN troca todos */
  if (!isnan(r)) return r;
  uint32_t u;
  if ((c->fpscr & FPSCR_DN) || (!isnan(a) && !isnan(b))) { u = DEFAULT_NAN32; memcpy(&r, &u, 4); return r; }
  memcpy(&u, &r, 4);
  u |= 0x00400000u; /* propaga o NaN do operando, silencioso e com o sinal dele */
  if (isnan(a)) { memcpy(&u, &a, 4); u |= 0x00400000u; } else if (isnan(b)) { memcpy(&u, &b, 4); u |= 0x00400000u; }
  memcpy(&r, &u, 4);
  return r;
}
static double nan64(const Cpu *c, double r, double a, double b) {
  if (!isnan(r)) return r;
  uint64_t u;
  if ((c->fpscr & FPSCR_DN) || (!isnan(a) && !isnan(b))) { u = DEFAULT_NAN64; memcpy(&r, &u, 8); return r; }
  if (isnan(a)) { memcpy(&u, &a, 8); } else { memcpy(&u, &b, 8); }
  u |= 0x0008000000000000ull;
  memcpy(&r, &u, 8);
  return r;
}

static int round_enter(const Cpu *c) { /* devolve o modo antigo, ou -1 se o arredondamento é o do padrão (nada a restaurar) */
  static const int map[4] = {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO};
  int rm = (c->fpscr >> 22) & 3;
  if (!rm) return -1;
  int old = fegetround();
  fesetround(map[rm]);
  return old;
}
static void round_leave(int old) { if (old >= 0) fesetround(old); }

/* operações escalares; `volatile` impede o compilador de dobrar ou reordenar a conta em volta de fesetround */
/* a divisão de ponto flutuante por zero é definida pelo IEEE 754 (infinito ou NaN) e é exatamente o que o VFP faz: o verificador opcional float-divide-by-zero do UBSan não vale para estas contas */
#if defined(__GNUC__)
#define IEEE_DIV __attribute__((no_sanitize("float-divide-by-zero")))
#else
#define IEEE_DIV
#endif
IEEE_DIV static float f_arith(int op, float a, float b) {
  volatile float x = a, y = b, r;
  switch (op) {
  case 0: r = x + y; break;
  case 1: r = x - y; break;
  case 2: r = x * y; break;
  default: r = x / y; break;
  }
  return r;
}
IEEE_DIV static double d_arith(int op, double a, double b) {
  volatile double x = a, y = b, r;
  switch (op) {
  case 0: r = x + y; break;
  case 1: r = x - y; break;
  case 2: r = x * y; break;
  default: r = x / y; break;
  }
  return r;
}

static float sf(Cpu *c, int op, float a, float b) { return nan32(c, f_arith(op, fz32(c, a), fz32(c, b)), a, b); }
static double sd(Cpu *c, int op, double a, double b) { return nan64(c, d_arith(op, fz64(c, a), fz64(c, b)), a, b); }
static float fres(const Cpu *c, float r) { return fz32(c, r); }
static double dres(const Cpu *c, double r) { return fz64(c, r); }

/* índice do registrador com o banco circular do modo vetorial: bancos de 8 simples ou de 4 duplos */
static inline int vidx(int base, int i, int stride, int bank_mask) { return (base & ~bank_mask) | ((base + i * stride) & bank_mask); }

static uint32_t f2i(const Cpu *c, double v, bool is_unsigned, bool tz) {
  if (isnan(v)) return 0;
  double r;
  if (tz) r = trunc(v);
  else switch ((c->fpscr >> 22) & 3) { case 1: r = ceil(v); break; case 2: r = floor(v); break; case 3: r = trunc(v); break; default: r = nearbyint(v); break; }
  if (is_unsigned) return r <= 0 ? 0 : r >= 4294967296.0 ? 0xFFFFFFFFu : (uint32_t)r;
  return r >= 2147483648.0 ? 0x7FFFFFFFu : r < -2147483648.0 ? 0x80000000u : (uint32_t)(int32_t)r;
}

static void data_proc(Cpu *c, uint32_t insn, bool dbl) {
  int idx = (BIT(insn, 23) << 3) | (BIT(insn, 21) << 2) | (BIT(insn, 20) << 1) | BIT(insn, 6);
  int len = (int)((c->fpscr >> 16) & 7) + 1, stride = ((c->fpscr >> 20) & 3) == 0 ? 1 : 2;
  int bank = dbl ? 3 : 7;
  int d, n, m;
  if (dbl) {
    if (idx < 14 && (BIT(insn, 22) || BIT(insn, 7) || BIT(insn, 5))) { fault_undef(c); return; } /* VFPv2 só tem D0-D15 (nas operações de um operando e nas conversões estes bits têm outro uso) */
    d = BITS(insn, 15, 12); n = BITS(insn, 19, 16); m = BITS(insn, 3, 0);
  } else {
    d = (BITS(insn, 15, 12) << 1) | BIT(insn, 22); n = (BITS(insn, 19, 16) << 1) | BIT(insn, 7); m = (BITS(insn, 3, 0) << 1) | BIT(insn, 5);
  }
  int rm_old = round_enter(c);
  bool ext = idx >= 14; /* operações de um operando só e conversões: Fn escolhe a operação */
  if (ext) {
    int fn = BITS(insn, 19, 16), op7 = BIT(insn, 7);
    if (dbl && (((fn <= 5 || fn == 12 || fn == 13 || fn == 7) && BIT(insn, 5)) || ((fn <= 5 || fn == 8) && BIT(insn, 22)))) { fault_undef(c); round_leave(rm_old); return; }
    bool vec_ok = fn <= 1; /* só VMOV/VABS/VNEG/VSQRT podem ser vetoriais */
    int cnt = (vec_ok && (d & ~bank) != 0) ? len : 1;
    if (!BIT(insn, 6)) { /* VMOV imediato */
      uint32_t imm8 = (BITS(insn, 19, 16) << 4) | BITS(insn, 3, 0);
      if (dbl) {
        uint64_t u = ((uint64_t)BIT(imm8, 7) << 63) | ((uint64_t)(!BIT(imm8, 6)) << 62) | ((uint64_t)(BIT(imm8, 6) ? 0xFF : 0) << 54) | ((uint64_t)BITS(imm8, 5, 4) << 52) | ((uint64_t)BITS(imm8, 3, 0) << 48);
        c->vfp.d[BITS(insn, 15, 12)] = u;
      } else {
        c->vfp.s[d] = (BIT(imm8, 7) << 31) | ((uint32_t)(!BIT(imm8, 6)) << 30) | ((BIT(imm8, 6) ? 0x1Fu : 0) << 25) | (BITS(imm8, 5, 4) << 23) | (BITS(imm8, 3, 0) << 19);
      }
      round_leave(rm_old);
      return;
    }
    switch (fn) {
    case 0: case 1:
      for (int i = 0; i < cnt; i++) {
        int di = vidx(d, i, stride, bank), mi = (m & ~bank) ? vidx(m, i, stride, bank) : m;
        if (dbl) {
          double v = getd(c, mi);
          if (fn == 0) { if (op7) { v = fabs(v); setd(c, di, v); } else c->vfp.d[di] = c->vfp.d[mi]; }
          else if (op7) setd(c, di, dres(c, nan64(c, sqrt(fz64(c, v)), v, v)));
          else { uint64_t u = c->vfp.d[mi] ^ 0x8000000000000000ull; c->vfp.d[di] = u; }
        } else {
          float v = getf(c, mi);
          if (fn == 0) { if (op7) { v = fabsf(v); setf(c, di, v); } else c->vfp.s[di] = c->vfp.s[mi]; }
          else if (op7) setf(c, di, fres(c, nan32(c, sqrtf(fz32(c, v)), v, v)));
          else c->vfp.s[di] = c->vfp.s[mi] ^ 0x80000000u;
        }
      }
      break;
    case 4: case 5: { /* VCMP, VCMPE (com zero em fn = 5) */
      uint32_t f;
      if (dbl) {
        double a = fz64(c, getd(c, d)), b = fn == 5 ? 0.0 : fz64(c, getd(c, m));
        f = isnan(a) || isnan(b) ? 0x3 : a == b ? 0x6 : a < b ? 0x8 : 0x2;
      } else {
        float a = fz32(c, getf(c, d)), b = fn == 5 ? 0.0f : fz32(c, getf(c, m));
        f = isnan(a) || isnan(b) ? 0x3 : a == b ? 0x6 : a < b ? 0x8 : 0x2;
      }
      c->fpscr = (c->fpscr & 0x0FFFFFFFu) | (f << 28);
      break;
    }
    case 7: /* VCVT entre precisões: dbl indica a precisão da origem */
      if (dbl) { double v = getd(c, m & 0xF); int di = (BITS(insn, 15, 12) << 1) | BIT(insn, 22); setf(c, di, fres(c, nan32(c, (float)fz64(c, v), (float)v, (float)v))); }
      else { float v = getf(c, m); setd(c, BITS(insn, 15, 12), dres(c, nan64(c, (double)fz32(c, v), v, v))); }
      break;
    case 8: { /* inteiro -> ponto flutuante (origem sempre um registrador simples) */
      uint32_t raw = c->vfp.s[(BITS(insn, 3, 0) << 1) | BIT(insn, 5)];
      if (dbl) setd(c, BITS(insn, 15, 12), op7 ? (double)(int32_t)raw : (double)raw);
      else { volatile float f = op7 ? (float)(int32_t)raw : (float)raw; setf(c, (BITS(insn, 15, 12) << 1) | BIT(insn, 22), f); }
      break;
    }
    case 12: case 13: { /* ponto flutuante -> inteiro (destino sempre um registrador simples) */
      double v = dbl ? fz64(c, getd(c, BITS(insn, 3, 0))) : (double)fz32(c, getf(c, (BITS(insn, 3, 0) << 1) | BIT(insn, 5)));
      c->vfp.s[(BITS(insn, 15, 12) << 1) | BIT(insn, 22)] = f2i(c, v, fn == 12, op7);
      break;
    }
    default: fault_undef(c); break;
    }
    round_leave(rm_old);
    return;
  }
  int cnt = (d & ~bank) != 0 ? len : 1;
  for (int i = 0; i < cnt; i++) {
    int di = vidx(d, i, stride, bank), ni = vidx(n, i, stride, bank), mi = (m & ~bank) ? vidx(m, i, stride, bank) : m;
    if (dbl) {
      double dv = getd(c, di), nv = getd(c, ni), mv = getd(c, mi), r;
      switch (idx) {
      case 0: r = sd(c, 0, dv, sd(c, 2, nv, mv)); break;                       /* VMLA */
      case 1: r = sd(c, 1, dv, sd(c, 2, nv, mv)); break;                       /* VMLS */
      case 2: r = sd(c, 1, sd(c, 2, nv, mv), dv); break;                       /* VNMLS: Fn*Fm - Fd */
      case 3: r = sd(c, 1, -sd(c, 2, nv, mv), dv); break;                      /* VNMLA: -(Fn*Fm) - Fd */
      case 4: r = sd(c, 2, nv, mv); break;                                     /* VMUL */
      case 5: r = -sd(c, 2, nv, mv); break;                                    /* VNMUL */
      case 6: r = sd(c, 0, nv, mv); break;                                     /* VADD */
      case 7: r = sd(c, 1, nv, mv); break;                                     /* VSUB */
      case 8: r = sd(c, 3, nv, mv); break;                                     /* VDIV */
      default: fault_undef(c); round_leave(rm_old); return;
      }
      setd(c, di, dres(c, r));
    } else {
      float dv = getf(c, di), nv = getf(c, ni), mv = getf(c, mi), r;
      switch (idx) {
      case 0: r = sf(c, 0, dv, sf(c, 2, nv, mv)); break;
      case 1: r = sf(c, 1, dv, sf(c, 2, nv, mv)); break;
      case 2: r = sf(c, 1, sf(c, 2, nv, mv), dv); break;
      case 3: r = sf(c, 1, -sf(c, 2, nv, mv), dv); break;
      case 4: r = sf(c, 2, nv, mv); break;
      case 5: r = -sf(c, 2, nv, mv); break;
      case 6: r = sf(c, 0, nv, mv); break;
      case 7: r = sf(c, 1, nv, mv); break;
      case 8: r = sf(c, 3, nv, mv); break;
      default: fault_undef(c); round_leave(rm_old); return;
      }
      setf(c, di, fres(c, r));
    }
  }
  round_leave(rm_old);
}

static uint32_t base_addr(const Cpu *c, int rn) { return rn == 15 ? (c->r[15] + 4) & ~3u : c->r[rn]; }

static void ldst(Cpu *c, uint32_t insn, bool dbl) {
  bool P = BIT(insn, 24), U = BIT(insn, 23), W = BIT(insn, 21), L = BIT(insn, 20);
  int rn = BITS(insn, 19, 16), imm = BITS(insn, 7, 0);
  uint32_t base = base_addr(c, rn);
  int vd = dbl ? (int)BITS(insn, 15, 12) : (int)((BITS(insn, 15, 12) << 1) | BIT(insn, 22));
  if (dbl && BIT(insn, 22)) { fault_undef(c); return; }
  c->budget -= 1;
  if (P && !W) { /* VLDR, VSTR */
    uint32_t a = U ? base + imm * 4 : base - imm * 4;
    if (dbl) {
      if (L) { c->vfp.d[vd] = (uint64_t)fast_rd32(c, a) | ((uint64_t)fast_rd32(c, a + 4) << 32); }
      else { fast_wr32(c, a, (uint32_t)c->vfp.d[vd]); fast_wr32(c, a + 4, (uint32_t)(c->vfp.d[vd] >> 32)); }
    } else {
      if (L) c->vfp.s[vd] = fast_rd32(c, a); else fast_wr32(c, a, c->vfp.s[vd]);
    }
    return;
  }
  if ((!P && !U && W) || (P && U && W) || (!P && !U && !W)) { fault_undef(c); return; }
  uint32_t words = (uint32_t)imm, a = P ? base - 4 * words : base; /* P=1 (U=0): DB, P=0 (U=1): IA */
  uint32_t wb = P ? a : base + 4 * words;
  int regs = dbl ? (int)(words >> 1) : (int)words;
  c->budget -= regs;
  for (int i = 0; i < regs; i++) {
    if (dbl) {
      int r = vd + i;
      if (r > 15) { fault_undef(c); return; }
      if (L) c->vfp.d[r] = (uint64_t)fast_rd32(c, a) | ((uint64_t)fast_rd32(c, a + 4) << 32);
      else { fast_wr32(c, a, (uint32_t)c->vfp.d[r]); fast_wr32(c, a + 4, (uint32_t)(c->vfp.d[r] >> 32)); }
      a += 8;
    } else {
      int r = vd + i;
      if (r > 31) { fault_undef(c); return; }
      if (L) c->vfp.s[r] = fast_rd32(c, a); else fast_wr32(c, a, c->vfp.s[r]);
      a += 4;
    }
  }
  if (W) c->r[rn] = wb;
}

static void transfer(Cpu *c, uint32_t insn, bool dbl) { /* bits 27:24 = 1110 e bit 4 = 1 */
  int opc = BITS(insn, 23, 21);
  bool L = BIT(insn, 20);
  int rt = BITS(insn, 15, 12);
  if (opc == 0 && !dbl) { /* VMOV Rt <-> Sn */
    int sn = (BITS(insn, 19, 16) << 1) | BIT(insn, 7);
    if (L) { if (rt == 15) { fault_undef(c); return; } c->r[rt] = c->vfp.s[sn]; } else c->vfp.s[sn] = rt == 15 ? c->r[15] + 4 : c->r[rt];
    return;
  }
  if (opc == 7 && !dbl) { /* VMRS, VMSR */
    int reg = BITS(insn, 19, 16);
    if (L) {
      uint32_t v = reg == 1 ? c->fpscr : reg == 0 ? 0x410120B4u : reg == 8 ? 0x40000000u : 0;
      if (reg != 1 && reg != 0 && reg != 8) { fault_undef(c); return; }
      if (rt == 15) c->cpsr = (c->cpsr & 0x0FFFFFFFu) | (v & 0xF0000000u); else c->r[rt] = v;
    } else if (reg == 1) c->fpscr = c->r[rt] & FPSCR_MASK;
    else if (reg != 8 && reg != 0) fault_undef(c); /* FPEXC e FPSID: a escrita é ignorada */
    return;
  }
  if (dbl && (opc & 6) == 0 && BITS(insn, 6, 5) == 0) { /* VMOV Dd[x] <-> Rt (parte alta ou baixa) */
    int dn = BITS(insn, 19, 16) | (BIT(insn, 7) << 4);
    if (dn > 15) { fault_undef(c); return; }
    int half = BIT(insn, 21);
    uint32_t *p = &c->vfp.s[dn * 2 + half];
    if (L) c->r[rt] = *p; else *p = c->r[rt];
    return;
  }
  fault_undef(c);
}

/* As quatro operações em precisão simples, com o arredondamento padrão e fora do modo vetorial: quase tudo o que os jogos calculam. As contas são as de f_arith, direto; um operando ou
 * resultado subnormal, ou um NaN, fica para data_proc, que segue o FPSCR. Devolve false sem ter mudado nada. */
static inline bool odd32(float f) { uint32_t u; memcpy(&u, &f, 4); return (u & 0x7FFFFFFFu) - 1u < 0x007FFFFFu; }
#if defined(__x86_64__) && !defined(__FMA__)
#define PROD(v) (v)
#else
static inline float prod_store(float f) { volatile float v = f; return v; } /* o produto é arredondado antes da soma: nada de multiplicar e somar numa instrução só */
#define PROD(v) prod_store(v)
#endif
IEEE_DIV static bool single_fast(Cpu *c, uint32_t insn) {
  if (c->fpscr & 0x00C70000u) return false;
  int d = (int)((BITS(insn, 15, 12) << 1) | BIT(insn, 22));
  float n = getf(c, (int)((BITS(insn, 19, 16) << 1) | BIT(insn, 7))), m = getf(c, (int)((BITS(insn, 3, 0) << 1) | BIT(insn, 5))), r;
  if (odd32(n) || odd32(m)) return false;
  switch ((BIT(insn, 23) << 3) | (BIT(insn, 21) << 2) | (BIT(insn, 20) << 1) | BIT(insn, 6)) {
  case 0: case 1: case 2: case 3: {
    float a = getf(c, d), p = PROD(n * m);
    if (odd32(a) || odd32(p)) return false;
    r = BIT(insn, 20) ? (BIT(insn, 6) ? -p - a : p - a) : BIT(insn, 6) ? a - p : a + p;
    break;
  }
  case 4: r = n * m; break;
  case 5: r = -(n * m); break;
  case 6: r = n + m; break;
  case 7: r = n - m; break;
  case 8: r = n / m; break;
  default: return false;
  }
  if (isnan(r) || odd32(r)) return false;
  setf(c, d, r);
  return true;
}

void vfp_exec(Cpu *c, uint32_t insn) {
  if ((insn & 0x0F000F10u) == 0x0E000A00u && single_fast(c, insn)) return;
  uint32_t cp = BITS(insn, 11, 8);
  if (cp != 10 && cp != 11) { fault_undef(c); return; }
  bool dbl = cp == 11;
  switch ((insn >> 24) & 0xF) {
  case 0xE:
    if (BIT(insn, 4)) transfer(c, insn, dbl); else data_proc(c, insn, dbl);
    return;
  case 0xC: case 0xD:
    if ((insn & 0x0FE00000) == 0x0C400000) { /* VMOV de dois registradores do núcleo para/de VFP */
      int rt = BITS(insn, 15, 12), rt2 = BITS(insn, 19, 16);
      bool L = BIT(insn, 20);
      if (dbl) {
        int dm = BITS(insn, 3, 0) | (BIT(insn, 5) << 4);
        if (dm > 15) { fault_undef(c); return; }
        if (L) { c->r[rt] = c->vfp.s[dm * 2]; c->r[rt2] = c->vfp.s[dm * 2 + 1]; } else { c->vfp.s[dm * 2] = c->r[rt]; c->vfp.s[dm * 2 + 1] = c->r[rt2]; }
      } else {
        int sm = (BITS(insn, 3, 0) << 1) | BIT(insn, 5);
        if (sm > 30) { fault_undef(c); return; }
        if (L) { c->r[rt] = c->vfp.s[sm]; c->r[rt2] = c->vfp.s[sm + 1]; } else { c->vfp.s[sm] = c->r[rt]; c->vfp.s[sm + 1] = c->r[rt2]; }
      }
      return;
    }
    ldst(c, insn, dbl);
    return;
  default:
    fault_undef(c);
  }
}
