/* O núcleo do interpretador, incluído três vezes por cpu.c: para o ARM9 e para o ARM7 com a temporização simples (IS9 e TMODE são constantes, e as perguntas somem na compilação) e uma vez para os dois com a
 * temporização do barramento (timing.h), que é opcional e pergunta em tempo de execução. As três fazem as mesmas contas.
 * Quem inclui define CORE(nome), IS9 e TMODE. */
#define mem_cost CORE(mem_cost)
#define rec CORE(rec)
#define rd8 CORE(rd8)
#define rd16 CORE(rd16)
#define rd32 CORE(rd32)
#define wr8 CORE(wr8)
#define wr16 CORE(wr16)
#define wr32 CORE(wr32)
#define ldr_word CORE(ldr_word)
#define ldr_half CORE(ldr_half)
#define ldr_shalf CORE(ldr_shalf)
#define fetch16 CORE(fetch16)
#define fetch32 CORE(fetch32)
#define arm_single CORE(arm_single)
#define arm_half CORE(arm_half)
#define arm_dword CORE(arm_dword)
#define arm_block CORE(arm_block)
#define arm_swap CORE(arm_swap)
#define arm_mcr_mrc CORE(arm_mcr_mrc)
#define arm_exec CORE(arm_exec)
#define arm_exec_nv CORE(arm_exec_nv)
#define thumb_exec CORE(thumb_exec)
#define run CORE(run)

/* ---- acesso à memória (com um custo simples por região) ---- */
static inline int mem_cost(uint32_t a) { return (a >> 24) == 2 ? 2 : 0; } /* (sem a temporização do barramento; com ela, timing.h não usa c->cyc) */
/* com a temporização do barramento ligada (timing.h), cada acesso é anotado e o custo da instrução sai de tm_instr */
static inline void rec(Cpu *c, uint32_t a, int sz, int wr) { if (TMODE && c->nacc < 17) { c->acc[c->nacc].a = a; c->acc[c->nacc].sz = (uint8_t)sz; c->acc[c->nacc].wr = (uint8_t)wr; c->nacc++; } }
/* Os caminhos curtos: a TCM e a memória principal (no ARM7, também a WRAM dele) direto daqui, na ordem do barramento (mem.c); o resto passa por ele. Os vigias de -DPOKE_TRACE ficam no barramento, então
 * com eles todo acesso passa por lá. */
#ifndef POKE_TRACE
#define NEAR_RD(a, mask, type) do { NDS *n_ = c->nds; \
    if (TMODE) break; /* com a temporização do barramento tudo passa por ele: é a referência dos testes para os atalhos */ \
    if (IS9) { \
      if ((a) - c->dtcm_base < c->dtcm_rsize) return *(const type *)&n_->dtcm[((a) - c->dtcm_base) & (0x3FFF & (mask))]; \
      if ((a) >> 24 == 2 && (a) >= c->itcm_rsize) return *(const type *)&n_->ram[(a) & (0x3FFFFF & (mask))]; \
    } else { \
      if ((a) >> 24 == 2) return *(const type *)&n_->ram[(a) & (0x3FFFFF & (mask))]; \
      if ((a) >> 23 == 7) return *(const type *)&n_->wram7[(a) & (0xFFFF & (mask))]; \
    } } while (0)
#define NEAR_WR(a, mask, type, v) do { NDS *n_ = c->nds; \
    if (TMODE) break; \
    if (IS9) { \
      if ((a) - c->dtcm_base < c->dtcm_size) { *(type *)&n_->dtcm[((a) - c->dtcm_base) & (0x3FFF & (mask))] = (type)(v); return; } \
      if ((a) >> 24 == 2 && (a) >= c->itcm_size) { *(type *)&n_->ram[(a) & (0x3FFFFF & (mask))] = (type)(v); return; } \
    } else { \
      if ((a) >> 24 == 2) { *(type *)&n_->ram[(a) & (0x3FFFFF & (mask))] = (type)(v); return; } \
      if ((a) >> 23 == 7) { *(type *)&n_->wram7[(a) & (0xFFFF & (mask))] = (type)(v); return; } \
    } } while (0)
#else
#define NEAR_RD(a, mask, type) ((void)0)
#define NEAR_WR(a, mask, type, v) ((void)0)
#endif
static uint32_t rd8(Cpu *c, uint32_t a) { rec(c, a, 1, 0); c->cyc += mem_cost(a); NEAR_RD(a, ~0u, uint8_t); return IS9 ? bus9_rd8(c->nds, a) : bus7_rd8(c->nds, a); }
static uint32_t rd16(Cpu *c, uint32_t a) { rec(c, a, 2, 0); c->cyc += mem_cost(a); NEAR_RD(a, ~1u, Half); return IS9 ? bus9_rd16(c->nds, a) : bus7_rd16(c->nds, a); }
static uint32_t rd32(Cpu *c, uint32_t a) { rec(c, a, 4, 0); c->cyc += mem_cost(a); NEAR_RD(a, ~3u, Word); return IS9 ? bus9_rd32(c->nds, a) : bus7_rd32(c->nds, a); }
static void wr8(Cpu *c, uint32_t a, uint32_t v) { rec(c, a, 1, 1); c->cyc += mem_cost(a); NEAR_WR(a, ~0u, uint8_t, v); if (IS9) bus9_wr8(c->nds, a, v); else bus7_wr8(c->nds, a, v); }
static void wr16(Cpu *c, uint32_t a, uint32_t v) { rec(c, a, 2, 1); c->cyc += mem_cost(a); NEAR_WR(a, ~1u, Half, v); if (IS9) bus9_wr16(c->nds, a, v); else bus7_wr16(c->nds, a, v); }
static void wr32(Cpu *c, uint32_t a, uint32_t v) { rec(c, a, 4, 1); c->cyc += mem_cost(a); NEAR_WR(a, ~3u, Word, v); if (IS9) bus9_wr32(c->nds, a, v); else bus7_wr32(c->nds, a, v); }
#undef NEAR_RD
#undef NEAR_WR
static inline uint32_t ldr_word(Cpu *c, uint32_t a) { return ror32(rd32(c, a & ~3u), (a & 3) * 8); }
/* LDRH desalinhado: o ARM7 gira o byte, o ARM9 ignora o bit 0 */
static inline uint32_t ldr_half(Cpu *c, uint32_t a) { return IS9 ? rd16(c, a & ~1u) : ror32(rd16(c, a & ~1u), (a & 1) * 8); }
static inline uint32_t ldr_shalf(Cpu *c, uint32_t a) {
  if (IS9) return (uint32_t)(int16_t)rd16(c, a & ~1u);
  return (a & 1) ? (uint32_t)(int8_t)rd8(c, a) : (uint32_t)(int16_t)rd16(c, a);
}

/* ---- busca de instruções: a ITCM e a memória principal direto; o resto em nds_fetch16 e nds_fetch32 (mem.c) ---- */
static inline uint32_t fetch16(Cpu *c, uint32_t a) {
  if (TMODE) return nds_fetch16(c, a);
  if (a >> 24 == 2 && (!IS9 || a >= c->itcm_rsize)) return *(const Half *)&c->nds->ram[a & 0x3FFFFE];
  if (IS9 && a < c->itcm_rsize) return *(const Half *)&c->nds->itcm[a & 0x7FFE];
  if (!IS9 && a >> 23 == 7) return *(const Half *)&c->nds->wram7[a & 0xFFFE];
  return nds_fetch16(c, a);
}
static inline uint32_t fetch32(Cpu *c, uint32_t a) {
  if (TMODE) return nds_fetch32(c, a);
  if (a >> 24 == 2 && (!IS9 || a >= c->itcm_rsize)) return *(const Word *)&c->nds->ram[a & 0x3FFFFC];
  if (IS9 && a < c->itcm_rsize) return *(const Word *)&c->nds->itcm[a & 0x7FFC];
  if (!IS9 && a >> 23 == 7) return *(const Word *)&c->nds->wram7[a & 0xFFFC];
  return nds_fetch32(c, a);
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
    if (rd == 15) { if (IS9 && !B) jump_x(c, v); else jump(c, v); }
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
  if (empty && IS9) { /* ARMv5: lista vazia não transfere nada, mas a base anda 0x40 (como o ARM946E-S é descrito e como outros emuladores o tratam; não conferido num aparelho); o ARM7 transfere o R15 */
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
        if (IS9 && !S) jump_x(c, v); else jump(c, v);
      } else if (user) user_reg_write(c, i, v);
      else c->r[i] = v;
    } else {
      uint32_t v;
      if (i == 15) v = c->pc + 12;
      else if (i == rn && W && !IS9 && i != lowest) v = final;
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
    else if (IS9 && (rlist == (1u << rn) || rn != highest)) c->r[rn] = final; /* ARMv5: LDM com a base na lista só não escreve de volta se ela for a última */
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

static void arm_mcr_mrc(Cpu *c, uint32_t op) {
  int cp = (op >> 8) & 15, opc1 = (op >> 21) & 7, crn = (op >> 16) & 15, rd = (op >> 12) & 15, opc2 = (op >> 5) & 7, crm = op & 15;
  if (!IS9 || cp != 15 || (c->cpsr & 0x1F) == MODE_USR) { undefined(c, op); return; }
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
    if (IS9) {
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
  if (!IS9) return;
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
          if (!IS9) { undefined(c, op); return; }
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
        if (R) { uint32_t v = rd32(c, addr); addr += 4; c->r[13] = addr; if (IS9) jump_x(c, v); else jump(c, v); return; }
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
        else wr32(c, addr, (i == rb && i != lowest && !IS9) ? final : c->r[i]);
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
      if (!IS9 || (op & 1)) { undefined(c, op); return; }
      uint32_t t = (c->r[14] + ((op & 0x7FF) << 1)) & ~3u;
      c->r[14] = (c->pc + 2) | 1;
      c->cpsr &= ~F_T;
      jump(c, t);
      return;
    }
    undefined(c, op);
  }
}

static void run(Cpu *c, int64_t until) {
  const int sh = IS9 ? 0 : 1;
  while (c->time < until) {
    if (c->halted) { c->time = until; return; }
    c->cyc = 1;
    c->branched = false;
    if (TMODE) { c->nacc = 0; c->skipped = false; c->dma_stall = 0; c->bios_cyc = 0; } /* só a temporização do barramento os lê */
    if (c->irq_line && !(c->cpsr & F_I)) {
      take_irq(c);
      c->time += TMODE ? tm_irq(c) : (int64_t)c->cyc << sh;
      continue;
    }
    uint32_t pc = c->pc;
    TRACE_HIT(c);
    uint32_t size, op;
    bool th = thumb(c);
    if (TMODE) c->in_exec = true;
    if (th) {
      size = 2;
      if (!TMODE && (pc >> 24) == 2) c->cyc += IS9 ? 0 : 1;
      op = fetch16(c, pc);
      thumb_exec(c, op);
    } else {
      size = 4;
      if (!TMODE && (pc >> 24) == 2) c->cyc += IS9 ? 0 : 2;
      op = fetch32(c, pc);
      uint32_t cd = op >> 28;
      if (cd == 14 || cond_ok(c, cd)) arm_exec(c, op);
      else { c->skipped = true; if (cd == 15) arm_exec_nv(c, op); }
    }
    if (TMODE) c->in_exec = false;
    if (c->retry) { c->retry = false; c->time += TMODE ? tm_retry(c) + c->bios_cyc : (int64_t)(c->cyc + 2) << sh; continue; } /* a instrução se repete (SWI esperando) */
    if (!c->branched) c->pc = pc + size;
    c->time += TMODE ? (c->dma_stall ? c->dma_stall : c->bios_cyc ? bios_total(c) : tm_instr(c, pc, op, th)) : (int64_t)c->cyc << sh;
  }
}

#undef mem_cost
#undef rec
#undef rd8
#undef rd16
#undef rd32
#undef wr8
#undef wr16
#undef wr32
#undef ldr_word
#undef ldr_half
#undef ldr_shalf
#undef fetch16
#undef fetch32
#undef arm_single
#undef arm_half
#undef arm_dword
#undef arm_block
#undef arm_swap
#undef arm_mcr_mrc
#undef arm_exec
#undef arm_exec_nv
#undef thumb_exec
#undef run
#undef CORE
#undef IS9
#undef TMODE
