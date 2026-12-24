#pragma once
/* As contas em precisão simples que vfp.c e o executor rápido (arm11_fast.inc) resolvem direto, sem passar pelo caminho geral. */
#include <math.h>
#include <string.h>

#include "n3ds.h"

#define BIT(x, n) (((x) >> (n)) & 1u)
#define BITS(x, hi, lo) (((x) >> (lo)) & ((1u << ((hi) - (lo) + 1)) - 1u))

static inline float getf(const Cpu *c, int i) { float f; memcpy(&f, &c->vfp.s[i], 4); return f; }
static inline void setf(Cpu *c, int i, float f) { memcpy(&c->vfp.s[i], &f, 4); }

/* a divisão de ponto flutuante por zero é definida pelo IEEE 754 (infinito ou NaN) e é exatamente o que o VFP faz: o verificador opcional float-divide-by-zero do UBSan não vale para estas contas */
#if defined(__GNUC__)
#define IEEE_DIV __attribute__((no_sanitize("float-divide-by-zero")))
#else
#define IEEE_DIV
#endif

/* As quatro operações em precisão simples, com o arredondamento padrão e fora do modo vetorial: quase tudo o que os jogos calculam. As contas são as de f_arith, direto; um operando ou
 * resultado subnormal, ou um NaN, fica para data_proc, que segue o FPSCR. Devolve false sem ter mudado nada. */
static inline bool odd32(float f) { uint32_t u; memcpy(&u, &f, 4); return (u & 0x7FFFFFFFu) - 1u < 0x007FFFFFu; }
#if defined(__x86_64__) && !defined(__FMA__)
#define PROD(v) (v)
#else
static inline float prod_store(float f) { volatile float v = f; return v; } /* o produto é arredondado antes da soma: nada de multiplicar e somar numa instrução só */
#define PROD(v) prod_store(v)
#endif
#define SINGLE_OP(insn) ((BIT(insn, 23) << 3) | (BIT(insn, 21) << 2) | (BIT(insn, 20) << 1) | BIT(insn, 6))
IEEE_DIV static inline bool single_fast(Cpu *c, uint32_t insn, unsigned op) {
  if (c->fpscr & 0x00C70000u) return false;
  int d = (int)((BITS(insn, 15, 12) << 1) | BIT(insn, 22));
  float n = getf(c, (int)((BITS(insn, 19, 16) << 1) | BIT(insn, 7))), m = getf(c, (int)((BITS(insn, 3, 0) << 1) | BIT(insn, 5))), r;
  if (odd32(n) || odd32(m)) return false;
  switch (op) { /* SINGLE_OP: constante nos tratadores do executor rápido */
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
