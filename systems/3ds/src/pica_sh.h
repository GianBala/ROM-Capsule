/* O interpretador de shaders (pica_sh.c), usado por pica.c. */
#ifndef PICA_SH_H
#define PICA_SH_H
#include "pica.h"

typedef struct { float v[4]; } V4;

enum { /* as operações depois da decodificação; as de fluxo ficam no fim */
  O_NOP, O_ADD, O_DP3, O_DP4, O_DPH, O_DST, O_EX2, O_LG2, O_LITP, O_MUL, O_SGE, O_SLT, O_FLR, O_MAX, O_MIN, O_RCP, O_RSQ, O_MOVA, O_MOV, O_MAD, O_CMP,
  O_BREAK, O_END, O_BREAKC, O_CALL, O_IFU, O_IFC, O_LOOP, O_JMPC, O_JMPU, O_EMIT, O_SETEMIT
};

enum { SH_DONE = 0, SH_END = 1, SH_BREAK = 2 };
/* instruções que uma execução do shader pode gastar (somando laços, ifs e chamadas aninhados): um programa corrompido não trava o emulador. Os shaders dos jogos gastam centenas por vértice. */
enum { SH_MAX_STEPS = 100000, SH_MAX_DEPTH = 32 }; /* a profundidade conta CALL, IF e LOOP aninhados (os do hardware são poucos); sem limite, um IF com destino para trás recursa até estourar a pilha */

typedef struct ShState {
  const ShProg *p;                /* o programa */
  const ShUni *c;                 /* os uniformes e o ponto de entrada (os dela, ou a cópia de um desenho que espera a vez) */
  V4 in[16], out[16], tmp[16];
  int a0[2], al;
  bool cx, cy;
  uint32_t steps;                 /* instruções já executadas nesta execução */
  void (*emit)(struct ShState *s); /* só no shader de geometria: o que fazer no EMIT e no SETEMIT */
  void (*set_emit)(struct ShState *s, uint32_t ins);
  void *ctx;
} ShState;

void sh_prepare(ShUnit *u); /* acha em u->prog o programa que está na unidade, e o decodifica se ele é novo; antes de sh_run, fora das threads */
/* Um desenho que espera a vez usa o programa de quando chegou. Nenhum programa pedido desde o último sh_release perde o lugar enquanto sh_full for falso. */
bool sh_full(void);
void sh_release(void);
void sh_run(ShState *s);    /* roda do ponto de entrada até o END */
#endif
