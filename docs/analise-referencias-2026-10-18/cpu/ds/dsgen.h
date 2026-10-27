/* Gerador de programas aleatórios do ARM7TDMI (ARM e Thumb) para o teste diferencial de CPU: mesma semente, mesmo programa. */
#ifndef CPUGEN_GBA_H
#define CPUGEN_GBA_H
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static uint32_t cg_s;
static uint32_t cg_rnd(void) { cg_s ^= cg_s << 13; cg_s ^= cg_s >> 17; cg_s ^= cg_s << 5; return cg_s; }
static uint32_t cg_pick(uint32_t n) { return cg_rnd() % n; }
static uint32_t cg_val(void) {
  switch (cg_pick(8)) { case 0: return 0; case 1: return 1; case 2: return 0x80000000u; case 3: return 0xFFFFFFFFu; case 4: return cg_pick(32); case 5: return 0x7FFFFFFFu; default: return cg_rnd(); }
}
#ifdef CG_RELOC /* (22/10/2026) região do código e dos dados escolhida em tempo de execução, para o diferencial de TEMPO (tcpu_*) */
static uint32_t cg_base_v = 0x02002000u, cg_prog_v = 0x02001000u;
#define CG_BASE cg_base_v
#define CG_PROG cg_prog_v
enum { CG_NPROG = 24 };
#else
enum { CG_BASE = 0x02002000u, CG_PROG = 0x02001000u, CG_NPROG = 24 };
#endif
typedef struct { uint32_t r[16]; uint32_t cpsr; int thumb; uint32_t dispcnt; uint32_t words[64]; int nwords; uint8_t scratch[0x800]; } CgProg;
static void cg_arm_inst7(uint32_t *w, int idx, int n);
static void cg_arm_v5(uint32_t *w) {
  uint32_t cond = cg_pick(8) == 0 ? cg_pick(15) : 14; int rd = cg_pick(11), rn = cg_pick(11), rm = cg_pick(11), rs = cg_pick(11);
  switch (cg_pick(8)) {
  case 0: *w = (cond << 28) | 0x016F0F10 | (rd << 12) | rm; break;                                  /* CLZ */
  case 1: *w = (cond << 28) | 0x01000050 | ((uint32_t)cg_pick(4) << 21) | (rn << 16) | (rd << 12) | rm; break; /* QADD QSUB QDADD QDSUB */
  case 2: *w = (cond << 28) | 0x01600080 | ((uint32_t)cg_pick(4) << 5) | (rd << 16) | (rs << 8) | rm; break;  /* SMULxy */
  case 3: *w = (cond << 28) | 0x01000080 | ((uint32_t)cg_pick(4) << 5) | (rd << 16) | (rn << 12) | (rs << 8) | rm; break; /* SMLAxy */
  case 4: *w = (cond << 28) | 0x01200080 | (cg_pick(2) ? 0x20 : 0) | ((uint32_t)cg_pick(2) << 6) | (rd << 16) | (rn << 12) | (rs << 8) | rm; break; /* SMLAWy / SMULWy */
  case 5: { int lo = rd, hi = rn; while (hi == lo) hi = cg_pick(11); *w = (cond << 28) | 0x01400080 | ((uint32_t)cg_pick(4) << 5) | (hi << 16) | (lo << 12) | (rs << 8) | rm; break; } /* SMLALxy */
  default: { int d = 2 * cg_pick(5); uint32_t p = cg_pick(2), u = cg_pick(2), wb = cg_pick(2); if (!p) wb = 0; uint32_t o = cg_pick(0x40); *w = (cond << 28) | (p << 24) | (u << 23) | (1u << 22) | (wb << 21) | (12u << 16) | (d << 12) | ((o >> 4) << 8) | (cg_pick(2) ? 0xD0 : 0xF0) | (o & 15); break; } /* LDRD / STRD */
  }
}
static void cg_arm_inst(uint32_t *w, int idx, int n) {
  if (getenv("CG_V5") && cg_pick(100) < 14) { cg_arm_v5(w); return; }
  cg_arm_inst7(w, idx, n);
}
static void cg_arm_inst7(uint32_t *w, int idx, int n) {
  uint32_t cond = cg_pick(8) == 0 ? cg_pick(15) : 14;
  uint32_t kind = cg_pick(100), op = 0;
  int rd = cg_pick(11), rn = cg_pick(13), rm = cg_pick(13), rs = cg_pick(11);
  if (cg_pick(25) == 0) rn = 15; if (cg_pick(25) == 0) rm = 15;
  if (kind < 45) { /* processamento de dados */
    uint32_t opc = cg_pick(16), s = cg_pick(2); if (opc >= 8 && opc <= 11) s = 1;
    uint32_t o2;
    uint32_t t = cg_pick(10);
    if (t < 3) { o2 = (1u << 25) | (cg_pick(16) << 8) | cg_pick(256); }
    else if (t < 7) { o2 = (cg_pick(32) << 7) | (cg_pick(4) << 5) | rm; }
    else { o2 = (rs << 8) | (cg_pick(4) << 5) | 0x10 | rm; if (rm == 15 || rn == 15) { /* o 4º operando por registrador lê pc+12: permitido */ } }
    if (opc == 1 && s && !(o2 & 0x10) && !(o2 & (1u << 25)) && ((o2 >> 5) & 3) == 1) o2 &= ~0x60u; /* EORS com LSR imediato: a tabela do melonDS 1.1 manda os casos ímpares para ROR (defeito da referência) */
    if ((o2 & 0x10) && !(o2 & (1u << 25))) { if (rn == 15) rn = 11; if (rm == 15) { o2 = (o2 & ~15u) | 11; } } /* o 4º operando por registrador lê pc + 12: a referência (melonDS) lê pc + 8 em Rn */
    op = (cond << 28) | (opc << 21) | (s << 20) | (rn << 16) | (rd << 12) | o2;
  } else if (kind < 55) { /* multiplicação */
    int a = rd, b = cg_pick(11), c = cg_pick(11), d = cg_pick(11);
    if (cg_pick(2)) { /* MUL/MLA */
      while (b == a) b = cg_pick(11);
      op = (cond << 28) | ((uint32_t)cg_pick(2) << 21) | (a << 16) | (d << 12) | (c << 8) | 0x90 | b; /* sem S: o C depois de MULS é indefinido */
    } else { /* longas: RdHi=a, RdLo=d, Rm=b, Rs=c; todos diferentes */
      while (d == a) d = cg_pick(11); while (b == a || b == d) b = cg_pick(11);
      op = (cond << 28) | (1u << 23) | ((uint32_t)cg_pick(4) << 21) | (a << 16) | (d << 12) | (c << 8) | 0x90 | b; /* sem S: o C é indefinido */
    }
  } else if (kind < 72) { /* LDR/STR/LDRB/STRB, base r12 */
    uint32_t p = cg_pick(2), u = cg_pick(2), b = cg_pick(2), wb = cg_pick(2), l = cg_pick(2), reg = cg_pick(3) == 0;
    if (!p) wb = 0;
    uint32_t off = reg ? ((cg_pick(2) ? 0 : cg_pick(4) << 5) << 0 | 11 | (cg_pick(3) << 7)) : cg_pick(wb || !p ? 0x40 : 0x200);
    if (reg) off = (cg_pick(4) == 0 ? (cg_pick(3) << 7) : 0) | 11;
    if (!reg && (wb || !p)) off &= ~3u; /* a base r12 continua alinhada */
    op = (cond << 28) | (1u << 26) | ((uint32_t)reg << 25) | (p << 24) | (u << 23) | (b << 22) | (wb << 21) | (l << 20) | (12u << 16) | (rd << 12) | off;
  } else if (kind < 82) { /* halfword e com sinal */
    uint32_t p = cg_pick(2), u = cg_pick(2), wb = cg_pick(2), l = cg_pick(2), sh = 1 + cg_pick(3), imm = cg_pick(2);
    if (!p) wb = 0;
    if (!l) sh = 1; /* STRH */
    if (imm) { uint32_t o = cg_pick(0x40); if (sh != 2) o &= ~1u; op = (cond << 28) | (p << 24) | (u << 23) | (1u << 22) | (wb << 21) | (l << 20) | (12u << 16) | (rd << 12) | ((o >> 4) << 8) | 0x90 | (sh << 5) | (o & 15); }
    else { op = (cond << 28) | (p << 24) | (u << 23) | (wb << 21) | (l << 20) | (12u << 16) | (rd << 12) | 0x90 | (sh << 5) | 11; }
  } else if (kind < 90) { /* LDM/STM base r12 */
    uint32_t p = cg_pick(2), u = cg_pick(2), wb = cg_pick(2), l = cg_pick(2), list = cg_rnd() & 0x07FF; /* r0-r10 */
    if (cg_pick(3) == 0) list |= 1u << 11;
    if (l) list &= ~(3u << 11);
    if (!list) list = 1u << rd;  /* STM com a base na lista só sem writeback: o mGBA guarda sempre a base antiga */
    if (l) list &= ~(3u << 11);
    if (!list) list = 1;
    op = (cond << 28) | (4u << 25) | (p << 24) | (u << 23) | (wb << 21) | (l << 20) | (12u << 16) | list;
  } else if (kind < 93) { /* SWP/SWPB */
    int sd = cg_pick(11), sm = cg_pick(11);
    op = (cond << 28) | (1u << 24) | ((uint32_t)cg_pick(2) << 22) | (12u << 16) | (sd << 12) | 0x90 | sm;
  } else if (kind < 96) { /* B para frente */
    int skip = cg_pick(4); if (idx + 1 + skip > n) skip = 0;
    op = (cond << 28) | (5u << 25) | (uint32_t)(skip - 1 + 0 > 0 ? skip - 1 : 0);
    op = (cond << 28) | (5u << 25) | ((uint32_t)(skip - 1) & 0xFFFFFF); /* destino = pc + 8 + 4 * (skip - 1) = instrução idx + 1 + skip */
  } else if (kind < 98) { /* MRS Rd, CPSR */
    op = (cond << 28) | 0x010F0000 | (rd << 12);
  } else { /* MSR CPSR_f, Rm ou imediato */
    if (cg_pick(2)) op = (cond << 28) | 0x0128F000 | (rm == 15 ? 0 : rm);
    else op = (cond << 28) | 0x0328F000 | (cg_pick(16) << 8) | cg_pick(256);
  }
  *w = op;
}
static uint16_t cg_thumb_inst(int idx, int n) {
  int rd = cg_pick(6), rs = cg_pick(8), rn = cg_pick(8);
  uint32_t k = cg_pick(100);
  if (k < 14) return (uint16_t)((cg_pick(3) << 11) | (cg_pick(32) << 6) | (rs << 3) | rd);                    /* F1 */
  if (k < 22) { uint32_t i = cg_pick(2); return (uint16_t)(0x1800 | (i << 10) | (cg_pick(2) << 9) | (cg_pick(8) << 6) | (rs << 3) | rd); } /* F2 */
  if (k < 34) return (uint16_t)(0x2000 | (cg_pick(4) << 11) | (cg_pick(6) << 8) | cg_pick(256));              /* F3 */
  if (k < 52) { uint32_t o = cg_pick(16); if (o == 13) o = 14; return (uint16_t)(0x4000 | (o << 6) | (rs << 3) | rd); }  /* F4; sem MUL: o C depois dele é indefinido no ARM7 */
  if (k < 58) { /* F5: hi regs; destino r8-r12 ou baixo; nunca PC, SP nem BX */
    uint32_t opc = cg_pick(3); int hd = cg_pick(2), hs = cg_pick(2); int d = cg_pick(8), s = cg_pick(8);
    if (!hd && !hs) hs = 1;
    int dd = hd ? 8 + cg_pick(5) : cg_pick(6); int ss = hs ? 8 + cg_pick(8) : s; (void)d;
    if (ss == 13 && 0) ss = 12;
    if (opc != 1 && hd) dd = 8 + cg_pick(4); /* r12 não: base */
    return (uint16_t)(0x4400 | (opc << 8) | ((dd >> 3) << 7) | ((ss >> 3) << 6) | ((ss & 7) << 3) | (dd & 7));
  }
  if (k < 62) return (uint16_t)(0x4800 | (rd << 8) | cg_pick(8));                                              /* F6 LDR pc-relativo (palavras do próprio programa) */
  if (k < 70) return (uint16_t)(0x5000 | (cg_pick(8) << 9) | (7 << 6) | (6 << 3) | rd);                       /* F7/F8 registrador, rb = r6, ro = r7 */
  if (k < 78) return (uint16_t)(0x6000 | (cg_pick(4) << 11) | (cg_pick(32) << 6) | (6 << 3) | rd);             /* F9 imediato */
  if (k < 83) return (uint16_t)(0x8000 | (cg_pick(2) << 11) | (cg_pick(32) << 6) | (6 << 3) | rd);            /* F10 halfword */
  if (k < 87) return (uint16_t)(0x9000 | (cg_pick(2) << 11) | (rd << 8) | cg_pick(64));                       /* F11 relativo ao sp */
  if (k < 90) return (uint16_t)(0xA000 | (cg_pick(2) << 11) | (rd << 8) | cg_pick(32));                       /* F12 */
  if (k < 92) return (uint16_t)(0xB000 | (cg_pick(2) << 7) | cg_pick(8));                                      /* F13 */
  if (k < 95) { uint32_t l = cg_pick(2), r = cg_pick(2); uint32_t list = cg_rnd() & 0x3F; if (l) r = 0; if (!list && !r) list = 1; return (uint16_t)(0xB400 | (l << 11) | (r << 8) | list); } /* F14 */
  if (k < 98) { uint32_t l = cg_pick(2); uint32_t list = cg_rnd() & 0x3F; if (!list) list = 1; if (l) list &= ~(1u << 6); if (!list) list = 1; return (uint16_t)(0xC000 | (l << 11) | (6 << 8) | list); } /* F15 base r6 (sem r6 na lista de LDMIA) */
  if (k < 99) { int skip = cg_pick(3); if (idx + 1 + skip > n) skip = 0; return (uint16_t)(0xD000 | (cg_pick(14) << 8) | ((uint32_t)(skip - 1) & 0xFF)); } /* F16 */
  { int skip = cg_pick(3); if (idx + 1 + skip > n) skip = 0; return (uint16_t)(0xE000 | ((uint32_t)(skip - 1) & 0x7FF)); } /* F18 */
}

#include <stdlib.h>
static uint32_t cg_wild(void) {
  const char *e = getenv("CG_REGION"); /* 0x?? = só esta região (byte alto); vazio = várias */
  if (e && *e) { uint32_t top = strtoul(e, 0, 16); return (top << 24) + 0x1000 + (cg_rnd() % (cg_pick(3) ? 0x400 : 0x00FFE000)); } /* longe das bordas da região */
  static const uint32_t regions[] = {0x02000000, 0x02040000, 0x02FFFF00, 0x03000000, 0x03007F00, 0x03FFFF00, 0x03FF8000, 0x05000000, 0x05000400, 0x05FFFC00, 0x06000000, 0x06010000, 0x06017F00, 0x06018000, 0x06020000, 0x06FFFF00,
                                     0x07000000, 0x07000400, 0x07FFFC00, 0x08000000, 0x08003FF0, 0x08004000, 0x09000000, 0x0A000000, 0x0DFFFFF0, 0x0E000000, 0x0E00FFFF, 0x0E010000, 0x10000000, 0x20000000, 0xF0000000, 0x00004000, 0x01000000, 0x01FFFFF0};
  uint32_t b = regions[cg_pick(sizeof regions / sizeof regions[0])];
  return b + cg_pick(0x80) - (cg_pick(2) ? 0x40 : 0);
}
static void cg_arm_mem(uint32_t *w) {
  uint32_t cond = cg_pick(10) == 0 ? cg_pick(15) : 14, kind = cg_pick(100), op;
  int rn = cg_pick(5), rd = 5 + cg_pick(5);
  uint32_t p = cg_pick(2), u = cg_pick(2), wb = cg_pick(2), l = cg_pick(2);
  if (getenv("CG_READONLY")) { l = 1; if (kind >= 90) kind = 0; }
  if (!p) wb = 0;
  if (kind < 40) { uint32_t b = cg_pick(2); op = (cond << 28) | (1u << 26) | (p << 24) | (u << 23) | (b << 22) | (wb << 21) | (l << 20) | (rn << 16) | (rd << 12) | cg_pick(0x40); }
  else if (kind < 70) { uint32_t sh = l ? 1 + cg_pick(3) : 1, o = cg_pick(0x40); op = (cond << 28) | (p << 24) | (u << 23) | (1u << 22) | (wb << 21) | (l << 20) | (rn << 16) | (rd << 12) | ((o >> 4) << 8) | 0x90 | (sh << 5) | (o & 15); }
  else if (kind < 90) { uint32_t list = (cg_rnd() & 0x3E0) | (l ? 0 : (cg_pick(2) ? 0 : 1u << cg_pick(5))); if (l) list &= 0x3E0; if (!l && wb) list &= ~(1u << rn); if (!list) list = 1u << 5; op = (cond << 28) | (4u << 25) | (p << 24) | (u << 23) | (wb << 21) | (l << 20) | (rn << 16) | list; }
  else { op = (cond << 28) | (1u << 24) | ((uint32_t)cg_pick(2) << 22) | (rn << 16) | (rd << 12) | 0x90 | (5 + cg_pick(5)); }
  *w = op;
}
static void cg_make(CgProg *p, uint32_t seed, int thumb) {
  cg_s = seed * 2654435761u ^ 0x9E3779B9u; if (!cg_s) cg_s = 1; for (int i = 0; i < 6; i++) cg_rnd();
  memset(p, 0, sizeof *p); p->thumb = thumb;
  for (int i = 0; i < 11; i++) p->r[i] = cg_val();
  p->r[11] = 4 * cg_pick(8) + (thumb ? 0 : cg_pick(2) * 2); p->r[12] = CG_BASE; p->r[13] = CG_BASE; p->r[14] = cg_rnd();
  if (thumb) { p->r[6] = CG_BASE; p->r[7] = 2 * cg_pick(16); p->r[11] = cg_rnd(); p->r[12] = cg_rnd(); }
  p->cpsr = 0x1F | 0xC0 | (cg_pick(16) << 28);
  p->dispcnt = (getenv("CG_MODE") ? (uint32_t)atoi(getenv("CG_MODE")) : cg_pick(6)) | 0x80; /* modo de vídeo sorteado; tela em branco forçado para não desenhar */
  if (thumb == 2) { for (int i = 0; i < 5; i++) p->r[i] = cg_wild(); for (int i = 5; i < 11; i++) p->r[i] = cg_val(); p->r[11] = 4 * cg_pick(8); }
  for (int i = 0; i < 0x800; i++) p->scratch[i] = (uint8_t)cg_rnd();
  int n = CG_NPROG;
  if (thumb == 2) {
    for (int i = 0; i < n; i++) cg_arm_mem(&p->words[i]);
    p->words[n] = 0xEAFFFFFE; p->nwords = n + 1;
    for (int i = n + 1; i < 40; i++) p->words[i] = cg_rnd();
  } else if (!thumb) {
    for (int i = 0; i < n; i++) cg_arm_inst(&p->words[i], i, n);
    p->words[n] = 0xEAFFFFFE; p->nwords = n + 1; /* b . */
    for (int i = n + 1; i < 40; i++) p->words[i] = cg_rnd();
  } else {
    uint16_t *h = (uint16_t *)p->words;
    for (int i = 0; i < n; i++) h[i] = cg_thumb_inst(i, n);
    h[n] = 0xE7FE; /* b . */
    for (int i = n + 1; i < 80; i++) h[i] = (uint16_t)cg_rnd();
    p->nwords = 40;
  }
}
#endif
