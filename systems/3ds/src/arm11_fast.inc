/* O executor rápido do conjunto ARM (incluído por arm11.c): cada página de código tem uma cópia já decodificada, com uma entrada por instrução (o tratador
 * especializado e a palavra), e o que o interpretador simples lê e grava na memória a cada instrução (PC, orçamento de ciclos e cpsr) anda em
 * registradores do host, de tratador em tratador, por chamadas de cauda. O resultado é o mesmo do interpretador simples (cpu_run_simples), ciclo a ciclo:
 * o que um tratador não resolve (operando PC, acesso que falha ou cruza a página, SVC, instrução rara) ele passa para f_slow, que guarda o estado e chama
 * arm_step. engine_test compara os dois em sequências sorteadas.
 *
 * As entradas são decodificadas na primeira execução. Uma página com código decodificado sai da tabela de escrita rápida (wpg): a escrita nela passa pelo
 * caminho lento de mem.c, que apaga as entradas atingidas. Os CROs são mapeados com escrita e execução, e as relocações chegam depois. */

/* A chamada de cauda tem de ser garantida, senão a pilha cresce a cada instrução: pelo atributo musttail (GCC 15, clang) ou pela opção -foptimize-sibling-calls, que o
 * system.mk passa junto com -DN3DS_CAUDA. Sem nenhum dos dois, sem otimização ou com sanitizador (que instrumenta o fim das funções), cada tratador devolve o controle ao
 * laço de cpu_run: mais lento, com o mesmo resultado. */
#if defined(__has_attribute)
#if __has_attribute(musttail)
#define MUSTTAIL __attribute__((musttail))
#endif
#endif
#if (defined(MUSTTAIL) || defined(N3DS_CAUDA)) && defined(__OPTIMIZE__) && !defined(__SANITIZE_ADDRESS__) && !defined(__SANITIZE_THREAD__) && !defined(N3DS_SEM_CAUDA)
#define FAST_TAIL 1
#else
#define FAST_TAIL 0
#endif
#ifndef MUSTTAIL
#define MUSTTAIL
#endif

#define FARGS Cpu *c, FastOp *ip, int64_t bud, uint32_t fl
typedef void FastFn(FARGS);
#define FENT (PAGE_SIZE / 4)

static void f_decode(FARGS);
static void f_slow(FARGS);
static void f_miss(FARGS);
static void f_cross(FARGS);
static void f_thumb(FARGS);

/* a entrada guarda a distância até f_decode, em 32 bits: zero = ainda não decodificada */
#define FN_OF(e) ((FastFn *)((intptr_t)f_decode + (intptr_t)(e)->fn))
#define FN_SET(e, f) ((e)->fn = (int32_t)((intptr_t)(f) - (intptr_t)f_decode))
#define FPC(ip) (c->fva + (uint32_t)(((const char *)(ip) - (const char *)c->fast) / 2)) /* 8 bytes por entrada, 4 por instrução */
#define SAVE(pc_) (c->r[15] = (pc_), c->budget = bud, c->cpsr = fl)

#if FAST_TAIL
#define TO(fn, ip_) MUSTTAIL return fn(c, (ip_), bud, fl)
#define GO(ip_) do { FastOp *q_ = (ip_); if (__builtin_expect(bud <= 0, 0)) { SAVE(FPC(q_)); return; } bud--; TO(FN_OF(q_), q_); } while (0)
#else
#define TO(fn, ip_) do { fn(c, (ip_), bud, fl); return; } while (0)
#define GO(ip_) do { c->tip = (ip_); c->budget = bud; c->cpsr = fl; return; } while (0)
#endif
/* desvio para um endereço ARM qualquer (já alinhado) */
#define JUMP(t_) do { \
    uint32_t to_ = (t_); \
    FastOp *d_ = c->dpg[to_ >> PAGE_BITS]; \
    if (__builtin_expect(!d_ || bud <= 0, 0)) { c->r[15] = to_; TO(f_miss, ip); } \
    c->fva = to_ & ~0xFFFu; c->fast = d_; \
    GO(d_ + ((to_ & 0xFFF) >> 2)); \
  } while (0)
/* desvio com troca de conjunto pelo bit 0 */
#define JUMP_EX(t_) do { \
    uint32_t tx_ = (t_); \
    if (__builtin_expect(tx_ & 1, 0)) { fl |= FT; c->r[15] = tx_ & ~1u; TO(f_thumb, ip); } \
    JUMP(tx_ & ~3u); \
  } while (0)

/* ---- a cópia decodificada das páginas ---- */
static FastOp *fast_page(N3DS *n, uint32_t pc) {
  uint32_t pg = pc >> PAGE_BITS;
  if (!n->rpg[pg] || !(n->perm[pg] & PERM_X)) return NULL;
  FastOp *d = calloc(FENT + 1, sizeof *d);
  if (!d) return NULL;
  FN_SET(&d[FENT], f_cross);
  n->dpg[pg] = d;
  n->wpg[pg] = NULL;
  return d;
}

void code_drop(N3DS *n, uint32_t pg) { free(n->dpg[pg]); n->dpg[pg] = NULL; }

void code_written(N3DS *n, uint32_t va, uint32_t len) { /* a faixa cabe numa página */
  FastOp *d = n->dpg[va >> PAGE_BITS];
  if (!d || !len) return;
  uint32_t a = (va & 0xFFF) >> 2, b = ((va & 0xFFF) + len - 1) >> 2;
  memset(d + a, 0, (b - a + 1) * sizeof *d);
}

/* ---- as saídas do caminho rápido ---- */
static void f_miss(FARGS) { /* c->r[15] = destino: a página ainda não tem cópia, não pode executar, ou o orçamento acabou */
  (void)ip;
  uint32_t pc = c->r[15];
  c->budget = bud; c->cpsr = fl; c->tip = NULL;
  if (bud <= 0) return;
  FastOp *d = c->dpg[pc >> PAGE_BITS];
  if (!d) d = fast_page(c->sys, pc);
  if (!d) {
    N3DS *n = c->sys;
    if (n->rpg[pc >> PAGE_BITS] && (n->perm[pc >> PAGE_BITS] & PERM_X)) { cpu_run_simples(c, bud); return; } /* sem memória para a cópia */
    c->fault = FAULT_PREFETCH; c->fault_addr = pc; c->fault_pc = pc;
    return;
  }
  JUMP(pc);
}

static void f_cross(FARGS) { bud++; JUMP(c->fva + PAGE_SIZE); } /* a entrada depois da última da página: não é uma instrução */

static void f_thumb(FARGS) { /* c->r[15] = destino, FT ligado: o conjunto Thumb roda no interpretador simples até voltar para o ARM */
  c->budget = bud; c->cpsr = fl; c->tip = NULL;
  run_simples(c, true);
  bud = c->budget; fl = c->cpsr;
  if (bud <= 0 || c->fault) return;
  JUMP(c->r[15]);
}

/* chama um tratador do interpretador simples com o estado guardado */
#define F_CALL(NAME, FN) \
  static void NAME(FARGS) { \
    uint32_t next = FPC(ip) + 4, page = c->fva; \
    SAVE(next); \
    FN(c, ip->insn); \
    bud = c->budget; fl = c->cpsr; \
    if (__builtin_expect(c->r[15] == next && c->fva == page && !(fl & FT), 1)) GO(ip + 1); \
    if (fl & FT) TO(f_thumb, ip); \
    JUMP(c->r[15]); \
  }
F_CALL(f_slow, arm_step)
F_CALL(f_uncond, arm_uncond)
F_CALL(f_mul, arm_mul)
F_CALL(f_media, arm_media)
F_CALL(f_vfp, vfp_exec)

/* ---- ponto flutuante: o que os jogos mais usam, sem guardar o estado (nenhum destes lê o PC, o orçamento ou o cpsr pela estrutura). O que sai do comum (arredondamento, modo vetorial, subnormal, NaN,
 * acesso que cruza a página ou falha) segue para f_vfp sem ter mudado nada ---- */
#define F_VS(OP) static void fv_##OP(FARGS) { if (__builtin_expect(!single_fast(c, ip->insn, OP), 0)) TO(f_vfp, ip); GO(ip + 1); }
F_VS(0) F_VS(1) F_VS(2) F_VS(3) F_VS(4) F_VS(5) F_VS(6) F_VS(7) F_VS(8)
static FastFn *const FVS[9] = {fv_0, fv_1, fv_2, fv_3, fv_4, fv_5, fv_6, fv_7, fv_8};
#define VLEN 0x00070000u /* FPSCR: o comprimento do modo vetorial */
#define VSD(i) (((i) >> 11 & 30) | BIT(i, 22))
#define VSM(i) (((i) << 1 & 30) | BIT(i, 5))
#define VSN(i) (((i) >> 15 & 30) | BIT(i, 7))
#define F_VUN(NAME, EXPR) static void NAME(FARGS) { /* VMOV, VABS e VNEG: só bits */ \
    uint32_t i = ip->insn, v = c->vfp.s[VSM(i)]; \
    if (__builtin_expect(c->fpscr & VLEN, 0)) TO(f_vfp, ip); \
    c->vfp.s[VSD(i)] = (EXPR); \
    GO(ip + 1); }
F_VUN(fv_mov, v) F_VUN(fv_abs, v & 0x7FFFFFFFu) F_VUN(fv_neg, v ^ 0x80000000u)
#define F_VCMP(NAME, B) static void NAME(FARGS) { \
    uint32_t i = ip->insn; \
    float x = getf(c, (int)VSD(i)), y = (B); \
    if (__builtin_expect(odd32(x) || odd32(y), 0)) TO(f_vfp, ip); \
    c->fpscr = (c->fpscr & 0x0FFFFFFFu) | (isnan(x) || isnan(y) ? 0x30000000u : x == y ? 0x60000000u : x < y ? 0x80000000u : 0x20000000u); \
    GO(ip + 1); }
F_VCMP(fv_cmp, getf(c, (int)VSM(i))) F_VCMP(fv_cmpz, 0.0f)
static void fv_flags(FARGS) { fl = (fl & 0x0FFFFFFFu) | (c->fpscr & 0xF0000000u); GO(ip + 1); } /* VMRS APSR_nzcv, FPSCR */
static void fv_tocore(FARGS) { uint32_t i = ip->insn; c->r[(i >> 12) & 15] = c->vfp.s[VSN(i)]; GO(ip + 1); }
static void fv_fromcore(FARGS) { uint32_t i = ip->insn; c->vfp.s[VSN(i)] = c->r[(i >> 12) & 15]; GO(ip + 1); }
/* VLDR e VSTR: W palavras (1 ou 2) */
#define F_VLS(NAME, L, W) static void NAME(FARGS) { \
    uint32_t i = ip->insn, rn = (i >> 16) & 15, base = rn == 15 ? FPC(ip) + 8 : c->r[rn], off = (i & 255) * 4, a = BIT(i, 23) ? base + off : base - off, o = a & 0xFFF; \
    uint8_t *p = (L ? c->rpg : c->wpg)[a >> PAGE_BITS]; \
    uint32_t *v = &c->vfp.s[W == 1 ? VSD(i) : (i >> 11) & 30]; \
    if (__builtin_expect(!p || o + 4 * W > PAGE_SIZE, 0)) TO(f_vfp, ip); \
    if (L) memcpy(v, p + o, 4 * W); else memcpy(p + o, v, 4 * W); \
    bud--; \
    GO(ip + 1); }
F_VLS(fv_ldrs, 1, 1) F_VLS(fv_strs, 0, 1) F_VLS(fv_ldrd, 1, 2) F_VLS(fv_strd, 0, 2)
/* VLDM e VSTM (e VPUSH e VPOP) de registradores simples ou duplos que cabem na página e no banco; vfp_pick só manda para cá as formas válidas */
#define F_VLSM(NAME, L) static void NAME(FARGS) { \
    uint32_t i = ip->insn, rn = (i >> 16) & 15, n4 = (i & 255) * 4, base = c->r[rn], a = BIT(i, 24) ? base - n4 : base, o = a & 0xFFF; \
    uint8_t *p = (L ? c->rpg : c->wpg)[a >> PAGE_BITS]; \
    uint32_t *v = &c->vfp.s[BIT(i, 8) ? (i >> 11) & 30 : VSD(i)]; \
    if (__builtin_expect(!p || o + n4 > PAGE_SIZE, 0)) TO(f_vfp, ip); \
    if (L) memcpy(v, p + o, n4); else memcpy(p + o, v, n4); \
    bud -= 1 + (BIT(i, 8) ? n4 / 8 : n4 / 4); \
    if (BIT(i, 21)) c->r[rn] = BIT(i, 24) ? a : base + n4; \
    GO(ip + 1); }
F_VLSM(fv_ldm, 1) F_VLSM(fv_stm, 0)

/* o tratador de uma instrução de coprocessador que roda sempre (condição 14) */
static FastFn *vfp_pick(uint32_t i) {
  const bool dbl = BIT(i, 8);
  const uint32_t rn = (i >> 16) & 15, rt = (i >> 12) & 15, w = i & 255;
  if ((i & 0xE00) != 0xA00) return f_vfp; /* só os coprocessadores 10 e 11 existem */
  if ((i & 0x0F000000) == 0x0E000000) {
    if (dbl) return f_vfp;
    if (!BIT(i, 4)) {
      const unsigned op = SINGLE_OP(i);
      if (op <= 8) return FVS[op];
      if (op != 15) return f_vfp;
      switch (rn << 1 | BIT(i, 7)) {
      case 0: return fv_mov; case 1: return fv_abs; case 2: return fv_neg;
      case 8: case 9: return fv_cmp; case 10: case 11: return fv_cmpz;
      default: return f_vfp;
      }
    }
    if ((i & 0x0FFFFF00) == 0x0EF1FA00) return fv_flags;
    if ((i & 0x00E00000) == 0 && rt != 15) return BIT(i, 20) ? fv_tocore : fv_fromcore;
    return f_vfp;
  }
  if (dbl && BIT(i, 22)) return f_vfp; /* só há D0 a D15 */
  if ((i & 0x0F200000) == 0x0D000000) return dbl ? (BIT(i, 20) ? fv_ldrd : fv_strd) : BIT(i, 20) ? fv_ldrs : fv_strs;
  if (rn == 15 || !w || (dbl && (w & 1)) || (BIT(i, 24) ? !BIT(i, 21) || BIT(i, 23) : !BIT(i, 23))) return f_vfp;
  if ((dbl ? (rt << 1) : (rt << 1 | BIT(i, 22))) + w > 32) return f_vfp;
  return BIT(i, 20) ? fv_ldm : fv_stm;
}

static FastFn *FASTTAB[4096]; /* mesmo índice de sempre: bits 27:20 e 7:4 */
#define FIDX(i) ((((i) >> 16) & 0xFF0) | (((i) >> 4) & 15))

static void f_cond(FARGS) { /* instrução condicional que não é desvio */
  uint32_t i = ip->insn;
  if (!((CONDM[i >> 28] >> (fl >> 28)) & 1)) GO(ip + 1);
  TO(FASTTAB[FIDX(i)], ip);
}
static void f_cond_slow(FARGS) {
  if (!((CONDM[ip->insn >> 28] >> (fl >> 28)) & 1)) GO(ip + 1);
  TO(f_slow, ip);
}

/* ---- processamento de dados ---- */
#define F_DP_END(OP, S, B_, CARRY_) \
    uint32_t r; \
    if (dp_calc(&fl, OP, S, c->r[(i >> 16) & 15], B_, CARRY_, &r)) c->r[(i >> 12) & 15] = r; \
    GO(ip + 1);
#define F_DPI(OP, S) static void fi_##OP##_##S(FARGS) { \
    uint32_t i = ip->insn; unsigned rot = (i >> 8) & 15; \
    uint32_t b = ror32(i & 0xFF, 2 * rot); \
    F_DP_END(OP, S, b, rot ? b >> 31 : (fl & FC) != 0) }
#define F_DPR(OP, S, T) static void fr_##OP##_##S##_##T(FARGS) { \
    uint32_t i = ip->insn; bool carry = (fl & FC) != 0; \
    uint32_t b = shift_imm(c, c->r[i & 15], T, (i >> 7) & 31, &carry); \
    F_DP_END(OP, S, b, carry) }
#define F_DPS(OP, S, T) static void fs_##OP##_##S##_##T(FARGS) { \
    uint32_t i = ip->insn; bool carry = (fl & FC) != 0; \
    uint32_t b = shift_reg(c->r[i & 15], T, c->r[(i >> 8) & 15], &carry); \
    F_DP_END(OP, S, b, carry) }
#define F_DP(OP, S) F_DPI(OP, S) F_DPR(OP, S, 0) F_DPR(OP, S, 1) F_DPR(OP, S, 2) F_DPR(OP, S, 3) F_DPS(OP, S, 0) F_DPS(OP, S, 1) F_DPS(OP, S, 2) F_DPS(OP, S, 3)
#define F_OPS(X) X(0, 0) X(0, 1) X(1, 0) X(1, 1) X(2, 0) X(2, 1) X(3, 0) X(3, 1) X(4, 0) X(4, 1) X(5, 0) X(5, 1) X(6, 0) X(6, 1) X(7, 0) X(7, 1) \
                 X(8, 1) X(9, 1) X(10, 1) X(11, 1) X(12, 0) X(12, 1) X(13, 0) X(13, 1) X(14, 0) X(14, 1) X(15, 0) X(15, 1)
F_OPS(F_DP)

/* ---- LDR, STR, LDRB, STRB: M = 0 pré-indexado, 1 pré-indexado com escrita de volta, 2 pós-indexado ---- */
#define F_LDST(I, U, B, L, M) static void fm_##I##U##B##L##M(FARGS) { \
    uint32_t i = ip->insn, off, base = c->r[(i >> 16) & 15]; \
    if (I) { bool carry = (fl & FC) != 0; off = shift_imm(c, c->r[i & 15], (i >> 5) & 3, (i >> 7) & 31, &carry); } else off = i & 0xFFF; \
    uint32_t ea = U ? base + off : base - off, addr = M == 2 ? base : ea, o = addr & 0xFFF; \
    uint8_t *p = (L ? c->rpg : c->wpg)[addr >> PAGE_BITS]; \
    if (__builtin_expect(!p || (!B && o > 0xFFC), 0)) TO(f_slow, ip); \
    uint32_t v; \
    if (L) { \
      if (B) v = p[o]; else memcpy(&v, p + o, 4); \
      if (M) c->r[(i >> 16) & 15] = ea; \
      c->r[(i >> 12) & 15] = v; \
      bud--; \
    } else { \
      v = c->r[(i >> 12) & 15]; \
      if (B) p[o] = (uint8_t)v; else memcpy(p + o, &v, 4); \
      if (M) c->r[(i >> 16) & 15] = ea; \
    } \
    GO(ip + 1); }
#define F_LDST_M(I, U, B, L) F_LDST(I, U, B, L, 0) F_LDST(I, U, B, L, 1) F_LDST(I, U, B, L, 2)
#define F_LDST_ALL(X) X(0, 0, 0, 0) X(0, 0, 0, 1) X(0, 0, 1, 0) X(0, 0, 1, 1) X(0, 1, 0, 0) X(0, 1, 0, 1) X(0, 1, 1, 0) X(0, 1, 1, 1) \
                      X(1, 0, 0, 0) X(1, 0, 0, 1) X(1, 0, 1, 0) X(1, 0, 1, 1) X(1, 1, 0, 0) X(1, 1, 0, 1) X(1, 1, 1, 0) X(1, 1, 1, 1)
F_LDST_ALL(F_LDST_M)

static void f_literal(FARGS) { /* LDR Rt, [PC, #±imm] */
  uint32_t i = ip->insn, base = FPC(ip) + 8, off = i & 0xFFF, addr = BIT(i, 23) ? base + off : base - off, o = addr & 0xFFF, v;
  const uint8_t *p = c->rpg[addr >> PAGE_BITS];
  if (__builtin_expect(!p || o > 0xFFC, 0)) TO(f_slow, ip);
  memcpy(&v, p + o, 4);
  c->r[(i >> 12) & 15] = v;
  bud--;
  GO(ip + 1);
}

static void f_literal_pc(FARGS) { /* LDR PC, [PC, #±imm]: o salto longo que o ligador põe entre módulos */
  uint32_t i = ip->insn, base = FPC(ip) + 8, off = i & 0xFFF, addr = BIT(i, 23) ? base + off : base - off, o = addr & 0xFFF, v;
  const uint8_t *p = c->rpg[addr >> PAGE_BITS];
  if (__builtin_expect(!p || o > 0xFFC, 0)) TO(f_slow, ip);
  memcpy(&v, p + o, 4);
  bud--;
  JUMP_EX(v);
}
static void f_adr(FARGS) { /* ADD e SUB Rd, PC, #imm */
  uint32_t i = ip->insn, base = FPC(ip) + 8, imm = ror32(i & 0xFF, 2 * ((i >> 8) & 15));
  c->r[(i >> 12) & 15] = BIT(i, 23) ? base + imm : base - imm;
  GO(ip + 1);
}
static void f_nop(FARGS) { GO(ip + 1); }
static void f_tls(FARGS) { c->r[(ip->insn >> 12) & 15] = c->tls; GO(ip + 1); }
static void f_ldrex(FARGS) {
  uint32_t i = ip->insn, addr = c->r[(i >> 16) & 15], o = addr & 0xFFF;
  const uint8_t *p = c->rpg[addr >> PAGE_BITS];
  if (__builtin_expect(!p || o > 0xFFC, 0)) TO(f_slow, ip);
  c->excl_addr = addr; c->excl_valid = true;
  memcpy(&c->r[(i >> 12) & 15], p + o, 4);
  GO(ip + 1);
}
static void f_strex(FARGS) {
  uint32_t i = ip->insn, addr = c->r[(i >> 16) & 15], o = addr & 0xFFF, ok = c->excl_valid && c->excl_addr == addr;
  uint8_t *p = c->wpg[addr >> PAGE_BITS];
  if (__builtin_expect(!p || o > 0xFFC, 0)) TO(f_slow, ip);
  if (ok) memcpy(p + o, &c->r[i & 15], 4);
  c->r[(i >> 12) & 15] = !ok;
  c->excl_valid = false;
  GO(ip + 1);
}

/* ---- meia palavra, byte com sinal e palavra dupla: K = 0 STRH, 1 LDRH, 2 LDRSB, 3 LDRSH, 4 LDRD, 5 STRD ---- */
#define F_EXTRA(K, I, M) static void fx_##K##I##M(FARGS) { \
    uint32_t i = ip->insn, base = c->r[(i >> 16) & 15], off = I ? ((i >> 4) & 0xF0) | (i & 15) : c->r[i & 15]; \
    uint32_t ea = BIT(i, 23) ? base + off : base - off, addr = M == 2 ? base : ea, o = addr & 0xFFF; \
    unsigned rt = (i >> 12) & 15; \
    uint8_t *p = (K == 0 || K == 5 ? c->wpg : c->rpg)[addr >> PAGE_BITS]; \
    if (__builtin_expect(!p || o > (K >= 4 ? 0xFF8 : K == 2 ? 0xFFF : 0xFFE), 0)) TO(f_slow, ip); \
    uint32_t v = 0; uint16_t h; \
    bud--; \
    if (K == 0) { h = (uint16_t)c->r[rt]; memcpy(p + o, &h, 2); } \
    else if (K == 5) memcpy(p + o, &c->r[rt], 8); \
    else if (K == 4) memcpy(&c->r[rt], p + o, 8); \
    else if (K == 2) v = (uint32_t)(int32_t)(int8_t)p[o]; \
    else { memcpy(&h, p + o, 2); v = K == 1 ? h : (uint32_t)(int32_t)(int16_t)h; } \
    if (M) c->r[(i >> 16) & 15] = ea; \
    if (K >= 1 && K <= 3) c->r[rt] = v; /* com a base igual ao destino vale o que foi lido */ \
    GO(ip + 1); }
#define F_EXTRA_M(K) F_EXTRA(K, 0, 0) F_EXTRA(K, 0, 1) F_EXTRA(K, 0, 2) F_EXTRA(K, 1, 0) F_EXTRA(K, 1, 1) F_EXTRA(K, 1, 2)
F_EXTRA_M(0) F_EXTRA_M(1) F_EXTRA_M(2) F_EXTRA_M(3) F_EXTRA_M(4) F_EXTRA_M(5)

/* ---- LDM e STM que cabem na página ---- */
#define F_LDM(P, U, W, L) static void fb_##P##U##W##L(FARGS) { \
    uint32_t i = ip->insn, list = i & 0xFFFF, rn = (i >> 16) & 15, base = c->r[rn], n4 = 4 * bits16(list); \
    uint32_t a = U ? (P ? base + 4 : base) : (P ? base - n4 : base - n4 + 4), wbv = U ? base + n4 : base - n4, o = a & 0xFFF; \
    uint8_t *p = (L ? c->rpg : c->wpg)[a >> PAGE_BITS]; \
    if (__builtin_expect(!p || o + n4 > PAGE_SIZE, 0)) TO(f_slow, ip); \
    p += o; \
    bud -= n4 / 4; \
    if (L) { \
      for (uint32_t l = list & 0x7FFF; l; l &= l - 1, p += 4) memcpy(&c->r[__builtin_ctz(l)], p, 4); \
      if (W && !(list & (1u << rn))) c->r[rn] = wbv; \
      if (list & 0x8000) { uint32_t t; memcpy(&t, p, 4); JUMP_EX(t); } \
    } else { \
      for (uint32_t l = list; l; l &= l - 1, p += 4) { \
        unsigned k = (unsigned)__builtin_ctz(l); \
        uint32_t v = c->r[k]; \
        if (W && k == rn && (list & ((1u << k) - 1))) v = wbv; \
        memcpy(p, &v, 4); \
      } \
      if (W) c->r[rn] = wbv; \
    } \
    GO(ip + 1); }
#define F_LDM_ALL(X) X(0, 0, 0, 0) X(0, 0, 0, 1) X(0, 0, 1, 0) X(0, 0, 1, 1) X(0, 1, 0, 0) X(0, 1, 0, 1) X(0, 1, 1, 0) X(0, 1, 1, 1) \
                     X(1, 0, 0, 0) X(1, 0, 0, 1) X(1, 0, 1, 0) X(1, 0, 1, 1) X(1, 1, 0, 0) X(1, 1, 0, 1) X(1, 1, 1, 0) X(1, 1, 1, 1)
static inline uint32_t bits16(uint32_t v) {
  v -= (v >> 1) & 0x5555; v = (v & 0x3333) + ((v >> 2) & 0x3333); v = (v + (v >> 4)) & 0x0F0F;
  return (v + (v >> 8)) & 31;
}
F_LDM_ALL(F_LDM)

/* ---- desvios. Nos que ficam dentro da página a entrada guarda, no lugar da palavra, a distância em bytes até a entrada de destino ---- */
#define NEAR(ip) ((FastOp *)((char *)(ip) + (int32_t)(ip)->insn))
static inline uint32_t b_target(uint32_t pc, uint32_t i) { return pc + 8 + (uint32_t)((int32_t)(i << 8) >> 6); }
static void f_b(FARGS) { GO(NEAR(ip)); }
static void f_bl(FARGS) { c->r[14] = FPC(ip) + 4; GO(NEAR(ip)); }
static void f_b_far(FARGS) { JUMP(b_target(FPC(ip), ip->insn)); }
static void f_bl_far(FARGS) { uint32_t pc = FPC(ip); c->r[14] = pc + 4; JUMP(b_target(pc, ip->insn)); }
static void f_bx(FARGS) { JUMP_EX(c->r[ip->insn & 15]); }
static void f_blx(FARGS) { uint32_t t = c->r[ip->insn & 15]; c->r[14] = FPC(ip) + 4; JUMP_EX(t); }
#define F_BCC(CC, TEST) static void f_b##CC(FARGS) { if (TEST) GO(NEAR(ip)); GO(ip + 1); }
F_BCC(0, fl & FZ) F_BCC(1, !(fl & FZ)) F_BCC(2, fl & FC) F_BCC(3, !(fl & FC)) F_BCC(4, fl & FN) F_BCC(5, !(fl & FN)) F_BCC(6, fl & FV) F_BCC(7, !(fl & FV))
F_BCC(8, (fl & (FC | FZ)) == FC) F_BCC(9, (fl & (FC | FZ)) != FC)
F_BCC(10, !((fl ^ (fl << 3)) & FN)) F_BCC(11, (fl ^ (fl << 3)) & FN)
F_BCC(12, !((fl ^ (fl << 3)) & FN) && !(fl & FZ)) F_BCC(13, ((fl ^ (fl << 3)) & FN) || (fl & FZ))
static FastFn *const FBCC[15] = {f_b0, f_b1, f_b2, f_b3, f_b4, f_b5, f_b6, f_b7, f_b8, f_b9, f_b10, f_b11, f_b12, f_b13, f_b};

/* ---- multiplicações de 32 bits e extensões ---- */
#define F_MUL(A, S) static void f_mul_##A##S(FARGS) { \
    uint32_t i = ip->insn, r = c->r[i & 15] * c->r[(i >> 8) & 15]; \
    if (A) r += c->r[(i >> 12) & 15]; \
    c->r[(i >> 16) & 15] = r; \
    if (S) fl = (fl & ~(FN | FZ)) | (r & FN) | (r == 0 ? FZ : 0); \
    bud -= 2; \
    GO(ip + 1); }
F_MUL(0, 0) F_MUL(0, 1) F_MUL(1, 0) F_MUL(1, 1)
#define F_EXT(K) static void f_ext_##K(FARGS) { \
    uint32_t i = ip->insn, e = extend(ror32(c->r[i & 15], 8 * ((i >> 10) & 3)), K), rn = (i >> 16) & 15; \
    c->r[(i >> 12) & 15] = rn == 15 ? e : extend_add(c->r[rn], e, K); \
    GO(ip + 1); }
F_EXT(0) F_EXT(1) F_EXT(2) F_EXT(4) F_EXT(5) F_EXT(6)

/* ---- SIMD de 8 e 16 bits (SADD16 e família), SEL e PKH. As formas sem sinal de 8 bits, que os decodificadores de vídeo usam o tempo todo, são feitas nos
 * quatro bytes de uma vez; as outras, pela mesma conta do interpretador simples com a operação constante ---- */
typedef uint8_t V8b __attribute__((vector_size(8)));
static inline __attribute__((always_inline)) uint32_t par_fast(uint32_t *fl, int op1, int op2, uint32_t a, uint32_t b) {
  if (op1 < 5 || op2 < 4) return parallel_fl(fl, op1, op2, a, b);
  if (op1 == 7 && op2 == 4) return (a & b) + (((a ^ b) & 0xFEFEFEFEu) >> 1); /* UHADD8 */
  if (op1 == 7) return parallel_fl(fl, op1, op2, a, b);
  V8b x = (V8b)(uint64_t)a, y = (V8b)(uint64_t)b, r = op2 == 4 ? x + y : x - y, m = op2 == 4 ? (V8b)(r < x) : (V8b)(x >= y); /* m: vai um (soma), sem empréstimo (subtração) */
  if (op1 == 6) return (uint32_t)(uint64_t)(op2 == 4 ? r | m : r & m); /* UQADD8, UQSUB8 */
  *fl = (*fl & ~0x000F0000u) | ((((uint32_t)(uint64_t)m & 0x08040201u) * 0x01010101u) >> 24 << 16); /* UADD8, USUB8: um bit de GE por byte */
  return (uint32_t)(uint64_t)r;
}
#define F_PAR(OP1, OP2) static void fp_##OP1##_##OP2(FARGS) { \
    uint32_t i = ip->insn; \
    c->r[(i >> 12) & 15] = par_fast(&fl, OP1, OP2, c->r[(i >> 16) & 15], c->r[i & 15]); \
    GO(ip + 1); }
#define F_PAR_ROW(X, OP1) X(OP1, 0) X(OP1, 1) X(OP1, 2) X(OP1, 3) X(OP1, 4) X(OP1, 7)
#define F_PAR_ALL(X) F_PAR_ROW(X, 1) F_PAR_ROW(X, 2) F_PAR_ROW(X, 3) F_PAR_ROW(X, 5) F_PAR_ROW(X, 6) F_PAR_ROW(X, 7)
F_PAR_ALL(F_PAR)
static void f_sel(FARGS) {
  static const uint32_t M[16] = {0, 0xFF, 0xFF00, 0xFFFF, 0xFF0000, 0xFF00FF, 0xFFFF00, 0xFFFFFF, 0xFF000000, 0xFF0000FF, 0xFF00FF00, 0xFF00FFFF, 0xFFFF0000, 0xFFFF00FF, 0xFFFFFF00, 0xFFFFFFFF};
  uint32_t i = ip->insn, m = M[(fl >> 16) & 15];
  c->r[(i >> 12) & 15] = (c->r[(i >> 16) & 15] & m) | (c->r[i & 15] & ~m);
  GO(ip + 1);
}
static void f_pkhbt(FARGS) { uint32_t i = ip->insn; c->r[(i >> 12) & 15] = (c->r[(i >> 16) & 15] & 0xFFFF) | ((c->r[i & 15] << ((i >> 7) & 31)) & 0xFFFF0000u); GO(ip + 1); }
static void f_pkhtb(FARGS) {
  uint32_t i = ip->insn, sh = (i >> 7) & 31;
  c->r[(i >> 12) & 15] = (c->r[(i >> 16) & 15] & 0xFFFF0000u) | ((uint32_t)((int32_t)c->r[i & 15] >> (sh ? sh : 31)) & 0xFFFF);
  GO(ip + 1);
}

/* ---- a decodificação ---- */
static void fast_init(void) {
#define T_DP(OP, S) FDP[OP][S][0] = fi_##OP##_##S; \
    FDP[OP][S][1] = fr_##OP##_##S##_0; FDP[OP][S][2] = fr_##OP##_##S##_1; FDP[OP][S][3] = fr_##OP##_##S##_2; FDP[OP][S][4] = fr_##OP##_##S##_3; \
    FDP[OP][S][5] = fs_##OP##_##S##_0; FDP[OP][S][6] = fs_##OP##_##S##_1; FDP[OP][S][7] = fs_##OP##_##S##_2; FDP[OP][S][8] = fs_##OP##_##S##_3;
#define T_LS(I, U, B, L) FLS[I][U][B][L][0] = fm_##I##U##B##L##0; FLS[I][U][B][L][1] = fm_##I##U##B##L##1; FLS[I][U][B][L][2] = fm_##I##U##B##L##2;
#define T_X(K) FX[K][0][0] = fx_##K##00; FX[K][0][1] = fx_##K##01; FX[K][0][2] = fx_##K##02; FX[K][1][0] = fx_##K##10; FX[K][1][1] = fx_##K##11; FX[K][1][2] = fx_##K##12;
#define T_BM(P, U, W, L) FBM[P][U][W][L] = fb_##P##U##W##L;
  FastFn *FDP[16][2][9] = {{{0}}}, *FLS[2][2][2][2][3], *FX[6][2][3], *FBM[2][2][2][2];
  F_OPS(T_DP) F_LDST_ALL(T_LS) T_X(0) T_X(1) T_X(2) T_X(3) T_X(4) T_X(5) F_LDM_ALL(T_BM)
  static FastFn *const MUL[4] = {f_mul_00, f_mul_01, f_mul_10, f_mul_11};
  static FastFn *const EXT[8] = {f_ext_0, NULL, f_ext_1, f_ext_2, f_ext_4, NULL, f_ext_5, f_ext_6};
  FastFn *FPAR[8][8] = {{0}};
#define T_PAR(OP1, OP2) FPAR[OP1][OP2] = fp_##OP1##_##OP2;
  F_PAR_ALL(T_PAR)
  for (int hi = 0; hi < 256; hi++) for (int lo = 0; lo < 16; lo++) {
    int top = hi >> 5, op = (hi >> 1) & 15, s = hi & 1, P = (hi >> 4) & 1, U = (hi >> 3) & 1, B = (hi >> 2) & 1, W = (hi >> 1) & 1;
    bool misc = op >= 8 && op <= 11 && !s; /* TST..CMN sem S é o espaço das instruções diversas */
    FastFn *f = f_slow;
    if (top == 0 && (lo & 9) == 9) {
      if (lo == 9) { if (hi < 4) f = MUL[hi]; else if (hi == 4 || (hi >= 8 && hi < 16)) f = f_mul; }
      else if (P || !W) f = FX[s ? (lo >> 1) & 3 : lo == 11 ? 0 : lo == 13 ? 4 : 5][B][P ? W : 2];
    } else if (top == 0 && misc) { if (hi == 0x12 && lo == 1) f = f_bx; else if (hi == 0x12 && lo == 3) f = f_blx; }
    else if (top == 0) f = FDP[op][s][(lo & 1 ? 5 : 1) + ((lo >> 1) & 3)];
    else if (top == 1) { if (!misc) f = FDP[op][s][0]; }
    else if (top == 3 && (lo & 1) && hi < 0x68) f = FPAR[hi & 7][lo >> 1] ? FPAR[hi & 7][lo >> 1] : f_media;
    else if (hi == 0x68 && lo == 11) f = f_sel;
    else if (hi == 0x68 && (lo & 3) == 1) f = lo & 4 ? f_pkhtb : f_pkhbt;
    else if (top == 3 && (lo & 1)) f = lo == 7 && (hi & 0xF8) == 0x68 && EXT[hi & 7] ? EXT[hi & 7] : f_media;
    else if (top == 2 || top == 3) f = FLS[top & 1][U][B][s][P ? W : 2];
    else if (top == 4) f = FBM[P][U][W][s];
    else if (top == 5) f = P ? f_bl_far : f_b_far;
    else if (top == 6 || (top == 7 && !P)) f = f_vfp;
    FASTTAB[(hi << 4) | lo] = f;
  }
}

/* O tratador da instrução, sem olhar a condição. Os tratadores da tabela não tratam o PC como operando: aqui é que essas formas vão para f_slow. */
static FastFn *fast_pick(uint32_t i) {
  FastFn *f = FASTTAB[FIDX(i)];
  uint32_t top = (i >> 25) & 7, a = (i >> 16) & 15, d = (i >> 12) & 15, s = (i >> 8) & 15, m = i & 15;
  if ((i & 0x0FFFF000) == 0x0320F000) return f_nop;                       /* dicas: NOP, YIELD, WFE, WFI, SEV */
  if ((i & 0x0FFF0FFF) == 0x0E1D0F70 && d != 15) return f_tls;            /* MRC do TPIDRURO */
  if ((i & 0x0FFF0000) == 0x024F0000 || (i & 0x0FFF0000) == 0x028F0000) return d == 15 ? f_slow : f_adr; /* SUB e ADD com o PC */
  if ((i & 0x0FF00FFF) == 0x01900F9F && a != 15 && d != 15) return f_ldrex;
  if ((i & 0x0FF00FF0) == 0x01800F90 && a != 15 && d != 15 && m != 15) return f_strex;
  switch (top) {
  case 0:
    if (f == f_mul || f == f_slow) return f;
    if (f == f_bx || f == f_blx) return m == 15 ? f_slow : f;
    if ((i & 0x90) == 0x90) {
      if ((i & 0x60) == 0) return a == 15 || d == 15 || s == 15 || m == 15 ? f_slow : f;            /* MUL, MLA */
      if (!BIT(i, 20) && BIT(i, 6) && ((d & 1) || d == 14)) return f_slow;                          /* LDRD e STRD com registrador inválido */
      return a == 15 || d == 15 || (!BIT(i, 22) && m == 15) ? f_slow : f;
    }
    return a == 15 || d == 15 || m == 15 || (BIT(i, 4) && s == 15) ? f_slow : f;
  case 1: return a == 15 || d == 15 ? f_slow : f;
  case 3:
    if (BIT(i, 4)) { /* na família do SADD16 e no SEL os bits 11:8 valem 15; o resto da faixa é indefinido */
      if (f == f_media) return f;
      if (d == 15 || m == 15) return f_slow;
      if ((i & 0x07800000) == 0x06000000 || f == f_sel) return a == 15 || s != 15 ? f_slow : f;
      return (f == f_pkhbt || f == f_pkhtb) && a == 15 ? f_slow : f;
    } /* fallthrough */
  case 2:
    if (a == 15 && (i & 0x0F700000) == 0x05100000) return d == 15 ? f_literal_pc : f_literal;
    return a == 15 || d == 15 || (top == 3 && m == 15) ? f_slow : f;
  case 4: return a == 15 || !(i & 0xFFFF) || (!BIT(i, 20) && BIT(i, 15)) ? f_slow : f;
  case 6: return f;
  case 7: if (f == f_vfp && (s & 14) == 10) return f; return f_slow;
  default: return f;
  }
}

static void f_decode(FARGS) {
  uint32_t i, idx = (uint32_t)(ip - c->fast), cc;
  memcpy(&i, c->rpg[c->fva >> PAGE_BITS] + 4 * idx, 4);
  cc = i >> 28;
  ip->insn = i;
  if (cc == 15) FN_SET(ip, f_uncond);
  else {
    int32_t t = (int32_t)idx + 2 + ((int32_t)(i << 8) >> 8);
    bool b = ((i >> 25) & 7) == 5, near = t >= 0 && t < (int32_t)FENT;
    if (b && near && (cc == 14 || !BIT(i, 24))) {
      FN_SET(ip, BIT(i, 24) ? f_bl : FBCC[cc]);
      ip->insn = (uint32_t)((t - (int32_t)idx) * (int32_t)sizeof *ip);
    } else {
      FastFn *f = fast_pick(i);
      FN_SET(ip, cc != 14 ? (f == FASTTAB[FIDX(i)] ? f_cond : f_cond_slow) : f == f_vfp ? vfp_pick(i) : f);
    }
  }
  TO(FN_OF(ip), ip);
}

void cpu_run(Cpu *c, int64_t cycles) {
  int64_t bud = cycles;
  uint32_t fl = c->cpsr;
  FastOp *ip = NULL;
  c->budget = cycles;
  c->tip = NULL;
  if (cycles <= 0) return;
  if (fl & FT) f_thumb(c, ip, bud, fl);
  else f_miss(c, ip, bud, fl);
#if !FAST_TAIL
  while (c->tip) {
    if (c->budget <= 0) { c->r[15] = FPC(c->tip); break; }
    ip = c->tip;
    c->tip = NULL;
    FN_OF(ip)(c, ip, c->budget - 1, c->cpsr);
  }
#endif
  c->instr += (uint64_t)(cycles - (c->budget > 0 ? c->budget : 0));
}
