/* Registro de acessos a registradores (E/S) do DS, só para a validação contra a referência (docs/validacao-de-jogo/README.md, estratégias E1 e E2).
 * NÃO faz parte do produto: sem -DPOKE_IOTRACE os ganchos viram nada e o executável é o mesmo de antes. Com a opção, a variável POKE_IOTRACE escolhe o modo:
 *   audit|ARQ.tsv                   conta, por registrador, os valores lidos e escritos (E1: acha o que a referência faz variar e o nosso motor mantém constante);
 *   trace|ARQ.txt|F0|F1[|A-B,...]   uma linha por acesso entre os VBlanks F0 e F1, só nas faixas de endereço dadas (E2: compara o fluxo de operações).
 * O formato é o mesmo do gancho que se coloca num NDS.cpp do melonDS (docs/validacao-de-jogo/ds/iotrace_melon.py), para os dois lados poderem ser comparados. */
#ifndef IOTRACE_H
#define IOTRACE_H

#include <stdint.h>

#ifdef POKE_IOTRACE
extern int g_iot_on;
void iotrace_init(void);
void iotrace_frame(void);
void iotrace_io(int cpu, int wr, uint32_t addr, int size, uint32_t val, uint32_t pc);
void iotrace_gx(int cmd, uint32_t param, int64_t pop_arm9);
#define IOTRACE_INIT() iotrace_init()
#define IOTRACE_FRAME() iotrace_frame()
#define IOTRACE(cpu, wr, a, sz, v, pc) do { if (g_iot_on) iotrace_io((cpu), (wr), (a), (sz), (v), (pc)); } while (0)
#define IOTRACE_GX(cmd, param, pop) do { if (g_iot_on) iotrace_gx((cmd), (param), (pop)); } while (0)
#else
#define IOTRACE_INIT() ((void)0)
#define IOTRACE_FRAME() ((void)0)
#define IOTRACE(cpu, wr, a, sz, v, pc) ((void)0)
#define IOTRACE_GX(cmd, param, pop) ((void)0)
#endif

#endif
