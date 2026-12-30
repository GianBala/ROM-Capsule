/* O interpretador dos shaders da PICA200 (vértices e geometria). O programa é decodificado uma vez (sh_prepare) em instruções com os operandos já resolvidos; a execução trabalha nos
 * registradores de 4 componentes com os vetores do GCC. As instruções vêm da documentação pública (3dbrew: GPU/Shader Instruction Set). */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pica_sh.h"

typedef float V __attribute__((vector_size(16)));
typedef int32_t M __attribute__((vector_size(16)));

#define SPLAT(x) ({ float x_ = (x); (V){x_, x_, x_, x_}; })
#define SELV(m, a, b) ((V)(((m) & (M)(a)) | (~(m) & (M)(b))))
static inline V ld(const V4 *p) { V v; memcpy(&v, p, 16); return v; }

/* 0 x infinito vale 0 na GPU (em C seria NaN) */
static inline V mulz(V a, V b) { V p = a * b; return (V)((M)p & ((p == p) | (a != a) | (b != b))); }

static void dec_src(ShSrc *s, uint32_t reg, uint32_t idx, uint32_t sw, uint32_t neg) {
  s->reg = (uint8_t)reg; s->idx = (uint8_t)idx; s->neg = neg ? 0x80000000u : 0;
  for (int i = 0; i < 4; i++) s->sw[i] = (uint8_t)((sw >> (6 - 2 * i)) & 3);
  s->plain = sw == 0x1B;
}

static void decode(const ShUnit *u, uint32_t pc, ShOp *o) {
  static const uint8_t ALU[32] = {O_ADD, O_DP3, O_DP4, O_DPH, O_DST, O_EX2, O_LG2, O_LITP, O_MUL, O_SGE, O_SLT, O_FLR, O_MAX, O_MIN, O_RCP, O_RSQ,
                                  O_NOP, O_NOP, O_MOVA, O_MOV, O_NOP, O_NOP, O_NOP, O_NOP, O_DPH, O_DST, O_SGE, O_SLT, O_NOP, O_NOP, O_NOP, O_NOP};
  uint32_t ins = u->code[pc], opc = ins >> 26, d;
  memset(o, 0, sizeof *o);
  o->ins = ins;
  if (opc >= 0x30) { /* MAD e MADI (o operando largo é o 3) */
    bool inv = opc < 0x38;
    uint32_t idx = (ins >> 22) & 3;
    d = u->desc[ins & 0x1F];
    o->op = O_MAD; o->dst = (uint8_t)((ins >> 24) & 0x1F);
    dec_src(&o->s[0], (ins >> 17) & 0x1F, 0, (d >> 5) & 0xFF, (d >> 4) & 1);
    dec_src(&o->s[1], inv ? (ins >> 12) & 0x1F : (ins >> 10) & 0x7F, inv ? 0 : idx, (d >> 14) & 0xFF, (d >> 13) & 1);
    dec_src(&o->s[2], inv ? (ins >> 5) & 0x7F : (ins >> 5) & 0x1F, inv ? idx : 0, (d >> 23) & 0xFF, (d >> 22) & 1);
  } else if (opc < 0x20) {
    bool inv = opc >= 0x18; /* DPHI, DSTI, SGEI e SLTI: o operando largo é o 2 */
    uint32_t idx = (ins >> 19) & 3;
    d = u->desc[ins & 0x7F];
    o->op = ALU[opc]; o->dst = (uint8_t)((ins >> 21) & 0x1F);
    dec_src(&o->s[0], inv ? (ins >> 14) & 0x1F : (ins >> 12) & 0x7F, inv ? 0 : idx, (d >> 5) & 0xFF, (d >> 4) & 1);
    dec_src(&o->s[1], inv ? (ins >> 7) & 0x7F : (ins >> 7) & 0x1F, inv ? idx : 0, (d >> 14) & 0xFF, (d >> 13) & 1);
  } else {
    d = u->desc[ins & 0x7F];
    o->to = (uint16_t)((ins >> 10) & 0xFFF); o->num = (uint8_t)ins;
    switch (opc) {
    case 0x20: o->op = O_BREAK; break;
    case 0x22: o->op = O_END; break;
    case 0x23: o->op = O_BREAKC; break;
    case 0x24: case 0x25: case 0x26: o->op = O_CALL; o->kind = (uint8_t)(opc - 0x24); break; /* 0 sempre, 1 pela condição, 2 pelo uniforme booleano */
    case 0x27: o->op = O_IFU; break;
    case 0x28: o->op = O_IFC; break;
    case 0x29: o->op = O_LOOP; break;
    case 0x2A: o->op = O_EMIT; break;
    case 0x2B: o->op = O_SETEMIT; break;
    case 0x2C: o->op = O_JMPC; break;
    case 0x2D: o->op = O_JMPU; break;
    case 0x2E: case 0x2F:
      o->op = O_CMP;
      dec_src(&o->s[0], (ins >> 12) & 0x7F, (ins >> 19) & 3, (d >> 5) & 0xFF, (d >> 4) & 1);
      dec_src(&o->s[1], (ins >> 7) & 0x1F, 0, (d >> 14) & 0xFF, (d >> 13) & 1);
      break;
    default: break; /* 0x21 é NOP; os outros são desconhecidos */
    }
  }
  for (int k = 0; k < 4; k++) o->mask[k] = (d >> (3 - k)) & 1 ? -1 : 0;
  for (int k = 0; k < 4; k++) o->wm |= (uint8_t)(((d >> (3 - k)) & 1) << k);
  o->full = o->wm == 15;
}

/* os programas decodificados. A thread do motor os procura e os troca; as outras só leem os que ela entregou */
enum { SH_PROGS = 64 };
static ShProg progs[SH_PROGS];
static uint32_t prog_use, prog_round = 1;

bool sh_full(void) {
  for (int i = 0; i < SH_PROGS; i++) if (progs[i].held != prog_round) return false;
  return true;
}
void sh_release(void) { prog_round++; }

void sh_prepare(ShUnit *u) {
  if (u->dirty || !u->prog || u->prog->key != u->key) { /* mudou, ou o lugar dele foi para outro */
    uint32_t end = u->code_top < 4096 ? u->code_top : 4096;
    uint64_t key = pica_mem_hash((const uint8_t *)u->code, end * 4) * 0x9E3779B97F4A7C15ull ^ pica_mem_hash((const uint8_t *)u->desc, sizeof u->desc) ^ end;
    ShProg *p = NULL;
    for (int i = 0; i < SH_PROGS && !p; i++) if (progs[i].ops && progs[i].key == key && progs[i].top == end) p = &progs[i];
    if (!p) {
      p = &progs[0];
      for (int i = 1; i < SH_PROGS; i++) { /* o que não é pedido há mais tempo; um seguro, só se todos estiverem */
        bool a = progs[i].held == prog_round, b = p->held == prog_round;
        if (a != b ? b : progs[i].used < p->used) p = &progs[i];
      }
      if (p->cap < end + 1) {
        ShOp *o = realloc(p->ops, (end + 1) * sizeof *o);
        if (!o) { if (!p->ops) abort(); end = p->cap - 1; } else { p->ops = o; p->cap = end + 1; }
      }
      for (uint32_t i = 0; i < end; i++) decode(u, i, &p->ops[i]);
      p->key = key; p->top = end;
    }
    u->prog = p; u->key = key; u->dirty = false;
  }
  ShProg *p = &progs[u->prog - progs];
  p->used = ++prog_use; p->held = prog_round;
}

static inline __attribute__((always_inline)) V fetch(const ShState *s, const ShSrc *c) {
  static const float ONE[4] = {1.0f, 1.0f, 1.0f, 1.0f};
  const float *r;
  if (c->reg < 0x10) r = s->in[c->reg].v;
  else if (c->reg < 0x20) r = s->tmp[c->reg - 0x10].v;
  else {
    int ci = c->reg - 0x20;
    if (c->idx) {
      int off = c->idx == 1 ? s->a0[0] : c->idx == 2 ? s->a0[1] : s->al;
      if (off < -128 || off > 127) off = 0;
      ci = (ci + off) & 0x7F;
    }
    r = ci > 95 ? ONE : s->c->fconst[ci];
  }
  V v;
  if (c->plain) memcpy(&v, r, 16); else v = (V){r[c->sw[0]], r[c->sw[1]], r[c->sw[2]], r[c->sw[3]]};
  return (V)((M)v ^ (int32_t)c->neg);
}

static bool cond(const ShState *s, uint32_t ins) {
  int op = (ins >> 22) & 3;
  bool x = s->cx == (bool)((ins >> 25) & 1), y = s->cy == (bool)((ins >> 24) & 1);
  return op == 0 ? (x || y) : op == 1 ? (x && y) : op == 2 ? x : y;
}
static bool cmp_op(uint32_t op, float a, float b) {
  switch (op) { case 0: return a == b; case 1: return a != b; case 2: return a < b; case 3: return a <= b; case 4: return a > b; case 5: return a >= b; default: return true; }
}
static int to_addr(float v) { return v != v ? 0 : v < -1000.0f ? -1000 : v > 1000.0f ? 1000 : (int)v; } /* fora de -128..127 o deslocamento vale 0 (fetch) */


static int run(ShState *s, uint32_t pc, uint32_t end, int depth) {
  if (depth > SH_MAX_DEPTH) return SH_END;
  const ShProg *p = s->p;
  if (end > p->top) end = p->top;
  while (pc < end) {
    if (++s->steps > SH_MAX_STEPS) return SH_END;
    const ShOp *o = &p->ops[pc++];
    V r;
#define A fetch(s, &o->s[0])
#define B fetch(s, &o->s[1])
    switch (o->op) {
    case O_ADD: r = A + B; break;
    case O_DP3: { V p = mulz(A, B); r = SPLAT(p[0] + p[1] + p[2]); break; }
    case O_DP4: { V p = mulz(A, B); r = SPLAT(p[0] + p[1] + p[2] + p[3]); break; }
    case O_DPH: { V b = B, p = mulz(A, b); r = SPLAT(p[0] + p[1] + p[2] + b[3]); break; }
    case O_DST: { V a = A, b = B; r = (V){1.0f, mulz(a, b)[1], a[2], b[3]}; break; }
    case O_EX2: r = SPLAT(exp2f(A[0])); break;
    case O_LG2: r = SPLAT(log2f(A[0])); break;
    case O_LITP: {
      V a = A;
      float x = a[0] < 0 ? 0 : a[0], y = a[1] < -127.9961f ? -127.9961f : a[1] > 127.9961f ? 127.9961f : a[1];
      s->cx = a[0] >= 0; s->cy = a[3] >= 0;
      r = (V){1.0f, x, (a[3] > 0 || a[3] < 0) ? powf(x > 0 ? x : 0, y) : 0, 1.0f};
      break;
    }
    case O_MUL: r = mulz(A, B); break;
    case O_SGE: r = (V)((A >= B) & (M)SPLAT(1.0f)); break;
    case O_SLT: r = (V)((A < B) & (M)SPLAT(1.0f)); break;
    case O_FLR: { V a = A; r = (V){floorf(a[0]), floorf(a[1]), floorf(a[2]), floorf(a[3])}; break; }
    case O_MAX: { V a = A, b = B; r = SELV(a > b, a, b); break; }
    case O_MIN: { V a = A, b = B; r = SELV(a < b, a, b); break; }
    case O_RCP: { float a = A[0]; r = SPLAT(a == 0 ? INFINITY : 1.0f / a); break; }
    case O_RSQ: { float a = A[0]; r = SPLAT(a == 0 ? INFINITY : 1.0f / sqrtf(a)); break; }
    case O_MOVA: { V a = A; if (o->mask[0]) s->a0[0] = to_addr(a[0]); if (o->mask[1]) s->a0[1] = to_addr(a[1]); continue; }
    case O_MOV: r = A; break;
    case O_MAD: r = mulz(A, B) + fetch(s, &o->s[2]); break;
    case O_CMP: { V a = A, b = B; s->cx = cmp_op((o->ins >> 24) & 7, a[0], b[0]); s->cy = cmp_op((o->ins >> 21) & 7, a[1], b[1]); continue; }
    case O_BREAK: return SH_BREAK;
    case O_END: return SH_END;
    case O_BREAKC: if (cond(s, o->ins)) return SH_BREAK; continue;
    case O_CALL: {
      bool go = o->kind == 0 || (o->kind == 1 ? cond(s, o->ins) : (s->c->bools >> ((o->ins >> 22) & 15)) & 1);
      if (go && depth < 8 && run(s, o->to, (uint32_t)o->to + o->num, depth + 1) == SH_END) return SH_END;
      continue;
    }
    case O_IFU: case O_IFC: {
      bool go = o->op == O_IFU ? (s->c->bools >> ((o->ins >> 22) & 15)) & 1 : cond(s, o->ins);
      int k = go ? run(s, pc, o->to, depth + 1) : run(s, o->to, (uint32_t)o->to + o->num, depth + 1);
      if (k != SH_DONE) return k;
      pc = (uint32_t)o->to + o->num;
      continue;
    }
    case O_LOOP: {
      uint32_t iv = s->c->ints[(o->ins >> 22) & 3];
      int count = (int)(iv & 0xFF), step = (int)((iv >> 16) & 0xFF);
      s->al = (int)((iv >> 8) & 0xFF);
      for (int i = 0; i <= count; i++) {
        int k = run(s, pc, (uint32_t)o->to + 1, depth + 1);
        if (k == SH_END) return SH_END;
        if (k == SH_BREAK) break;
        s->al += step;
      }
      pc = (uint32_t)o->to + 1;
      continue;
    }
    case O_JMPC: if (cond(s, o->ins)) pc = o->to; continue;
    case O_JMPU: if (((s->c->bools >> ((o->ins >> 22) & 15)) & 1) ^ (o->ins & 1)) pc = o->to; continue; /* o bit 0 de NUM inverte o teste */
    case O_EMIT: if (s->emit) s->emit(s); continue;           /* entrega as saídas atuais à montagem da geometria */
    case O_SETEMIT: if (s->emit) s->set_emit(s, o->ins); continue; /* o vértice de destino, se fecha a primitiva e se inverte o sentido */
    default: continue;
    }
#undef A
#undef B
    V4 *d = o->dst < 0x10 ? &s->out[o->dst] : &s->tmp[o->dst - 0x10];
    if (!o->full) { M m; memcpy(&m, o->mask, 16); r = SELV(m, r, ld(d)); }
    memcpy(d, &r, 16);
  }
  return SH_DONE;
}

void sh_run(ShState *s) { run(s, s->c->entry, 4096, 0); }
