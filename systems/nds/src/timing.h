/* Temporização do barramento do DS (DS-27; cabeçalho incluído por cpu.c e sys.c, para os executores de teste não precisarem de outro arquivo), opção desligada por padrão (nds->bus_timing). Em ciclos do ARM9 (o barramento e o ARM7 andam a metade).
 * Os números vêm de medição por caixa-preta contra o melonDS (ROMs de tempo e o diferencial por instrução de docs/analise-referencias-2026-10-18/cpu/ds): nenhuma tabela foi copiada. */
#pragma once
#include "nds.h"

/* custo de um acesso, por região (ciclos do ARM9): n16/n32 = não sequencial, s16/s32 = sequencial */
typedef struct { uint8_t n16, s16, n32, s32; } Tm;

/* cacheabilidade pela unidade de proteção (a região de número maior vence): bit 0 = dados (com o D-cache ligado), bit 1 = código (com o I-cache ligado) */
static inline int pu_cacheable(Cpu *c, uint32_t a) {
  int f = 0;
  if (!(c->cp_ctrl & 1)) return ((c->cp_ctrl & 4) ? 1 : 0) | ((c->cp_ctrl & (1u << 12)) ? 2 : 0); /* sem a PU, tudo vale */
  for (int n = 7; n >= 0; n--) {
    uint32_t r = c->cp_region[n];
    if (!(r & 1)) continue;
    int sz = ((r >> 1) & 31) + 1; /* o tamanho é 2^sz bytes */
    uint64_t span = 1ull << sz;
    uint64_t base = (uint64_t)(r & 0xFFFFF000u) & ~(span - 1);
    if (a >= base && a < base + span) {
      if (c->cp_dcache & (1u << n)) f |= 1;
      if (c->cp_icache & (1u << n)) f |= 2;
      break;
    }
  }
  return ((f & 1) && (c->cp_ctrl & 4) ? 1 : 0) | ((f & 2) && (c->cp_ctrl & (1u << 12)) ? 2 : 0);
}

static inline Tm tm9_region(Cpu *c, uint32_t a, bool code) {
  uint32_t rs = c->itcm_rsize;
  if (a < rs) return (Tm){1, 1, 1, 1};
  if (!code && a - c->dtcm_base < c->dtcm_rsize) return (Tm){1, 1, 1, 1};
  if (pu_cacheable(c, a) & (code ? 2 : 1)) return (Tm){3, 1, 3, 1}; /* na memória com cache o custo é fixo: 3 no primeiro acesso, 1 nos seguintes */
  switch (a >> 24) {
  case 0x02: return (Tm){16, 2, 18, 4};      /* memória principal: barramento de 16 bits, 8 ciclos do barramento no primeiro acesso e 1 por meia palavra seguinte */
  case 0x03: return (Tm){8, 2, 8, 2};        /* WRAM compartilhada */
  case 0x04: return (Tm){8, 2, 8, 2};        /* E/S */
  case 0x05: case 0x06: return (Tm){8, 2, 10, 4}; /* paleta e VRAM: barramento de 16 bits */
  case 0x07: return (Tm){8, 2, 8, 2};        /* OAM */
  default: return (Tm){8, 2, 8, 2};         /* cartucho do GBA, BIOS e o resto: 8 ciclos (medido nos acessos aleatórios) */
  }
}

/* custo de buscar a palavra (ARM) ou meia palavra (Thumb) em `a`; com cache, a primeira palavra de uma linha de 32 bytes ou a primeira depois de um desvio custa 3 e as outras 1 */
static inline int fetch9(Cpu *c, uint32_t a, bool thumb, bool branch) {
  (void)thumb;
  if (!(a < c->itcm_rsize) && (pu_cacheable(c, a) & 2)) return (branch || !(a & 0x1F)) ? 3 : 1;
  return tm9_region(c, a, true).n32; /* sem cache, mesmo uma instrução Thumb custa a busca de uma palavra (medido) */
}

/* custo de um acesso a dados; `seq` = continua o anterior na mesma instrução */
static inline int data9(Cpu *c, uint32_t a, int sz, bool seq) {
  Tm t = tm9_region(c, a, false);
  if (sz == 4) return seq ? t.s32 : t.n32;
  return seq ? t.s16 : t.n16;
}

/* ciclos de execução além do primeiro (o do próprio ciclo de execução, que a busca esconde) */
static inline int extra9_arm(uint32_t op) {
  if ((op & 0x0F000010) == 0x0E000010) return (op & (1u << 20)) ? 3 : 2; /* MRC e MCR */
  if ((op & 0x0E000090) == 0x00000090) { /* multiplicações, swp e meia palavra */
    if ((op & 0x0FB000F0) == 0x01000090) return 0;                                      /* SWP */
    if ((op & 0x0FC000F0) == 0x00000090 || (op & 0x0F8000F0) == 0x00800090) return 1;  /* MUL/MLA, UMULL, SMULL... */
    return 0;
  }
  if ((op & 0x0C000000) == 0 && !(op & (1u << 25))) {
    if (((op >> 23) & 3) == 2 && !(op & (1u << 20))) return (op & 0x0FF00090) == 0x01400080; /* espaço do ARMv5: só SMLALxy gasta mais um ciclo (CLZ, saturadas, SMULxy... não) */
    if (op & 0x10) return 1;                                                            /* processamento de dados com deslocamento por registrador */
  }
  return 0;
}

/* Thumb: ciclos além do primeiro */
static inline int extra9_thumb(uint32_t op) {
  if ((op & 0xFC00) == 0x4000) { /* formato 4: deslocamentos por registrador (LSL, LSR, ASR, ROR) e MUL gastam mais um ciclo */
    int o = (op >> 6) & 15;
    return o == 2 || o == 3 || o == 4 || o == 7 || o == 13;
  }
  return 0;
}

/* ---- ARM7 (ARM7TDMI, 33 MHz): custos em ciclos do ARM7; o resultado de tm7_instr vai em ciclos do ARM9 (o dobro) ---- */
static inline Tm tm7_region(uint32_t a) {
  if ((a >> 24) == 2) return (Tm){8, 1, 9, 2};   /* memória principal: barramento de 16 bits */
  switch (a >> 24) {
  case 0x06: return (Tm){1, 1, 2, 2};            /* VRAM vista pelo ARM7: barramento de 16 bits */
  case 0x08: case 0x09: case 0x0A: return (Tm){10, 6, 16, 12}; /* cartucho do GBA, com as esperas de EXMEMCNT depois do boot */
  default: return (Tm){1, 1, 1, 1};              /* WRAM, E/S, BIOS */
  }
}
static inline int data7(uint32_t a, int sz, bool seq, bool wr) {
  Tm t = tm7_region(a);
  if ((a >> 24) == 0x0A && wr) return t.n16; /* SRAM de 8 bits: uma escrita de palavra grava um byte só */
  if (sz == 4) return seq ? t.s32 : t.n32;
  return seq ? t.s16 : t.n16;
}
static inline int fetch7(uint32_t a, bool thumb, bool seq) {
  Tm t = tm7_region(a);
  if (thumb) return seq ? t.s16 : t.n16;
  return seq ? t.s32 : t.n32;
}

/* desvios "de verdade" (B, BL, BX, BLX): custam só o reenchimento do pipeline; as outras instruções que escrevem o pc (MOV, LDR, LDM, POP...) custam o que custariam mais o reenchimento */
static inline bool branch_class(uint32_t op, bool thumb) {
  if (thumb) return (op & 0xF000) == 0xD000 || (op & 0xF800) == 0xE000 || (op & 0xF800) == 0xF800 || (op & 0xF800) == 0xE800 || (op & 0xFF07) == 0x4700;
  if ((op >> 28) == 15) return (op & 0xFE000000) == 0xFA000000;
  return (op & 0x0E000000) == 0x0A000000 || (op & 0x0FFFFFD0) == 0x012FFF10;
}

static inline int64_t refill7(uint32_t pc, bool nth) { return fetch7(pc, nth, false) + fetch7(pc + (nth ? 2 : 4), nth, true); }

static inline int64_t tm7_instr(Cpu *c, uint32_t pc, uint32_t op, bool thumb) {
  bool th = thumb;
  int icyc = c->cyc - 1;                  /* ciclos internos da própria instrução (deslocamento por registrador, multiplicação) */
  if (c->branched) icyc -= 2;             /* jump() soma 2 ao escrever o pc: aqui o reenchimento é contado à parte */
  if (!th && (op & 0x0F8000F0) == 0x00800090 && (op & (1u << 21))) icyc -= 1; /* UMLAL e SMLAL: o acumulador não custa o ciclo a mais que o ARM7TDMI cobra */
  int64_t t;
  uint32_t fa = pc + (th ? 4 : 8);
  if (!c->nacc) {
    if (c->skipped) icyc = 0;
    int cc = fetch7(fa, th, icyc == 0);   /* sequencial, a menos que haja ciclos internos antes da busca */
    t = icyc + cc;
    c->seq7 = true;
  } else { /* instrução com acessos a dados */
    int cc = fetch7(fa, th, false);        /* com acesso a dados a busca é não sequencial */
    int d = 0;
    bool load = !c->acc[0].wr;
    for (int i = 0; i < c->nacc; i++) {
      bool seq = i > 0 && c->acc[i].a == c->acc[i - 1].a + c->acc[i - 1].sz;
      d += data7(c->acc[i].a, c->acc[i].sz, seq, c->acc[i].wr);
    }
    bool dmain = (c->acc[0].a >> 24) == 2, cmain = (fa >> 24) == 2;
    if (dmain) {
      if (cmain) t = cc + d;
      else { int a = cc + d - 3, b = cc > d ? cc : d; t = a > b ? a : b; }
    } else if (cmain) {
      int dd = d + (load ? 1 : 0);
      int a = cc + dd - 3, b = cc > dd ? cc : dd; t = a > b ? a : b;
    } else t = cc + d + (load ? 1 : 0);
    c->seq7 = false;
  }
  if (c->branched) {
    int64_t refill = refill7(c->pc, c->cpsr & F_T);
    t = branch_class(op, th) ? refill : t + refill;
    c->seq7 = true;
  }
  return t * 2;
}

/* reenchimento do pipeline depois de um desvio para `pc` (nth: o destino é Thumb): a palavra do destino traz duas instruções em Thumb, e só um destino em meia palavra ímpar precisa da seguinte */
static inline int64_t refill9(Cpu *c, uint32_t pc, bool nth) {
  if (nth) { uint32_t w = pc & ~3u; return fetch9(c, w, true, true) + ((pc & 2) ? fetch9(c, w + 4, true, false) : 0); }
  return fetch9(c, pc, false, true) + fetch9(c, pc + 4, false, false);
}

static inline int64_t tm_instr(Cpu *c, uint32_t pc, uint32_t op, bool thumb) {
  if (!c->is9) return tm7_instr(c, pc, op, thumb);
  /* Thumb: a busca traz uma palavra com duas instruções; a segunda (pc & 2) já veio na busca anterior e não custa nada */
  int numC = thumb && (pc & 2) ? 0 : fetch9(c, pc + (thumb ? 4 : 8), thumb, false);
  int numD = 0;
  for (int i = 0; i < c->nacc; i++) {
    bool seq = i > 0 && c->acc[i].a == c->acc[i - 1].a + c->acc[i - 1].sz;
    numD += data9(c, c->acc[i].a, c->acc[i].sz, seq);
  }
  int64_t t;
  if (!c->nacc) t = numC;
  else { int a = numC + numD - 6, b = numC > numD ? numC : numD; t = a > b ? a : b; }
  if (!thumb && !c->skipped) t += extra9_arm(op);
  if (thumb) t += extra9_thumb(op);
  if (c->branched) {
    int64_t refill = refill9(c, c->pc, c->cpsr & F_T);
    t = branch_class(op, thumb) ? refill : t + refill;
  }
  return t;
}

/* entrada na interrupção: a busca do vetor e da palavra seguinte */
static inline int64_t tm_irq(Cpu *c) {
  bool th = c->cpsr & F_T;
  return c->is9 ? fetch9(c, c->pc, th, true) + fetch9(c, c->pc + 4, th, false) : 6;
}
/* instrução que se repete (SWI esperando por uma interrupção) */
static inline int64_t tm_retry(Cpu *c) { return c->is9 ? 4 : 6; }

/* ---- chamadas do BIOS (SWI) ----
 * O melonDS executa um BIOS livre em ARM de verdade (busca de 8 ciclos no ARM9); o nosso faz as chamadas em C. Cada chamada cobra o que o melonDS gasta (medido: ciclos do próprio processador,
 * a chamada feita da TCM do ARM9 / da WRAM do ARM7 e os dados nelas), mais o que a região de cada acesso muda (uma LDR/STR com a busca no BIOS) e o reenchimento do retorno. */
static inline void bios_add(Cpu *c, int64_t v9, int64_t v7) { c->bios_cyc += c->is9 ? v9 : v7 * 2; }

/* o acesso a `a` dentro do corpo da chamada: no ARM9, combine(8, D) - 8 = max(D - 6, 0) (a busca do BIOS esconde parte do acesso); no ARM7, a LDR/STR com a busca na BIOS (1 ciclo) contra a mesma na WRAM */
static inline void bios_acc(Cpu *c, uint32_t a, int sz, bool wr) {
  if (c->is9) { int d = data9(c, a, sz, false); if (d > 6) c->bios_cyc += d - 6; return; }
  int d = data7(a, sz, false, wr);
  int t = (a >> 24) == 2 ? d : 1 + d + (wr ? 0 : 1);
  c->bios_cyc += (int64_t)(t - (wr ? 2 : 3)) * 2;
}

/* custo da instrução que chamou o BIOS: o corpo (bios_cyc) e a diferença do reenchimento no retorno, que nas medidas era de duas palavras ARM na TCM / WRAM (2 ciclos) */
static inline int64_t bios_total(Cpu *c) {
  bool nth = c->cpsr & F_T;
  bios_acc(c, c->pc - 2, 1, false); /* o tratador lê o número da chamada no byte da própria instrução (LDRB [lr, #-2]), na região de onde ela foi chamada */
  return c->bios_cyc + (c->is9 ? refill9(c, c->pc, nth) - 2 : (refill7(c->pc, nth) - 2) * 2);
}

/* ---- DMA: duração de uma transferência (medida contra o melonDS com a CPU parada na espera: ROMs de tempo em docs/analise-referencias-2026-10-18/cpu/ds) ----
 * Para n unidades com endereços crescentes: D(n) = c + s*n em ticks do barramento (2 ciclos do ARM9), e D(1) próprio. As tabelas dão {s, c, D(1)} por classe da origem e do destino:
 * 0 principal, 1 WRAM, 2 E/S, 3 VRAM, 4 OAM, 5 cartucho, 6 paleta. O custo de cada unidade é o da leitura mais o da escrita (1 tick por meia palavra sequencial, mais 1 se os dois
 * lados são a mesma memória); a memória principal, quando intercalada (principal para principal) ou percorrida sem endereços crescentes, paga o acesso não sequencial. */
static const int8_t DMA_TAB16[7][7][3] = {
  {{16,0,16},{2,6,7},{2,6,7},{2,6,7},{2,6,7},{0,0,0},{2,6,7}},
  {{2,6,8},{3,0,3},{2,0,2},{2,0,2},{2,0,2},{0,0,0},{2,0,2}},
  {{2,6,8},{2,0,2},{3,0,3},{2,0,2},{2,0,2},{0,0,0},{2,0,2}},
  {{2,6,8},{2,0,2},{2,0,2},{3,0,3},{2,0,2},{0,0,0},{2,0,2}},
  {{2,6,8},{2,0,2},{2,0,2},{2,0,2},{3,0,3},{0,0,0},{2,0,2}},
  {{2,6,8},{2,0,2},{2,0,2},{2,0,2},{2,0,2},{0,0,0},{2,0,2}},
  {{2,6,8},{2,0,2},{2,0,2},{2,0,2},{2,0,2},{0,0,0},{3,0,3}},
};
static const int8_t DMA_TAB32[7][7][3] = {
  {{18,0,18},{2,8,9},{2,8,9},{3,7,9},{2,8,9},{0,0,0},{3,7,9}},
  {{3,6,9},{3,0,3},{2,0,2},{3,0,3},{2,0,2},{0,0,0},{3,0,3}},
  {{3,6,9},{2,0,2},{3,0,3},{3,0,3},{2,0,2},{0,0,0},{3,0,3}},
  {{4,5,9},{3,0,3},{3,0,3},{5,0,5},{3,0,3},{0,0,0},{4,0,4}},
  {{3,6,9},{2,0,2},{2,0,2},{3,0,3},{3,0,3},{0,0,0},{3,0,3}},
  {{3,6,9},{2,0,2},{2,0,2},{3,0,3},{2,0,2},{0,0,0},{3,0,3}},
  {{4,5,9},{3,0,3},{3,0,3},{4,0,4},{3,0,3},{0,0,0},{5,0,5}},
};

static inline int dma_cls(uint32_t a) {
  switch (a >> 24) {
  case 0x02: return 0;
  case 0x03: return 1;
  case 0x04: return 2;
  case 0x06: return 3;
  case 0x07: return 4;
  case 0x08: case 0x09: case 0x0A: return 5;
  case 0x05: return 6;
  default: return 1;
  }
}

/* ciclos do ARM9 gastos por uma rodada de `units` unidades; sc e dc são os modos de passo de DMAxCNT (0 e 3: crescente, 1: decrescente, 2: fixo) */
static inline int64_t tm_dma(uint32_t src, uint32_t dst, int size, int sc, int dc, uint32_t units) {
  int cs = dma_cls(src), cd = dma_cls(dst), z = size == 4;
  const int8_t *e = (z ? DMA_TAB32 : DMA_TAB16)[cs][cd];
  int s = e[0], c = e[1];
  int64_t t;
  bool sinc = sc == 0 || sc == 3, dinc = dc == 0 || dc == 3, nonseq = false;
  if (cs == 0 && cd != 0 && !sinc) { s += z ? 8 : 7; c = sc == 1 ? -1 : 0; nonseq = true; } /* a leitura da memória principal deixa de ser sequencial */
  if (cd == 0 && cs != 0 && !dinc) { s += 6; c = 0; nonseq = true; }          /* e a escrita também */
  if (units == 1 && !nonseq) t = e[2];
  else t = c + (int64_t)s * units;
  if (cs == 0 && cd != 0 && sinc && t > 244) t += t / 244 * 8; /* paradas periódicas da leitura da memória principal em rajada (aproximação: 8 ticks a cada ~244) */
  return t * 2;
}
