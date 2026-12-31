/* Testes do motor do Nintendo DS sem janela e sem ROM de jogo: processadores ARM7/ARM9 (programas montados à mão em
 * engine_progs.h), memória, interrupções, temporizadores, DMA, IPC, matemática, SPI (save, firmware, toque, relógio), cartucho,
 * BIOS simulado, vídeo 2D, 3D e som. Cada seção usa uma máquina nova (reset()). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "testcompat.h"
#include "tone.h"

#include "../src/hires.h"
#include "../src/hires_rast.h"
#include "../src/nds.h"
#include "../src/wifi_ar.h"
#include "engine_progs.h"

static int fails;
#define CHECKQ(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } } while (0) /* sem linha de "ok": para o que se confere muitas vezes */
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)

static NDS G;
#define A9 (&G.c9)
#define A7 (&G.c7)

/* Deixa o rádio programado para o canal c (1 a 14) como a WM faz: lê do firmware os índices do rádio por canal e as 14 dados de cada um (ficha 3.h) e grava no estado do chip, como o comando 5 de
 * W_RF_DATA2 gravaria. Os testes do chip supõem o canal 1, como antes da dedução do canal. */
static void prog_canal(NDS *n, int c) {
  unsigned ini = n->fw[0x42], nrf = n->fw[0x43], nbb = n->fw[0xCE + ini];
  unsigned rf0 = 0xCE + ini + 1 + nbb * 15;
  for (unsigned k = 0; k < nrf; k++) {
    unsigned idx = n->fw[rf0 + 15 * k] & 0x3F, dado = n->fw[rf0 + 15 * k + 1 + (c - 1)];
    n->wifi.rf[idx] = 0x00050000u | idx << 8 | dado;
  }
}

static void reset(void) {
  if (G.g3.vram[0]) g3_free(&G);
  memset(&G, 0, sizeof G);
  g3_init(&G);
  cpu_reset(A9, &G, true);
  cpu_reset(A7, &G, false);
  A9->cpsr = A7->cpsr = MODE_SYS; /* interrupções ligadas no processador */
  A9->cp_ctrl = 0x00057078 | (1u << 13); /* TCM ligadas, como o BIOS deixa; as regiões são configuradas por cada teste */
  cpu9_cp15_changed(A9);
  bios_init(&G);
  for (int i = 0; i < EV_COUNT; i++) G.ev[i] = INT64_MAX;
  G.ev[EV_LINE] = LINE_CYCLES;
  G.ev[EV_HBLANK] = HBLANK_AT;
  spu_reset(&G);
  wifi_reset(&G);
  fw_init(&G);
  prog_canal(&G, 1);
  G.wramcnt = 3;
  G.exmem = 0xE880;
  G.powcnt1 = 0x820F;
  G.powcnt2 = 1; /* alto-falantes ligados, como o BIOS deixa */
  G.sav_path[0] = 0;
  irq_update(&G);
}

static void put_arm(Cpu *c, uint32_t addr, const uint32_t *w, int n) {
  for (int i = 0; i < n; i++) { if (c->is9) bus9_wr32(&G, addr + 4 * i, w[i]); else bus7_wr32(&G, addr + 4 * i, w[i]); }
}
static void put_thumb(Cpu *c, uint32_t addr, const uint16_t *w, int n) {
  for (int i = 0; i < n; i++) { if (c->is9) bus9_wr16(&G, addr + 2 * i, w[i]); else bus7_wr16(&G, addr + 2 * i, w[i]); }
}
#define LOAD_ARM(c, addr, prog) put_arm(c, addr, prog, (int)(sizeof prog / 4))
#define LOAD_THUMB(c, addr, prog) put_thumb(c, addr, prog, (int)(sizeof prog / 2))
static void start(Cpu *c, uint32_t pc, bool thumb) {
  c->pc = pc;
  c->cpsr = (c->cpsr & ~F_T) | (thumb ? F_T : 0);
  c->halted = false;
}
static void run(Cpu *c, int64_t cycles) { c->time = 0; cpu_run(c, cycles); }
static void step(Cpu *c, int n) { for (int i = 0; i < n; i++) cpu_run(c, c->time + 1); }
static uint32_t rd9(uint32_t a) { return bus9_rd32(&G, a); }
static uint32_t rd7(uint32_t a) { return bus7_rd32(&G, a); }

/* roda o mesmo programa ARM num dos processadores e devolve o processador */
static Cpu *exec_arm(bool is9, uint32_t addr, const uint32_t *prog, int words, int64_t cycles) {
  Cpu *c = is9 ? A9 : A7;
  put_arm(c, addr, prog, words);
  start(c, addr, false);
  run(c, cycles);
  return c;
}
#define EXEC(is9, addr, prog, cycles) exec_arm(is9, addr, prog, (int)(sizeof prog / 4), cycles)

static void cpu_tests(void) {
  puts("== ARMv5: CLZ, saturação, multiplicações de 16 bits");
  reset();
  A9->r[1] = 0x00010000; A9->r[3] = 0; A9->r[5] = 0xFFFFFFFF;
  EXEC(true, 0x02000000, P_clz, 100);
  CHECK(A9->r[0] == 15 && A9->r[2] == 32 && A9->r[4] == 0, "CLZ: 15 para 0x00010000, 32 para zero, 0 para 0xFFFFFFFF");
  reset();
  A7->r[1] = 0x00010000;
  EXEC(false, 0x02000000, P_clz, 100);
  CHECK(A7->undefined_count >= 1 && A7->last_undef_pc == 0x02000000, "o ARM7 (ARMv4) não tem CLZ: instrução indefinida");

  reset();
  A9->r[1] = 0x7FFFFFFF; A9->r[2] = 1; A9->r[4] = 0x80000000; A9->r[5] = 1; A9->r[10] = 5; A9->r[11] = 0x60000000;
  EXEC(true, 0x02000000, P_qarith, 200);
  CHECK(A9->r[0] == 0x7FFFFFFF && (A9->r[9] & F_Q), "QADD satura em +MAX e liga o flag Q");
  CHECK(A9->r[3] == 0x80000000, "QSUB satura em -MAX");
  CHECK(A9->r[6] == 0x7FFFFFFF && (A9->r[12] & F_Q), "QDADD: o dobro satura e a soma também");
  reset();
  A9->r[1] = 10; A9->r[2] = 3; A9->r[4] = 10; A9->r[5] = 3; A9->r[10] = 1; A9->r[11] = 2;
  EXEC(true, 0x02000000, P_qarith, 200);
  CHECK(A9->r[0] == 13 && A9->r[3] == 7 && A9->r[6] == 5 && !(A9->r[12] & F_Q), "sem estouro: valores exatos e Q desligado");

  reset();
  A9->r[1] = 0xFFFE0003; A9->r[2] = 0x00050004; A9->r[7] = 0x00010000; A9->r[8] = 0x00004000; A9->r[10] = 5;
  EXEC(true, 0x02000000, P_smul, 200);
  CHECK(A9->r[0] == 12 && A9->r[3] == 15 && A9->r[4] == (uint32_t)-8 && A9->r[5] == (uint32_t)-10, "SMULBB/BT/TB/TT escolhem as metades certas, com sinal");
  CHECK(A9->r[6] == 16384 && A9->r[9] == 16389, "SMULWB e SMLAWB: 32x16 bits, desloca 16");
  reset();
  A9->r[1] = 0x7FFF; A9->r[2] = 0x7FFF; A9->r[3] = 0x7FFFFFFF; A9->r[7] = 3; A9->r[8] = 0xFFFE; A9->r[5] = 10; A9->r[6] = 0;
  EXEC(true, 0x02000000, P_smla_q, 200);
  CHECK(A9->r[0] == 0xBFFF0000 && (A9->r[4] & F_Q), "SMLABB: estouro da soma liga o Q e o resultado dá a volta");
  CHECK(A9->r[5] == 4 && A9->r[6] == 0, "SMLALBB acumula em 64 bits (10 + 3*-2 = 4)");
  reset();
  A9->r[1] = 0x7FFF; A9->r[2] = 0x7FFF; A9->r[3] = 0x7FFFFFFF; A9->r[7] = 1; A9->r[8] = 1; A9->r[5] = 0xFFFFFFFF; A9->r[6] = 0x7FFFFFFF;
  EXEC(true, 0x02000000, P_smla_q, 200);
  CHECK(A9->r[5] == 0 && A9->r[6] == 0x80000000, "SMLALBB com o acumulador no limite de 64 bits dá a volta, sem comportamento indefinido");

  puts("== ARMv5: LDRD/STRD, BLX, interworking");
  reset();
  EXEC(true, 0x02000000, P_ldrd, 200);
  CHECK(A9->r[6] == 0x11 && A9->r[7] == 0x22 && rd9(0x02000800) == 0x11 && rd9(0x02000804) == 0x22, "STRD e LDRD movem dois registradores consecutivos");

  reset();
  LOAD_THUMB(A9, 0x02000100, P_blx_reg_thumb);
  EXEC(true, 0x02000000, P_blx_reg, 400);
  CHECK(A9->r[0] == 7 && A9->r[1] == 5 && !(A9->cpsr & F_T), "BLX registrador chama Thumb, o BX LR volta ao ARM");
  reset();
  LOAD_THUMB(A9, 0x02000100, P_blx_reg_thumb);
  EXEC(true, 0x02000000, P_blx_imm, 400);
  CHECK(A9->r[0] == 7 && A9->r[1] == 9 && !(A9->cpsr & F_T), "BLX imediato (ARM -> Thumb) e retorno");
  reset();
  put_arm(A9, 0x02000100, P_blx_thumb_to_arm_target, (int)(sizeof P_blx_thumb_to_arm_target / 4));
  put_thumb(A9, 0x02000000, P_blx_thumb_to_arm, (int)(sizeof P_blx_thumb_to_arm / 2));
  start(A9, 0x02000000, true);
  run(A9, 400);
  CHECK(A9->r[0] == 42 && A9->r[2] == 3 && (A9->cpsr & F_T), "BLX imediato (Thumb -> ARM), e o BX LR devolve para o Thumb");
  reset();
  put_thumb(A7, 0x02000000, P_blx_thumb_to_arm, (int)(sizeof P_blx_thumb_to_arm / 2));
  start(A7, 0x02000000, true);
  run(A7, 100);
  CHECK(A7->undefined_count >= 1, "o ARM7 não tem o BLX imediato do Thumb");

  reset();
  bus9_wr32(&G, 0x02000800, 0x02000101);
  put_arm(A9, 0x02000000, P_ldr_pc, (int)(sizeof P_ldr_pc / 4));
  start(A9, 0x02000000, false);
  step(A9, 2);
  CHECK((A9->cpsr & F_T) && A9->pc == 0x02000100, "ARM9: LDR pc com bit 0 ligado troca para Thumb");
  reset();
  bus7_wr32(&G, 0x02000800, 0x02000101);
  put_arm(A7, 0x02000000, P_ldr_pc, (int)(sizeof P_ldr_pc / 4));
  start(A7, 0x02000000, false);
  step(A7, 2);
  CHECK(!(A7->cpsr & F_T) && A7->pc == 0x02000100, "ARM7: LDR pc não troca de estado");
  reset();
  bus9_wr32(&G, 0x02000800, 0x02000200);
  put_thumb(A9, 0x02000000, P_thumb_pop_pc, (int)(sizeof P_thumb_pop_pc / 2));
  start(A9, 0x02000000, true);
  step(A9, 3);
  CHECK(!(A9->cpsr & F_T) && A9->pc == 0x02000200, "ARM9: POP {pc} com bit 0 desligado vai para o ARM");
  reset();
  bus7_wr32(&G, 0x02000800, 0x02000200);
  put_thumb(A7, 0x02000000, P_thumb_pop_pc, (int)(sizeof P_thumb_pop_pc / 2));
  start(A7, 0x02000000, true);
  step(A7, 3);
  CHECK((A7->cpsr & F_T) && A7->pc == 0x02000200, "ARM7: POP {pc} continua em Thumb");

  puts("== LDM/STM com a base na lista, LDRH desalinhado");
  reset(); bus7_wr32(&G, 0x02000800, 0xAAAA0001); bus7_wr32(&G, 0x02000804, 0xBBBB0002);
  EXEC(false, 0x02000000, P_ldm_wb, 100);
  CHECK(A7->r[0] == 0xAAAA0001 && A7->r[1] == 0xBBBB0002, "ARM7: LDM com a base na lista e writeback: vale o valor carregado");
  reset(); bus9_wr32(&G, 0x02000800, 0xAAAA0001); bus9_wr32(&G, 0x02000804, 0xBBBB0002);
  EXEC(true, 0x02000000, P_ldm_wb, 100);
  CHECK(A9->r[0] == 0x02000808 && A9->r[1] == 0xBBBB0002, "ARM9: a base não é a última da lista, então o writeback vale");
  reset();
  EXEC(false, 0x02000000, P_stm_wb, 100);
  CHECK(rd7(0x02000800) == 0x55 && rd7(0x02000804) == 0x02000808 && A7->r[2] == 0x02000808, "ARM7: STM guarda a base nova quando ela não é a primeira da lista");
  reset();
  EXEC(true, 0x02000000, P_stm_wb, 100);
  CHECK(rd9(0x02000800) == 0x55 && rd9(0x02000804) == 0x02000800 && A9->r[2] == 0x02000808, "ARM9: STM sempre guarda a base antiga");
  reset(); bus7_wr16(&G, 0x02000800, 0xAABB);
  EXEC(false, 0x02000000, P_ldrh_odd, 100);
  CHECK(A7->r[0] == 0xBB0000AA && A7->r[1] == 0xFFFFFFAA, "ARM7: LDRH desalinhado gira o byte; LDRSH vira LDRSB");
  reset(); bus9_wr16(&G, 0x02000800, 0xAABB);
  EXEC(true, 0x02000000, P_ldrh_odd, 100);
  CHECK(A9->r[0] == 0xAABB && A9->r[1] == 0xFFFFAABB, "ARM9: LDRH/LDRSH desalinhados ignoram o bit 0");

  puts("== laço simples e custo de tempo");
  reset();
  EXEC(true, 0x02000000, P_add_loop, 2000);
  CHECK(A9->r[0] == 55 && A9->r[1] == 0, "laço com SUBS/BNE soma 10+9+...+1 = 55");
  CHECK(A9->time >= 2000, "o processador consome o tempo que lhe dão");
  reset();
  Cpu *x = EXEC(false, 0x02000000, P_add_loop, 2000);
  CHECK(x->r[0] == 55, "o ARM7 executa o mesmo laço");
  reset();
  A9->cyc = 0;
  put_arm(A9, 0x02000000, P_add_loop, (int)(sizeof P_add_loop / 4));
  start(A9, 0x02000000, false);
  run(A9, 10000);
  int64_t t9 = A9->time;
  reset();
  put_arm(A7, 0x02000000, P_add_loop, (int)(sizeof P_add_loop / 4));
  start(A7, 0x02000000, false);
  uint32_t r0_7 = 0;
  A7->time = 0; cpu_run(A7, 10000); r0_7 = A7->r[0];
  CHECK(t9 >= 10000 && A7->time >= 10000 && r0_7 == 55, "os dois processadores rodam o mesmo laço por 10000 ciclos");

  puts("== coprocessador 15: TCM, identificação e espera por interrupção");
  reset();
  EXEC(true, 0x02000000, P_cp15_tcm, 200);
  CHECK(A9->dtcm_base == 0x00800000 && A9->dtcm_size == 0x4000 && A9->itcm_size == 0x02000000, "MCR configura a DTCM (16 KB em 0x00800000) e a ITCM (região de 32 MB)");
  CHECK(A9->r[1] == 0x0080000A && A9->r[2] == 0x41059461, "MRC devolve a região da DTCM e o ID do ARM946E-S");
  bus9_wr32(&G, 0x00800004, 0x12345678);
  bus9_wr32(&G, 0x00000100, 0xCAFEF00D);
  CHECK(rd9(0x00800004) == 0x12345678 && rd9(0x02000004) != 0x12345678 && G.dtcm[4] == 0x78, "a DTCM responde no endereço configurado e não toca na memória principal");
  CHECK(rd9(0x00000100) == 0xCAFEF00D && rd9(0x01FF8100) == 0xCAFEF00D && G.itcm[0x100] == 0x0D, "a ITCM espelha a cada 32 KB dentro da região");
  CHECK(rd7(0x00800004) == 0, "o ARM7 não enxerga a TCM do ARM9");

  reset();
  EXEC(true, 0x02000000, P_wfi, 200);
  CHECK(A9->halted && A9->r[1] == 0, "MCR c7,c0,4 (esperar interrupção) para o ARM9");
  G.ie[0] = 1 << IRQ_VBLANK;
  nds_raise_irq(&G, 0, IRQ_VBLANK);
  CHECK(!A9->halted, "uma interrupção habilitada acorda o processador mesmo com IME desligado");
  run(A9, 200);
  CHECK(A9->r[1] == 1, "e a execução continua depois da instrução de espera");

  puts("== interrupções: vetor do BIOS, ponteiro do jogo, retorno");
  reset();
  A9->cp_dtcm = 0x027E000A; cpu9_cp15_changed(A9);
  bus9_wr32(&G, 0x027E3FFC, 0x02000400);
  A9->bank_sp[2] = 0x023F0000;
  LOAD_ARM(A9, 0x02000400, P_irq_handler);
  bus9_wr32(&G, 0x02000F00, 0);
  G.ie[0] = 1 << IRQ_VBLANK; G.ime[0] = 1;
  put_arm(A9, 0x02000000, P_idle, (int)(sizeof P_idle / 4));
  start(A9, 0x02000000, false);
  run(A9, 50);
  nds_raise_irq(&G, 0, IRQ_VBLANK);
  CHECK(A9->irq_line, "IME ligado e IE&IF não nulo = linha de interrupção do ARM9");
  run(A9, 400);
  CHECK(rd9(0x02000F00) == 1 && !(G.iflag[0] & 1), "ARM9: o BIOS chamou o tratador (ponteiro na DTCM+0x3FFC) uma vez e o IF foi limpo");
  CHECK((A9->cpsr & 0x1F) == MODE_SYS && !(A9->cpsr & F_I), "e voltou ao modo sistema com interrupções ligadas");
  reset();
  A9->cp_dtcm = 0x027E000A; cpu9_cp15_changed(A9);
  bus9_wr32(&G, 0x027E3FFC, 0x02000400); A9->bank_sp[2] = 0x023F0000;
  LOAD_ARM(A9, 0x02000400, P_irq_handler);
  G.ie[0] = 1; G.ime[0] = 1; A9->cpsr |= F_I;
  put_arm(A9, 0x02000000, P_idle, (int)(sizeof P_idle / 4)); start(A9, 0x02000000, false);
  nds_raise_irq(&G, 0, IRQ_VBLANK);
  run(A9, 400);
  CHECK(rd9(0x02000F00) == 0 && (G.iflag[0] & 1), "com o bit I do CPSR ligado a interrupção fica pendente");
  A9->cpsr &= ~F_I;
  run(A9, 400);
  CHECK(rd9(0x02000F00) == 1, "e é atendida assim que o I desliga");
  reset();
  bus7_wr32(&G, 0x0380FFFC, 0x02000400);
  A7->bank_sp[2] = 0x023F0000;
  LOAD_ARM(A7, 0x02000400, P_irq_handler);
  G.ie[1] = 1 << IRQ_VBLANK; G.ime[1] = 1;
  put_arm(A7, 0x02000000, P_idle, (int)(sizeof P_idle / 4));
  start(A7, 0x02000000, false);
  run(A7, 50);
  nds_raise_irq(&G, 1, IRQ_VBLANK);
  run(A7, 400);
  CHECK(rd7(0x02000F00) == 1 && !(G.iflag[1] & 1), "ARM7: o BIOS chama o tratador guardado em 0x0380FFFC");

  puts("== BIOS simulado: IntrWait espera o aviso e repete a instrução");
  reset();
  A9->cp_dtcm = 0x027E000A; cpu9_cp15_changed(A9);
  bus9_wr32(&G, 0x027E3FFC, 0x02000400); A9->bank_sp[2] = 0x023F0000;
  LOAD_ARM(A9, 0x02000400, P_irq_handler);
  bus9_wr32(&G, 0x027E3FF8, 0);
  EXEC(true, 0x02000000, P_swi_intrwait, 300);
  CHECK(A9->halted && A9->r[5] != 99 && G.ime[0] == 1, "IntrWait: liga o IME, para a CPU e fica esperando");
  bus9_wr32(&G, 0x027E3FF8, 1);
  G.ie[0] = 1;
  nds_raise_irq(&G, 0, IRQ_VBLANK);
  run(A9, 600);
  CHECK(A9->r[5] == 99 && rd9(0x027E3FF8) == 0, "com o bit no aviso do BIOS a espera termina e o bit é consumido");
  reset();
  bus7_wr32(&G, 0x0380FFFC, 0x02000400); A7->bank_sp[2] = 0x023F0000;
  LOAD_ARM(A7, 0x02000400, P_irq_handler);
  EXEC(false, 0x02000000, P_swi_intrwait, 300);
  CHECK(A7->halted && A7->r[5] != 99, "ARM7: IntrWait espera");
  bus7_wr32(&G, 0x0380FFF8, 1); G.ie[1] = 1;
  nds_raise_irq(&G, 1, IRQ_VBLANK);
  run(A7, 600);
  CHECK(A7->r[5] == 99 && rd7(0x0380FFF8) == 0, "ARM7: o aviso fica em 0x0380FFF8");
}


/* ---------------- registradores e periféricos ---------------- */

#define W9(a, v) bus9_wr32(&G, a, v)
#define W9H(a, v) bus9_wr16(&G, a, v)
#define W9B(a, v) bus9_wr8(&G, a, v)
#define W7(a, v) bus7_wr32(&G, a, v)
#define W7H(a, v) bus7_wr16(&G, a, v)
#define W7B(a, v) bus7_wr8(&G, a, v)

static void memory_tests(void) {
  puts("== mapa de memória");
  reset();
  W9(0x02000010, 0xDEADBEEF);
  CHECK(rd9(0x02400010) == 0xDEADBEEF && rd9(0x02C00010) == 0xDEADBEEF && rd7(0x02800010) == 0xDEADBEEF, "memória principal: 4 MB espelhados, visíveis pelos dois processadores");
  W9H(0x02000020, 0x1234); W9B(0x02000022, 0x56); W9B(0x02000023, 0x78);
  CHECK(rd9(0x02000020) == 0x78561234, "escritas de 16 e 8 bits compõem a palavra (pequena-endian)");

  G.wramcnt = 0;
  W9(0x03000004, 0x11111111);
  CHECK(rd9(0x03000004) == 0x11111111 && rd9(0x03008004) == 0x11111111, "WRAM compartilhada, modo 0: 32 KB do ARM9, espelhados");
  CHECK(rd7(0x03000004) != 0x11111111, "no modo 0 o ARM7 enxerga só a sua WRAM privada");
  W7(0x03800010, 0x22222222);
  CHECK(rd7(0x03000010) == 0x22222222 && rd7(0x03810010) == 0x22222222, "WRAM do ARM7 (64 KB): espelha em 0x03800000 e, no modo 0, também em 0x03000000");
  G.wramcnt = 1;
  W9(0x03000000, 0xAAAA5555);
  G.wramcnt = 2;
  CHECK(rd7(0x03000000) == 0xAAAA5555, "modo 1 dá ao ARM9 a segunda metade; no modo 2 o ARM7 enxerga essa metade em 0x03000000");
  G.wramcnt = 3;
  CHECK(rd9(0x03000000) == 0, "modo 3: o ARM9 não enxerga a WRAM compartilhada (lê zero)");
  W7(0x03007FFC, 0x77777777);
  CHECK(rd7(0x03007FFC) == 0x77777777 && rd7(0x03707FFC) == 0x77777777, "modo 3: o ARM7 usa os 32 KB inteiros, espelhados até 0x037FFFFF");
  W9(0x03000000, 0x99999999);
  CHECK(rd7(0x03000000) == 0, "escrita do ARM9 sem WRAM é ignorada");

  W9H(0x05000002, 0x001F);
  CHECK(bus9_rd16(&G, 0x05000002) == 0x001F && bus9_rd16(&G, 0x05000802) == 0x001F, "paleta: 2 KB espelhados");
  W9B(0x05000004, 0xFF);
  CHECK(bus9_rd16(&G, 0x05000004) == 0, "escrita de 8 bits na paleta é ignorada");
  W9H(0x07000004, 0x1234);
  CHECK(bus9_rd16(&G, 0x07000004) == 0x1234 && bus9_rd16(&G, 0x07000804) == 0x1234, "OAM: 2 KB espelhados");
  CHECK(rd9(0x08000000) == 0xFFFFFFFF && bus9_rd8(&G, 0x0A000000) == 0xFF, "slot do GBA vazio lê 0xFF");

  puts("== TCM: modo de carga");
  reset();
  cp15_write(A9, 0, 9, 1, 0, 0x0200000A);          /* DTCM em 0x02000000, 16 KB, por cima da RAM */
  W9(0x02000000, 0x11111111);
  A9->cp_ctrl |= 1u << 17; cpu9_cp15_changed(A9);   /* modo de carga da DTCM */
  CHECK(rd9(0x02000000) == 0, "modo de carga: a leitura ignora a DTCM e enxerga a memória por baixo");
  W9(0x02000000, 0x22222222);
  CHECK(rd9(0x02000000) == 0, "e a escrita vai para a DTCM, sem tocar a memória por baixo");
  A9->cp_ctrl &= ~(1u << 17); cpu9_cp15_changed(A9);
  CHECK(rd9(0x02000000) == 0x22222222, "fora do modo de carga a DTCM mostra o que foi escrito");
  A9->cp_itcm = 0xC; A9->cp_ctrl |= 1u << 19; cpu9_cp15_changed(A9);
  W9(0x00000010, 0x33333333);
  CHECK(rd9(0x00000010) == 0, "modo de carga da ITCM: leitura de dados também ignora a ITCM");
  A9->cp_ctrl &= ~(1u << 19); cpu9_cp15_changed(A9);
  CHECK(rd9(0x00000010) == 0x33333333, "e a escrita tinha ido para ela");

  puts("== VRAM: bancos A-I e suas visões");
  reset();
  W9B(0x04000240, 0x80);                      /* banco A em LCDC */
  W9(0x06800000, 0x11223344);
  CHECK(G.vram[0] == 0x44 && G.vram[3] == 0x11 && rd9(0x06800000) == 0x11223344, "LCDC: o banco A aparece em 0x06800000");
  W9B(0x04000240, 0x81);                      /* A como fundo do motor A, deslocamento 0 */
  CHECK(rd9(0x06000000) == 0x11223344 && rd9(0x06800000) == 0, "MST 1: o banco A passa para os fundos do motor A e sai do LCDC");
  W9B(0x04000240, 0x89);                      /* deslocamento 1 */
  CHECK(rd9(0x06020000) == 0x11223344 && rd9(0x06000000) == 0, "deslocamento 1: 0x06020000");
  W9B(0x04000241, 0x8A);                      /* B como objetos do motor A, deslocamento 1 */
  W9(0x06420004, 0x55667788);
  CHECK(G.vram[0x20004] == 0x88 && rd9(0x06420004) == 0x55667788, "banco B como OBJ do motor A (0x06400000 + 0x20000)");
  W9B(0x04000242, 0x82);                      /* C para o ARM7 */
  W9B(0x04000243, 0x8A);                      /* D para o ARM7, deslocamento 1 */
  W7(0x06000008, 0xC0C0C0C0); W7(0x06020008, 0xD0D0D0D0);
  CHECK(G.vram[0x40008] == 0xC0 && G.vram[0x60008] == 0xD0 && rd7(0x06000008) == 0xC0C0C0C0 && rd7(0x06020008) == 0xD0D0D0D0, "C e D mapeados no ARM7 (0x06000000 e 0x06020000)");
  CHECK(bus7_rd8(&G, 0x04000240) == 3, "VRAMSTAT do ARM7 mostra C e D no ARM7");
  W9B(0x04000244, 0x80); W9B(0x04000245, 0x80); W9(0x06880000, 0xE0E0E0E0); W9(0x06890000, 0xF0F0F0F0);
  CHECK(G.vram[0x80000] == 0xE0 && G.vram[0x90000] == 0xF0, "E e F em LCDC (0x06880000 e 0x06890000)");
  W9B(0x04000240, 0x83);
  CHECK(G.pg_tex[0] == &G.vram[0] && G.pg_tex[7] == &G.vram[7 * 0x4000], "MST 3: A é o espaço de textura 0");
  W9B(0x04000241, 0x8B);
  CHECK(G.pg_tex[8] == &G.vram[0x20000], "B com deslocamento 1 é o espaço de textura 1");
  W9B(0x04000244, 0x83);
  CHECK(G.pg_texpal[0] == &G.vram[0x80000] && G.pg_texpal[3] == &G.vram[0x80000 + 3 * 0x4000], "E como paleta de textura (4 espaços de 16 KB)");
  W9B(0x04000244, 0x84);
  CHECK(G.pg_bgxa[0] == &G.vram[0x80000] && G.pg_bgxa[3] == &G.vram[0x80000 + 3 * 0x2000], "E como paleta estendida de fundos do motor A (4 x 8 KB)");
  W9B(0x04000245, 0x85);
  CHECK(G.pg_objxa == &G.vram[0x90000], "F como paleta estendida de objetos do motor A");
  W9B(0x04000248, 0x81); W9B(0x04000249, 0x81);
  W9(0x06200000, 0x48484848); W9(0x06208000, 0x49494949);
  CHECK(G.vram[0x98000] == 0x48 && G.vram[0xA0000] == 0x49, "H e I como fundos do motor B (0x06200000 e 0x06208000)");
  W9B(0x04000249, 0x83);
  CHECK(G.pg_objxb == &G.vram[0xA0000], "I como paleta estendida de objetos do motor B");
  W9B(0x04000240, 0);
  CHECK(rd9(0x06000000) == 0 && rd9(0x06800000) == 0, "banco desligado não aparece em lugar nenhum");
  W9(0x06A00000, 0x5555);
  CHECK(rd9(0x06A00000) == 0, "endereços de VRAM sem banco leem zero e a escrita é ignorada");
}


static void idle_both(void) {
  put_arm(A9, 0x02000000, P_idle, (int)(sizeof P_idle / 4));
  start(A9, 0x02000000, false);
  start(A7, 0x02000000, false);
}

/* O interpretador é compilado uma vez para cada processador, com atalhos para a memória principal, a TCM e a WRAM do ARM7 (cpu_core.inc). A versão da temporização do barramento não tem atalhos: aqui as
 * mesmas instruções sorteadas rodam nas duas, uma de cada vez, e registradores e memória têm de sair iguais. */
static uint32_t g_sorte = 0x2545F491;
static uint32_t sorte(void) { g_sorte ^= g_sorte << 13; g_sorte ^= g_sorte >> 17; g_sorte ^= g_sorte << 5; return g_sorte; }
static uint32_t sorte_n(uint32_t n) { return (uint32_t)(((uint64_t)sorte() * n) >> 32); }
enum { NW = 6 };
static const struct { uint32_t off, len; } CW[NW] = { /* as faixas da memória que as sequências podem tocar */
  {offsetof(NDS, ram) + 0x8000, 0x4000}, {offsetof(NDS, ram) + 0x10000, 0x4000}, {offsetof(NDS, itcm), 0x8000}, {offsetof(NDS, dtcm), 0x4000}, {offsetof(NDS, wram), 0x8000}, {offsetof(NDS, wram7), 0x10000}};
static bool core_mem_ok(const Cpu *c, uint32_t a, bool wr) { /* escritas só nas faixas acompanhadas; leituras em qualquer memória que não seja E/S */
  if (c->is9 && (a - c->dtcm_base < (wr ? c->dtcm_size : c->dtcm_rsize) || a < (wr ? c->itcm_size : c->itcm_rsize))) return true;
  if (a >> 24 == 2) return !wr || (a & 0x3FFFFF) - 0x8000 < 0x4000 || (a & 0x3FFFFF) - 0x10000 < 0x4000;
  return a >> 24 == 3;
}
static bool core_pc_ok(const Cpu *c, uint32_t a) { return (c->is9 && a < c->itcm_rsize) || a >> 24 == 2 || a >> 24 == 3; }
static uint32_t core_arm(void) {
  uint32_t r = sorte(), cc = sorte_n(6) ? 14u << 28 : sorte_n(14) << 28, b = 4 + sorte_n(8);
  switch (sorte_n(9)) {
  case 0: return cc | 0x02000000 | (r & 0x01FF7FFF);
  case 1: return cc | (r & 0x01FF7FEF);
  case 2: return cc | (r & 0x01FF7F7F) | 0x10;
  case 3: case 4: return cc | 0x04000000 | (r & 0x01F0F07F & (sorte_n(8) ? ~0x8000u : ~0u)) | b << 16;
  case 5: return cc | 0x00400090 | (r & 0x01B0706F) | 0x20 | b << 16;
  case 6: return cc | 0x08000000 | (r & 0x01B0FFFF & (sorte_n(6) ? ~0x8000u : ~0u)) | b << 16;
  case 7: return cc | 0x0A000000 | (sorte_n(2) << 24) | ((sorte_n(16) - 6) & 0xFFFFFF);
  default: return sorte_n(2) ? cc | 0x01000090 | (r & 0x0040700F) | b << 16 : cc | 0x012FFF10 | sorte_n(2) << 5 | (12 + sorte_n(3));
  }
}
static uint32_t core_thumb(void) {
  for (;;) { uint32_t r = sorte() >> 16; if ((r & 0xFF00) != 0xDF00) return sorte_n(4) ? r : 0x6000 | (r & 0x3FFF); } /* sem SWI */
}
static bool core_same(const Cpu *a, const Cpu *b) {
  return !memcmp(a->r, b->r, 15 * 4) && a->pc == b->pc && a->cpsr == b->cpsr && a->spsr == b->spsr && !memcmp(a->bank_sp, b->bank_sp, sizeof a->bank_sp) && !memcmp(a->bank_lr, b->bank_lr, sizeof a->bank_lr) &&
         a->undefined_count == b->undefined_count && a->halted == b->halted;
}
static void core_tests(void) {
  puts("== o interpretador de cada processador contra o que passa sempre pelo barramento");
  static uint8_t antes[NW][0x10000], ref[NW][0x10000];
  long rodadas = 0, instr = 0, ruins = 0, tcm_sobre_ram = 0, no[4] = {0};
  reset();
  for (int w = 0; w < NW; w++) for (uint32_t i = 0; i < CW[w].len; i++) ((uint8_t *)&G + CW[w].off)[i] = (uint8_t)sorte();
  for (int it = 0; it < 30000 && ruins < 5; it++) {
    Cpu *c = it & 1 ? A9 : A7;
    cpu_reset(c, &G, c->is9);
    G.wramcnt = c->is9 ? 0 : 3; /* a WRAM compartilhada fica com quem roda */
    c->cpsr = MODE_SYS | (sorte() & 0xF0000000u);
    if (c->is9) { /* a DTCM no lugar de sempre ou por cima da memória principal; a ITCM pequena ou por cima dela; às vezes no modo de carga (só as escritas vão para a TCM) */
      static const uint32_t DT[4] = {0x027C000A, 0x0080000A, 0x0200800A, 0x0201000A};
      c->cp_dtcm = DT[sorte_n(4)]; c->cp_itcm = sorte_n(3) ? 0x20 : 17 << 1;
      c->cp_ctrl = 0x00052078 | (sorte_n(6) ? 0 : 1u << 17) | (sorte_n(6) ? 0 : 1u << 19);
      cpu9_cp15_changed(c);
      tcm_sobre_ram += c->itcm_size > 0x02000000 || c->dtcm_base >> 20 == 0x20;
    }
    const uint32_t LUGAR9[4] = {0x02008000, 0x00000400, 0x02410000, 0x0300A000}, LUGAR7[4] = {0x02008000, 0x0380C400, 0x02410000, 0x0300A000};
    const int l = (int)sorte_n(4);
    const uint32_t pc = (c->is9 ? LUGAR9 : LUGAR7)[l] + 0x100 + 4 * sorte_n(64) + (l == 1 && c->is9 ? 0x4000 * sorte_n(2) : 0);
    const bool th = sorte_n(2);
    c->pc = pc;
    if (th) c->cpsr |= F_T;
    for (int k = 0; k < 24; k++) { /* o código entra por onde o processador busca: no modo de carga e com regiões sobrepostas não é a mesma memória da escrita */
      uint32_t a = pc - 16 + (uint32_t)k * (th ? 2 : 4), v = th ? core_thumb() : core_arm();
      uint8_t *p = c->is9 && a < c->itcm_rsize ? &G.itcm[a & 0x7FFF] : a >> 24 == 2 ? &G.ram[a & 0x3FFFFF] : a >> 23 == 7 ? &G.wram7[a & 0xFFFF] : &G.wram[a & 0x7FFF];
      memcpy(p, &v, th ? 2 : 4);
    }
    for (int k = 0; k < 4; k++) c->r[k] = sorte_n(3) ? sorte_n(64) : sorte();
    for (int k = 4; k < 12; k++) {
      static const uint32_t B9[6] = {0x02009000, 0x02011000, 0x00001000, 0x027C1000, 0x03001000, 0x00801000}, B7[6] = {0x02009000, 0x02411000, 0x03801000, 0x0380F000, 0x03009000, 0x0380FF80};
      c->r[k] = (c->is9 ? B9 : B7)[sorte_n(6)] + (sorte_n(6) ? 4 * sorte_n(256) : sorte_n(1024));
    }
    for (int k = 12; k < 15; k++) c->r[k] = k == 13 && sorte_n(3) ? 0x02009800 : pc + 4 * sorte_n(4) + sorte_n(2);
    for (int w = 0; w < NW; w++) memcpy(antes[w], (uint8_t *)&G + CW[w].off, CW[w].len);
    const Cpu c0 = *c;
    static Cpu est[12];
    int n = 0;
    bool ok = true;
    G.bus_timing = 1; /* a referência, até a instrução que sairia das faixas acompanhadas */
    while (n < 12 && ok && core_pc_ok(c, c->pc)) {
      cpu_run(c, c->time + 1);
      for (int k = 0; k < c->nacc; k++) ok &= core_mem_ok(c, c->acc[k].a, c->acc[k].wr);
      if (ok) est[n++] = *c;
    }
    if (!ok) { /* a última saiu das faixas: volta tudo e refaz sem ela */
      for (int k = 0; k < c->nacc; k++) if (c->acc[k].wr && c->acc[k].a >> 24 == 2) memset(&G.ram[c->acc[k].a & 0x3FFFFC], 0, 4); /* fora das faixas a memória principal é toda zero */
      *c = c0;
      for (int w = 0; w < NW; w++) memcpy((uint8_t *)&G + CW[w].off, antes[w], CW[w].len);
      for (int k = 0; k < n; k++) cpu_run(c, c->time + 1);
    }
    for (int w = 0; w < NW; w++) { memcpy(ref[w], (uint8_t *)&G + CW[w].off, CW[w].len); memcpy((uint8_t *)&G + CW[w].off, antes[w], CW[w].len); }
    *c = c0;
    G.bus_timing = 0;
    int k = 0;
    for (; k < n; k++) { /* na referência a segunda instrução Thumb de uma palavra não custa nada, e um passo dela pode valer duas */
      cpu_run(c, c->time + 1); instr++;
      if (!core_same(&est[k], c) && c->is9 && (c->cpsr & F_T)) { cpu_run(c, c->time + 1); instr++; }
      if (!core_same(&est[k], c)) break;
    }
    bool mem = true;
    for (int w = 0; w < NW; w++) mem &= !memcmp(ref[w], (uint8_t *)&G + CW[w].off, CW[w].len);
    rodadas += n > 0; no[l] += n > 0;
    if (k < n || !mem) {
      ruins++;
      const Cpu *a = &est[k < n ? k : n - 1];
      printf("  sequência %d (ARM%d, %s, código em %08X), passo %d de %d: pc %08X/%08X cpsr %08X/%08X memória %d\n", it, c->is9 ? 9 : 7, th ? "Thumb" : "ARM", pc, k, n, a->pc, c->pc, a->cpsr, c->cpsr, mem);
    }
  }
  printf("  %ld sequências (%ld %ld %ld %ld por lugar do código), %ld instruções, %ld com a TCM sobre a memória principal\n", rodadas, no[0], no[1], no[2], no[3], instr, tcm_sobre_ram);
  CHECK(ruins == 0, "sequências sorteadas: os atalhos de cada processador dão o mesmo que o barramento");
  CHECK(rodadas > 25000 && instr > 100000 && tcm_sobre_ram > 6000 && no[0] > 5000 && no[1] > 5000 && no[2] > 5000 && no[3] > 5000, "...com as sequências cobrindo a TCM por cima da memória e os quatro lugares do código");

  int erradas = 0; /* as condições, pela definição */
  reset();
  for (int f = 0; f < 16; f++) for (uint32_t cc = 0; cc < 15; cc++) {
    const bool N = f & 8, Z = f & 4, C = f & 2, V = f & 1;
    const bool e[15] = {Z, !Z, C, !C, N, !N, V, !V, C && !Z, !C || Z, N == V, N != V, !Z && N == V, Z || N != V, true};
    const uint32_t mov = cc << 28 | 0x03A00001; /* MOVcc r0, #1 */
    put_arm(A7, 0x02000000, &mov, 1);
    A7->r[0] = 0; A7->pc = 0x02000000; A7->cpsr = MODE_SYS | (uint32_t)f << 28;
    step(A7, 1);
    erradas += A7->r[0] != e[cc];
  }
  CHECK(erradas == 0, "as 15 condições com as 16 combinações de N, Z, C e V");

  /* Com os dois processadores parados o motor vai direto ao próximo evento; com um só parado não pode: o outro o acorda a qualquer momento. Os dois leem o próprio temporizador (ligados juntos), um antes de
   * pedir a interrupção de sincronização e o outro ao acordar. */
  for (int quem = 0; quem < 2; quem++) {
    int pior = 0;
    for (uint32_t voltas = 40; voltas < 400; voltas += 45) {
      static const uint32_t acorda[] = {0xE1D410B0, 0xEAFFFFFE}, chama[] = {0xE2500001, 0x1AFFFFFD, 0xE1D410B0, 0xE1C650B0, 0xEAFFFFFE};
      Cpu *par = quem ? A7 : A9, *vai = quem ? A9 : A7;
      reset();
      put_arm(A9, 0x02000000, acorda, 2); put_arm(A9, 0x02000100, chama, 5);
      start(par, 0x02000000, false); start(vai, 0x02000100, false);
      par->halted = true; par->r[4] = vai->r[4] = 0x04000100;
      vai->r[0] = voltas; vai->r[5] = 0x2000; vai->r[6] = 0x04000180;
      if (quem) { W7H(0x04000180, 0x4000); W7(0x04000210, 1u << IRQ_IPCSYNC); } else { W9H(0x04000180, 0x4000); W9(0x04000210, 1u << IRQ_IPCSYNC); }
      W9H(0x04000100, 0); W9H(0x04000102, 0x80); W7H(0x04000100, 0); W7H(0x04000102, 0x80);
      nds_run_frame(&G);
      const int atraso = (int)par->r[1] - (int)vai->r[1];
      if (!par->r[1] || !vai->r[1] || abs(atraso) > pior) pior = !par->r[1] || !vai->r[1] ? 99999 : abs(atraso);
    }
    CHECK(pior <= 80, quem ? "o ARM7 parado acorda logo que o ARM9 chama" : "o ARM9 parado acorda logo que o ARM7 chama");
    if (pior > 80) printf("  atraso de %d ticks\n", pior);
  }
  reset(); /* os dois parados: o quadro fecha, com todas as linhas e a interrupção do fim da imagem na hora */
  idle_both();
  A9->halted = A7->halted = true;
  W9H(0x04000004, 8); W9(0x04000210, 1); W9H(0x04000100, 0); W9H(0x04000102, 0x80);
  A9->r[4] = 0x04000100;
  { static const uint32_t le[] = {0xE1D410B0, 0xEAFFFFFE}; put_arm(A9, 0x02000000, le, 2); }
  nds_run_frame(&G); /* o quadro fecha no mesmo evento que acorda o ARM9: ele só roda no seguinte */
  const bool acordou = G.frame_ready && !A9->halted && A7->halted && bus9_rd16(&G, 0x04000006) == 192;
  nds_run_frame(&G);
  CHECK(acordou && A9->r[1] > 0, "com os dois parados o quadro anda até a interrupção do VBlank");
}

static void empty_list_tests(void) {
  puts("== LDM/STM com lista vazia (ARMv5 x ARMv4)");
  static const uint32_t target[] = {0xE3A06007, 0xEAFFFFFE};      /* mov r6, #7 ; b . */
  reset();
  W9(0x02000A00, 0x02000020);
  put_arm(A9, 0x02000020, target, 2);
  EXEC(true, 0x02000000, P_ldm_empty, 300);
  CHECK(A9->r[5] == 1 && A9->r[6] == 0 && A9->r[2] == 0x02000A40, "ARM9: LDM com lista vazia não carrega o PC; só a base anda 0x40");
  reset();
  W7(0x02000A00, 0x02000020);
  put_arm(A7, 0x02000020, target, 2);
  EXEC(false, 0x02000000, P_ldm_empty, 300);
  CHECK(A7->r[6] == 7 && A7->r[5] == 0 && A7->r[2] == 0x02000A40, "ARM7: LDM com lista vazia carrega o R15 da memória e a base anda 0x40");
  reset();
  EXEC(true, 0x02000000, P_stm_empty, 300);
  CHECK(rd9(0x02000B00) == 0 && A9->r[2] == 0x02000B40, "ARM9: STM com lista vazia não grava nada e a base anda 0x40");
  reset();
  EXEC(false, 0x02000000, P_stm_empty, 300);
  CHECK(rd7(0x02000B00) == 0x02000010 && A7->r[2] == 0x02000B40, "ARM7: STM com lista vazia grava o PC + 12");
}

static void irq_ipc_tests(void) {
  puts("== interrupções (IME/IE/IF)");
  reset();
  W9(0x04000210, 1u << IRQ_VBLANK);
  nds_raise_irq(&G, 0, IRQ_VBLANK);
  CHECK(rd9(0x04000214) & 1, "o evento liga o bit no IF");
  CHECK(!A9->irq_line, "IME desligado: a linha de IRQ do processador fica baixa");
  W9(0x04000208, 1);
  CHECK(A9->irq_line, "IME e IE ligados com IF pendente: linha de IRQ alta");
  W9(0x04000214, 1);
  CHECK(!(rd9(0x04000214) & 1) && !A9->irq_line, "escrever 1 no IF apaga o bit e baixa a linha");
  nds_raise_irq(&G, 1, IRQ_TIMER0);
  CHECK(!(rd9(0x04000214) & (1u << IRQ_TIMER0)) && (rd7(0x04000214) & (1u << IRQ_TIMER0)), "o IF de cada processador é independente");
  W9(0x04000210, 0);
  nds_raise_irq(&G, 0, IRQ_HBLANK);
  CHECK(!A9->irq_line, "IE zerado: sem IRQ mesmo com IF pendente");

  puts("== registradores de E/S: leitura (medida contra o melonDS)");
  reset();
  bus9_wr16(&G, 0x04000010, 0xFFFF); bus9_wr16(&G, 0x04000050, 0xFFFF); bus9_wr16(&G, 0x04000052, 0xFFFF); bus9_wr16(&G, 0x0400006C, 0xFFFF);
  CHECK(bus9_rd16(&G, 0x04000010) == 0 && bus9_rd16(&G, 0x04000050) == 0x3FFF && bus9_rd16(&G, 0x04000052) == 0x1F1F && bus9_rd16(&G, 0x0400006C) == 0xC01F,
        "registradores só de escrita (rolagem dos fundos) leem zero; BLDCNT, BLDALPHA e MASTER_BRIGHT só devolvem os bits que existem");
  bus9_wr32(&G, 0x040000B0, 0x02000100); bus9_wr32(&G, 0x040000B4, 0x02000200);
  CHECK(bus9_rd32(&G, 0x040000B0) == 0 && bus9_rd32(&G, 0x040000B4) == 0, "endereços de origem e destino do DMA leem zero");
  bus9_wr8(&G, 0x04000240, 0xFF); bus9_wr8(&G, 0x04000244, 0xFF); bus9_wr8(&G, 0x04000248, 0xFF);
  CHECK(bus9_rd8(&G, 0x04000240) == 0x9B && bus9_rd8(&G, 0x04000244) == 0x87 && bus9_rd8(&G, 0x04000248) == 0x83, "VRAMCNT: cada banco só tem os seus bits (A: 9B, E: 87, H: 83)");
  bus7_wr32(&G, 0x04000400, 0xFFFFFFFF); bus7_wr32(&G, 0x04000404, 0xFFFFFFFF);
  CHECK(bus7_rd32(&G, 0x04000400) == 0xFF7F837Fu && bus7_rd32(&G, 0x04000404) == 0, "canal de som: o controle devolve os bits que existem e o endereço da fonte lê zero");

  puts("== IPC: sincronização e FIFO");
  reset();
  W7H(0x04000180, 0x4000);                    /* ARM7 habilita a IRQ de sincronização */
  W9H(0x04000180, 0x0500 | 0x2000);           /* ARM9 manda 5 e pede a IRQ no outro lado */
  CHECK((bus7_rd16(&G, 0x04000180) & 0xF) == 5, "o dado do IPCSYNC de um lado aparece nos 4 bits baixos do outro");
  CHECK(rd7(0x04000214) & (1u << IRQ_IPCSYNC), "bit 13 com a IRQ habilitada no destino liga o IF 16");
  nds_raise_irq(&G, 0, 0); G.iflag[1] = 0;
  W9H(0x04000180, 0x0700);
  CHECK(!(G.iflag[1] & (1u << IRQ_IPCSYNC)), "sem o bit 13 não há IRQ");
  CHECK(((bus7_rd16(&G, 0x04000180) >> 8) & 0xF) == 0, "o dado enviado pelo ARM9 não aparece na parte de saída do ARM7");

  reset();
  W9H(0x04000184, 0x8000); W7H(0x04000184, 0x8000);
  CHECK((bus9_rd16(&G, 0x04000184) & 0x303) == 0x101 && (bus7_rd16(&G, 0x04000184) & 0x303) == 0x101, "FIFOs vazias: envio vazio (bit 0) e recepção vazia (bit 8) nos dois lados");
  W9(0x04000188, 0x11111111); W9(0x04000188, 0x22222222);
  CHECK(!(bus7_rd16(&G, 0x04000184) & 0x100) && !(bus9_rd16(&G, 0x04000184) & 1), "depois do envio a recepção do outro lado e o envio deste lado deixam de estar vazios");
  CHECK(rd7(0x04100000) == 0x11111111 && rd7(0x04100000) == 0x22222222, "FIFO preserva a ordem");
  CHECK(rd7(0x04100000) == 0x22222222 && (bus7_rd16(&G, 0x04000184) & 0x4000), "ler FIFO vazia devolve o último valor e liga o erro (bit 14)");
  W7H(0x04000184, 0xC000);
  CHECK(!(bus7_rd16(&G, 0x04000184) & 0x4000), "escrever 1 no bit 14 apaga o erro");
  for (int i = 0; i < 16; i++) W9(0x04000188, 0x100 + i);
  CHECK(bus9_rd16(&G, 0x04000184) & 0x2, "16 palavras: FIFO de envio cheia (bit 1)");
  CHECK(bus7_rd16(&G, 0x04000184) & 0x200, "e a de recepção do outro lado cheia (bit 9)");
  W9(0x04000188, 0xDEAD);
  CHECK(bus9_rd16(&G, 0x04000184) & 0x4000, "envio com FIFO cheia liga o erro e descarta a palavra");
  CHECK(rd7(0x04100000) == 0x100, "a primeira palavra continua sendo a da frente");
  W9H(0x04000184, 0x8008);
  CHECK(bus9_rd16(&G, 0x04000184) & 1, "bit 3 esvazia a FIFO de envio");

  reset();
  W7H(0x04000184, 0x8400); W9H(0x04000184, 0x8004);
  CHECK(G.iflag[0] & (1u << IRQ_IPCSEND), "habilitar a IRQ de 'envio vazio' com a FIFO vazia a dispara");
  G.iflag[0] = 0;
  W9(0x04000188, 0x1234);
  CHECK(G.iflag[1] & (1u << IRQ_IPCRECV), "a primeira palavra recebida dispara a IRQ de 'recepção não vazia'");
  (void)rd7(0x04100000);
  CHECK(G.iflag[0] & (1u << IRQ_IPCSEND), "esvaziar a FIFO dispara a IRQ de 'envio vazio' no remetente");
}

static void timer_dma_tests(void) {
  puts("== temporizadores");
  reset();
  W9H(0x04000100, 0xF000);
  W9H(0x04000102, 0x0080);
  A9->time = 512;
  CHECK(timer_read(&G, 0, 0) == 0xF000 + 256, "prescaler 1: um passo a cada 2 ciclos do ARM9");
  W9H(0x04000106, 0x0081);
  W9H(0x04000104, 0x0000);
  W9H(0x04000106, 0x0081);
  A9->time = 512 + 128 * 10;
  CHECK(timer_read(&G, 0, 1) == 10, "prescaler 64: um passo a cada 128 ciclos");
  W9H(0x0400010A, 0x0082); W9H(0x04000108, 0);
  W9H(0x0400010A, 0x0082);
  A9->time += 512 * 7;
  CHECK(timer_read(&G, 0, 2) == 7, "prescaler 256: um passo a cada 512 ciclos");
  W9H(0x0400010E, 0x0083); W9H(0x0400010C, 0);
  W9H(0x0400010E, 0x0083);
  A9->time += 2048 * 3;
  CHECK(timer_read(&G, 0, 3) == 3, "prescaler 1024: um passo a cada 2048 ciclos");
  W9H(0x0400010E, 0x0003);
  A9->time += 99999;
  CHECK(timer_read(&G, 0, 3) == 3, "temporizador desligado congela o valor");

  for (int cpu = 0; cpu < 2; cpu++) {
    /* uma escrita de 8 bits só troca o byte escolhido: o outro byte do reload e do controle continua como estava */
    reset();
    uint32_t base = 0x04000100;
    void (*wh)(NDS *, uint32_t, uint32_t) = cpu ? bus7_wr16 : bus9_wr16;
    void (*wb)(NDS *, uint32_t, uint32_t) = cpu ? bus7_wr8 : bus9_wr8;
    wh(&G, base, 0x1234);
    wb(&G, base + 1, 0x56);
    CHECK(G.timer[cpu][0].reload == 0x5634, cpu ? "ARM7: escrever o byte alto do reload mantém o byte baixo (0x1234 e 0x56 viram 0x5634)" : "ARM9: escrever o byte alto do reload mantém o byte baixo (0x1234 e 0x56 viram 0x5634)");
    wb(&G, base, 0x78);
    CHECK(G.timer[cpu][0].reload == 0x5678, cpu ? "ARM7: ...e o byte baixo mantém o alto" : "ARM9: ...e o byte baixo mantém o alto");
    wb(&G, base + 2, 0x80);
    CHECK(G.timer[cpu][0].on, cpu ? "ARM7: ligar o timer pelo byte baixo do controle" : "ARM9: ligar o timer pelo byte baixo do controle");
    wb(&G, base + 3, 0x00);
    CHECK(G.timer[cpu][0].on && G.timer[cpu][0].cnt == 0x80, cpu ? "ARM7: escrever zero no byte alto do controle não desliga o timer" : "ARM9: escrever zero no byte alto do controle não desliga o timer");
    wb(&G, base + 2, 0x00);
    CHECK(!G.timer[cpu][0].on, cpu ? "ARM7: zero no byte baixo do controle desliga" : "ARM9: zero no byte baixo do controle desliga");
  }

  reset();
  idle_both();
  W9H(0x04000100, (uint16_t)(0xFFFF - 99)); W9H(0x04000102, 0x00C0);    /* 100 passos de 2 ciclos, com IRQ */
  W9H(0x04000104, (uint16_t)(0xFFFF - 9));  W9H(0x04000106, 0x00C4);    /* conta estouros do anterior, a cada 10 */
  W9H(0x04000108, 0xFFFF);                  W9H(0x0400010A, 0x00C0);    /* período 1 passo = 2 ciclos */
  nds_run_frame(&G);
  CHECK(G.iflag[0] & (1u << (IRQ_TIMER0 + 0)), "o estouro liga o IF do temporizador 0");
  CHECK(G.iflag[0] & (1u << (IRQ_TIMER0 + 1)), "em cascata, o temporizador 1 estoura a cada 10 estouros do 0");
  uint16_t t1 = timer_read(&G, 0, 1);
  CHECK(t1 == 0xFFF6 + (G.now / 200) % 10, "o contador em cascata avançou exatamente um passo por estouro do temporizador 0");
  G.iflag[0] = 0;

  reset();
  idle_both();
  W7H(0x04000100, 0xFFF0); W7H(0x04000102, 0x00C0);
  nds_run_frame(&G);
  CHECK((G.iflag[1] & (1u << IRQ_TIMER0)) && !(G.iflag[0] & (1u << IRQ_TIMER0)), "os temporizadores do ARM7 são separados dos do ARM9");

  puts("== DMA");
  reset();
  W9(0x02000800, 0x11111111); W9(0x02000804, 0x22222222); W9(0x02000808, 0x33333333); W9(0x0200080C, 0x44444444);
  W9(0x040000B0, 0x02000800); W9(0x040000B4, 0x02000900); W9(0x040000B8, 4 | (1u << 26) | (1u << 31));
  CHECK(rd9(0x02000900) == 0x11111111 && rd9(0x0200090C) == 0x44444444, "DMA imediato de 32 bits copia 4 palavras");
  CHECK(!(rd9(0x040000B8) & (1u << 31)), "o bit de habilitação é apagado ao terminar");
  W9(0x02000A00, 0xEEEEEEEE); W9(0x02000A04, 0xEEEEEEEE);
  W9(0x040000BC, 0x02000800); W9(0x040000C0, 0x02000A00); W9(0x040000C4, 3 | (1u << 31));
  CHECK(rd9(0x02000A00) == 0x11111111 && rd9(0x02000A04) == 0xEEEE2222, "DMA de 16 bits move só 3 meias-palavras");
  W9(0x040000C8, 0x02000800); W9(0x040000CC, 0x02000A10); W9(0x040000D0, 2 | (1u << 21) | (1u << 26) | (1u << 31));
  CHECK(rd9(0x02000A10) == 0x11111111 && rd9(0x02000A0C) == 0x22222222, "destino decrescente escreve de cima para baixo");
  W9(0x040000D4, 0x02000800); W9(0x040000D8, 0x02000B00); W9(0x040000DC, 4 | (2u << 23) | (1u << 26) | (1u << 31));
  CHECK(rd9(0x02000B00) == 0x11111111 && rd9(0x02000B0C) == 0x11111111, "origem fixa repete a mesma palavra");

  /* o DMA não enxerga a memória fortemente acoplada: com a DTCM sobre a RAM, a CPU lê a DTCM e o DMA lê a RAM */
  reset();
  cp15_write(A9, 0, 9, 1, 0, 0x0200000A);          /* DTCM em 0x02000000, 16 KB */
  W9(0x02000000, 0xAAAAAAAA);
  W9(0x040000B0, 0x02000000); W9(0x040000B4, 0x02100000); W9(0x040000B8, 1 | (1u << 26) | (1u << 31));
  CHECK(rd9(0x02000000) == 0xAAAAAAAA && rd9(0x02100000) == 0, "DMA lê a RAM por baixo da DTCM");

  reset();
  idle_both();
  W9(0x02000800, 0xCAFE0001); W9(0x02000900, 0);
  W9(0x040000B0, 0x02000800); W9(0x040000B4, 0x02000900); W9(0x040000B8, 1 | (1u << 26) | (1u << 27) | (1u << 30) | (1u << 31));
  CHECK(rd9(0x02000900) == 0, "DMA no VBlank não copia na hora");
  nds_run_frame(&G);
  CHECK(rd9(0x02000900) == 0xCAFE0001, "copia quando o quadro chega ao VBlank");
  CHECK(G.iflag[0] & (1u << IRQ_DMA0), "bit 30 liga o IF do canal");
  CHECK(!(rd9(0x040000B8) & (1u << 31)), "sem repetição o canal se desabilita");
  W9(0x02000800, 0xCAFE0002);
  nds_run_frame(&G);
  CHECK(rd9(0x02000900) == 0xCAFE0001, "e não dispara no quadro seguinte");

  reset();
  idle_both();
  W9(0x02000800, 0xCAFE0001);
  W9(0x040000B0, 0x02000800); W9(0x040000B4, 0x02000900);
  W9(0x040000B8, 1 | (3u << 21) | (2u << 23) | (1u << 25) | (1u << 26) | (1u << 27) | (1u << 31));
  nds_run_frame(&G);
  W9(0x02000800, 0xCAFE0002);
  nds_run_frame(&G);
  CHECK(rd9(0x02000900) == 0xCAFE0002 && (rd9(0x040000B8) & (1u << 31)), "repetição com recarga do destino: dispara a cada VBlank e o canal continua habilitado");

  reset();
  idle_both();
  W9(0x02000800, 0xCAFE0001); W9(0x02000804, 0xCAFE0002);
  W9(0x040000B0, 0x02000800); W9(0x040000B4, 0x02000900);
  W9(0x040000B8, 1 | (1u << 25) | (1u << 26) | (1u << 27) | (1u << 31));
  nds_run_frame(&G); nds_run_frame(&G);
  CHECK(rd9(0x02000900) == 0xCAFE0001 && rd9(0x02000904) == 0xCAFE0002, "repetição sem recarga: origem e destino continuam de onde pararam");

  reset();
  W7(0x02000800, 0x01020304); W7(0x02000804, 0x05060708);
  W7(0x040000B0, 0x02000800); W7(0x040000B4, 0x02000900); W7(0x040000B8, 3 | (1u << 31));
  CHECK(rd7(0x02000900) == 0x01020304 && rd7(0x02000904) == 0x00000708, "DMA imediato do ARM7 (16 bits, 3 unidades)");
  CHECK(!(rd7(0x040000B8) & (1u << 31)), "e o canal do ARM7 também se desabilita");
}

static void div64(uint16_t mode, uint64_t num, uint64_t den) {
  W9H(0x04000280, mode);
  W9(0x04000290, (uint32_t)num); W9(0x04000294, (uint32_t)(num >> 32));
  W9(0x04000298, (uint32_t)den); W9(0x0400029C, (uint32_t)(den >> 32));
  G.c9.time += 100; /* a conta leva 18 ou 34 ciclos do barramento (36 ou 68 do ARM9) */
}
static uint64_t div_q(void) { return rd9(0x040002A0) | (uint64_t)rd9(0x040002A4) << 32; }
static uint64_t div_r(void) { return rd9(0x040002A8) | (uint64_t)rd9(0x040002AC) << 32; }

static void math_input_tests(void) {
  puts("== divisão e raiz quadrada");
  reset();
  div64(0, 100, 7);
  CHECK(div_q() == 14 && div_r() == 2, "100 / 7 = 14 resto 2 (32 bits)");
  div64(0, (uint32_t)-100, 7);
  CHECK((int64_t)div_q() == -14 && (int64_t)div_r() == -2, "-100 / 7 = -14 resto -2 (quociente trunca para zero)");
  div64(1, 0x100000000ull, 3);
  CHECK(div_q() == 0x55555555 && div_r() == 1, "modo 1: numerador de 64 bits, divisor de 32");
  div64(2, 0x200000005ull, 0x100000000ull);
  CHECK(div_q() == 2 && div_r() == 5, "modo 2: 64 / 64 bits");
  div64(0, 123, 0);
  CHECK((rd9(0x04000280) & 0x4000) && rd9(0x040002A0) == 0xFFFFFFFF && div_r() == 123, "divisão por zero: flag no DIVCNT, quociente -1, resto = numerador");
  div64(0, (uint32_t)-5, 0);
  CHECK(rd9(0x040002A0) == 1, "divisão por zero com numerador negativo dá quociente +1");
  div64(0, 123, 0);
  CHECK(div_q() == 0x00000000FFFFFFFFull, "32 bits, por zero: quociente -1 com a palavra alta zerada (como documentado; não conferido num aparelho)");
  div64(0, (uint32_t)-123, 0);
  CHECK(div_q() == 0xFFFFFFFF00000001ull && div_r() == (uint64_t)-123, "32 bits, por zero, negativo: quociente +1 com a palavra alta toda ligada, resto com sinal");
  div64(0, 123, 555ull << 32);
  CHECK(!(rd9(0x04000280) & 0x4000) && div_q() == 0xFFFFFFFFull, "32 bits: divisor com só a palavra baixa zerada divide por zero mas não liga o flag de erro");
  div64(1, 0x600000000ull | 123, 0);
  CHECK((rd9(0x04000280) & 0x4000) && div_q() == ~0ull && div_r() == (0x600000000ull | 123), "64 / 32 por zero: quociente -1 de 64 bits e resto = numerador");
  div64(0, 7, 2);
  CHECK(!(rd9(0x04000280) & 0x4000) && div_q() == 3, "o flag de divisão por zero é limpo na divisão seguinte");
  div64(0, 0x80000000u, 0xFFFFFFFFu);
  CHECK(rd9(0x040002A0) == 0x80000000 && div_r() == 0, "INT_MIN / -1 não estoura e devolve 0x80000000");

  W9H(0x040002B0, 0); W9(0x040002B8, 144); W9(0x040002BC, 0); G.c9.time += 100;
  CHECK(rd9(0x040002B4) == 12, "raiz de 144 = 12");
  W9(0x040002B8, 150); G.c9.time += 100;
  CHECK(rd9(0x040002B4) == 12, "raiz de 150 = 12 (trunca)");
  W9(0x040002B8, 0xFFFFFFFF); G.c9.time += 100;
  CHECK(rd9(0x040002B4) == 65535, "raiz de 0xFFFFFFFF = 65535");
  W9H(0x040002B0, 1); W9(0x040002B8, 0); W9(0x040002BC, 1); G.c9.time += 100;
  CHECK(rd9(0x040002B4) == 0x10000, "modo 64 bits: raiz de 2^32 = 65536");

  /* bit de ocupado e espera (como no melonDS): 18 ciclos do barramento (36 do ARM9) em 32 bits, 34 (68) nos outros modos, 13 (26) a raiz; o resultado só aparece ao fim */
  reset();
  div64(0, 100, 7);
  W9H(0x04000280, 0); W9(0x04000290, 1000); W9(0x04000298, 10);
  CHECK((rd9(0x04000280) & 0x8000) && div_q() == 14, "escrever o divisor liga o bit de ocupado, e o resultado ainda é o de antes");
  G.c9.time += 35; CHECK((rd9(0x04000280) & 0x8000) && div_q() == 14, "32 bits: 35 ciclos do ARM9 depois ainda ocupado");
  G.c9.time += 1; CHECK(!(rd9(0x04000280) & 0x8000) && div_q() == 100 && div_r() == 0, "...e aos 36 a conta termina, o bit cai e o resultado aparece");
  W9H(0x04000280, 1); W9(0x04000290, 77); W9(0x04000294, 0); W9(0x04000298, 7); W9(0x0400029C, 0);
  G.c9.time += 67; CHECK(rd9(0x04000280) & 0x8000, "64 bits: 67 ciclos depois ainda ocupado");
  G.c9.time += 1; CHECK(!(rd9(0x04000280) & 0x8000) && div_q() == 11, "...e aos 68 termina");
  W9(0x04000298, 0); W9(0x0400029C, 0); G.c9.time += 40;
  W9(0x04000298, 7); CHECK(rd9(0x04000280) & 0x8000, "uma escrita nova liga o ocupado outra vez");
  G.c9.time += 67; W9(0x04000290, 70); G.c9.time += 67; CHECK(rd9(0x04000280) & 0x8000, "...e reinicia a espera: um operando escrito no meio dela a prolonga");
  G.c9.time += 1; CHECK(!(rd9(0x04000280) & 0x8000) && div_q() == 10, "...até 68 ciclos depois da última escrita");
  div64(0, 5, 0); G.c9.time += 100;
  W9H(0x04000280, 0); CHECK((rd9(0x04000280) & 0xC000) == 0x8000, "escrever o DIVCNT zera o flag de erro da conta anterior (só o ocupado liga)");
  G.c9.time += 100; CHECK((rd9(0x04000280) & 0xC000) == 0x4000, "no fim da nova conta o flag de divisão por zero volta");
  W9H(0x040002B0, 0); W9(0x040002B8, 0xFFFFFFFF); G.c9.time += 100; W9(0x040002B8, 49);
  CHECK((rd9(0x040002B0) & 0x8000) && rd9(0x040002B4) == 65535, "a raiz também liga o ocupado e guarda o resultado de antes");
  G.c9.time += 25; CHECK(rd9(0x040002B0) & 0x8000, "raiz: 25 ciclos do ARM9 depois ainda ocupada");
  G.c9.time += 1; CHECK(!(rd9(0x040002B0) & 0x8000) && rd9(0x040002B4) == 7, "...e aos 26 termina");

  puts("== teclas, X/Y, caneta, tampa");
  reset();
  CHECK(bus9_rd16(&G, 0x04000130) == 0x3FF && bus7_rd16(&G, 0x04000136) == 0x7F, "sem nada apertado: KEYINPUT = 0x3FF e EXTKEYIN = 0x7F");
  nds_set_keys(&G, KEY_A | KEY_L | KEY_X);
  CHECK((bus9_rd16(&G, 0x04000130) & 0x3FF) == (0x3FF & ~(KEY_A | KEY_L)), "A e L zeram seus bits (apertado = 0)");
  CHECK(bus7_rd16(&G, 0x04000136) == 0x7E, "X vai para o bit 0 do EXTKEYIN, não para o KEYINPUT");
  nds_set_keys(&G, KEY_Y);
  CHECK(bus7_rd16(&G, 0x04000136) == 0x7D && (bus9_rd16(&G, 0x04000130) & 0x3FF) == 0x3FF, "Y vai para o bit 1");
  nds_set_keys(&G, 0);
  nds_set_touch(&G, true, 10, 20);
  CHECK(bus7_rd16(&G, 0x04000136) == 0x3F, "caneta na tela zera o bit 6");
  nds_set_touch(&G, false, 0, 0);
  CHECK(bus7_rd16(&G, 0x04000136) == 0x7F, "e soltar a caneta devolve o bit");

  reset();
  W9H(0x04000132, 0x4000 | KEY_A);
  nds_set_keys(&G, KEY_B);
  CHECK(!(G.iflag[0] & (1u << IRQ_KEYPAD)), "KEYCNT (OU): tecla fora da máscara não dispara");
  nds_set_keys(&G, KEY_A);
  CHECK(G.iflag[0] & (1u << IRQ_KEYPAD), "tecla da máscara dispara a IRQ 12");
  G.iflag[0] = 0;
  W9H(0x04000132, 0xC000 | KEY_A | KEY_B);
  nds_set_keys(&G, 0); nds_set_keys(&G, KEY_A);
  CHECK(!(G.iflag[0] & (1u << IRQ_KEYPAD)), "KEYCNT (E): só uma das teclas não dispara");
  nds_set_keys(&G, KEY_A | KEY_B);
  CHECK(G.iflag[0] & (1u << IRQ_KEYPAD), "KEYCNT (E): as duas juntas disparam");
}

static void rtc_send(uint8_t b) {
  for (int i = 0; i < 8; i++) {
    int bit = (b >> i) & 1;
    rtc_write(&G, 0x14 | bit);              /* seleção + saída + dado, relógio baixo */
    rtc_write(&G, 0x14 | 2 | bit);          /* borda de subida: o relógio amostra o bit */
  }
}
static uint8_t rtc_recv(void) {
  uint8_t b = 0;
  for (int i = 0; i < 8; i++) {
    rtc_write(&G, 0x04);                    /* entrada, relógio baixo: o chip apresenta o bit (o NitroSDK lê aqui) */
    b |= (uint8_t)((rtc_read(&G) & 1) << i);
    rtc_write(&G, 0x04 | 2);                /* subida: só então o próximo bit */
  }
  return b;
}
static int unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

static void rtc_spi_tests(void) {
  puts("== relógio (RTC)");
  reset();
  G.rtc_status1 = 0x02;
  rtc_write(&G, 0x04); rtc_send(0x86);
  CHECK(rtc_recv() == 0x02, "registrador de status 1 lê o modo de 24 horas");
  rtc_write(&G, 0);
  rtc_write(&G, 0x04); rtc_send(0x06); rtc_send(0x0A);
  rtc_write(&G, 0);
  rtc_write(&G, 0x04); rtc_send(0x86);
  CHECK(rtc_recv() == 0x0A, "escrever o status 1 (comando 0x06 + byte) e ler de volta");
  rtc_write(&G, 0);
  G.rtc_status1 = 0x02;
  { /* o bit lido não pode andar com a subida do relógio nem chegar um bit atrasado (o jogo recebia 0x26 como 0x4C e achava a data inválida) */
    rtc_write(&G, 0x04); rtc_send(0x86);
    rtc_write(&G, 0x04);
    int antes = rtc_read(&G) & 1;
    rtc_write(&G, 0x04 | 2);
    CHECK((rtc_read(&G) & 1) == antes && antes == 0, "status 1 (0x02): o bit 0 chega na descida do relógio e fica estável na subida");
    rtc_write(&G, 0x04);
    CHECK((rtc_read(&G) & 1) == 1, "status 1 (0x02): o bit 1 chega na descida seguinte");
    rtc_write(&G, 0);
  }
  rtc_write(&G, 0x04); rtc_send(0xA6);
  time_t t0 = time(NULL);
  uint8_t d[7];
  for (int i = 0; i < 7; i++) d[i] = rtc_recv();
  time_t t1 = time(NULL);
  rtc_write(&G, 0);
  struct tm a, b;
  localtime_r(&t0, &a); localtime_r(&t1, &b);
  CHECK(unbcd(d[0]) == a.tm_year % 100 && unbcd(d[1]) == a.tm_mon + 1 && (unbcd(d[2]) == a.tm_mday || unbcd(d[2]) == b.tm_mday), "data e hora em BCD: ano, mês e dia do relógio do computador");
  CHECK(d[3] == a.tm_wday || d[3] == b.tm_wday, "dia da semana 0-6 (domingo = 0)");
  CHECK((unbcd(d[4] & 0x3F) == a.tm_hour || unbcd(d[4] & 0x3F) == b.tm_hour) && ((d[4] >> 6) & 1) == (a.tm_hour >= 12 || b.tm_hour >= 12), "hora de 24 horas com o bit PM (bit 6)");
  CHECK((unbcd(d[5]) == a.tm_min || unbcd(d[5]) == b.tm_min) && unbcd(d[6]) < 60, "minuto e segundo válidos");
  {
    G.clock = (ClockCfg){true, 5 * 3600}; G.clock_now = 1709211909; /* horário específico: 5 h à frente de 2024-02-29 13:05:09 */
    rtc_write(&G, 0x04); rtc_send(0xA6);
    for (int i = 0; i < 7; i++) d[i] = rtc_recv();
    rtc_write(&G, 0);
    CHECK(d[0] == 0x24 && d[1] == 0x02 && d[2] == 0x29 && d[3] == 4 && d[4] == (0x18 | 0x40) && d[5] == 0x05 && d[6] == 0x09, "horário específico: ano 24, 29/02, quinta (4), 18:05:09 com o bit PM");
    G.clock = (ClockCfg){true, 12 * 3600};
    rtc_write(&G, 0x04); rtc_send(0xA6);
    for (int i = 0; i < 7; i++) d[i] = rtc_recv();
    rtc_write(&G, 0);
    CHECK(d[1] == 0x03 && d[2] == 0x01 && d[3] == 5 && d[4] == 0x01 && d[5] == 0x05, "+12 h passa da meia-noite: 1º de março de 2024, sexta (5), 01:05, sem o bit PM");
    G.clock_now += 3 * 3600 + 55 * 60; /* o tempo real anda: o relógio também */
    rtc_write(&G, 0x04); rtc_send(0xE6);
    uint8_t h3[3];
    for (int i = 0; i < 3; i++) h3[i] = rtc_recv();
    rtc_write(&G, 0);
    CHECK(h3[0] == 0x05 && h3[1] == 0x00, "...e o horário específico segue andando com o tempo real (01:05 + 3h55 = 05:00)");
    G.clock = (ClockCfg){true, -13 * 3600 - 5 * 60 - 9}; G.clock_now = 1709211909;
    rtc_write(&G, 0x04); rtc_send(0xE6);
    for (int i = 0; i < 3; i++) h3[i] = rtc_recv();
    rtc_write(&G, 0);
    CHECK(h3[0] == 0 && h3[1] == 0 && h3[2] == 0, "deslocamento negativo: meia-noite em ponto");
    setenv("TZ", "UTC+3", 1); tzset();
    G.clock = (ClockCfg){false, 0}; /* relógio do PC: hora local (UTC-3) */
    rtc_write(&G, 0x04); rtc_send(0xE6);
    for (int i = 0; i < 3; i++) h3[i] = rtc_recv();
    rtc_write(&G, 0);
    unsetenv("TZ"); tzset();
    CHECK(h3[0] == 0x10 && h3[1] == 0x05 && h3[2] == 0x09, "relógio do PC: a hora local do computador (13:05:09 UTC vira 10:05:09 em UTC-3)");
    { /* relógio emulado (F0.3): o "agora" é a base mais o tempo emulado, não o do PC */
      G.clock = (ClockCfg){true, 0}; G.clock_now = 0; G.clock_emu = true; G.clock_emu_base = 1709211909; G.now = 0; /* 2024-02-29 13:05:09 */
      rtc_write(&G, 0x04); rtc_send(0xE6);
      for (int i = 0; i < 3; i++) h3[i] = rtc_recv();
      rtc_write(&G, 0);
      CHECK(h3[0] == (0x13 | 0x40) && h3[1] == 0x05 && h3[2] == 0x09, "relógio emulado: no instante 0 mostra a base (13:05:09)");
      G.now = (int64_t)(3 * 3600 + 55 * 60) * ARM9_HZ;
      rtc_write(&G, 0x04); rtc_send(0xE6);
      for (int i = 0; i < 3; i++) h3[i] = rtc_recv();
      rtc_write(&G, 0);
      CHECK(h3[0] == (0x17 | 0x40) && h3[1] == 0x00 && h3[2] == 0x09, "...e anda com o tempo emulado (13:05:09 + 3h55 = 17:00:09)");
      G.clock_emu = false; G.now = 0;
    }
    G.clock_now = 0;
    G.clock = (ClockCfg){false, 0};
  }
}

static uint8_t spi_dev(int dev, uint8_t v, bool hold) { return spi_write(&G, v, dev, hold); }
static int tsc_read(uint8_t ctrl) {
  spi_dev(2, ctrl, true);
  int hi = spi_dev(2, 0, true);
  int lo = spi_dev(2, 0, false);
  return (hi << 5) | (lo >> 3);
}

static void spi_tests(void) {
  puts("== SPI: tela de toque");
  reset();
  CHECK(tsc_read(0xD1) == 0 && tsc_read(0x91) == 0xFFF, "sem toque: X lê 0 e Y lê 0xFFF");
  nds_set_touch(&G, true, 128, 96);
  CHECK(tsc_read(0xD1) == 128 * 16 + 8 && tsc_read(0x91) == 96 * 16 + 8, "com toque: leitura = pixel * 16 + 8, igual à calibração do firmware");
  nds_set_touch(&G, true, 0, 0);
  CHECK(tsc_read(0xD1) == 8 && tsc_read(0x91) == 8, "canto superior esquerdo");
  nds_set_touch(&G, true, 255, 191);
  CHECK(tsc_read(0xD1) == 255 * 16 + 8 && tsc_read(0x91) == 191 * 16 + 8, "canto inferior direito");
  nds_set_touch(&G, false, 0, 0);

  /* o mesmo caminho pelos registradores do ARM7 */
  nds_set_touch(&G, true, 64, 32);
  W7H(0x040001C0, 0x8000 | 0x0200 | 0x0800);
  W7H(0x040001C2, 0xD1);
  W7H(0x040001C2, 0);
  int hi = bus7_rd16(&G, 0x040001C2) & 0xFF;
  W7H(0x040001C0, 0x8000 | 0x0200);
  W7H(0x040001C2, 0);
  int lo = bus7_rd16(&G, 0x040001C2) & 0xFF;
  CHECK(((hi << 5) | (lo >> 3)) == 64 * 16 + 8, "SPICNT/SPIDATA do ARM7: sequência de 3 bytes devolve o valor de X");
  CHECK(!(bus7_rd16(&G, 0x040001C0) & 0x80), "transferência concluída: bit de ocupado zerado");

  puts("== SPI: firmware");
  reset();
  spi_dev(1, 0x9F, true);
  CHECK(spi_dev(1, 0, true) == 0x20 && spi_dev(1, 0, true) == 0x40 && spi_dev(1, 0, false) == 0x12, "identificador JEDEC do firmware: 20 40 12");
  spi_dev(1, 0x03, true); spi_dev(1, 0x03, true); spi_dev(1, 0xFE, true); spi_dev(1, 0x00, true);
  CHECK(spi_dev(1, 0, true) == 5 && spi_dev(1, 0, true) == 0 && spi_dev(1, 0, false) == 0, "leitura das configurações do usuário: versão 5");
  uint16_t crc = nds_crc16(G.fw + 0x3FE00, 0x70, 0xFFFF);
  CHECK(G.fw[0x3FE72] == (crc & 0xFF) && G.fw[0x3FE73] == (crc >> 8), "as configurações do usuário têm o CRC16 certo (a BIOS e o SDK conferem)");
  CHECK(nds_crc16((const uint8_t *)"123456789", 9, 0xFFFF) == 0x4B37, "CRC16 do DS (MODBUS): '123456789' = 0x4B37");
  spi_dev(1, 0x05, true);
  CHECK(spi_dev(1, 0, false) == 0, "status: sem escrita habilitada");
  spi_dev(1, 0x0A, true); spi_dev(1, 0x03, true); spi_dev(1, 0xF0, true); spi_dev(1, 0x00, true); spi_dev(1, 0x11, false);
  spi_dev(1, 0x03, true); spi_dev(1, 0x03, true); spi_dev(1, 0xF0, true); spi_dev(1, 0x00, true);
  CHECK(spi_dev(1, 0, false) == 0xFF, "página escrita sem WREN é ignorada");
  spi_dev(1, 0x06, false);
  spi_dev(1, 0x05, true);
  CHECK(spi_dev(1, 0, false) == 2, "WREN liga o bit WEL do status");
  spi_dev(1, 0x0A, true); spi_dev(1, 0x03, true); spi_dev(1, 0xF0, true); spi_dev(1, 0x00, true); spi_dev(1, 0x11, true); spi_dev(1, 0x22, false);
  spi_dev(1, 0x03, true); spi_dev(1, 0x03, true); spi_dev(1, 0xF0, true); spi_dev(1, 0x00, true);
  CHECK(spi_dev(1, 0, true) == 0x11 && spi_dev(1, 0, false) == 0x22, "com WREN, a escrita de página vale e pode ser lida de volta");
  spi_dev(1, 0x05, true);
  CHECK(spi_dev(1, 0, false) == 0, "a escrita desliga o WEL");
}

/* ---------------- Wi-Fi ---------------- */

static uint16_t wr16(uint32_t a) { return (uint16_t)bus7_rd16(&G, a); }

/* auxiliares dos testes do MAC do Wi-Fi: captura dos quadros que vão ao ar e um chip já ligado (estado E3) */
static WifiAirFrame g_cap[8];
static int g_ncap;
static void cap_tx(void *ctx, const WifiAirFrame *f) { (void)ctx; if (g_ncap < 8) g_cap[g_ncap++] = *f; }
static int64_t g_ar_ate;   /* a consulta falsa de até onde o ar é conhecido (o link, nos pilotos) */
static bool ar_falso(void *ctx, int64_t t, bool poll) { (void)ctx; (void)poll; return t <= g_ar_ate; }
#define W_US2C(us) ((int64_t)(((us) * (uint64_t)ARM9_HZ + 999999u) / 1000000u))
static void wifi_up(void) {
  reset();
  G.powcnt2 = 3; G.iflag[1] = 0; G.ie[1] = 0; G.c7.time = 0;
  W7H(0x04808036, 0x0000); W7H(0x04808004, 0x0001); W7H(0x04808040, 0x8001); W7H(0x0480803C, 0x0002);
  wifi_event(&G, G.ev[EV_WIFI]);
  W7H(0x04808030, 0x8000);
  wifi_air_set(&G, cap_tx, NULL); g_ncap = 0;
}
static void put_tx(int hw, int len, int rate, int seed) { /* TXHDR de 12 bytes e o quadro (bytes seed + k) no endereço de meia-palavra hw */
  for (int k = 0; k < 6; k++) G.wifi.ram[hw + k] = 0;
  G.wifi.ram[hw + 4] = (uint16_t)rate; G.wifi.ram[hw + 5] = (uint16_t)len;
  for (int k = 0; k < len; k++) { uint32_t off = (uint32_t)hw * 2 + 12 + (uint32_t)k; uint16_t *h = &G.wifi.ram[off >> 1]; *h = (off & 1) ? (uint16_t)((*h & 0xFF) | (uint16_t)((seed + k) << 8)) : (uint16_t)((*h & 0xFF00) | (uint8_t)(seed + k)); }
}

static const uint8_t M_MY[6] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55}, M_BSS[6] = {0x00, 0x09, 0xBF, 0xAA, 0xBB, 0xCC}, M_OTH[6] = {0x00, 0x09, 0xBF, 0x11, 0x22, 0x33}, M_BC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF},
  M_CMD[6] = {3, 9, 0xBF, 0, 0, 0}, M_REP[6] = {3, 9, 0xBF, 0, 0, 0x10}, M_ACK[6] = {3, 9, 0xBF, 0, 0, 3};
static void rx_prog(const uint8_t *mac, const uint8_t *bss) {   /* programa W_MACADDR e W_BSSID */
  for (int i = 0; i < 3; i++) { W7H(0x04808018 + 2 * i, (uint16_t)(mac[2 * i] | mac[2 * i + 1] << 8)); W7H(0x04808020 + 2 * i, (uint16_t)(bss[2 * i] | bss[2 * i + 1] << 8)); }
}
static void rx_up(const uint8_t *mac, const uint8_t *bss, uint16_t flt, uint16_t flt2) { wifi_up(); rx_prog(mac, bss); W7H(0x048080D0, flt); W7H(0x048080E0, flt2); }
static void rx_frame(WifiAirFrame *f, int64_t t0, unsigned fc, const uint8_t *a1, const uint8_t *a2, const uint8_t *a3, int len, int seq) {
  memset(f, 0, sizeof *f);
  f->t0 = t0; f->channel = 1; f->rate = 2; f->kind = AIR_COMMON; f->preamble_us = 96; f->dur_us = 96 + (uint32_t)len * 4; f->len = (uint16_t)len;
  f->data[0] = (uint8_t)fc; f->data[1] = (uint8_t)(fc >> 8);
  memcpy(f->data + 4, a1, 6); memcpy(f->data + 10, a2, 6); memcpy(f->data + 16, a3, 6);
  f->data[22] = (uint8_t)seq; f->data[23] = (uint8_t)(seq >> 8);
  for (int k = 24; k < len; k++) f->data[k] = (uint8_t)(0xA0 + k);
}
static void rx_run(void) { for (int i = 0; i < 8 && G.ev[EV_WIFI] != INT64_MAX; i++) wifi_event(&G, G.ev[EV_WIFI]); }
/* injeta um quadro, deixa a recepção correr até o fim e devolve W_IF: bit 6 = o chip ouviu (IRQ06), bit 0 = o quadro foi guardado (IRQ00) */
static uint16_t rx_go(int64_t t0, unsigned fc, const uint8_t *a1, const uint8_t *a2, const uint8_t *a3, int len, int seq) {
  WifiAirFrame f; rx_frame(&f, t0, fc, a1, a2, a3, len, seq);
  W7H(0x04808010, 0xFFFF); wifi_air_rx(&G, &f); rx_run();
  return (uint16_t)(wr16(0x04808010) & 0x0041);
}

static void ramw8(uint32_t off, uint8_t v) { uint16_t *h = &G.wifi.ram[(off >> 1) & 0xFFF]; *h = (off & 1) ? (uint16_t)((*h & 0xFF) | (uint16_t)v << 8) : (uint16_t)((*h & 0xFF00) | v); }
static uint8_t ramr8(uint32_t off) { uint16_t h = G.wifi.ram[(off >> 1) & 0xFFF]; return (uint8_t)((off & 1) ? h >> 8 : h); }
static void ram_load(int hw, const WifiAirFrame *f, int rate) { put_tx(hw, f->len, rate, 0); for (int k = 0; k < f->len; k++) ramw8((uint32_t)hw * 2 + 12 + (uint32_t)k, f->data[k]); }   /* TXHDR e o quadro na RAM do chip */
static void ev_step(void) { wifi_event(&G, G.ev[EV_WIFI]); }
static uint16_t wif(void) { return wr16(0x04808010); }

/* ---- duas máquinas no mesmo processo (F2.5 do plano): o ar de uma entrega à outra, sem socket ---- */
static NDS H;   /* a segunda máquina; a G é o pai */
static void air_g_to_h(void *ctx, const WifiAirFrame *f) { (void)ctx; wifi_air_rx(&H, f); }
static void air_h_to_g(void *ctx, const WifiAirFrame *f) { (void)ctx; wifi_air_rx(&G, f); }
static void w7n(NDS *n, uint32_t a, uint16_t v) { bus7_wr16(n, a, v); }
static uint16_t r7n(NDS *n, uint32_t a) { return (uint16_t)bus7_rd16(n, a); }
static void n_ramw8(NDS *n, uint32_t off, uint8_t v) { uint16_t *h = &n->wifi.ram[(off >> 1) & 0xFFF]; *h = (off & 1) ? (uint16_t)((*h & 0xFF) | (uint16_t)v << 8) : (uint16_t)((*h & 0xFF00) | v); }
static uint8_t n_ramr8(NDS *n, uint32_t off) { uint16_t h = n->wifi.ram[(off >> 1) & 0xFFF]; return (uint8_t)((off & 1) ? h >> 8 : h); }
static void n_put(NDS *n, int hw, const WifiAirFrame *f, int rate) {   /* TXHDR e quadro na RAM do chip */
  for (int k = 0; k < 6; k++) n->wifi.ram[hw + k] = 0;
  n->wifi.ram[hw + 4] = (uint16_t)rate; n->wifi.ram[hw + 5] = f->len;
  for (int k = 0; k < f->len; k++) n_ramw8(n, (uint32_t)hw * 2 + 12 + (uint32_t)k, f->data[k]);
}
static void chip_up_n(NDS *n, int profile, const uint8_t *mac, const uint8_t *bss, uint16_t aid, uint16_t flt) {
  if (n->g3.vram[0]) g3_free(n); /* o G vem de um reset() com o 3D alocado: zerar sem liberar vazava (LeakSanitizer) */
  memset(n, 0, sizeof *n);
  n->profile = profile;
  for (int i = 0; i < EV_COUNT; i++) n->ev[i] = INT64_MAX;
  wifi_reset(n); fw_init(n);
  prog_canal(n, 1);
  n->powcnt2 = 3;
  w7n(n, 0x04808036, 0x0000); w7n(n, 0x04808004, 0x0001); w7n(n, 0x04808040, 0x8001); w7n(n, 0x0480803C, 0x0002);
  wifi_event(n, n->ev[EV_WIFI]);
  for (int i = 0; i < 3; i++) { w7n(n, 0x04808018 + 2 * i, (uint16_t)(mac[2 * i] | mac[2 * i + 1] << 8)); w7n(n, 0x04808020 + 2 * i, (uint16_t)(bss[2 * i] | bss[2 * i + 1] << 8)); }
  w7n(n, 0x04808052, 0x4200); w7n(n, 0x048080D0, flt); w7n(n, 0x048080BC, 7); w7n(n, 0x04808028, aid); w7n(n, 0x04808030, 0x8000);
}
static void pair_run(void) {   /* os eventos dos dois chips em ordem de tempo, até nenhum ter mais nada */
  for (int g = 0; g < 400; g++) {
    int64_t a = G.ev[EV_WIFI], b = H.ev[EV_WIFI];
    if (a == INT64_MAX && b == INT64_MAX) break;
    if (a <= b) wifi_event(&G, a); else wifi_event(&H, b);
  }
}
static uint8_t ring_byte(NDS *n, unsigned wr_before, unsigned off) {   /* o byte `off` do quadro que começou em wr_before (meias-palavras) no anel, depois do RXHDR de 12 bytes */
  unsigned hw = wr_before + 6 + off / 2;
  while (hw >= 0x100) hw -= 0x100;                 /* o anel do teste vai de 0 a 0x100 meias-palavras (BEGIN 4000, END 4200), longe dos quadros a transmitir */
  return (uint8_t)((off & 1) ? n->wifi.ram[hw] >> 8 : n->wifi.ram[hw] & 0xFF);
}
/* 100 rodadas do ciclo multijogador entre um pai e um filho, com dados que mudam a cada rodada, e uma 101ª com o filho ausente. Devolve um resumo dos dados trocados. */
static uint32_t pair_test(int *erros) {
  static const uint8_t PAR[6] = {0x00, 0x09, 0xBF, 0xAA, 0xBB, 0xCC}, FIL[6] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55};
  chip_up_n(&G, 1, PAR, PAR, 0, 0x0000); chip_up_n(&H, 2, FIL, PAR, 1, 0x0080);
  G.wifi.mac.air_tx = air_g_to_h; H.wifi.mac.air_tx = air_h_to_g;
  uint32_t resumo = 2166136261u;
  int64_t t = 300000;
  *erros = 0;
  for (int r = 0; r < 101; r++) {
    WifiAirFrame c, y;
    bool ausente = r == 100;
    rx_frame(&c, 0, 0x0228, M_CMD, M_BSS, M_BSS, 68, 0); c.data[24] = 0x06; c.data[25] = 0x01; c.data[26] = 0x02; c.data[27] = 0x00;
    for (int k = 28; k < 64; k++) c.data[k] = (uint8_t)(r * 3 + k);
    rx_frame(&y, 0, 0x0108, M_BSS, M_MY, M_REP, 40, 0);
    for (int k = 24; k < 36; k++) y.data[k] = (uint8_t)(r * 7 + k);
    w7n(&H, 0x04808028, ausente ? 0 : 1);
    n_put(&G, 0x100, &c, 0x14); n_put(&H, 0x180, &y, 0x14);
    w7n(&H, 0x04808094, 0x8180);
    w7n(&G, 0x04808010, 0xFFFF); w7n(&H, 0x04808010, 0xFFFF);
    unsigned wg = r7n(&G, 0x04808054), wh = r7n(&H, 0x04808054);
    G.c7.time = t; H.c7.time = t;
    w7n(&G, 0x048080C4, 0x0106); w7n(&G, 0x04808118, 158); w7n(&G, 0x04808090, 0x8100); w7n(&G, 0x048080AE, 0x0002);
    pair_run();
    if (getenv("PAIR_DEBUG") && r == 0) printf("  H: IF=%04X wr=%u tstate=%d rep_on=%d rep_empty=%d mask-bit=%u | G: IF=%04X tstate=%d replied=%04X mask=%04X T=%u\n", r7n(&H, 0x04808010), r7n(&H, 0x04808054), H.wifi.tstate, H.wifi.mac.rep_on, H.wifi.mac.rep_empty, 0u, r7n(&G, 0x04808010), G.wifi.tstate, G.wifi.mac.mp_replied, G.wifi.mac.mp_mask, G.wifi.mac.mp_T);
    bool pai_ok = n_ramr8(&G, 0x200) == (ausente ? 5 : 1) && (r7n(&G, 0x04808010) & 0x1000) && n_ramr8(&G, 0x202) == (ausente ? 2 : 0);
    if (!pai_ok) { (*erros)++; if (getenv("PAIR_DEBUG") && *erros < 6) printf("  r=%d pai: TXHDR0=%u TXHDR2=%u IF=%04X\n", r, n_ramr8(&G, 0x200), n_ramr8(&G, 0x202), r7n(&G, 0x04808010)); }
    if (!ausente) {
      for (int k = 24; k < 36; k++) { uint8_t v = ring_byte(&G, wg, (unsigned)k); if (v != y.data[k]) { (*erros)++; if (getenv("PAIR_DEBUG") && *erros < 6) printf("  r=%d pai k=%d v=%02X esperado=%02X wg=%u\n", r, k, v, y.data[k], wg); } resumo = (resumo ^ v) * 16777619u; }   /* o pai recebeu a resposta do filho */
      for (int k = 28; k < 64; k++) { uint8_t v = ring_byte(&H, wh, (unsigned)k); if (v != c.data[k]) { (*erros)++; if (getenv("PAIR_DEBUG") && *erros < 6) printf("  r=%d filho k=%d v=%02X esperado=%02X wh=%u\n", r, k, v, c.data[k], wh); } resumo = (resumo ^ v) * 16777619u; }   /* o filho recebeu o comando do pai */
      if (!(r7n(&G, 0x04808010) & 0x0001) || !(r7n(&H, 0x04808010) & 0x0001)) { (*erros)++; if (getenv("PAIR_DEBUG") && *erros < 6) printf("  r=%d IRQ00 G=%04X H=%04X\n", r, r7n(&G, 0x04808010), r7n(&H, 0x04808010)); }                                   /* IRQ00 nos dois */
    } else {
      uint16_t cs = r7n(&G, 0x048081D0);                                               /* W_CMD_STAT: uma falta do filho 1 (zera ao ler) */
      if (cs != 0x0100) (*erros)++;
      resumo = (resumo ^ cs) * 16777619u;
    }
    w7n(&G, 0x0480805A, r7n(&G, 0x04808054)); w7n(&H, 0x0480805A, r7n(&H, 0x04808054));   /* o programa lê tudo e avança o READCSR */
    t += 400000;
  }
  resumo = (resumo ^ r7n(&G, 0x04808210)) * 16777619u; resumo = (resumo ^ r7n(&H, 0x04808210)) * 16777619u;
  return resumo;
}

/* ---- N9 (TM-MP3): o ciclo multijogador de um pai com TRÊS filhos (AIDs 1 a 3), quatro máquinas no mesmo processo ---- */
static NDS H2, H3;
static NDS *const KID[3] = {&H, &H2, &H3};
static void air_g_to_kids(void *ctx, const WifiAirFrame *f) { (void)ctx; for (int i = 0; i < 3; i++) wifi_air_rx(KID[i], f); }   /* o CMD chega aos três */
static void air_kid_to_g(void *ctx, const WifiAirFrame *f) { (void)ctx; wifi_air_rx(&G, f); }                                     /* a resposta de um filho só interessa ao pai */
static void quad_run(void) {   /* os eventos dos quatro chips em ordem de tempo, até nenhum ter mais nada */
  NDS *p[4] = {&G, &H, &H2, &H3};
  for (int g = 0; g < 1200; g++) {
    int64_t best = INT64_MAX; int bi = -1;
    for (int i = 0; i < 4; i++) if (p[i]->ev[EV_WIFI] < best) { best = p[i]->ev[EV_WIFI]; bi = i; }
    if (bi < 0) break;
    wifi_event(p[bi], best);
  }
}
static bool ring_has(NDS *n, const uint8_t *sig, int len) {   /* a sequência sig está em algum ponto do anel (512 bytes, circular) */
  uint8_t lin[512 + 16];
  for (int i = 0; i < 512 + len; i++) { unsigned off = (unsigned)i % 512; uint16_t h = n->wifi.ram[off >> 1]; lin[i] = (uint8_t)((off & 1) ? h >> 8 : h); }
  for (int i = 0; i < 512; i++) if (!memcmp(lin + i, sig, (size_t)len)) return true;
  return false;
}
/* 100 rodadas: 80 com os três presentes (as respostas chegam na ordem dos AIDs, cada uma nos dados da rodada) e nas 20 últimas, em ciclo, o filho 2, o 3, o 1 e os três ausentes e uma rodada normal de novo.
 * Confere o TXHDR do CMD (0001, ou 0005 se alguém faltou), o TXHDR[02h] (os filhos que faltaram, um bit por AID), o W_CMD_STAT (um byte por filho), as respostas no anel do pai e o CMD no anel dos três. */
static uint32_t trio_test(int *erros) {
  static const uint8_t PAR[6] = {0x00, 0x09, 0xBF, 0xAA, 0xBB, 0xCC};
  static const uint8_t FIL[3][6] = {{0x00, 0x11, 0x22, 0x33, 0x44, 0x55}, {0x00, 0x11, 0x22, 0x33, 0x44, 0x66}, {0x00, 0x11, 0x22, 0x33, 0x44, 0x77}};
  static const uint8_t AUSC[5] = {0x04, 0x08, 0x02, 0x0E, 0x00};   /* bit a = o filho de AID a falta: o 2, o 3, o 1, os três e ninguém */
  chip_up_n(&G, 1, PAR, PAR, 0, 0x0000);
  for (int i = 0; i < 3; i++) { chip_up_n(KID[i], 2 + i, FIL[i], PAR, (uint16_t)(i + 1), 0x0080); KID[i]->wifi.mac.air_tx = air_kid_to_g; }
  G.wifi.mac.air_tx = air_g_to_kids;
  uint32_t resumo = 2166136261u;
  int64_t t = 300000;
  *erros = 0;
  for (int r = 0; r < 100; r++) {
    unsigned aus = r < 80 ? 0 : AUSC[(r - 80) % 5];                                    /* 80 rodadas com os três e, nas 20 últimas, as faltas em ciclo (entram e saem) */
    WifiAirFrame c, y[3];
    rx_frame(&c, 0, 0x0228, M_CMD, M_BSS, M_BSS, 68, 0); c.data[24] = 0x06; c.data[25] = 0x01; c.data[26] = 0x0E; c.data[27] = 0x00;
    for (int k = 28; k < 64; k++) c.data[k] = (uint8_t)(r * 3 + k);
    n_put(&G, 0x100, &c, 0x14);
    unsigned wk[3];
    for (int i = 0; i < 3; i++) {
      rx_frame(&y[i], 0, 0x0108, M_BSS, M_MY, M_REP, 40, 0);
      for (int k = 24; k < 36; k++) y[i].data[k] = (uint8_t)(r * 7 + k + 40 * i + 1);
      w7n(KID[i], 0x04808028, (aus >> (i + 1)) & 1 ? 0 : (uint16_t)(i + 1));
      n_put(KID[i], 0x180, &y[i], 0x14);
      w7n(KID[i], 0x04808094, 0x8180);
      w7n(KID[i], 0x04808010, 0xFFFF);
      wk[i] = r7n(KID[i], 0x04808054);
      KID[i]->c7.time = t;
    }
    w7n(&G, 0x04808010, 0xFFFF);
    G.c7.time = t;
    w7n(&G, 0x048080C4, 0x0106); w7n(&G, 0x04808118, 200); w7n(&G, 0x04808090, 0x8100); w7n(&G, 0x048080AE, 0x0002);
    quad_run();
    bool pai_ok = n_ramr8(&G, 0x200) == (aus ? 5 : 1) && (r7n(&G, 0x04808010) & 0x1000) && n_ramr8(&G, 0x202) == aus;
    if (!pai_ok) { (*erros)++; if (getenv("PAIR_DEBUG") && *erros < 6) printf("  r=%d pai: TXHDR0=%u TXHDR2=%u esperado %u IF=%04X\n", r, n_ramr8(&G, 0x200), n_ramr8(&G, 0x202), aus, r7n(&G, 0x04808010)); }
    uint16_t cs[2] = {r7n(&G, 0x048081D0), r7n(&G, 0x048081D2)};                       /* W_CMD_STAT: um byte por filho (zera ao ler) */
    for (int a = 1; a <= 3; a++) {
      unsigned v = (cs[a / 2] >> ((a & 1) * 8)) & 0xFF;
      if (v != ((aus >> a) & 1)) { (*erros)++; if (getenv("PAIR_DEBUG") && *erros < 6) printf("  r=%d W_CMD_STAT do filho %d = %u, esperado %u\n", r, a, v, (aus >> a) & 1); }
    }
    resumo = (resumo ^ cs[0]) * 16777619u; resumo = (resumo ^ cs[1]) * 16777619u;
    for (int i = 0; i < 3; i++) {
      bool presente = !((aus >> (i + 1)) & 1);
      if (presente && !ring_has(&G, y[i].data + 24, 12)) { (*erros)++; if (getenv("PAIR_DEBUG") && *erros < 6) printf("  r=%d a resposta do filho %d não está no anel do pai\n", r, i + 1); }
      if (!presente && ring_has(&G, y[i].data + 24, 12)) { (*erros)++; if (getenv("PAIR_DEBUG") && *erros < 6) printf("  r=%d o filho %d faltou mas a resposta dele está no anel do pai\n", r, i + 1); }
      for (int k = 28; k < 64; k++) { uint8_t v = ring_byte(KID[i], wk[i], (unsigned)k); if (v != c.data[k]) { (*erros)++; if (getenv("PAIR_DEBUG") && *erros < 6) printf("  r=%d filho %d: CMD k=%d v=%02X esperado=%02X\n", r, i + 1, k, v, c.data[k]); break; } }
    }
    w7n(&G, 0x0480805A, r7n(&G, 0x04808054));
    for (int i = 0; i < 3; i++) w7n(KID[i], 0x0480805A, r7n(KID[i], 0x04808054));
    t += 600000;
  }
  resumo = (resumo ^ r7n(&G, 0x04808210)) * 16777619u;
  for (int i = 0; i < 3; i++) resumo = (resumo ^ r7n(KID[i], 0x04808210)) * 16777619u;
  return resumo;
}

static void wifi_tests(void) {
  puts("== Wi-Fi (sem rede)");
  reset();
  G.powcnt2 = 1;
  W7H(0x04808018, 0x1234);
  CHECK(wr16(0x04808000) == 0 && wr16(0x04808018) == 0, "com a energia do Wi-Fi desligada (POWCNT2 bit 1), os registradores leem zero e ignoram escritas");
  G.powcnt2 = 3;
  CHECK(wr16(0x04808000) == 0xC340 && wr16(0x04800000) == 0xC340, "ID do chip (DS Lite) em 0x04808000 e no espelho 0x04800000");
  W7H(0x04808000, 0x1111);
  CHECK(wr16(0x04808000) == 0xC340, "o ID é só de leitura");
  W7H(0x04808006, 0xFFFF); W7H(0x0480802A, 0xFFFF); W7H(0x04808018, 0xFFFF); W7H(0x04808132, 0xFFFF);
  CHECK(wr16(0x04808006) == 0x007F && wr16(0x0480802A) == 0x07FF && wr16(0x04808018) == 0xFFFF && wr16(0x04808132) == 0x8FFF, "registradores com máscara: só os bits escrevíveis ficam (a biblioteca WL confere isso)");
  W7H(0x04804010, 0xBEEF);
  CHECK(wr16(0x04804010) == 0xBEEF && wr16(0x0480C010) == 0xBEEF && wr16(0x04806010) == 0, "RAM de 8 KB em 0x04804000, espelhada em 0x0480C000; a faixa seguinte é vazia");
  CHECK(wr16(0x04802000) == 0xFFFF, "a faixa entre os registradores e a RAM lê 0xFFFF");

  /* banda base: escrever 0x5000|índice grava o valor de 0x0480815A; ler 0x6000|índice devolve em 0x0480815C */
  W7H(0x0480815A, 0xA5); W7H(0x04808158, 0x5001);
  W7H(0x04808158, 0x6001);
  CHECK(wr16(0x0480815E) == 0 && wr16(0x0480815C) == 0xA5, "banda base: escrita e leitura de um registrador comum, sem ocupação");
  W7H(0x04808158, 0x6000);
  CHECK(wr16(0x0480815C) == 0x6D, "o registrador 0 da banda base é a identificação (0x6D)");
  W7H(0x0480815A, 0xFF); W7H(0x04808158, 0x5000); W7H(0x04808158, 0x6000);
  CHECK(wr16(0x0480815C) == 0x6D, "e registradores fixos da banda base ignoram escrita");
  W7H(0x0480815A, 0x77); W7H(0x04808158, 0x5013); W7H(0x04808158, 0x6013);
  CHECK(wr16(0x0480815C) == 0x77, "o 0x13 não é fixo e guarda o valor");

  /* interrupções: IF zera escrevendo 1 */
  G.wifi.io[0x010 >> 1] = 0x00C1;
  W7H(0x04808010, 0x0041);
  CHECK(wr16(0x04808010) == 0x0080, "W_IF: escrever 1 apaga o bit");

  /* passo 1 da ficha do chip (docs/analise-referencias-2026-10-18/ds-wifi/ficha-chip-wifi.md, tabela 2.2): valores ao ligar, máscaras, só leitura, só escrita */
  reset(); G.powcnt2 = 3;
  CHECK(wr16(0x04808036) == 0x0001 && wr16(0x04808038) == 0x0003 && wr16(0x0480802C) == 0x0707 && wr16(0x0480808C) == 0x0064 && wr16(0x048080D0) == 0x0401 && wr16(0x048080DA) == 0x0602,
        "valores ao ligar: W_POWER_US 0001, W_POWER_TX 0003, W_TX_RETRYLIMIT 0707, W_BEACONINT 0064, W_RXFILTER 0401, W_RX_LEN_CROP 0602");
  CHECK(wr16(0x0480819C) == 0x0004 && wr16(0x04808214) == 0x0009 && wr16(0x048080B0) == 0x0010 && wr16(0x04808134) == 0xFFFF && wr16(0x04808158) == 0,
        "valores ao ligar: W_RF_PINS 0004, W_RF_STATUS 0009, W_TXREQ_READ 0010, W_POST_BEACON FFFF; W_BB_CNT só escrita lê 0");
  W7H(0x04808028, 0xFFFF); W7H(0x04808056, 0xFFFF); W7H(0x04808008, 0xFFFF); W7H(0x04808064, 0xFFFF);
  CHECK(wr16(0x04808028) == 0x000F && wr16(0x04808056) == 0x0FFF && wr16(0x04808008) == 0xFFFF && wr16(0x04808064) == 0x0FFF, "máscaras: W_AID_LOW 000F, W_RXBUF_WR_ADDR 0FFF, W_TXSTATCNT FFFF, W_RXBUF_GAPDISP 0FFF");
  W7H(0x04808054, 0x1234); W7H(0x048080B0, 0xFFFF); W7H(0x04808214, 0x1234); W7H(0x0480819C, 0x1234);
  CHECK(wr16(0x04808054) == 0 && wr16(0x048080B0) == 0x0010 && wr16(0x04808214) == 0x0009 && wr16(0x0480819C) == 0x0004, "só leitura ignora a escrita: W_RXBUF_WRCSR, W_TXREQ_READ, W_RF_STATUS, W_RF_PINS");
  W7H(0x048080AC, 0xFFFF); W7H(0x048080AE, 0x0008);
  CHECK(wr16(0x048080AC) == 0 && wr16(0x048080AE) == 0, "só escrita (W_TXREQ_RESET, W_TXREQ_SET) lê 0 e não guarda");
  W7H(0x048080BC, 0x0007);
  CHECK(wr16(0x048080BC) == 0x0003, "W_PREAMBLE: o bit 2 (preâmbulo curto) só se escreve; a leitura devolve os bits 0 e 1");
  W7H(0x04808004, 0xFFFF);
  CHECK(wr16(0x04808004) == 0x9FFF, "W_MODE_RST: os bits 0 a 12 e 15 guardam; os bits 13 e 14 são efeitos só de escrita");

  /* passo 2: W_IF, W_IE, W_IF_SET e a regra da borda da linha IRQ_WIFI (ficha 3.0) */
  reset(); G.powcnt2 = 3; G.iflag[1] = 0; G.ie[1] = 0;
  W7H(0x04808012, 0x0001); W7H(0x0480821C, 0x0001);
  CHECK(wr16(0x04808010) == 0x0001 && wr16(0x0480821C) == 0x0001 && ((G.iflag[1] >> IRQ_WIFI) & 1), "W_IF_SET liga o bit sem efeito colateral e, com o bit em W_IE, levanta a linha IRQ_WIFI do ARM7 (bit 24)");
  G.iflag[1] = 0; /* o programa limpa o IF.24 com W_IF AND W_IE ainda diferente de zero */
  W7H(0x0480821C, 0x0001);
  CHECK(!((G.iflag[1] >> IRQ_WIFI) & 1), "regra da borda: com W_IF AND W_IE ainda diferente de zero, outro evento não levanta a linha");
  W7H(0x04808010, 0x0001); W7H(0x0480821C, 0x0001);
  CHECK(wr16(0x04808010) == 0x0001 && ((G.iflag[1] >> IRQ_WIFI) & 1), "...e depois de zerar W_IF o próximo evento levanta a linha de novo (limpar nunca levanta)");
  reset(); G.powcnt2 = 3; G.iflag[1] = 0; G.ie[1] = 0;
  W7H(0x0480821C, 0x0002);
  CHECK(wr16(0x04808010) == 0x0002 && !((G.iflag[1] >> IRQ_WIFI) & 1), "sem o bit em W_IE, o evento fica em W_IF e não levanta a linha");
  W7H(0x04808012, 0x0002);
  CHECK(((G.iflag[1] >> IRQ_WIFI) & 1), "escrever W_IE também é uma borda: W_IF AND W_IE passou de zero a diferente de zero");
  G.iflag[1] = 0; W7H(0x04808010, 0x0002); W7H(0x04808012, 0xFFFF); W7H(0x0480821C, 0x0400);
  CHECK(wr16(0x04808010) == 0 && !((G.iflag[1] >> IRQ_WIFI) & 1), "o bit 10 de W_IF não existe: nem W_IF_SET o liga");

  /* passo 3: energia do transceptor (ficha 3.a) */
  reset(); G.powcnt2 = 3; G.iflag[1] = 0; G.ie[1] = 0; G.c7.time = 1000;
  CHECK(wr16(0x0480803C) == 0x0200 && wr16(0x0480819C) == 0x0004 && wr16(0x04808214) == 0x0009, "E0 (recém-ligado): W_POWERSTATE 0200, W_RF_PINS 0004, W_RF_STATUS 0009");
  W7H(0x04808036, 0x0000); W7H(0x0480803C, 0x0002);
  CHECK(wr16(0x0480803C) == 0x0202 && G.ev[EV_WIFI] == INT64_MAX, "o pedido de ligar antes de W_MODE_RST.0 subir não vale: continua desligado e nada é agendado");
  W7H(0x04808004, 0x0001);
  CHECK(wr16(0x0480819C) == 0x0046 && wr16(0x04808214) == 0x0009, "W_MODE_RST.0 sobe: E1 (desligado), W_RF_PINS 0046");
  W7H(0x04808012, 0x0800); W7H(0x0480803C, 0x0002);
  CHECK(wr16(0x0480803C) == 0x0300 && ((G.iflag[1] >> IRQ_WIFI) & 1) && (wr16(0x04808010) & 0x0800), "pedido de ligar com o relógio do chip ligado e W_MODE_RST.0 = 1: E2 (ligando, W_POWERSTATE 0300) e IRQ11 no pedido");
  CHECK(G.ev[EV_WIFI] == 1000 + 137273 && wr16(0x0480819C) == 0x0046, "o transceptor fica pronto 2.048 µs depois (137.273 ciclos do ARM9) e até lá W_RF_PINS segue 0046");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x0480803C) == 0x0000 && wr16(0x0480819C) == 0x0084 && wr16(0x04808214) == 0x0001, "pronto: E3 (recepção ociosa): W_POWERSTATE 0000, W_RF_PINS 0084 (RX.ON), W_RF_STATUS 0001");
  W7H(0x04808040, 0x8001);
  CHECK(wr16(0x0480803C) == 0x0200 && wr16(0x0480819C) == 0x0046 && wr16(0x04808214) == 0x0009, "W_POWERFORCE = 8001 desliga o transceptor na hora (E1)");
  W7H(0x0480803C, 0x0002); W7H(0x04808040, 0x8001);
  CHECK(G.ev[EV_WIFI] == INT64_MAX && wr16(0x0480803C) == 0x0200, "desligar durante o \"ligando\" cancela a espera");
  W7H(0x04808036, 0x0001); W7H(0x0480803C, 0x0002);
  CHECK(wr16(0x0480803C) == 0x0202 && G.ev[EV_WIFI] == INT64_MAX, "com o relógio do chip parado (W_POWER_US = 1) o pedido de ligar não vale");
  W7H(0x04808036, 0x0000); W7H(0x0480803C, 0x0002); wifi_event(&G, G.ev[EV_WIFI]);
  W7H(0x04808004, 0x0000);
  CHECK(wr16(0x0480803C) == 0x0200 && wr16(0x0480819C) == 0x0046, "W_MODE_RST.0 cai: o transceptor é forçado a desligar");

  /* passo 4: contador de µs, viradas de "ms", beacon, IRQ13/14/15 e W_CMD_COUNT (ficha 3.b) */
#define US2C(us) ((int64_t)(((us) * (uint64_t)ARM9_HZ + 999999u) / 1000000u)) /* o ciclo do ARM9 em que o contador chega a us */
  reset(); G.powcnt2 = 3; G.iflag[1] = 0; G.ie[1] = 0; G.c7.time = 0;
  W7H(0x04808036, 0x0000); W7H(0x048080E8, 0x0001);
  G.c7.time = ARM9_HZ; /* 1 s depois */
  CHECK(wr16(0x048080F8) == 0x4240 && wr16(0x048080FA) == 0x000F && wr16(0x048080FC) == 0 && wr16(0x048080FE) == 0, "W_US_COUNT é calculado na leitura: 1 s depois de ligar vale 1.000.000 µs (000F4240)");
  W7H(0x048080F8, 0x1000);
  CHECK(wr16(0x048080F8) == 0x1000 && wr16(0x048080FA) == 0x000F, "escrever uma parte do contador troca só essa parte na hora");
  G.c7.time += ARM9_HZ;
  W7H(0x04808036, 0x0001);
  uint16_t cont = wr16(0x048080F8);
  G.c7.time += ARM9_HZ;
  CHECK(cont == 0x1000 + 0x4240 && wr16(0x048080F8) == cont, "o relógio do chip parado (W_POWER_US = 1) congela o contador");
  reset(); G.powcnt2 = 3; G.c7.time = 0;
  W7H(0x04808036, 0x0000); W7H(0x048080E8, 0x0000); G.c7.time = ARM9_HZ;
  CHECK(wr16(0x048080F8) == 0, "com W_US_COUNTCNT.0 = 0 o contador não anda");

  reset(); G.powcnt2 = 3; G.iflag[1] = 0; G.ie[1] = 0; G.c7.time = 0;
  W7H(0x04808036, 0x0000); W7H(0x0480808C, 3); W7H(0x0480811C, 3); W7H(0x04808110, 512); W7H(0x04808012, 0xE000);
  CHECK(G.ev[EV_WIFI] == INT64_MAX, "sem W_US_COUNTCNT e W_US_COMPARECNT, nada é agendado (custo zero)");
  W7H(0x048080E8, 1); W7H(0x048080EA, 1);
  CHECK(G.ev[EV_WIFI] == US2C(1024), "com o beacon armado, a primeira virada de \"ms\" (1.024 µs) é agendada");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x0480811C) == 2 && wr16(0x04808134) == 0xFFFE && wr16(0x04808010) == 0 && G.ev[EV_WIFI] == US2C(2048), "1ª virada: W_BEACON_COUNT 3 para 2 e W_POST_BEACON FFFF para FFFE, sem interrupção");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x0480811C) == 1 && G.ev[EV_WIFI] == US2C(2560), "2ª virada: W_BEACON_COUNT 1; o próximo evento é a IRQ15 (W_PRE_BEACON = 512 µs antes da IRQ14)");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x04808010) == 0x8000 && G.ev[EV_WIFI] == US2C(3072), "IRQ15 sai 512 µs antes da IRQ14 (em 2.560 µs)");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x04808010) == 0xC000 && wr16(0x0480811C) == 3 && wr16(0x04808134) == 0xFFFF && ((G.iflag[1] >> IRQ_WIFI) & 1), "IRQ14: W_BEACON_COUNT recarrega de W_BEACONINT (3), W_POST_BEACON volta a FFFF e a linha IRQ_WIFI sobe");
  G.c7.time = US2C(3072); /* o ARM7 está no instante da IRQ14 */
  W7H(0x04808134, 1); W7H(0x04808010, 0xC000); G.iflag[1] = 0;
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x04808134) == 0 && (wr16(0x04808010) & 0x2000), "W_POST_BEACON chega a 0 na virada: IRQ13 (não depende de W_US_COMPARECNT)");
  W7H(0x048080EA, 3); /* o bit 1 força a IRQ14 agora */
  CHECK((wr16(0x04808010) & 0x4000) && wr16(0x048080EA) == 1, "W_US_COMPARECNT.1 força a IRQ14 e não fica guardado");
  W7H(0x04808010, 0xFFFF); W7H(0x048080EA, 0); W7H(0x048080EA, 2);
  CHECK(!(wr16(0x04808010) & 0x4000), "a IRQ14 só sai com W_US_COMPARECNT.0 = 1 (nem a forçada sai sem ele)");

  reset(); G.powcnt2 = 3; G.c7.time = 0;
  W7H(0x04808036, 0x0000); W7H(0x04808118, 100); /* 100 passos de 10 µs */
  G.c7.time = 1341; /* 20 µs depois */
  CHECK(wr16(0x04808118) == 98, "W_CMD_COUNT decrementa a cada 10 µs (100 passos, 20 µs depois: 98)");
  G.c7.time = ARM9_HZ;
  CHECK(wr16(0x04808118) == 0, "...e para em 0");

  /* o acerto do comparador começa o período do beacon: a biblioteca do jogo só escreve W_BEACONINT e o comparador, nunca W_BEACON_COUNT (descoberto no teste de duas janelas) */
  reset(); G.powcnt2 = 3; G.iflag[1] = 0; G.ie[1] = 0; G.c7.time = 0;
  W7H(0x04808036, 0x0000); W7H(0x0480808C, 5); W7H(0x048080F2, 0); W7H(0x048080F4, 0); W7H(0x048080F6, 0); W7H(0x048080F0, 0x0C01);   /* intervalo de 5 ms; comparador em 3 ms com o bloqueio ligado */
  W7H(0x048080E8, 1); W7H(0x048080EA, 1);
  wifi_event(&G, G.ev[EV_WIFI]); wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(!(wr16(0x04808010) & 0x4000) && wr16(0x0480811C) == 0, "antes de o comparador bater não há IRQ14 e W_BEACON_COUNT segue em 0");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK((wr16(0x04808010) & 0x4000) && wr16(0x0480811C) == 5, "o comparador bateu (3 ms): IRQ14 e W_BEACON_COUNT recarrega com W_BEACONINT (5)");
  W7H(0x04808010, 0xFFFF);
  for (int i = 0; i < 4; i++) wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(!(wr16(0x04808010) & 0x4000) && wr16(0x0480811C) == 1, "o período seguinte conta 5 ms: depois de 4 viradas ainda não há IRQ14");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK((wr16(0x04808010) & 0x4000) && wr16(0x0480811C) == 5, "...e na 5ª sai a IRQ14 (o beacon se repete a cada W_BEACONINT)");
  /* a semente do gerador aleatório depende do perfil: duas janelas do mesmo jogo não sorteiam a mesma sequência */
  reset(); G.profile = 1; wifi_reset(&G); G.powcnt2 = 3; uint16_t sorteio1 = wr16(0x04808044);
  reset(); G.profile = 2; wifi_reset(&G); G.powcnt2 = 3; uint16_t sorteio2 = wr16(0x04808044);
  CHECK(sorteio1 != sorteio2 && sorteio1 != 0 && sorteio2 != 0, "o primeiro W_RANDOM do perfil 2 é diferente do do perfil 1 (sementes por perfil)");

  /* passo 13: VCOUNT aceita escrita (ARM9 e ARM7) e o valor novo vale no começo da linha seguinte (ficha 3.j) */
  reset(); G.line = 100; G.ev[EV_LINE] = G.now + LINE_CYCLES;
  bus7_wr16(&G, 0x04000006, 210);
  CHECK(G.line == 100 && bus7_rd16(&G, 0x04000006) == 100, "escrever VCOUNT não muda a linha na hora");
  nds_ev_line(&G, G.ev[EV_LINE]);
  CHECK(G.line == 211, "...no começo da linha seguinte a contagem passa a ser o valor escrito mais 1 (210 + 1; ARM7, 16 bits)");
  nds_ev_line(&G, G.ev[EV_LINE]);
  CHECK(G.line == 212, "...e a contagem segue dali");
  bus9_wr16(&G, 0x04000006, 5);
  nds_ev_line(&G, G.ev[EV_LINE]);
  CHECK(G.line == 6, "o ARM9 também escreve VCOUNT (5 + 1)");
  bus9_wr16(&G, 0x04000006, 300);
  nds_ev_line(&G, G.ev[EV_LINE]);
  CHECK(G.line == 7, "um valor fora da faixa (maior que 262) é ignorado");
  G.line = 203; bus7_wr16(&G, 0x04000006, 203); nds_ev_line(&G, G.ev[EV_LINE]);
  CHECK(G.line == 204, "escrever o valor que o VCOUNT já tem não muda nada (o que a WM dos jogos faz)");

  /* passo 5: portas de dados do anel de recepção e do buffer de transmissão (ficha 3.d e 3.e) */
  reset(); G.powcnt2 = 3; G.iflag[1] = 0; G.ie[1] = 0; G.c7.time = 0;
  for (int i = 0; i < 8; i++) G.wifi.ram[(0x0100 >> 1) + i] = (uint16_t)(0xA000 + i); /* RAM do chip em 0x4100 (índice 0x80) */
  W7H(0x04808050, 0x4100); W7H(0x04808052, 0x4110); W7H(0x04808058, 0x0100); W7H(0x0480805C, 2); W7H(0x04808012, 0x0200);
  uint16_t r0 = wr16(0x04808060), r1 = wr16(0x04808060);
  CHECK(r0 == 0xA000 && r1 == 0xA001 && wr16(0x04808058) == 0x0104 && wr16(0x0480805C) == 0, "W_RXBUF_RD_DATA lê em W_RXBUF_RD_ADDR e anda 2; W_RXBUF_COUNT decrementa a cada leitura");
  CHECK((wr16(0x04808010) & 0x0200) && ((G.iflag[1] >> IRQ_WIFI) & 1), "IRQ09 (Rxbuf Count Expired) quando W_RXBUF_COUNT chega a 0");
  uint16_t r2 = wr16(0x04808060);
  CHECK(r2 == 0xA002 && wr16(0x0480805C) == 0, "depois de 0, W_RXBUF_COUNT fica em 0 e a leitura continua andando");
  W7H(0x04808058, 0x010C); (void)wr16(0x04808060); (void)wr16(0x04808060);
  CHECK(wr16(0x04808058) == 0x0100, "o endereço de leitura volta de END (0x0110) a BEGIN (0x0100)");
  W7H(0x04808058, 0x0104); W7H(0x04808062, 0x0106); W7H(0x04808064, 4); (void)wr16(0x04808060);
  CHECK(wr16(0x04808058) == 0x010E && wr16(0x04808064) == 0, "ao chegar no GAP (0x0106), salta 2 x W_RXBUF_GAPDISP (4 meias-palavras) e o deslocamento vira 0 (DS Lite)");
  W7H(0x04808056, 0x0123); W7H(0x04808030, 0x8001);
  CHECK(wr16(0x04808054) == 0x0123 && wr16(0x04808030) == 0x8000, "W_RXCNT.0: W_RXBUF_WRCSR recebe W_RXBUF_WR_ADDR (esvazia o anel); só o bit 15 e os de máscara FF0E ficam guardados");

  reset(); G.powcnt2 = 3; G.iflag[1] = 0; G.ie[1] = 0;
  W7H(0x04808068, 0x0200); W7H(0x0480806C, 2); W7H(0x04808012, 0x0100);
  W7H(0x04808070, 0x1111); W7H(0x04808070, 0x2222);
  CHECK(G.wifi.ram[0x0200 >> 1] == 0x1111 && G.wifi.ram[0x0202 >> 1] == 0x2222 && wr16(0x04808068) == 0x0204 && wr16(0x0480806C) == 0, "W_TXBUF_WR_DATA grava em W_TXBUF_WR_ADDR e anda 2; W_TXBUF_COUNT decrementa");
  CHECK((wr16(0x04808010) & 0x0100) && ((G.iflag[1] >> IRQ_WIFI) & 1), "IRQ08 (Txbuf Count Expired) quando W_TXBUF_COUNT chega a 0");
  W7H(0x04808068, 0x0300); W7H(0x04808074, 0x0302); W7H(0x04808076, 3); W7H(0x04808070, 0x3333); W7H(0x04808070, 0x4444);
  CHECK(G.wifi.ram[0x0300 >> 1] == 0x3333 && G.wifi.ram[0x0302 >> 1] == 0 && G.wifi.ram[0x0308 >> 1] == 0x4444 && wr16(0x04808076) == 0, "ao chegar no GAP (0x0302) da escrita, salta 3 meias-palavras: o 2º dado cai em 0x0308");

  /* passos 7 e 8: o ar e a transmissão de LOC1 a LOC3 (ficha 3.d e 4) */
  wifi_up(); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080BC, 7); W7H(0x04808012, 0x0082); G.c7.time = 5000;
  W7H(0x048080A0, 0x8100); W7H(0x048080AE, 0x0001);
  CHECK(g_ncap == 1 && g_cap[0].t0 == 5000 && g_cap[0].channel == 1 && g_cap[0].rate == 2 && g_cap[0].preamble_us == 96 && g_cap[0].dur_us == 224 && g_cap[0].len == 32, "LOC1 pedida: o quadro vai ao ar em t0 com o canal, 2 Mbit/s, preâmbulo curto de 96 µs e duração 96 + 32 x 4 = 224 µs");
  CHECK(g_cap[0].data[0] == 0x10 && g_cap[0].data[5] == 0x15 && g_cap[0].data[22] == 0 && g_cap[0].data[23] == 0, "os bytes do quadro saem da RAM sem o TXHDR, com o número de sequência (0 << 4) nos bytes 22 e 23");
  CHECK(wr16(0x04808214) == 3 && wr16(0x0480819C) == 0x0044 && wr16(0x048080B6) == 0x0001 && G.ev[EV_WIFI] == 5000 + W_US2C(96), "F1: W_RF_STATUS 3 e W_RF_PINS 0044 no preâmbulo, W_TXBUSY.0 ligado, e a próxima fase é o fim do preâmbulo");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK((wr16(0x04808010) & 0x0080) && ((G.iflag[1] >> IRQ_WIFI) & 1) && wr16(0x0480819C) == 0x0046 && wr16(0x04808210) == 1 && G.ev[EV_WIFI] == 5000 + W_US2C(224), "F2: IRQ07 no fim do preâmbulo, W_RF_PINS 0046, W_TX_SEQNO passa a 1");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x048080B8) == 0x0001 && (G.wifi.ram[0x100] & 0xFF) == 1 && wr16(0x048080A0) == 0x0100 && wr16(0x048080B6) == 0 && wr16(0x04808214) == 1 && wr16(0x0480819C) == 0x0084 && (wr16(0x04808010) & 0x0002),
        "F3: W_TXSTAT 0001, TXHDR[00h] = 0001, o bit 15 de LOC1 cai, W_TXBUSY 0, transceptor livre (E3) e IRQ01");
  G.c7.time = 20000; put_tx(0x100, 32, 0x14, 0x10);
  W7H(0x048080A0, 0x8100);
  CHECK(g_ncap == 2 && g_cap[1].t0 == 20000 && g_cap[1].data[22] == 0x10 && g_cap[1].data[23] == 0, "o bit de W_TXREQ_READ continua ligado (não cai depois do envio): LOC1 de novo sai com o número de sequência 1 (1 << 4 = 0x10)");

  wifi_up(); put_tx(0x100, 28, 0x14, 0x30); put_tx(0x180, 36, 0x14, 0x50); W7H(0x048080BC, 7);
  W7H(0x048080A4, 0x8100); W7H(0x048080A8, 0x8180);
  CHECK(g_ncap == 0, "com a posição pedida (bit 15) mas sem o pedido em W_TXREQ_READ, nada sai");
  G.c7.time = 1000; W7H(0x048080AE, 0x000C);
  CHECK(g_ncap == 1 && g_cap[0].len == 36 && wr16(0x048080B6) == 0x000C, "LOC2 e LOC3 pendentes: sai primeiro a LOC3 (a ordem é LOC3, LOC2, LOC1) e W_TXBUSY mostra as duas");
  wifi_event(&G, G.ev[EV_WIFI]); wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x048080B8) == 0x2001 && g_ncap == 2 && g_cap[1].len == 28 && g_cap[1].t0 == 1000 + W_US2C(96 + 36 * 4), "ao fim da LOC3 (W_TXSTAT 2001), a LOC2 começa na hora, no instante em que a anterior terminou");
  wifi_event(&G, G.ev[EV_WIFI]); wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x048080B8) == 0x1001 && wr16(0x048080B6) == 0 && G.ev[EV_WIFI] == INT64_MAX, "fim da LOC2: W_TXSTAT 1001 e nada mais agendado");

  wifi_up(); put_tx(0x100, 28, 0x0A, 0x01); W7H(0x048080BC, 7); G.c7.time = 0;
  W7H(0x048080A0, 0x8100); W7H(0x048080AE, 0x0001);
  CHECK(g_ncap == 1 && g_cap[0].rate == 1 && g_cap[0].preamble_us == 192 && g_cap[0].dur_us == 416, "a 1 Mbit/s o preâmbulo é sempre o longo (192 µs) e cada byte leva 8 µs: 28 bytes = 416 µs");
  wifi_event(&G, G.ev[EV_WIFI]); wifi_event(&G, G.ev[EV_WIFI]);

  wifi_up(); put_tx(0x100, 32, 0x14, 0x10); W7H(0x04808194, 4);
  W7H(0x048080A0, 0x8100); W7H(0x048080AE, 0x0001);
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(g_cap[0].data[22] == 0x26 && wr16(0x04808210) == 0, "com W_TX_HDR_CNT.2 = 1 o chip não troca o número de sequência nem soma o contador");
  wifi_event(&G, G.ev[EV_WIFI]);

  wifi_up(); put_tx(0x100, 32, 0x14, 0x10); W7H(0x04808040, 0x8001);
  W7H(0x04808036, 0x0000); W7H(0x04808004, 0x0001);
  wifi_up(); put_tx(0x100, 32, 0x14, 0x10);
  W7H(0x048080A0, 0x8100); W7H(0x048080AE, 0x0001); W7H(0x04808040, 0x8001);
  CHECK(wr16(0x04808214) == 3, "pedir para desligar com um quadro em curso não desliga na hora (T8)");
  wifi_event(&G, G.ev[EV_WIFI]); wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(wr16(0x04808214) == 9 && wr16(0x0480819C) == 0x0046 && wr16(0x048080B8) == 0x0001, "...termina o quadro (W_TXSTAT 0001) e então desliga (E1)");

  wifi_up(); put_tx(0x100, 32, 0x14, 0x10); W7H(0x04808040, 0x8001);
  W7H(0x048080A0, 0x8100); G.c7.time = 777; W7H(0x048080AE, 0x0001);
  CHECK(g_ncap == 0 && wr16(0x048080B6) == 0x0001, "transmissão pedida com o transceptor desligado fica pendente (W_TXBUSY.0 ligado) e nada vai ao ar");
  G.c7.time = 100; W7H(0x0480803C, 0x0002);
  CHECK(g_ncap == 0, "...ainda pendente enquanto o transceptor liga (E2)");
  wifi_event(&G, G.ev[EV_WIFI]);
  CHECK(g_ncap == 1 && g_cap[0].t0 == 100 + 137273, "...e começa quando ele fica pronto (2.048 µs depois do pedido de ligar)");
  wifi_event(&G, G.ev[EV_WIFI]); wifi_event(&G, G.ev[EV_WIFI]);

  /* passo 9: recepção (ficha 3.e) */
  {
    WifiAirFrame f; int64_t t0 = 10000, tr = t0 + W_US2C(96), tf = t0 + W_US2C(96 + 40 * 4);
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); rx_frame(&f, t0, 0x0080, M_BC, M_BSS, M_BSS, 40, 0x0010); wifi_air_rx(&G, &f);
    CHECK(G.ev[EV_WIFI] == tr, "um quadro vindo do ar agenda o começo da recepção em t0 + preâmbulo");
    wifi_event(&G, tr);
    CHECK(wr16(0x04808214) == 6 && wr16(0x0480819C) == 0x0087 && (wr16(0x04808010) & 0x0041) == 0x0040 && wr16(0x04808268) == 6 && G.ev[EV_WIFI] == tf, "R1: ouve em E3 (W_RF_STATUS 6, W_RF_PINS 0087, IRQ06, W_RXTX_ADDR = WRCSR + 6) e o fim fica agendado em t0 + duração");
    wifi_event(&G, tf);
    CHECK(G.wifi.ram[0] == 0x8011 && G.wifi.ram[1] == 0x0040 && G.wifi.ram[3] == 0x0014 && G.wifi.ram[4] == 36 && G.wifi.ram[5] == 0x4080 && G.wifi.ram[6] == 0x0080 && wr16(0x04808054) == 24 && (wr16(0x04808010) & 1) && wr16(0x04808214) == 1,
          "R3: beacon do BSSID certo vai ao anel (RXHDR 8011 0040 .... 0014 0024 4080 e o quadro sem o FCS), WRCSR anda 24 meias-palavras (alinhado a 4 bytes), IRQ00 e volta a E3");
    CHECK(G.ev[EV_WIFI] == INT64_MAX, "nada mais agendado");
  }
  rx_up(M_MY, M_BSS, 0x0000, 0x0008);
  CHECK(rx_go(20000, 0x0080, M_BC, M_OTH, M_OTH, 40, 0) == 0x0040 && wr16(0x04808054) == 0, "beacon de outro BSSID com W_RXFILTER.0 = 0: ouvido (IRQ06) mas recusado, sem IRQ00 e o anel não anda");
  W7H(0x048080D0, 0x0001);
  CHECK(rx_go(40000, 0x0080, M_BC, M_OTH, M_OTH, 40, 0) == 0x0041 && G.wifi.ram[0] == 0x0011 && wr16(0x04808054) == 24, "...com W_RXFILTER.0 = 1 é guardado, com o bit 15 do RXHDR (BSSID igual) desligado");
  rx_up(M_MY, M_BSS, 0x0000, 0x0008);
  CHECK(rx_go(20000, 0x0040, M_BC, M_OTH, M_OTH, 40, 0) == 0x0040, "gestão (sondagem) de outro BSSID sem os bits 9 e 10 de W_RXFILTER: recusada");
  W7H(0x048080D0, 0x0200);
  CHECK(rx_go(40000, 0x0040, M_BC, M_OTH, M_OTH, 40, 0) == 0x0041, "...com o bit 9 é aceita");
  rx_up(M_MY, M_BSS, 0x0000, 0x0008);
  CHECK(rx_go(20000, 0x0090, M_BC, M_OTH, M_OTH, 40, 0) == 0x0041 && G.wifi.ram[0] == 0x0010, "gestão de outro subtipo (ATIM) nunca é recusada, código 0");
  CHECK(rx_go(40000, 0x0108, M_OTH, M_BSS, M_BSS, 40, 0) == 0x0040, "endereço 1 individual diferente do W_MACADDR: recusado");
  CHECK(rx_go(60000, 0x4008, M_BC, M_BSS, M_BSS, 40, 0) == 0x0040, "quadro com WEP e W_WEP_CNT.15 = 0: recusado");
  W7H(0x04808032, 0x8000);
  CHECK(rx_go(80000, 0x4008, M_BC, M_BSS, M_BSS, 40, 0) == 0x0041 && G.wifi.ram[4 + 24] == 28, "...com o WEP ligado é guardado e o comprimento usa o byte alto de W_RX_LEN_CROP (6 meias-palavras: 40 - 12 = 28)");
  rx_up(M_MY, M_BSS, 0x0000, 0x0004);
  CHECK(rx_go(20000, 0x0228, M_CMD, M_BSS, M_MY, 40, 0x0230) == 0x0040, "dados FromDS com o bit 2 de W_RXFILTER2 (índice ToDS + 2 x FromDS = 2): recusado");
  W7H(0x048080E0, 0x0002);
  CHECK(rx_go(40000, 0x0228, M_CMD, M_BSS, M_MY, 40, 0x0240) == 0x0041, "...e com só o bit 1 (ToDS) o FromDS é aceito");
  rx_up(M_MY, M_BSS, 0x0000, 0x0008);
  CHECK(rx_go(20000, 0x0328, M_CMD, M_BSS, M_MY, 40, 0x0230) == 0x0040, "dados ToDS e FromDS ao mesmo tempo com o bit 3 de W_RXFILTER2 (índice 3): recusado");
  rx_up(M_BSS, M_BSS, 0x0000, 0x0002);
  CHECK(rx_go(20000, 0x0108, M_BSS, M_MY, M_REP, 40, 0) == 0x0040, "dados ToDS com o bit 1 de W_RXFILTER2: recusado");
  W7H(0x048080E0, 0x0000);
  CHECK(rx_go(40000, 0x0108, M_BSS, M_MY, M_REP, 40, 0) == 0x0041 && G.wifi.ram[0] == 0x801E, "...sem ele é uma REPLY com dados (código E, BSSID igual)");
  CHECK(rx_go(60000, 0x0158, M_BSS, M_MY, M_REP, 40, 0) == 0x0040, "REPLY vazia (subtipo 5) sem o bit 8 de W_RXFILTER: recusada");
  W7H(0x048080D0, 0x0100);
  CHECK(rx_go(80000, 0x0158, M_BSS, M_MY, M_REP, 40, 0) == 0x0041 && G.wifi.ram[24] == 0x801F, "...com o bit 8 é a REPLY vazia (código F)");
  CHECK(rx_go(100000, 0x0808, M_BC, M_BSS, M_BSS, 40, 0) == 0x0040, "quadro repetido (FC.11) sem W_RXFILTER.0: recusado");
  rx_up(M_MY, M_BSS, 0x0000, 0x0008);
  CHECK(rx_go(20000, 0x0228, M_CMD, M_BSS, M_MY, 40, 0x0230) == 0x0041 && G.wifi.ram[0] == 0x801C, "CMD do multijogador (FromDS, endereço 1 03:09:BF:00:00:00): código C");
  CHECK(rx_go(40000, 0x0228, M_CMD, M_BSS, M_MY, 40, 0x0230) == 0x0040 && wr16(0x04808054) == 24, "o mesmo CMD de novo (mesmo controle de sequência): ouvido, mas não guardado");
  CHECK(rx_go(60000, 0x0228, M_CMD, M_BSS, M_MY, 40, 0x0240) == 0x0041 && wr16(0x04808054) == 48, "um CMD com outro controle de sequência é guardado");
  CHECK(rx_go(80000, 0x0218, M_ACK, M_BSS, M_MY, 40, 0) == 0x0040, "ACK do CMD (código D) sem o bit 7 de W_RXFILTER: recusado");
  W7H(0x048080D0, 0x0080);
  CHECK(rx_go(100000, 0x0218, M_ACK, M_BSS, M_MY, 40, 0) == 0x0041 && G.wifi.ram[48] == 0x801D, "...com o bit 7 é guardado como ACK (código D)");
  rx_up(M_BSS, M_BSS, 0x0000, 0x0008);
  CHECK(rx_go(20000, 0x00A4, M_BSS, M_MY, M_MY, 40, 0) == 0x0041 && G.wifi.ram[0] == 0x8015, "PS-Poll (controle subtipo A) para o BSSID do aparelho: código 5");
  CHECK(rx_go(40000, 0x00D4, M_BSS, M_MY, M_MY, 40, 0) == 0x0040, "os outros quadros de controle não vão ao anel");

  rx_up(M_MY, M_BSS, 0x0000, 0x0008); W7H(0x04808030, 0x0000);
  CHECK(rx_go(20000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0) == 0, "sem W_RXCNT.15 o chip não ouve");
  rx_up(M_MY, M_BSS, 0x0000, 0x0008); W7H(0x04808052, 0x4000);
  CHECK(rx_go(20000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0) == 0, "com W_RXBUF_BEGIN = W_RXBUF_END não há recepção");
  rx_up(M_MY, M_BSS, 0x0000, 0x0008);
  { WifiAirFrame f; rx_frame(&f, 20000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0); f.channel = 6; W7H(0x04808010, 0xFFFF); wifi_air_rx(&G, &f); rx_run();
    CHECK((wr16(0x04808010) & 0x0041) == 0, "quadro em outro canal: não ouvido"); }
  rx_up(M_MY, M_BSS, 0x0000, 0x0008); W7H(0x04808040, 0x8001);
  CHECK(rx_go(20000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0) == 0, "com o transceptor desligado (E1) o chip não ouve");

  rx_up(M_MY, M_BSS, 0x0000, 0x0008); W7H(0x0480805A, 10);
  CHECK(rx_go(20000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0) == 0x0040 && wr16(0x04808054) == 0, "anel quase cheio (só 10 meias-palavras livres até o READCSR): o quadro é perdido, sem IRQ00");
  rx_up(M_MY, M_BSS, 0x0000, 0x0008); W7H(0x04808056, 1018); W7H(0x04808030, 0x8001); W7H(0x0480805A, 500);
  CHECK(wr16(0x04808054) == 1018 && rx_go(20000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0) == 0x0041 && G.wifi.ram[1018] == 0x8011 && G.wifi.ram[0] == 0x0080 && wr16(0x04808054) == 18, "o quadro dá a volta no anel: o RXHDR em 1018 a 1023, o quadro a partir de BEGIN e o WRCSR em 18");
  rx_up(M_MY, M_BSS, 0x0000, 0x0008); W7H(0x048080DA, 0x0600);
  CHECK(rx_go(20000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0) == 0x0041 && G.wifi.ram[4] == 40 && wr16(0x04808054) == 26, "com W_RX_LEN_CROP = 0600 o FCS não é cortado: comprimento 40 e 26 meias-palavras");

  { WifiAirFrame f; int64_t t0 = 10000, tr = t0 + W_US2C(96), tf = t0 + W_US2C(96 + 40 * 4);
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); rx_frame(&f, t0, 0x0080, M_BC, M_BSS, M_BSS, 40, 0); wifi_air_rx(&G, &f); wifi_event(&G, tr);
    W7H(0x04808040, 0x8001);
    CHECK(wr16(0x04808214) == 6, "pedir para desligar com um quadro em recepção não desliga na hora");
    wifi_event(&G, tf);
    CHECK(wr16(0x04808214) == 9 && wr16(0x04808054) == 24, "...o quadro termina (e é guardado) e então o transceptor desliga");
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080A0, 0x8100);
    rx_frame(&f, t0, 0x0080, M_BC, M_BSS, M_BSS, 40, 0); wifi_air_rx(&G, &f); wifi_event(&G, tr);
    W7H(0x048080AE, 0x0001);
    CHECK(g_ncap == 0 && wr16(0x048080B6) == 1, "transmissão pedida durante uma recepção espera (W_TXBUSY.0)");
    wifi_event(&G, tf);
    CHECK(g_ncap == 1 && g_cap[0].t0 == tf, "...e sai no instante em que a recepção termina");
    rx_run();
    /* um quadro cujo começo cai no meio da nossa transmissão não é ouvido */
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080BC, 7); W7H(0x048080A0, 0x8100); G.c7.time = 0; W7H(0x048080AE, 0x0001);
    rx_frame(&f, 1000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0); W7H(0x04808010, 0xFFFF); wifi_air_rx(&G, &f); rx_run();
    CHECK(g_ncap == 1 && (wr16(0x04808010) & 0x0040) == 0 && wr16(0x04808054) == 0, "transmitindo, o chip não ouve outro quadro (sem IRQ06 e o anel não anda)");
    /* ...mas o quadro que ele não ouviu ocupa o meio até o fim: outra transmissão pedida quando a nossa acaba espera o fim dele, um DIFS e o recuo */
    { int64_t fim_nosso = g_cap[0].t0 + W_US2C(g_cap[0].dur_us), fim_outro = 1000 + W_US2C(96 + 40 * 4);
      wifi_event(&G, fim_nosso);
      put_tx(0x200, 32, 0x14, 0x30); W7H(0x048080A4, 0x8200); G.c7.time = fim_nosso; W7H(0x048080AE, 0x0004);
      CHECK(g_ncap == 1 && (wr16(0x048080B6) & 4), "acesso ao meio: com um quadro não ouvido ainda no ar, a transmissão pedida espera (W_TXBUSY.2)");
      rx_run();
      CHECK(g_ncap == 2 && g_cap[1].t0 >= fim_outro + W_US2C(50) && g_cap[1].t0 <= fim_outro + W_US2C(50 + 20 * 15), "...e sai depois do fim dele, de um DIFS (50 µs) e de um recuo de até 15 intervalos de 20 µs");
    }
  }

  /* acesso ao meio (wifi_mac.c, meio_ocupado_ate): o chip sente a portadora desde t0 + 4 µs e respeita o NAV do CMD */
  { WifiAirFrame f; int64_t t0 = 100000, tf = t0 + W_US2C(96 + 40 * 4);
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080A0, 0x8100);
    rx_frame(&f, t0, 0x0080, M_BC, M_BSS, M_BSS, 40, 0); wifi_air_rx(&G, &f);
    G.c7.time = t0 + W_US2C(4); W7H(0x048080AE, 0x0001);
    CHECK(g_ncap == 0 && wr16(0x048080B6) == 1, "acesso ao meio: pedida no preâmbulo de outro quadro (t0 + 4 µs), a transmissão espera, embora o chip só ouça no fim do preâmbulo");
    rx_run();
    CHECK(g_ncap == 1 && g_cap[0].t0 >= tf + W_US2C(50) && g_cap[0].t0 <= tf + W_US2C(50 + 20 * 15), "...e sai depois do fim do quadro, de um DIFS e de um recuo");
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080A0, 0x8100);
    rx_frame(&f, t0, 0x0080, M_BC, M_BSS, M_BSS, 40, 0); wifi_air_rx(&G, &f);
    G.c7.time = t0 + W_US2C(4) - 1; W7H(0x048080AE, 0x0001);
    CHECK(g_ncap == 1 && g_cap[0].t0 == t0 + W_US2C(4) - 1, "...antes de t0 + 4 µs o chip ainda não sente o quadro e transmite na hora (os dois colidem)");
    rx_run();
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080A0, 0x8100);
    rx_frame(&f, t0, 0x0080, M_BC, M_BSS, M_BSS, 40, 0); f.channel = 6; wifi_air_rx(&G, &f);
    G.c7.time = t0 + 4096; W7H(0x048080AE, 0x0001);
    CHECK(g_ncap == 1 && g_cap[0].t0 == t0 + 4096, "...um quadro em outro canal não ocupa o meio");
    rx_run();
    /* a decisão só é tomada com o ar conhecido até t - 4 µs (com link, as outras janelas podem estar até W atrás): sem isso vira um evento, e o evento pede ao laço que espere (link_waiting) */
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080A0, 0x8100);
    g_ar_ate = 0; wifi_air_set_known(&G, ar_falso);
    G.c7.time = 50000; W7H(0x048080AE, 0x0001);
    CHECK(g_ncap == 0 && G.wifi.mac.dec_on && G.wifi.mac.dec_at == 50000, "acesso ao meio: com o ar ainda não conhecido até t - 4 µs, a transmissão pedida não sai na hora (a decisão vira um evento em t)");
    G.link_waiting = false; wifi_event(&G, 50000);
    CHECK(g_ncap == 0 && G.link_waiting && G.wifi.mac.dec_on, "...e o evento, ainda sem o ar conhecido, pede ao laço que espere as outras janelas (link_waiting)");
    g_ar_ate = INT64_MAX; G.link_waiting = false; wifi_event(&G, 50000);
    CHECK(g_ncap == 1 && g_cap[0].t0 == 50000 && !G.wifi.mac.dec_on && !G.link_waiting, "...com o ar conhecido, a decisão sai no instante do pedido, como se não tivesse esperado");
    rx_run(); wifi_air_set_known(&G, NULL);
    /* o NAV do CMD: a duração dele (aqui 500 µs) reserva o meio depois do fim, para as respostas e o ACK */
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080A0, 0x8100);
    rx_frame(&f, t0, 0x0228, M_CMD, M_OTH, M_OTH, 40, 0); f.data[2] = 500 & 0xFF; f.data[3] = 500 >> 8; wifi_air_rx(&G, &f); wifi_event(&G, tf);
    G.c7.time = tf + W_US2C(10); W7H(0x048080AE, 0x0001);
    CHECK(g_ncap == 0, "acesso ao meio: depois do CMD de outro BSS, o NAV (a duração do CMD) segura a transmissão");
    rx_run();
    CHECK(g_ncap == 1 && g_cap[0].t0 >= tf + W_US2C(500 + 50) && g_cap[0].t0 <= tf + W_US2C(500 + 50 + 20 * 15), "...até o fim do NAV, um DIFS e o recuo");
    /* a duração dos outros quadros não vale: as respostas do Black 2 e do White 2 saem com 5A5Ah (o nosso chip não reescreve o campo, como faria o de verdade) */
    rx_up(M_MY, M_BSS, 0x0000, 0x0008); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080A0, 0x8100);
    rx_frame(&f, t0, 0x0118, M_BSS, M_OTH, M_REP, 40, 0); f.data[2] = 0x5A; f.data[3] = 0x5A; wifi_air_rx(&G, &f); wifi_event(&G, tf);
    G.c7.time = tf + W_US2C(10); W7H(0x048080AE, 0x0001);
    CHECK(g_ncap == 1 && g_cap[0].t0 == tf + W_US2C(10), "acesso ao meio: a duração 5A5Ah de uma resposta não liga o NAV (a transmissão sai na hora)");
    rx_run();
  }

  /* o beacon não espera o meio (só os quadros de LOC esperam): com outro quadro no ar, sai na hora da IRQ14 */
  { WifiAirFrame fb; int64_t t0 = 1000000;
    wifi_up(); W7H(0x048080BC, 7); W7H(0x048080E8, 1); put_tx(0x100, 64, 0x14, 0x20); W7H(0x04808080, 0x8100); W7H(0x04808008, 0x8000);
    rx_frame(&fb, t0 - 1000, 0x0080, M_BC, M_OTH, M_OTH, 40, 0); wifi_air_rx(&G, &fb);
    G.c7.time = t0; W7H(0x048080EA, 0x0003);
    CHECK(g_ncap == 1 && g_cap[0].kind == AIR_BEACON && g_cap[0].t0 == t0, "acesso ao meio: o beacon não espera o meio ocupado e sai na hora da IRQ14 (adiá-lo atrasava a sincronia da arena do Battles for four)");
    rx_run();
  }

  /* passo 10: beacon (ficha 3.g) */
  {
    int64_t t0 = 1000000; uint64_t st = (uint64_t)(t0 + W_US2C(96)) * 1000000u / ARM9_HZ;
    wifi_up(); W7H(0x048080BC, 7); W7H(0x048080E8, 1); put_tx(0x100, 64, 0x14, 0x20); W7H(0x04808080, 0x8100); W7H(0x04808008, 0x8000);
    G.c7.time = t0; W7H(0x048080EA, 0x0003);
    CHECK(g_ncap == 1 && g_cap[0].kind == AIR_BEACON && g_cap[0].t0 == t0 && g_cap[0].dur_us == 352 && g_cap[0].len == 64 && (wif() & 0x4000) && (wr16(0x048080B6) & 0x10),
          "IRQ14: o beacon sai na hora (preâmbulo curto, 64 bytes = 352 µs) e W_TXBUSY.4 liga");
    int ok = 1; for (int k = 0; k < 8; k++) if (g_cap[0].data[24 + k] != (uint8_t)(st >> (8 * k))) ok = 0;
    CHECK(ok && g_cap[0].data[22] == 0 && g_cap[0].data[23] == 0, "o carimbo no ar é o W_US_COUNT do emissor no fim do preâmbulo, e o beacon leva o número de sequência do chip");
    ev_step();
    CHECK((wif() & 0x80) && wr16(0x04808210) == 1 && ramr8(0x200 + 12 + 24) == (uint8_t)st && !(wif() & 2), "F2: IRQ07, o carimbo vai também para a RAM e W_TX_SEQNO soma 1");
    ev_step();
    CHECK(wr16(0x048080B8) == 0x0301 && (wif() & 2) && (wr16(0x04808080) & 0x8000) && !(wr16(0x048080B6) & 0x10) && wr16(0x04808214) == 1,
          "F3: W_TXSTAT 0301 e IRQ01 (com W_TXSTATCNT.15), o bit 15 da posição do beacon fica e W_TXBUSY.4 cai");
    wifi_up(); W7H(0x048080BC, 7); put_tx(0x100, 64, 0x14, 0x20); W7H(0x04808080, 0x8100); W7H(0x048080EA, 0x0003); ev_step(); ev_step();
    CHECK(wr16(0x048080B8) == 0x0301 && !(wif() & 2), "sem W_TXSTATCNT.15 o beacon não dá IRQ01");
  }
  {
    WifiAirFrame f; uint64_t stamp = 5000000; int64_t t0 = 20000, tf = t0 + W_US2C(96 + 40 * 4);
    rx_up(M_MY, M_BSS, 0x0001, 0x0008); W7H(0x048080E8, 1);
    rx_frame(&f, t0, 0x0080, M_BC, M_BSS, M_BSS, 40, 0); for (int k = 0; k < 8; k++) f.data[24 + k] = (uint8_t)(stamp >> (8 * k)); wifi_air_rx(&G, &f); rx_run();
    CHECK(wifi_us_get(&G, tf) == stamp + 160 && wifi_us_get(&G, tf + W_US2C(1000)) == stamp + 160 + 1000, "beacon do BSSID certo acerta o W_US_COUNT: carimbo + o tempo de ar dos dados (160 µs), e o contador segue andando");
    rx_up(M_MY, M_BSS, 0x0001, 0x0008); W7H(0x048080E8, 1);
    rx_frame(&f, t0, 0x0080, M_BC, M_OTH, M_OTH, 40, 0); for (int k = 0; k < 8; k++) f.data[24 + k] = (uint8_t)(stamp >> (8 * k)); wifi_air_rx(&G, &f); rx_run();
    CHECK(wifi_us_get(&G, tf) < 1000000, "beacon de outro BSSID não mexe no contador");
  }

  /* passo 11: o ciclo do pai (ficha 3.f), com o exemplo numérico da ficha: CMD de 68 bytes, T = 262 µs, 1 filho, resposta de 40 bytes */
  {
    WifiAirFrame f, r; int64_t t0 = 1000, tC = t0 + W_US2C(96 + 68 * 4), tR = tC + W_US2C(16), tA = tC + W_US2C(16 + 272);
    rx_up(M_BSS, M_BSS, 0x0000, 0x0008); W7H(0x048080BC, 7);
    rx_frame(&f, 0, 0x0228, M_CMD, M_BSS, M_BSS, 68, 0); f.data[24] = 0x06; f.data[25] = 0x01; f.data[26] = 0x02; f.data[27] = 0x00; ram_load(0x100, &f, 0x14);
    W7H(0x048080C4, 0x0106); W7H(0x04808118, 158); G.c7.time = t0; W7H(0x04808090, 0x8100); W7H(0x048080AE, 0x0002);
    CHECK(g_ncap == 1 && g_cap[0].kind == AIR_CMD && g_cap[0].t0 == t0 && g_cap[0].len == 68 && g_cap[0].dur_us == 368 && (wr16(0x048080B6) & 2) && g_cap[0].data[0] == 0x28, "CMD: sai na hora (368 µs) e W_TXBUSY.1 liga");
    ev_step();
    CHECK((wif() & 0x80) && wr16(0x04808210) == 1, "IRQ07 do CMD e W_TX_SEQNO soma 1");
    ev_step();
    CHECK(wr16(0x048080B8) == 0x0800 && wr16(0x04808214) == 5 && wr16(0x0480819C) == 0x0084 && G.ev[EV_WIFI] == tA && !(wif() & 2), "fim do CMD (tC): W_TXSTAT 0800, W_RF_STATUS 5, W_RF_PINS 0084; sem IRQ01 sem W_TXSTATCNT.14; o ACK fica agendado para tC + 16 + (10 + T) x N");
    rx_frame(&r, tR, 0x0108, M_BSS, M_MY, M_REP, 40, 0); W7H(0x04808010, 0xFFFF); wifi_air_rx(&G, &r);
    ev_step();
    CHECK((wif() & 0x40) && wr16(0x04808214) == 6, "o pai ouve a resposta do filho no seu intervalo (IRQ06, E4)");
    ev_step();
    CHECK((wif() & 1) && G.wifi.ram[0] == 0x801E && wr16(0x04808214) == 5, "...guarda a REPLY no anel (código E) e volta a esperar (E6)");
    W7H(0x04808010, 0xFFFF); ev_step();
    uint16_t resta = wifi_cmd_count_at(&G, tA);
    CHECK(g_ncap == 2 && g_cap[1].kind == AIR_ACK && g_cap[1].t0 == tA && g_cap[1].len == 32 && g_cap[1].dur_us == 96 + 128 && wr16(0x04808214) == 7, "fim da janela: o ACK sai em tA (32 bytes, 224 µs) e W_RF_STATUS 7");
    CHECK(g_cap[1].data[0] == 0x18 && g_cap[1].data[1] == 0x02 && g_cap[1].data[4] == 0x03 && g_cap[1].data[9] == 0x03 && g_cap[1].data[10] == 0x00 && g_cap[1].data[11] == 0x09 && g_cap[1].data[16] == 0x00 && g_cap[1].data[17] == 0x09
          && g_cap[1].data[22] == 0x10 && g_cap[1].data[24] == (uint8_t)resta && g_cap[1].data[25] == (uint8_t)(resta >> 8) && g_cap[1].data[26] == 0 && g_cap[1].data[27] == 0,
          "o ACK: FC 0218, endereço 1 03:09:BF:00:00:03, BSSID e MAC, sequência 1 << 4, restante de W_CMD_COUNT e nenhum filho faltando");
    ev_step();
    CHECK((wif() & 0x80) && wr16(0x04808214) == 8, "IRQ07 do ACK (a segunda do ciclo) e W_RF_STATUS 8");
    W7H(0x04808010, 0xFFFF); ev_step();
    CHECK(ramr8(0x200) == 1 && ramr8(0x202) == 0 && ramr8(0x204) == 1 && wr16(0x04808210) == 2 && wr16(0x048080B8) == 0x0B01 && (wif() & 0x1000) && !(wif() & 2) && wr16(0x04808090) == 0x0100 && !(wr16(0x048080B6) & 2) && wr16(0x04808214) == 1 && G.ev[EV_WIFI] == INT64_MAX,
          "fim do ACK (tE): TXHDR do CMD 0001, ninguém faltou, TXHDR[04h] + 1, W_TX_SEQNO 2, W_TXSTAT 0B01, IRQ12, bit 15 e W_TXBUSY.1 caem, volta a E3");
  }
  {
    WifiAirFrame f; int64_t t0 = 1000, tC = t0 + W_US2C(96 + 68 * 4), tA = tC + W_US2C(16 + 272);
    rx_up(M_BSS, M_BSS, 0x0000, 0x0008); W7H(0x048080BC, 7); W7H(0x04808008, 0x6000);
    rx_frame(&f, 0, 0x0228, M_CMD, M_BSS, M_BSS, 68, 0); f.data[24] = 0x06; f.data[25] = 0x01; f.data[26] = 0x02; f.data[27] = 0x00; ram_load(0x100, &f, 0x14);
    W7H(0x048080C4, 0x0106); W7H(0x04808118, 158); G.c7.time = t0; W7H(0x04808090, 0x8100); W7H(0x048080AE, 0x0002);
    ev_step(); W7H(0x04808010, 0xFFFF); ev_step();
    CHECK(wr16(0x048080B8) == 0x0800 && (wif() & 2), "com W_TXSTATCNT.14 o fim do CMD dá a IRQ01");
    W7H(0x04808010, 0xFFFF); ev_step();
    CHECK(g_cap[1].t0 == tA && g_cap[1].data[26] == 0x02, "ninguém respondeu: o ACK leva o filho que faltou no corpo");
    ev_step(); W7H(0x04808010, 0xFFFF); ev_step();
    CHECK(ramr8(0x200) == 5 && ramr8(0x202) == 2 && ramr8(0x204) == 0 && wr16(0x048080B8) == 0x0B01 && (wif() & 0x1002) == 0x1002 && wr16(0x04808090) == 0x0100,
          "ciclo incompleto: TXHDR do CMD 0005, filho 1 faltou, TXHDR[04h] igual, W_TXSTAT 0B01, IRQ01 (W_TXSTATCNT.13) e IRQ12");
    CHECK(wr16(0x048081D0) == 0x0100 && wr16(0x048081D0) == 0, "W_CMD_STAT conta uma falta do filho 1 e zera ao ler");
  }
  {
    WifiAirFrame f;
    rx_up(M_BSS, M_BSS, 0x0000, 0x0008); W7H(0x048080BC, 7);
    rx_frame(&f, 0, 0x0228, M_CMD, M_BSS, M_BSS, 68, 0); f.data[24] = 0x06; f.data[25] = 0x01; f.data[26] = 0x02; f.data[27] = 0x00; ram_load(0x100, &f, 0x14);
    W7H(0x048080C4, 0x0106); W7H(0x04808118, 20); G.c7.time = 1000; W7H(0x04808090, 0x8100); W7H(0x048080AE, 0x0002);
    int64_t rem = (int64_t)wifi_cmd_count_at(&G, 1000) * 10;
    CHECK(g_ncap == 0 && (wr16(0x048080B6) & 2) && G.ev[EV_WIFI] == 1000 + W_US2C((uint64_t)(rem - 100)), "o CMD não cabe em W_CMD_COUNT: nada vai ao ar e a falha fica para quando o restante chegar a 100 µs");
    ev_step();
    CHECK(g_ncap == 0 && ramr8(0x200) == 5 && wr16(0x04808210) == 1 && (wif() & 0x1000) && wr16(0x04808090) == 0x0100 && !(wr16(0x048080B6) & 2) && wr16(0x04808214) == 1,
          "...e então falha: TXHDR[00h] 0005, W_TX_SEQNO + 1, IRQ12, o bit 15 do CMD cai");
    rx_up(M_BSS, M_BSS, 0x0000, 0x0008); W7H(0x04808090, 0x8100);
    CHECK(wr16(0x04808090) == 0x0100, "W_TXBUF_CMD só aceita o bit 15 com W_CMD_COUNT ≠ 0");
  }

  /* passo 12: o ciclo do filho (ficha 3.f), o mesmo exemplo numérico */
  {
    WifiAirFrame c, r; int64_t t0 = 5000, tC = t0 + W_US2C(96 + 68 * 4), tr = t0 + W_US2C(96);
    rx_up(M_MY, M_BSS, 0x0080, 0x0008); W7H(0x048080BC, 7); W7H(0x04808028, 0x0001);
    rx_frame(&r, 0, 0x0108, M_BSS, M_MY, M_REP, 40, 0); ram_load(0x180, &r, 0x14); W7H(0x04808094, 0x8180);
    rx_frame(&c, t0, 0x0228, M_CMD, M_BSS, M_BSS, 68, 0x0230); c.data[24] = 0x06; c.data[25] = 0x01; c.data[26] = 0x02; c.data[27] = 0x00;
    W7H(0x04808010, 0xFFFF); wifi_air_rx(&G, &c);
    CHECK(G.ev[EV_WIFI] == tr, "o CMD chega: a recepção começa em t0 + 96 µs");
    ev_step(); ev_step();
    CHECK((wif() & 1) && G.wifi.ram[0] == 0x801C && wr16(0x04808098) == 0x8180 && wr16(0x04808094) == 0 && ramr8(0x300 + 4) == 1 && ramr8(0x300 + 12 + 22) == 0 && wr16(0x04808210) == 1 && wr16(0x04808214) == 5 && G.ev[EV_WIFI] == tC + W_US2C(16),
          "fim do CMD (tC): guardado (código C), REPLY1 passa para REPLY2, TXHDR[04h] + 1, número de sequência na resposta, W_RF_STATUS 5, e a resposta é agendada em tC + 16 µs");
    ev_step();
    CHECK(g_ncap == 1 && g_cap[0].kind == AIR_REPLY && g_cap[0].t0 == tC + W_US2C(16) && g_cap[0].len == 40 && g_cap[0].rate == 2 && g_cap[0].dur_us == 256 && g_cap[0].data[0] == r.data[0] && g_cap[0].data[39] == r.data[39] && wr16(0x04808214) == 7,
          "a resposta preparada sai na sua vez (40 bytes, 256 µs)");
    W7H(0x04808010, 0xFFFF); ev_step();
    CHECK((wif() & 0x80) && wr16(0x04808214) == 8, "IRQ07 da resposta e W_RF_STATUS 8");
    W7H(0x04808010, 0xFFFF); ev_step();
    CHECK(wr16(0x04808214) == 1 && wr16(0x048080B8) == 0x0401 && !(wif() & 2) && wr16(0x04808210) == 1, "fim da resposta: volta a E3, W_TXSTAT 0401, sem IRQ01 sem W_TXSTATCNT.12 (a resposta com dados não gasta outro número de sequência)");
    /* o mesmo CMD de novo (mesmo controle de sequência): não é guardado, mas é respondido, agora com a resposta vazia (REPLY1 está vazio) */
    c.t0 = 40000; W7H(0x04808010, 0xFFFF); wifi_air_rx(&G, &c); ev_step(); ev_step();
    CHECK(!(wif() & 1) && (wif() & 0x40), "CMD repetido: ouvido mas não guardado");
    ev_step();
    CHECK(g_ncap == 2 && g_cap[1].kind == AIR_REPLY && g_cap[1].len == 28 && g_cap[1].data[0] == 0x58 && g_cap[1].data[1] == 0x01 && g_cap[1].data[2] == 0xF0 && g_cap[1].data[4] == 0x00 && g_cap[1].data[5] == 0x09 && g_cap[1].data[10] == 0x00 && g_cap[1].data[11] == 0x11
          && g_cap[1].data[16] == 0x03 && g_cap[1].data[21] == 0x10 && g_cap[1].data[22] == 0x10 && g_cap[1].dur_us == 96 + 28 * 4, "...e é respondido com a resposta vazia (28 bytes, FC 0158, endereço 3 03:09:BF:00:00:10, sequência 1 << 4)");
    ev_step(); ev_step();
    CHECK(wr16(0x04808210) == 2 && wr16(0x04808214) == 1, "a resposta vazia gasta o número de sequência no fim");
  }
  {
    WifiAirFrame c; int64_t t0 = 5000, tC = t0 + W_US2C(96 + 68 * 4);
    rx_up(M_MY, M_BSS, 0x0080, 0x0008); W7H(0x048080BC, 7); W7H(0x04808028, 0x0001); W7H(0x04808094, 0x8180);
    rx_frame(&c, t0, 0x0228, M_CMD, M_BSS, M_BSS, 68, 0x0230); c.data[24] = 0x06; c.data[25] = 0x01; c.data[26] = 0x04; c.data[27] = 0x00;
    wifi_air_rx(&G, &c); rx_run();
    CHECK(g_ncap == 0 && wr16(0x04808094) == 0x8180 && wr16(0x04808098) == 0 && wr16(0x04808214) == 1, "o bit do filho não está na máscara do CMD (o pai repete só para quem faltou): nada vai ao ar e a resposta preparada continua em REPLY1");
    WifiAirFrame q; rx_frame(&q, 0, 0x0108, M_BSS, M_MY, M_REP, 40, 0); ram_load(0x180, &q, 0x14);
    c.data[26] = 0x02; c.data[22] ^= 0x10; c.t0 = 40000; wifi_air_rx(&G, &c); rx_run();
    CHECK(g_ncap == 1 && g_cap[0].len == 40 && wr16(0x04808098) == 0x8180 && wr16(0x04808094) == 0, "...e sai no ciclo seguinte que o chama");
    c.data[22] ^= 0x10; c.t0 = t0;
    rx_up(M_MY, M_BSS, 0x0080, 0x0008); W7H(0x048080BC, 7); W7H(0x04808028, 0x0002); W7H(0x04808094, 0x8180);
    c.data[26] = 0x06; wifi_air_rx(&G, &c); ev_step(); ev_step();
    CHECK(G.ev[EV_WIFI] == tC + W_US2C(16 + 272), "dois filhos na máscara: o de AID 2 responde no segundo intervalo, tC + 16 + (10 + T) x 1");
    rx_up(M_MY, M_BSS, 0x0080, 0x0008); W7H(0x048080BC, 7); W7H(0x04808028, 0x0000);
    wifi_air_rx(&G, &c); rx_run();
    CHECK(g_ncap == 0 && (wif() & 1), "sem W_AID_LOW (não é filho) o CMD é guardado mas não respondido");
    WifiAirFrame r; rx_up(M_MY, M_BSS, 0x0080, 0x0008); W7H(0x048080BC, 7); W7H(0x04808028, 0x0001);
    rx_frame(&r, 0, 0x0108, M_BSS, M_MY, M_REP, 40, 0); ram_load(0x180, &r, 0x14); W7H(0x04808094, 0x8180);
    c.data[24] = 0x40; c.data[25] = 0x00; c.data[26] = 0x02; wifi_air_rx(&G, &c); rx_run();
    CHECK(g_ncap == 1 && g_cap[0].len == 28, "a resposta preparada que não cabe no tempo T do CMD é trocada pela vazia");
  }

  /* F2.5: duas máquinas no mesmo processo, o ar de uma entregue à outra (sem socket) */
  {
    int e1, e2;
    uint32_t h1 = pair_test(&e1);
    CHECK(e1 == 0, "100 rodadas do ciclo MP entre um pai e um filho: o pai recebe a resposta e o filho o comando, com os dados de cada rodada, IRQ00 nos dois, TXHDR do CMD 0001 e IRQ12");
    CHECK(r7n(&G, 0x04808210) == 202 && r7n(&H, 0x04808210) == 100, "o pai gastou 2 números de sequência por rodada (o do CMD e o do ACK, também na rodada sem filho) e o filho 1 (a resposta); a rodada sem filho deixa TXHDR 0005, filho 1 faltando, IRQ12 e W_CMD_STAT 1");
    uint32_t h2 = pair_test(&e2);
    CHECK(e2 == 0 && h1 == h2, "uma segunda rodada de tudo dá exatamente o mesmo resultado (determinismo)");
    int e3, e4;
    uint32_t t1 = trio_test(&e3);
    CHECK(e3 == 0, "100 rodadas do ciclo MP entre um pai e TRÊS filhos (AIDs 1 a 3): as respostas chegam na ordem dos AIDs com os dados da rodada, o CMD chega aos três, e quando o filho 2, o 3, o 1 ou os três faltam o TXHDR do CMD fica 0005, o TXHDR[02h] marca quem faltou e o W_CMD_STAT conta um por filho");
    CHECK(r7n(&G, 0x04808210) == 200, "o pai gastou 2 números de sequência por rodada (o CMD e o ACK), 100 rodadas");
    uint32_t t2 = trio_test(&e4);
    CHECK(e4 == 0 && t1 == t2, "uma segunda rodada de tudo dá exatamente o mesmo resultado (determinismo, pai com 3 filhos)");
  }

  puts("== firmware: bloco de configuração do Wi-Fi");
  CHECK(G.fw[0x2C] == 0x38 && G.fw[0x2D] == 0x01, "tamanho do bloco: 0x138");
  uint16_t crc = nds_crc16(G.fw + 0x2C, 0x138, 0);
  CHECK(G.fw[0x2A] == (crc & 0xFF) && G.fw[0x2B] == (crc >> 8), "CRC16 do bloco (semente 0) no endereço 0x2A: a biblioteca WL se declara em erro fatal se não conferir");
  CHECK(G.fw[0x40] == 3 && G.fw[0x3C] == 0xFE && G.fw[0x3D] == 0x3F, "chip de rádio tipo 3 e canais 1-13 habilitados");
}

/* ---------------- memória de backup ---------------- */

static void sv_ctrl(bool hold) { auxspi_ctrl(&G, 0xA000 | (hold ? 0x40 : 0)); }
static uint8_t sv(uint8_t b, bool hold) { sv_ctrl(hold); return auxspi_data(&G, b); }
static void sv_cmd3(uint8_t cmd, uint32_t addr, bool hold) {
  sv(cmd, true); sv((uint8_t)(addr >> 16), true); sv((uint8_t)(addr >> 8), true); sv((uint8_t)addr, hold);
}
static void sv_wren(void) { sv(0x06, false); }
static uint8_t sv_peek(uint32_t addr) { sv_cmd3(0x03, addr, true); return sv(0, false); }

static char tmpdir[256];
static void make_tmpdir(void) {
  if (tmpdir[0]) return;
  const char *base = getenv("TMPDIR");
  snprintf(tmpdir, sizeof tmpdir, "%s/nds_test_XXXXXX", base && *base ? base : PN_TMP);
  if (!mkdtemp(tmpdir)) { perror("mkdtemp"); exit(2); }
}
static void tmp_path(char *out, size_t n, const char *name) { make_tmpdir(); snprintf(out, n, "%s/%s", tmpdir, name); }
static void write_file(const char *path, const void *data, size_t len) {
  FILE *f = fopen(path, "wb");
  if (!f || fwrite(data, 1, len, f) != len) { perror(path); exit(2); }
  fclose(f);
}

/* saída do infravermelho de teste: guarda o último quadro que o jogo escreveu */
static uint8_t g_ir_visto[IR_MAXLEN + 8]; static unsigned g_ir_nvisto; static int64_t g_ir_tvisto; static int g_ir_saidas;
static void ir_cap(void *ctx, const uint8_t *d, unsigned n, int64_t t0) {
  (void)ctx;
  g_ir_nvisto = n; g_ir_tvisto = t0; g_ir_saidas++;
  memcpy(g_ir_visto, d, n > IR_MAXLEN ? IR_MAXLEN : n);
}

static uint8_t irsv(uint8_t b, bool hold) { return sv(b, hold); }   /* o `sv` fica escondido em wifi_ar_tests pelo vetor do socketpair */

static void save_tests(void) {
  puts("== memória de backup (Flash de 512 KB)");
  reset();
  cart_init(&G);
  CHECK(G.save_type == SAVE_FLASH && G.save_size == 0x80000, "sem arquivo de save: Flash de 512 KB, tudo 0xFF");
  sv(0x9F, true);
  CHECK(sv(0, true) == 0x20 && sv(0, true) == 0x40 && sv(0, false) == 0x12, "RDID: 20 40 12");
  sv(0x05, true);
  CHECK(sv(0, false) == 0, "status: WEL desligado");
  sv_cmd3(0x0A, 0x100, true); sv(0x12, true); sv(0x34, false);
  CHECK(sv_peek(0x100) == 0xFF, "escrita sem WREN é ignorada");
  sv_wren();
  sv(0x05, true);
  CHECK(sv(0, false) == 2, "WREN liga o bit WEL");
  sv_cmd3(0x0A, 0x100, true); sv(0x12, true); sv(0x34, false);
  CHECK(sv_peek(0x100) == 0x12 && sv_peek(0x101) == 0x34 && sv_peek(0x102) == 0xFF, "página escrita (0x0A) e lida de volta");
  sv(0x05, true);
  CHECK(sv(0, false) == 0, "terminar a escrita desliga o WEL");

  /* cartuchos com infravermelho (código do jogo começando com I): o primeiro byte da transação é do transceptor; 0x00 repassa o resto para a Flash e 0x08 devolve o ID 0xAA */
  {
    static uint8_t irrom[0x200]; memcpy(irrom + 0x0C, "IPKE", 4);
    free(G.save); reset(); G.rom = irrom; G.rom_size = sizeof irrom; cart_init(&G);
    CHECK(G.save_ir, "o código do jogo começando com I liga o transceptor de infravermelho");
    sv(0x08, true); CHECK(sv(0, true) == 0xAA && sv(0, false) == 0xAA, "infravermelho: o comando 0x08 devolve o ID 0xAA");
    sv(0x00, true); sv(0x9F, true); CHECK(sv(0, true) == 0x20 && sv(0, true) == 0x40 && sv(0, false) == 0x12, "...e com o prefixo 0x00 os comandos seguem para a memória de backup (RDID: 20 40 12)");
    sv(0x00, true); sv_cmd3(0x03, 0, true); CHECK(sv(0, false) == 0xFF, "...incluindo uma leitura");

    /* o dispositivo como transporte (medido no código do jogo): 0x02 ESCREVE um quadro, que sai ao fim da transação; 0x01 LÊ o quadro mais antigo (comprimento, bytes, e com comprimento 0 um byte a mais) */
    nds_ir_set(&G, ir_cap, NULL);
    G.now = 4242;
    sv(0x02, true); sv(0x56, false);
    CHECK(g_ir_saidas == 1 && g_ir_nvisto == 1 && g_ir_visto[0] == 0x56 && g_ir_tvisto == 4242, "infravermelho: o comando 0x02 escreve um quadro de 1 byte, que sai ao fim da transação, com o instante do motor");
    sv(0x02, true); for (int i = 0; i < 10; i++) sv((uint8_t)(0xA0 + i), i < 9);
    CHECK(g_ir_saidas == 2 && g_ir_nvisto == 10 && g_ir_visto[0] == 0xA0 && g_ir_visto[9] == 0xA9, "...e de 10 bytes, na ordem");
    sv(0x02, true); for (int i = 0; i < IR_MAXLEN + 20; i++) sv((uint8_t)i, i < IR_MAXLEN + 19);
    CHECK(g_ir_saidas == 3 && g_ir_nvisto == IR_MAXLEN && g_ir_visto[IR_MAXLEN - 1] == (uint8_t)(IR_MAXLEN - 1), "...um quadro maior que 181 bytes sai cortado em 181");
    sv(0x02, false);
    CHECK(g_ir_saidas == 3, "...escrever sem nenhum byte não manda quadro");
    sv(0x01, true); CHECK(sv(0, true) == 0 && sv(0, false) == 0, "infravermelho: o comando 0x01 com a fila vazia devolve comprimento 0 e um byte de enchimento");
    static const uint8_t q1[3] = {0x11, 0x22, 0x33};
    nds_ir_rx(&G, 5000, q1, 3);
    G.now = 4999; sv(0x01, true);
    CHECK(sv(0, false) == 0, "...um quadro que ainda está no ar (disponível só em 5000) não aparece em 4999");
    G.now = 5000; sv(0x01, true);
    CHECK(sv(0, true) == 3 && sv(0, true) == 0x11 && sv(0, true) == 0x22 && sv(0, false) == 0x33, "...e aparece em 5000: comprimento 3 e os três bytes");
    sv(0x01, true); CHECK(sv(0, true) == 0 && sv(0, false) == 0, "...o quadro lido saiu da fila");
    for (int k = 0; k < IR_QN + 1; k++) { uint8_t q = (uint8_t)(0x40 + k); nds_ir_rx(&G, 0, &q, 1); }
    sv(0x01, true); CHECK(sv(0, true) == 1 && sv(0, false) == 0x41, "...fila cheia: o quadro mais antigo se perde (o 0x40) e o 0x41 passa a ser o primeiro");
    for (int k = 2; k < IR_QN; k++) { sv(0x01, true); sv(0, true); sv(0, false); }   /* descarta o 0x42 ao 0x47 */
    sv(0x01, true); CHECK(sv(0, true) == 1 && sv(0, false) == 0x48, "...e os quadros saem na ordem em que chegaram (do 0x41 ao 0x48)");
    sv(0x01, true); CHECK(sv(0, true) == 0 && sv(0, false) == 0, "...até esvaziar");
    nds_ir_rx(&G, 0, q1, 3);
    sv(0x07, true); CHECK(sv(0, true) == 0 && sv(0, false) == 0, "infravermelho: um comando desconhecido devolve zeros");
    sv(0x01, true); CHECK(sv(0, true) == 3, "...e não mexe na fila");
    sv(0, false);                                                              /* termina a transação: o quadro de 3 bytes sai da fila */
    nds_ir_rx(&G, 0, q1, 0); nds_ir_rx(&G, 0, q1, IR_MAXLEN + 1);
    sv(0x01, true); CHECK(sv(0, true) == 0 && sv(0, false) == 0, "...quadro vazio ou maior que 181 bytes não entra na fila");
    nds_ir_set(&G, NULL, NULL); g_ir_saidas = 0;
    sv(0x02, true); sv(0x56, false);
    CHECK(g_ir_saidas == 0, "sem saída ligada o quadro escrito some, sem derrubar nada");
    G.rom = NULL; G.rom_size = 0;
    free(G.save); reset(); cart_init(&G); CHECK(!G.save_ir, "sem o código de infravermelho, o SPI não ganha o byte de comando");
  }

  /* regressão do Black: o jogo solta o 'hold' no AUXSPICNT antes de mandar o último byte; esse byte ainda pertence à transação */
  sv_wren();
  sv_cmd3(0x0A, 0x200, true); sv(0xAB, true);
  sv_ctrl(false); auxspi_data(&G, 0xCD);
  CHECK(sv_peek(0x200) == 0xAB && sv_peek(0x201) == 0xCD, "último byte enviado depois de soltar o 'hold' ainda é gravado");

  sv_wren(); sv_cmd3(0x02, 0x300, true); sv(0x0F, false);
  sv_wren(); sv_cmd3(0x02, 0x300, true); sv(0xF0, false);
  CHECK(sv_peek(0x300) == 0x00, "programação de página (0x02) faz E bit a bit com o conteúdo, como a Flash de verdade");
  sv_wren(); sv_cmd3(0x0A, 0x300, true); sv(0xF0, false);
  CHECK(sv_peek(0x300) == 0xF0, "0x0A sobrescreve o byte (inclusive trocando bits de 0 para 1, o que 0x02 não faz)");
  sv_wren(); sv_cmd3(0x0A, 0x600, true); sv(0x12, true); sv(0x34, false);
  sv_wren(); sv_cmd3(0x0A, 0x600, true); sv(0x56, false);
  CHECK(sv_peek(0x600) == 0x56 && sv_peek(0x601) == 0x34, "regressão do Diamond: 0x0A parcial não apaga o resto da página (o jogo grava rodapés no meio de páginas com dados)");
  sv_wren(); sv_cmd3(0xDB, 0x300, false);
  CHECK(sv_peek(0x300) == 0xFF && sv_peek(0x2FF) == 0xFF, "apagar página (0xDB)");

  sv_wren(); sv_cmd3(0x0A, 0x10005, true); sv(0x66, false);
  sv_wren(); sv_cmd3(0x0A, 0x20005, true); sv(0x77, false);
  sv_wren(); sv_cmd3(0xD8, 0x10000, false);
  CHECK(sv_peek(0x10005) == 0xFF && sv_peek(0x20005) == 0x77, "apagar setor (0xD8) limpa 64 KB e preserva o resto");
  sv_cmd3(0x0B, 0x20005, true); sv(0, true);
  CHECK(sv(0, false) == 0x77, "leitura rápida (0x0B) tem um byte de espera");
  sv_cmd3(0x03, 0x7FFFF, true); sv(0, true);
  CHECK(sv(0, false) == G.save[0], "a leitura sequencial dá a volta no fim da Flash");
  sv_wren(); sv(0xC7, false);
  CHECK(sv_peek(0x20005) == 0xFF, "apagar tudo (0xC7)");
  free(G.save);

  puts("== save: arquivo, tipo por tamanho, EEPROM");
  char path[512];
  tmp_path(path, sizeof path, "jogo.sav");
  reset();
  snprintf(G.sav_path, sizeof G.sav_path, "%s", path);
  cart_init(&G);
  sv_wren(); sv_cmd3(0x0A, 0x500, true); sv(0x5A, false);
  CHECK(G.save_dirty, "escrita marca o save como sujo");
  save_flush(&G);
  uint8_t *file = malloc(0x80000);
  FILE *f = fopen(path, "rb");
  size_t got = f ? fread(file, 1, 0x80000, f) : 0;
  if (f) fclose(f);
  char tmp[600];
  snprintf(tmp, sizeof tmp, "%s.tmp", path);
  CHECK(got == 0x80000 && file[0x500] == 0x5A && !G.save_dirty && access(tmp, F_OK) != 0, "save_flush grava o arquivo inteiro de forma atômica (sem .tmp sobrando)");
  free(G.save);
  reset();
  snprintf(G.sav_path, sizeof G.sav_path, "%s", path);
  cart_init(&G);
  CHECK(sv_peek(0x500) == 0x5A && !G.save_dirty, "um novo cart_init recarrega o arquivo");
  sv_wren(); sv_cmd3(0x0A, 0x500, true); sv(0x6B, false);
  snprintf(G.sav_path, sizeof G.sav_path, "%s/nao/existe/jogo.sav", tmpdir);
  save_flush(&G);
  CHECK(G.save_dirty, "se o disco falha, o save continua sujo para tentar de novo");
  CHECK(G.save_failed && strstr(G.warn, "jogo.sav") && strstr(G.warn, "No such file"), "o erro de gravação deixa um aviso para o usuário, com o caminho e o motivo");
  G.warn[0] = 0; /* a casca mostrou e apagou o aviso */
  save_flush(&G);
  CHECK(G.save_failed && !G.warn[0], "uma segunda falha seguida não repete o aviso");
  snprintf(G.sav_path, sizeof G.sav_path, "%s", path);
  save_flush(&G);
  CHECK(!G.save_dirty && !G.save_failed, "uma gravação que dá certo apaga a marca de falha");
  free(G.save); free(file);

  static const struct { size_t size; int type; const char *what; } kinds[] = {
    {512, SAVE_EEPROM_TINY, "512 B: EEPROM pequena"}, {8192, SAVE_EEPROM, "8 KB: EEPROM"}, {32768, SAVE_FRAM, "32 KB: FRAM"},
    {65536, SAVE_EEPROM, "64 KB: EEPROM"}, {262144, SAVE_FLASH, "256 KB: Flash"}, {1048576, SAVE_FLASH, "1 MB: Flash"} };
  for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
    uint8_t *buf = malloc(kinds[i].size);
    memset(buf, 0xFF, kinds[i].size);
    tmp_path(path, sizeof path, "tipo.sav");
    write_file(path, buf, kinds[i].size);
    free(buf);
    reset();
    snprintf(G.sav_path, sizeof G.sav_path, "%s", path);
    cart_init(&G);
    CHECK(G.save_type == kinds[i].type && G.save_size == kinds[i].size, kinds[i].what);
    free(G.save);
  }

  tmp_path(path, sizeof path, "eeprom.sav");
  uint8_t *e = malloc(65536); memset(e, 0xFF, 65536); write_file(path, e, 65536); free(e);
  reset();
  snprintf(G.sav_path, sizeof G.sav_path, "%s", path);
  cart_init(&G);
  sv_wren(); sv(0x02, true); sv(0x12, true); sv(0x34, true); sv(0x99, false);
  sv(0x03, true); sv(0x12, true); sv(0x34, true);
  CHECK(sv(0, false) == 0x99, "EEPROM de 64 KB: endereço de 2 bytes");
  free(G.save);

  tmp_path(path, sizeof path, "tiny.sav");
  e = malloc(512); memset(e, 0xFF, 512); write_file(path, e, 512); free(e);
  reset();
  snprintf(G.sav_path, sizeof G.sav_path, "%s", path);
  cart_init(&G);
  sv_wren(); sv(0x0A, true); sv(0x05, true); sv(0x77, false);
  sv(0x03, true); sv(0x05, true);
  CHECK(sv(0, false) == 0xFF, "EEPROM de 512 B: a escrita 0x0A usa o bit A8 e não altera o endereço 0x005");
  sv(0x0B, true); sv(0x05, true);
  CHECK(sv(0, false) == 0x77, "e a leitura 0x0B (A8 = 1) encontra o byte em 0x105");
  free(G.save);
}

/* ---------------- Slot-1: leitura da ROM ---------------- */

static uint32_t rom_word(const uint8_t *rom, uint32_t a) { uint32_t v; memcpy(&v, rom + a, 4); return v; }

static void card_start(const uint8_t cmd[8], unsigned block) {
  memcpy(G.romcmd, cmd, 8);
  cart_romctrl_write(&G, 0x80000000u | (block << 24));
}
/* leva a transferência até o fim, devolvendo as palavras lidas */
static int card_run(uint32_t *out, int max) {
  int n = 0;
  while (G.card_busy && n < max) {
    G.now = G.ev[EV_CART];
    cart_event(&G);
    if (G.card_word_ready) out[n++] = cart_data_read(&G);
  }
  return n;
}

static void cart_tests(void) {
  puts("== Slot-1: comandos da ROM");
  reset();
  size_t rs = 2u << 20;
  uint8_t *rom = malloc(rs);
  for (size_t i = 0; i < rs; i++) rom[i] = (uint8_t)(i * 7 + (i >> 8) * 13 + 3);
  G.rom = rom; G.rom_size = rs;
  cart_init(&G);
  CHECK(G.card_chip_id == 0x000001C2, "ID do chip: fabricante 0xC2, capacidade (2 MB - 1) no byte 1");
  CHECK(cart_chip_id(3u << 20) == 0x000003C2 && cart_chip_id(512u << 10) == 0x000100C2 && cart_chip_id(256u << 20) == 0x0000FFC2 && cart_chip_id(512u << 20) == 0x0000FEC2,
        "ID do chip sobre o tamanho arredondado para potência de 2: 3 MB conta como 4, 256 MB = 0xFF, 512 MB = 0xFE, abaixo de 1 MB = 0x100");
  uint32_t w[256];
  static const uint8_t b7[8] = {0xB7, 0x00, 0x01, 0x00, 0x00, 0, 0, 0};
  card_start(b7, 1);
  CHECK(G.romctrl & 0x80000000u, "ROMCTRL fica ocupado enquanto lê");
  int n = card_run(w, 256);
  CHECK(n == 128 && w[0] == rom_word(rom, 0x10000) && w[127] == rom_word(rom, 0x101FC), "B7: 0x200 bytes a partir do endereço pedido");
  CHECK(!(G.romctrl & 0x80000000u) && !G.card_busy, "ao fim, o bit de ocupado é apagado");

  static const uint8_t b7wrap[8] = {0xB7, 0x00, 0x01, 0x0F, 0x00, 0, 0, 0};
  card_start(b7wrap, 1);
  n = card_run(w, 256);
  CHECK(n == 128 && w[0] == rom_word(rom, 0x10F00) && w[64] == rom_word(rom, 0x10000), "B7: a leitura dá a volta a cada 4 KB");

  static const uint8_t b7low[8] = {0xB7, 0x00, 0x00, 0x10, 0x00, 0, 0, 0};
  card_start(b7low, 1);
  n = card_run(w, 256);
  CHECK(n == 128 && w[0] == rom_word(rom, 0x8000), "B7 abaixo de 0x8000 devolve a área segura (0x8000 em diante)");

  /* além do fim do chip o endereço dá a volta (o chip não liga as linhas acima da capacidade). O overlay do Fly do Black 2 e do White 2 lê "capacidade + X" e exige o mesmo CRC
   * de X; com 0xFFFFFFFF ali o jogo apagava o próprio overlay e terminava. */
  static const uint8_t b7mir[8] = {0xB7, 0x00, 0x21, 0x00, 0x00, 0, 0, 0}; /* 0x210000 = capacidade (2 MB) + 0x10000 */
  card_start(b7mir, 1);
  n = card_run(w, 256);
  CHECK(n == 128 && w[0] == rom_word(rom, 0x10000) && w[127] == rom_word(rom, 0x101FC), "B7 além da capacidade do chip: espelha o endereço módulo a capacidade");
  static const uint8_t b7mirlow[8] = {0xB7, 0x00, 0x20, 0x10, 0x00, 0, 0, 0}; /* 0x201000 = capacidade + 0x1000 */
  card_start(b7mirlow, 1);
  n = card_run(w, 256);
  CHECK(n == 128 && w[0] == rom_word(rom, 0x8000) && w[127] == rom_word(rom, 0x81FC), "o espelho vem antes da área segura: capacidade + 0x1000 também devolve 0x8000 em diante");
  {
    size_t rs3 = 3u << 20; /* arquivo menor que o chip (3 MB num chip de 4 MB): o que está depois do arquivo é 0xFF e o espelho continua valendo acima de 4 MB */
    uint8_t *rom3 = malloc(rs3);
    for (size_t i = 0; i < rs3; i++) rom3[i] = (uint8_t)(i * 5 + (i >> 8) * 3 + 1);
    uint8_t *rom_ok = G.rom; size_t rs_ok = G.rom_size;
    G.rom = rom3; G.rom_size = rs3;
    static const uint8_t b7gap[8] = {0xB7, 0x00, 0x35, 0x00, 0x00, 0, 0, 0}; /* 0x350000: dentro do chip, depois do arquivo */
    card_start(b7gap, 1);
    n = card_run(w, 256);
    CHECK(n == 128 && w[0] == 0xFFFFFFFFu && w[127] == 0xFFFFFFFFu, "B7 entre o fim do arquivo e o fim do chip devolve 0xFF");
    static const uint8_t b7mir3[8] = {0xB7, 0x00, 0x41, 0x00, 0x00, 0, 0, 0}; /* 0x410000 = 4 MB + 0x10000 */
    card_start(b7mir3, 1);
    n = card_run(w, 256);
    CHECK(n == 128 && w[0] == rom_word(rom3, 0x10000), "e acima da capacidade (4 MB) o espelho volta ao começo do arquivo");
    G.rom = rom_ok; G.rom_size = rs_ok;
    free(rom3);
  }

  static const uint8_t c90[8] = {0x90, 0, 0, 0, 0, 0, 0, 0};
  card_start(c90, 7);
  n = card_run(w, 8);
  CHECK(n == 1 && w[0] == 0x000001C2, "comando 0x90 devolve o ID do chip (bloco de 4 bytes)");

  static const uint8_t c00[8] = {0};
  card_start(c00, 1);
  n = card_run(w, 256);
  CHECK(n == 128 && w[0] == rom_word(rom, 0) && w[64] == rom_word(rom, 0x100) && w[127] == rom_word(rom, 0x1FC), "comando 0x00 lê o cabeçalho");

  G.exmem &= ~0x800u;
  auxspi_ctrl(&G, 0x4000);
  card_start(b7, 1);
  card_run(w, 256);
  CHECK((G.iflag[0] & (1u << IRQ_CARDDONE)) && !(G.iflag[1] & (1u << IRQ_CARDDONE)), "IRQ 19 vai para o ARM9 quando ele é o dono do slot");
  G.iflag[0] = 0;
  G.exmem |= 0x800u;
  card_start(b7, 1);
  card_run(w, 256);
  CHECK(G.iflag[1] & (1u << IRQ_CARDDONE), "e para o ARM7 quando o bit 11 do EXMEMCNT é 1");

  /* DMA ligado ao slot: uma palavra por pedido do cartão */
  G.exmem &= ~0x800u;
  W9(0x040000B0, 0x04100010); W9(0x040000B4, 0x02200000);
  W9(0x040000B8, 128 | (2u << 23) | (1u << 26) | (5u << 27) | (1u << 31));
  card_start(b7, 1);
  for (int i = 0; i < 300 && G.card_busy; i++) { G.now = G.ev[EV_CART]; cart_event(&G); }
  CHECK(rd9(0x02200000) == rom_word(rom, 0x10000) && rd9(0x022001FC) == rom_word(rom, 0x101FC), "DMA com disparo do cartão (modo 5) copia o bloco inteiro");
  free(G.save);
  free(rom);
  G.rom = NULL;
}

/* ---------------- boot direto ---------------- */

static void boot_tests(void) {
  puts("== boot direto (sem BIOS)");
  uint8_t rom[0x10000];
  memset(rom, 0, sizeof rom);
  memcpy(rom + 0x0C, "TEST", 4);
  uint32_t hdr[8] = {0x4000, 0x02000800, 0x02000800, (uint32_t)sizeof P_boot9, 0x5000, 0x037F8000, 0x037F8000, (uint32_t)sizeof P_boot7};
  memcpy(rom + 0x20, hdr, sizeof hdr);
  memcpy(rom + 0x4000, P_boot9, sizeof P_boot9);
  memcpy(rom + 0x5000, P_boot7, sizeof P_boot7);
  char path[512], sav[512];
  tmp_path(path, sizeof path, "teste.nds");
  tmp_path(sav, sizeof sav, "teste.sav");
  write_file(path, rom, sizeof rom);
  remove(sav);
  if (G.g3.vram[0]) g3_free(&G);
  CHECK(nds_load(&G, path, sav), "nds_load aceita a ROM sintética");
  { /* a mesma ROM no meio de outro arquivo (o executável com ela embutida), com um deslocamento que não é múltiplo de 64 KiB: o mapeamento começa antes, no alinhamento */
    char emb[512];
    tmp_path(emb, sizeof emb, "teste_embutida.bin");
    enum { PRE = 100003 };
    static uint8_t big[PRE + sizeof rom + 9];
    memset(big, 0xAB, sizeof big);
    memcpy(big + PRE, rom, sizeof rom);
    write_file(emb, big, sizeof big);
    nds_free(&G);
    CHECK(nds_load_profile_at(&G, emb, PRE, sizeof rom, sav, 1) && G.rom_size == sizeof rom && rd9(0x02000800) == P_boot9[0] && rd7(0x037F8000) == P_boot7[0] && !memcmp(G.rom_hdr, rom, 0x200),
          "a ROM sai do meio de outro arquivo, mesmo com o deslocamento fora do alinhamento");
    nds_free(&G);
    CHECK(!nds_load_profile_at(&G, emb, sizeof big + 1, 0, sav, 1) && !G.rom, "um deslocamento depois do fim do arquivo é recusado");
    CHECK(!nds_load_profile_at(&G, emb, PRE, sizeof rom + 100, sav, 1) && !G.rom, "uma faixa que passa do fim do arquivo é recusada");
    remove(emb);
    if (G.g3.vram[0]) g3_free(&G);
    CHECK(nds_load(&G, path, sav), "...e a carga do arquivo inteiro continua igual");
  }
  CHECK(rd9(0x02000800) == P_boot9[0] && rd7(0x037F8000) == P_boot7[0], "os binários do ARM9 e do ARM7 são copiados para o endereço de carga (o do ARM7 vai para a WRAM dele)");
  CHECK(A9->pc == 0x02000800 && A7->pc == 0x037F8000, "cada processador começa no seu ponto de entrada");
  CHECK(G.wramcnt == 3 && A9->dtcm_base == 0x03000000 && A9->dtcm_size == 0x4000 && A9->r[13] == 0x03002F7C, "estado do firmware: WRAM compartilhada com o ARM7, DTCM de 16 KB em 0x03000000 e pilha do ARM9 dentro dela");
  CHECK(rd9(0x027FFE0C) == 0x54534554 && rd7(0x027FFE0C) == 0x54534554, "cabeçalho da ROM em 0x027FFE00, visível aos dois processadores");
  CHECK(rd9(0x027FF800) == G.card_chip_id, "ID do chip na memória principal (o SDK confere)");
  CHECK(bus7_rd32(&G, 0x04000134) == (0x8000u | 0x7Fu << 16) && bus7_rd32(&G, 0x04000308) == 0x1204 && (bus9_rd32(&G, 0x04000320) & 0xFF) == 46,
        "valores de repouso depois do boot direto: RCNT 0x8000, BIOSPROT 0x1204 e RDLINES_COUNT 46");
  CHECK(rd9(0x027FF868) == 0x3FE00, "endereço das configurações do usuário no firmware em 0x027FF868");
  CHECK(bus9_rd8(&G, 0x027FFC86) == 'P' && bus9_rd8(&G, 0x027FFC80) == 5, "configurações do usuário do firmware em 0x027FFC80");
  CHECK(bus9_rd8(&G, 0x027FFC80 + 0x58) == 0x08 && bus9_rd8(&G, 0x027FFC80 + 0x5C) == 16, "calibração da tela de toque copiada junto");
  nds_run_frame(&G);
  CHECK(rd9(0x02000F00) == 0x12345678, "o programa do ARM9 executou");
  CHECK(rd7(0x02000F04) == 0x9ABCDEF0, "o programa do ARM7 executou");
  nds_free(&G);

  uint8_t bad[0x4000];
  memset(bad, 0, sizeof bad);
  write_file(path, bad, sizeof bad);
  CHECK(!nds_load(&G, path, sav), "arquivo que não é uma ROM de DS é recusado");
  write_file(path, bad, 100);
  CHECK(!nds_load(&G, path, sav), "arquivo pequeno demais é recusado");
}


/* ---------------- vídeo 2D ---------------- */

/* o motor 2D põe cada canal de 5 bits em 6 (x2) e o final em 8 repetindo os 2 bits de cima: 31 vira 62 e depois 251; só o branco forçado e a tela
 * desligada chegam a 255 (63 de 6 bits) */
enum { RED = 0xFFFB0000, GREEN = 0xFF00FB00, BLUE = 0xFF0000FB, WHITE = 0xFFFFFFFF, BLACK = 0xFF000000 };
#define PIX(e, x, y) (G.fb[e][(y) * SCREEN_W + (x)])

static void line_of(int y) { for (int i = 0; i < 3; i++) ppu_latch_dispcnt(&G); /* o DISPCNT já vale (o atraso de duas linhas tem teste próprio) */ ppu_prerender_objs(&G, y); ppu_render_line(&G, y); }

/* motor A com o banco A como memória dos fundos (0x06000000) e o banco B como memória dos objetos (0x06400000) */
static void ppu_reset(void) {
  reset();
  W9B(0x04000240, 0x81);
  W9B(0x04000241, 0x82);
  W9H(0x05000000, 0x7C00);                     /* pano de fundo azul */
  W9H(0x05000002, 0x001F);                     /* cor 1 do fundo: vermelho */
  W9H(0x05000004, 0x03E0);                     /* cor 2: verde */
  W9H(0x05000202, 0x03E0);                     /* cor 1 do objeto: verde */
  W9H(0x05000204, 0x001F);                     /* cor 2 do objeto: vermelho */
}
static void fill_tile4(uint32_t base, int tile, uint8_t idx) {
  for (int i = 0; i < 32; i++) W9B(base + tile * 32 + i, idx | idx << 4);
}

static void ppu_tests(void) {
  puts("== vídeo 2D: fundos de texto");
  ppu_reset();
  fill_tile4(0x06000000, 1, 1);
  W9H(0x06000800, 1);                           /* mapa em 0x800: primeiro bloco usa o tile 1 */
  W9(0x04000000, 0x00010100);
  W9H(0x04000008, 0x0100);
  line_of(0);
  CHECK(PIX(0, 0, 0) == RED && PIX(0, 7, 0) == RED && PIX(0, 8, 0) == BLUE, "BG0 4 bits: o tile 1 pinta 8 pixels de vermelho; o tile 0 é transparente e deixa o pano de fundo");
  W9(0x04000000, 0x00010000);                   /* BG0 desligado */
  for (int i = 0; i < 3; i++) ppu_latch_dispcnt(&G);
  W9(0x04000000, 0x00010100);                   /* ligado de novo, na linha 0 */
  for (int y = 0; y < 3; y++) { ppu_latch_dispcnt(&G); ppu_render_line(&G, y); }
  CHECK(PIX(0, 0, 0) == BLUE && PIX(0, 0, 1) == BLUE && PIX(0, 0, 2) == RED, "ligar o BG0 só vale duas linhas depois (as linhas 0 e 1 mostram o pano de fundo)");
  W9(0x04000000, 0x00010000);
  ppu_latch_dispcnt(&G); ppu_render_line(&G, 3);
  CHECK(PIX(0, 0, 3) == BLUE, "desligar o BG0 vale na hora");
  W9(0x04000000, 0x00010000);                   /* só o pano de fundo */
  idle_both();
  static const uint32_t raster[] = {0xE3A00404, 0xE3A03405, 0xE3A0201F,   /* r0 = IO, r3 = paleta, r2 = vermelho */
                                    0xE1D010B6, 0xE351000A, 0x1AFFFFFC,   /* espera VCOUNT == 10 */
                                    0xE1C320B0, 0xEAFFFFFE};              /* troca a cor do pano de fundo e para */
  put_arm(A9, 0x02000000, raster, (int)(sizeof raster / 4));
  start(A9, 0x02000000, false);
  nds_run_frame(&G);
  CHECK(PIX(0, 0, 9) == BLUE && PIX(0, 0, 10) == RED && PIX(0, 0, 11) == RED,
        "a linha é desenhada no começo do HBlank: o que o programa escreve logo depois do início da linha 10 já vale para ela, não só para a 11");
  W9H(0x05000000, 0x7C00);                      /* o pano de fundo volta a ser azul */
  W9(0x04000000, 0x00010180);                   /* BG0 ligado com o bloqueio de tela (bit 7) */
  for (int i = 0; i < 3; i++) ppu_latch_dispcnt(&G);
  W9(0x04000000, 0x00010100);                   /* bloqueio desligado: só vale duas linhas depois */
  for (int y = 0; y < 3; y++) { ppu_latch_dispcnt(&G); ppu_render_line(&G, y); }
  CHECK(PIX(0, 0, 0) == WHITE && PIX(0, 0, 1) == WHITE && PIX(0, 0, 2) == RED, "desligar o bloqueio de tela só vale duas linhas depois (as linhas 0 e 1 saem brancas); ligá-lo vale na hora");
  W9(0x04000000, 0x00010180);
  ppu_latch_dispcnt(&G); ppu_render_line(&G, 3);
  CHECK(PIX(0, 0, 3) == WHITE, "ligar o bloqueio de tela vale na hora");
  W9(0x04000000, 0x00010100);
  for (int i = 0; i < 3; i++) ppu_latch_dispcnt(&G);
  W9(0x04000000, 0x00010400 | 6);               /* modo 6, só o BG2 */
  W9H(0x0400000C, 2 << 14 | 0x2000);            /* bitmap grande de 512x256 (tamanho 2), com repetição */
  W9H(0x04000020, 0x100); W9H(0x04000026, 0x100);
  G.ref_x[0][0] = 0; G.ref_y[0][0] = 300 << 8;
  W9B(0x06000000 + 44 * 512, 1);                /* linha 44: vermelho; a 300 só valeria num bitmap de 512 de altura */
  line_of(0);
  CHECK(PIX(0, 0, 0) == RED, "bitmap grande de 512x256: a linha 300 dá a volta e cai na 44");
  W9H(0x04000020, 0); W9H(0x04000026, 0);
  W9(0x04000000, 0x00010100 | 6);
  line_of(0);
  CHECK(PIX(0, 0, 0) == BLUE, "modo 6: o BG0 só existe como camada 3D, o fundo de texto não aparece (só o bitmap grande no BG2)");
  W9(0x04000000, 0x00010100 | 7);
  line_of(0);
  CHECK(PIX(0, 0, 0) == RED, "modo 7: só os fundos de texto 0 e 1");
  W9(0x04000000, 0x00010100);
  W9H(0x04000010, 4);
  line_of(0);
  CHECK(PIX(0, 3, 0) == RED && PIX(0, 4, 0) == BLUE, "rolagem horizontal de 4 pixels");
  W9H(0x04000010, 0);

  /* tile 2: só o primeiro pixel de cada linha; tile 3: só a primeira linha */
  for (int r = 0; r < 8; r++) W9B(0x06000000 + 2 * 32 + r * 4, 0x01);
  for (int i = 0; i < 4; i++) W9B(0x06000000 + 3 * 32 + i, 0x11);
  W9H(0x06000800, 2);
  line_of(0);
  CHECK(PIX(0, 0, 0) == RED && PIX(0, 1, 0) == BLUE, "o primeiro nibble é o pixel da esquerda");
  W9H(0x06000800, 2 | 0x400);
  line_of(0);
  CHECK(PIX(0, 0, 0) == BLUE && PIX(0, 7, 0) == RED, "espelhamento horizontal");
  W9H(0x06000800, 3);
  line_of(0); line_of(7);
  CHECK(PIX(0, 0, 0) == RED && PIX(0, 0, 7) == BLUE, "tile com só a linha 0 pintada");
  W9H(0x06000800, 3 | 0x800);
  line_of(0); line_of(7);
  CHECK(PIX(0, 0, 0) == BLUE && PIX(0, 0, 7) == RED, "espelhamento vertical");

  /* paleta do mapa: 4 bits altos escolhem o banco de 16 cores */
  W9H(0x05000020 + 2, 0x03E0);
  W9H(0x06000800, 1 | (1 << 12));
  line_of(0);
  CHECK(PIX(0, 0, 0) == GREEN, "banco de paleta 1 vem do mapa");

  /* 256 cores */
  for (int i = 0; i < 64; i++) W9B(0x06000000 + 4 * 64 + i, 2);
  W9H(0x06000800, 4);
  W9H(0x04000008, 0x0180);
  line_of(0);
  CHECK(PIX(0, 0, 0) == GREEN && PIX(0, 7, 0) == GREEN && PIX(0, 8, 0) == BLUE, "fundo de 256 cores");

  puts("== vídeo 2D: mosaico");
  ppu_reset();
  fill_tile4(0x06000000, 1, 1);
  for (int i = 0; i < 4; i++) W9B(0x06000000 + 3 * 32 + i, 0x11); /* tile 3: só a linha 0 pintada */
  W9H(0x06000800, 3); W9H(0x06000840, 3);                           /* tiles 3 nas duas primeiras linhas do mapa */
  W9(0x04000000, 0x00010100);
  W9H(0x04000008, 0x0100);
  for (int y = 0; y < 12; y++) line_of(y);
  CHECK(PIX(0, 0, 0) == RED && PIX(0, 0, 1) == BLUE && PIX(0, 0, 8) == RED, "sem mosaico: cada linha é a sua (só a linha 0 de cada tile é vermelha)");
  W9H(0x04000008, 0x0140);                   /* BG0 com mosaico... */
  W9H(0x0400004C, 0x0030);                   /* ...vertical de 4 linhas (valor 3 nos bits 4-7) */
  for (int y = 0; y < 12; y++) line_of(y);
  CHECK(PIX(0, 0, 0) == RED && PIX(0, 0, 1) == RED && PIX(0, 0, 3) == RED, "mosaico vertical: as linhas 1 a 3 repetem a linha 0 do bloco");
  CHECK(PIX(0, 0, 4) == BLUE && PIX(0, 0, 7) == BLUE, "...o bloco seguinte começa na linha 4, que no tile é transparente");
  CHECK(PIX(0, 0, 8) == RED && PIX(0, 0, 11) == RED, "...e o terceiro bloco (linhas 8 a 11) repete a linha 8, a primeira de outro tile");
  W9H(0x04000008, 0x0100);                   /* mosaico desligado no BG: a configuração do registrador não vale */
  for (int y = 0; y < 12; y++) line_of(y);
  CHECK(PIX(0, 0, 1) == BLUE, "sem o bit de mosaico no BG0, o registrador é ignorado");
  W9H(0x0400004C, 0);

  puts("== vídeo 2D: modos de exibição e brilho");
  ppu_reset();
  fill_tile4(0x06000000, 1, 1);
  W9H(0x06000800, 1);
  W9H(0x04000008, 0x0100);
  W9(0x04000000, 0x00010100 | 0x80);
  line_of(0);
  CHECK(PIX(0, 0, 0) == WHITE, "bit 7 do DISPCNT (tela em branco forçado) mostra branco");
  W9(0x04000000, 0x00000100);
  line_of(0);
  CHECK(PIX(0, 0, 0) == WHITE, "modo de exibição 0 mostra branco");
  W9(0x04000000, 0x00010100);
  G.powcnt1 &= ~2u;
  line_of(0);
  CHECK(PIX(0, 0, 0) == BLACK && PIX(0, 100, 0) == BLACK, "motor A desligado no POWCNT1: preto");
  G.powcnt1 |= 2u;

  W9H(0x0400006C, 0x4000 | 8);
  line_of(0);
  CHECK(PIX(0, 0, 0) == 0xFFFB7D7D && PIX(0, 100, 0) == 0xFF7D7DFB, "brilho mestre para cima, 8/16 (63 - c) * 8 / 16 sem viés: vermelho puro vira 251,125,125");
  W9H(0x0400006C, 0x8000 | 8);
  line_of(0);
  CHECK(PIX(0, 0, 0) == 0xFF7D0000 && PIX(0, 100, 0) == 0xFF00007D, "brilho mestre para baixo, 8/16, com viés 15: 62 vira 31 (125)");
  W9H(0x0400006C, 0x4000 | 16);
  line_of(0);
  CHECK(PIX(0, 0, 0) == WHITE && PIX(0, 100, 0) == WHITE, "brilho mestre 16/16 para cima: branco");
  W9H(0x0400006C, 0);

  puts("== vídeo 2D: captura de tela");
  ppu_reset();
  W9B(0x04000243, 0x80);                      /* banco D em LCDC (0x06860000) */
  W9H(0x05000000, 0x001F);                    /* pano de fundo vermelho */
  W9H(0x06860000, 0x7C00);                    /* o que a VRAM já tem: azul */
  W9(0x04000000, 0x000E0000);                 /* modo 2: a tela mostra o banco D (bits 18-19 = 3), nenhuma camada ligada */
  W9(0x04000064, 0x80000000 | 3 << 16 | 3 << 20 | 16);   /* captura 256x192 no banco D, fonte A (saída do motor 2D) com EVA = 16 */
  line_of(0);
  CHECK(PIX(0, 0, 0) == BLUE, "modo 2: a tela mostra a VRAM lida antes da captura da mesma linha");
  CHECK(bus9_rd16(&G, 0x06860000) == 0x801F, "a captura grava a saída do motor 2D (vermelho, alfa 1) mesmo com a tela mostrando a VRAM, não lixo");
  line_of(0);
  CHECK(PIX(0, 0, 0) == RED, "a linha seguinte mostra o que a captura gravou");
  W9B(0x04000243, 0);                         /* banco D fora de LCDC: a captura não grava e a tela mostra preto */
  W9H(0x06860000, 0x7C00);
  line_of(0);
  CHECK(PIX(0, 0, 0) == BLACK, "banco fora de LCDC no modo 2: preto");
  W9(0x04000064, 0);

  puts("== vídeo 2D: efeitos de mistura");
  ppu_reset();
  fill_tile4(0x06000000, 1, 1);
  for (int i = 0; i < 32; i++) W9H(0x06000800 + 2 * i, 1);
  W9H(0x04000008, 0x0100);
  W9(0x04000000, 0x00010100);
  W9H(0x04000050, 0x0001 | 0x0040 | 0x2000);   /* BG0 sobre o pano de fundo, mistura alfa */
  W9H(0x04000052, 8 | (8 << 8));
  line_of(0);
  CHECK(PIX(0, 0, 0) == 0xFF7D007D, "mistura alfa 8/16 + 8/16 de vermelho e azul: (62 * 8 + 62 * 8 + 8) >> 4 = 31 de 6 bits");
  W9H(0x04000052, 16 | (0 << 8));
  line_of(0);
  CHECK(PIX(0, 0, 0) == RED, "alfa 16/0: só a camada de cima");
  W9H(0x04000050, 0x0001 | 0x0080);            /* clarear */
  W9H(0x04000054, 16);
  line_of(0);
  CHECK(PIX(0, 0, 0) == WHITE, "clarear 16/16 o BG0: branco");
  W9H(0x04000050, 0x0001 | 0x00C0);            /* escurecer */
  line_of(0);
  CHECK(PIX(0, 0, 0) == BLACK, "escurecer 16/16 o BG0: preto");
  W9H(0x04000050, 0x0002 | 0x0080);            /* o efeito mira outro fundo: o BG0 fica intacto */
  line_of(0);
  CHECK(PIX(0, 0, 0) == RED, "o efeito só vale para a camada marcada no BLDCNT");

  puts("== vídeo 2D: janelas");
  W9H(0x04000050, 0);
  W9(0x04000000, 0x00010100 | 0x2000);          /* janela 0 ligada */
  W9H(0x04000040, (10 << 8) | 20);              /* x de 10 a 20 */
  W9H(0x04000044, (0 << 8) | 192);
  W9H(0x04000048, 0x0020);                      /* dentro da janela 0: nenhum fundo */
  W9H(0x0400004A, 0x003F);                      /* fora: tudo */
  for (int y = 0; y <= 5; y++) ppu_update_windows(&G, y); /* a faixa de linhas liga na linha de cima (0) e fica ligada */
  line_of(5);
  CHECK(PIX(0, 9, 5) == RED && PIX(0, 10, 5) == BLUE && PIX(0, 19, 5) == BLUE && PIX(0, 20, 5) == RED, "a janela 0 esconde o BG0 em [10, 20)");
  W9H(0x04000044, (100 << 8) | 192);
  G.win_active[0][0] = 0; /* uma janela nova começa desligada: só liga quando a linha chega a Y1 */
  for (int y = 0; y <= 5; y++) ppu_update_windows(&G, y);
  line_of(5);
  CHECK(PIX(0, 15, 5) == RED, "fora do intervalo vertical a janela não vale");

  puts("== turbo: o quadro que ninguém verá não é composto, mas deixa o mesmo estado");
  ppu_reset();
  W9(0x04000000, 0x00010100 | 0x2000);
  W9H(0x04000040, (200 << 8) | 50);             /* x1 = 200 > x2 = 50: a faixa de colunas termina a linha ligada */
  W9H(0x04000044, (0 << 8) | 192);
  W9H(0x04000048, 0x0020); W9H(0x0400004A, 0x003F);
  W9H(0x04000022, 0x20); W9H(0x04000026, 0x113); /* BG2PB e BG2PD: o ponto de referência anda a cada linha */
  G.win_active[0][0] = 0; G.ref_x[0][0] = 0x1000; G.ref_y[0][0] = 0x2000;
  for (int y = 0; y <= 5; y++) ppu_update_windows(&G, y);
  line_of(5);
  uint8_t win_cheio = G.win_active[0][0];
  int32_t rx_cheio = G.ref_x[0][0], ry_cheio = G.ref_y[0][0];
  G.win_active[0][0] = 0; G.ref_x[0][0] = 0x1000; G.ref_y[0][0] = 0x2000;
  for (int y = 0; y <= 5; y++) ppu_update_windows(&G, y);
  PIX(0, 15, 5) = 0xDEADBEEF;
  G.skip_draw = true;
  for (int i = 0; i < 3; i++) ppu_latch_dispcnt(&G);
  ppu_render_line(&G, 5);
  G.skip_draw = false;
  CHECK((win_cheio & 2) && G.win_active[0][0] == win_cheio, "pular o desenho: o trinco horizontal da janela termina a linha como se ela tivesse sido desenhada");
  CHECK(G.ref_x[0][0] == rx_cheio && G.ref_y[0][0] == ry_cheio && rx_cheio != 0x1000, "pular o desenho: o ponto de referência dos fundos afins avança igual");
  CHECK(PIX(0, 15, 5) == 0xDEADBEEF, "pular o desenho: a linha pulada não é composta");
  G.skip_draw = true; G.cap_recent = 0; G.dispcapcnt = 0;
  CHECK(ppu_skipping(&G), "pula quando o quadro não será visto");
  G.dispcapcnt = 0x80000000u;
  CHECK(!ppu_skipping(&G), "...mas não com a captura de tela ligada (ela grava a imagem na VRAM e o jogo a lê)");
  G.dispcapcnt = 0; G.cap_recent = 5;
  CHECK(!ppu_skipping(&G), "...nem logo depois de ela ter estado ligada");
  G.cap_recent = 0; G.skip_draw = false;
  CHECK(!ppu_skipping(&G), "...nem quando o quadro será visto");
  G.skip_draw = true; G.dispcapcnt = 0x80000000u; PIX(0, 15, 6) = 0xDEADBEEF;
  for (int i = 0; i < 3; i++) ppu_latch_dispcnt(&G);
  ppu_render_line(&G, 6);
  CHECK(PIX(0, 15, 6) != 0xDEADBEEF && G.cap_recent == 300, "com a captura ligada num quadro sem imagem a linha é composta, e o jogo passa a ficar 300 quadros sem pulos");
  G.skip_draw = false; G.dispcapcnt = 0; G.cap_recent = 0;

  puts("== vídeo 2D: objetos desenhados com uma linha de antecedência e mosaico de OBJ");
  ppu_reset();
  fill_tile4(0x06400000, 0, 1);
  W9(0x04000000, 0x00011000 | 0x10);
  for (int i = 0; i < 128; i++) W9H(0x07000000 + 8 * i, 0x200);   /* todos os objetos desligados */
  W9H(0x07000002, 20); W9H(0x07000004, 0);
  idle_both();
  static const uint32_t spr[] = {0xE3A00404, 0xE3A03407, 0xE3A0200A,   /* r0 = IO, r3 = OAM, r2 = 10 (y, ligado) */
                                 0xE1D010B6, 0xE351000A, 0x1AFFFFFC,   /* espera VCOUNT == 10 */
                                 0xE1C320B0, 0xEAFFFFFE};              /* liga o objeto 0 com y = 10 e para */
  put_arm(A9, 0x02000000, spr, (int)(sizeof spr / 4));
  start(A9, 0x02000000, false);
  nds_run_frame(&G);
  CHECK(PIX(0, 20, 10) == BLUE && PIX(0, 20, 11) == GREEN && PIX(0, 20, 17) == GREEN && PIX(0, 20, 18) == BLUE,
        "os objetos de uma linha são desenhados no HBlank da anterior: ligado pelo programa já na linha 10, o objeto de y = 10 só aparece da linha 11 em diante");

  ppu_reset();
  W9(0x04000000, 0x00011000 | 0x10);
  for (int r = 0; r < 8; r++) for (int b = 0; b < 4; b++) W9B(0x06400000 + r * 4 + b, (r & 1) ? 0x22 : 0x21); /* linhas pares: verde e vermelho alternados; ímpares: vermelhas */
  for (int i = 0; i < 128; i++) W9H(0x07000000 + 8 * i, 0x200);
  W9H(0x07000000, 10 | 0x1000); W9H(0x07000002, 20); W9H(0x07000004, 0);   /* objeto 0 em (20, 10), com mosaico */
  W9H(0x0400004C, 3 << 8 | 1 << 12);                                       /* blocos de 4 pontos por 2 linhas */
  G.line = LINES - 1;
  for (int i = 0; i < 3; i++) ppu_latch_dispcnt(&G);
  ppu_prerender_objs(&G, 0);
  for (int y = 0; y < 14; y++) { G.line = y; ppu_latch_dispcnt(&G); ppu_render_line(&G, y); ppu_prerender_objs(&G, y + 1); }
  G.line = 0;
  CHECK(PIX(0, 20, 10) == GREEN && PIX(0, 21, 10) == GREEN && PIX(0, 23, 10) == GREEN && PIX(0, 24, 10) == GREEN && PIX(0, 25, 10) == GREEN,
        "mosaico horizontal de OBJ: os pontos de cada bloco de 4 repetem o primeiro (sem mosaico o pixel 21 seria vermelho; o 25 é do bloco que começa no 24, não do que começa no 20)");
  CHECK(PIX(0, 20, 11) == GREEN && PIX(0, 21, 11) == GREEN && PIX(0, 20, 13) == GREEN,
        "mosaico vertical de OBJ: a linha 11 repete a 10 e a 13 repete a 12 (sem mosaico as linhas ímpares são vermelhas)");

  /* mosaico horizontal com dois objetos de prioridades diferentes no mesmo bloco: um ponto de prioridade mais alta começa um bloco novo */
  ppu_reset();
  W9(0x04000000, 0x00011000 | 0x10);
  fill_tile4(0x06400000, 0, 1);                 /* tile 0: verde */
  fill_tile4(0x06400000, 1, 2);                 /* tile 1: vermelho */
  for (int i = 0; i < 128; i++) W9H(0x07000000 + 8 * i, 0x200);
  W9H(0x07000000, 10 | 0x1000); W9H(0x07000002, 20); W9H(0x07000004, 0 | 1 << 10);        /* A: tile 0, prioridade 1, em x = 20 */
  W9H(0x07000008, 10 | 0x1000); W9H(0x0700000A, 22); W9H(0x0700000C, 1 | 0 << 10);        /* B: tile 1, prioridade 0, em x = 22 */
  W9H(0x0400004C, 3 << 8);                      /* blocos de 4 pontos, sem mosaico vertical */
  G.line = LINES - 1;
  for (int i = 0; i < 3; i++) ppu_latch_dispcnt(&G);
  ppu_prerender_objs(&G, 0);
  for (int y = 0; y < 12; y++) { G.line = y; ppu_latch_dispcnt(&G); ppu_render_line(&G, y); ppu_prerender_objs(&G, y + 1); }
  G.line = 0;
  CHECK(PIX(0, 20, 10) == GREEN && PIX(0, 21, 10) == GREEN && PIX(0, 22, 10) == RED && PIX(0, 23, 10) == RED,
        "mosaico de OBJ: no bloco de 4, o ponto do objeto de prioridade mais alta (x = 22) começa um bloco novo e os seguintes o repetem");

  puts("== vídeo 2D: objetos");
  ppu_reset();
  fill_tile4(0x06400000, 0, 1);
  W9(0x04000000, 0x00011000 | 0x10);            /* objetos ligados, mapeamento 1D */
  W9H(0x07000000, 10);                          /* atributo 0: y = 10, quadrado */
  W9H(0x07000002, 20);                          /* atributo 1: x = 20, tamanho 8x8 */
  W9H(0x07000004, 0);                           /* atributo 2: tile 0, paleta 0 */
  for (int i = 1; i < 128; i++) W9H(0x07000000 + 8 * i, 0x200);   /* os outros 127 desligados */
  line_of(10); line_of(17); line_of(18); line_of(9);
  CHECK(PIX(0, 20, 10) == GREEN && PIX(0, 27, 10) == GREEN && PIX(0, 28, 10) == BLUE && PIX(0, 19, 10) == BLUE, "objeto 8x8 em (20, 10)");
  CHECK(PIX(0, 20, 17) == GREEN && PIX(0, 20, 18) == BLUE && PIX(0, 20, 9) == BLUE, "e ocupa exatamente 8 linhas");
  W9H(0x07000002, 20 | 0x1000);
  W9H(0x07000004, 0);
  for (int r = 0; r < 8; r++) W9B(0x06400000 + 32 * 1 + r * 4, 0x01);
  W9H(0x07000004, 1);
  line_of(10);
  CHECK(PIX(0, 27, 10) == GREEN && PIX(0, 20, 10) == BLUE, "espelhamento horizontal do objeto: o pixel 0 do tile vai para x = 27");

  /* prioridade entre objeto e fundo: com a mesma prioridade o objeto fica na frente */
  fill_tile4(0x06000000, 1, 1);
  for (int i = 0; i < 64; i++) W9H(0x06000800 + 2 * i, 1);
  W9H(0x04000008, 0x0100);
  W9(0x04000000, 0x00011000 | 0x10 | 0x0100);
  W9H(0x07000002, 20);
  W9H(0x07000004, 0);
  line_of(10);
  CHECK(PIX(0, 20, 10) == GREEN, "objeto e BG0 com prioridade 0: o objeto vence");
  W9H(0x07000004, 1 << 10);
  line_of(10);
  CHECK(PIX(0, 20, 10) == RED, "objeto com prioridade 1 fica atrás do BG0 de prioridade 0");
  W9H(0x07000004, 1 << 10); W9H(0x04000008, 0x0102);
  line_of(10);
  CHECK(PIX(0, 20, 10) == GREEN, "BG0 com prioridade 2: o objeto de prioridade 1 passa na frente");
  /* dois objetos na mesma posição: com a mesma prioridade vale o de menor índice no OAM; com prioridade menor vale o outro */
  fill_tile4(0x06400000, 2, 2);
  W9H(0x07000008, 10); W9H(0x0700000A, 20); W9H(0x0700000C, 2 | (1 << 10));
  line_of(10);
  CHECK(PIX(0, 20, 10) == GREEN, "objetos de mesma prioridade: o de menor índice no OAM fica na frente");
  W9H(0x0700000C, 2);
  line_of(10);
  CHECK(PIX(0, 20, 10) == RED, "o objeto de prioridade numericamente menor passa na frente mesmo com índice maior");
  W9H(0x07000008, 0x200);
  W9H(0x07000004, 0);
  W9H(0x05000200 + 17 * 2, 0x7FFF);              /* cor 17 da paleta de objetos: branco */
  W9H(0x07000000, 10 | 0x2000);                  /* 256 cores: o tile 0 passa a ter 64 bytes, e a primeira linha é 0x11 */
  line_of(10);
  CHECK(PIX(0, 20, 10) == 0xFFFBFBFB, "objeto de 256 cores indexa a paleta inteira (cor 0x11: o branco de uma paleta é 62 de 6 bits, 251)");
}

static void ppu_other_tests(void) {
  puts("== vídeo 2D: fundo afim, VRAM direta e motor B");
  ppu_reset();
  W9(0x04000000, 0x00010402);                   /* modo 2, BG2 ligado: afim */
  W9H(0x0400000C, 0x0100);                      /* BG2CNT: base do mapa em 0x800, caracteres em 0, 128x128 */
  for (int i = 0; i < 64; i++) W9B(0x06000000 + 64 + i, 2);   /* tile 1 inteiro na cor 2 (verde) */
  W9B(0x06000800, 1);
  W9H(0x04000020, 0x100); W9H(0x04000022, 0); W9H(0x04000024, 0); W9H(0x04000026, 0x100);
  W9(0x04000028, 0); W9(0x0400002C, 0);
  ppu_vblank(&G);
  line_of(0);
  CHECK(PIX(0, 0, 0) == GREEN && PIX(0, 7, 0) == GREEN && PIX(0, 8, 0) == BLUE, "BG2 afim com PA = PD = 1,0: um tile de 8x8");
  W9H(0x04000020, 0x80); W9H(0x04000026, 0x80);
  ppu_vblank(&G);
  line_of(0);
  CHECK(PIX(0, 15, 0) == GREEN && PIX(0, 16, 0) == BLUE, "PA = PD = 0,5 amplia por dois");

  ppu_reset();
  W9B(0x04000240, 0x80);                        /* banco A em LCDC para escrever os pixels */
  W9H(0x06800000 + 3 * 512 + 10, 0x03E0);
  W9B(0x04000240, 0x80);
  W9(0x04000000, 0x00020000);                   /* modo de exibição 2: bitmap direto do banco A */
  line_of(3); line_of(4);
  CHECK(PIX(0, 5, 3) == GREEN && PIX(0, 0, 3) == BLACK && PIX(0, 5, 4) == BLACK, "exibição direta da VRAM: RGB555 do banco A");

  ppu_reset();
  W9B(0x04000248, 0x81);                        /* banco H = fundos do motor B */
  W9H(0x05000400, 0x7C00); W9H(0x05000402, 0x001F);
  for (int i = 0; i < 32; i++) W9B(0x06200000 + 32 + i, 0x11);
  W9H(0x06200800, 1);
  W9(0x04001000, 0x00010100);
  W9H(0x04001008, 0x0100);
  line_of(0);
  CHECK(PIX(1, 0, 0) == RED && PIX(1, 8, 0) == BLUE, "motor B desenha na própria memória e paleta (0x05000400)");
  CHECK(PIX(0, 0, 0) == WHITE, "e não mexe no motor A (modo de exibição 0: branco)");

  /* FIFO de exibição pela memória principal (DISP_MMEM_FIFO, 0x04000068; modo de exibição 3; fonte B da captura; DMA de modo 4), como no melonDS */
  ppu_reset(); idle_both();
  W9(0x04000068, 0x03E0001F);
  CHECK(G.dfifo[0] == 0x001F && G.dfifo[1] == 0x03E0 && G.dfifo_w == 2, "escrita de 32 bits na FIFO: dois pixels, o ponteiro anda 2");
  W9H(0x04000068, 0x7C00); CHECK(G.dfifo[2] == 0x7C00 && G.dfifo_w == 2, "16 bits na parte baixa: guarda sem andar");
  W9H(0x0400006A, 0x0123); CHECK(G.dfifo[3] == 0x0123 && G.dfifo_w == 4, "16 bits na parte alta: guarda e anda 2");
  W9B(0x04000068, 0x12); CHECK(G.dfifo[4] == 0x1212, "8 bits: o byte vale nos dois lados do pixel");
  W9B(0x0400006B, 0); CHECK(G.dfifo_w == 6, "o byte mais alto só anda o ponteiro");
  for (int i = 0; i < 16; i++) G.dfifo[i] = (i % 3 == 0) ? 0x001F : (i % 3 == 1) ? 0x03E0 : 0x7C00;
  G.dfifo_w = 0; G.dfifo_r = 0;
  W9(0x04000000, 0x00030000);                   /* modo de exibição 3 */
  nds_run_frame(&G);
  CHECK(PIX(0, 0, 100) == RED && PIX(0, 1, 100) == GREEN && PIX(0, 2, 100) == BLUE && PIX(0, 16, 100) == RED && PIX(0, 17, 100) == GREEN, "modo 3: a tela repete os 16 pixels da FIFO (ela nunca esvazia)");
  CHECK(PIX(0, 15, 5) == RED && PIX(0, 255, 5) == RED && PIX(0, 254, 5) == BLUE, "...até o fim da linha (o último pixel é o 15 do ciclo)");
  G.dfifo_r = 3; G.dfifo_w = 6; nds_run_frame(&G);
  CHECK(G.dfifo_r == 0 && G.dfifo_w == 0, "a FIFO volta ao começo no VBlank (os dois ponteiros)");

  /* o DMA de modo 4 do ARM9 alimenta a FIFO: 4 palavras a cada 8 pixels, e a imagem é a sequência da memória */
  ppu_reset(); idle_both();
  for (int i = 0; i < 0xC000; i++) W9H(0x02200000 + 2 * i, (uint16_t)i); /* 191 linhas de 256 pixels */
  W9(0x040000B0, 0x02200000); W9(0x040000B4, 0x04000068); W9(0x040000B8, 4 | (2u << 21) | (1u << 25) | (1u << 26) | (4u << 27) | (1u << 31));
  nds_run_frame(&G);                            /* sem o modo 3 nem a captura: só o DMA de modo 4 faz o controlador de vídeo ler a FIFO */
  CHECK(G.dfifo_line[0] == (uint16_t)(190 * 256) && G.dfifo_line[5] == (uint16_t)(190 * 256 + 5) && G.dfifo_line[255] == (uint16_t)(190 * 256 + 255), "DMA de modo 4: os pixels de uma linha são a sequência da memória de origem");

  /* a fonte B da captura (bit 25) lê a FIFO: B sozinha copia a linha para o banco de destino */
  ppu_reset(); idle_both();
  W9B(0x04000242, 0x80);                        /* banco C em LCDC */
  for (int i = 0; i < 16; i++) G.dfifo[i] = (uint16_t)(0x8000 | (i + 1));
  W9(0x04000000, 0x00010000);
  W9(0x04000064, 16 | (16u << 8) | (2u << 16) | (1u << 25) | (1u << 29) | (1u << 31)); /* destino C, fonte B (FIFO) */
  nds_run_frame(&G);
  CHECK(G.vram[2 * 0x20000 + 256] == 0x01 && G.vram[2 * 0x20000 + 258] == 0x02 && G.vram[2 * 0x20000 + 286] == 0x10 && G.vram[2 * 0x20000 + 288] == 0x01, "captura com a fonte B na FIFO: a linha (a 1, a primeira do quadro depois do reset) tem os 16 pixels da FIFO repetidos");
}


/* ---------------- 3D ---------------- */

#define G3(cmd, v) W9(0x04000400 + 4 * (cmd), (v))
#define OP_MTX_MODE 0x10
#define OP_PUSH 0x11
#define OP_POP 0x12
#define OP_IDENTITY 0x15
#define OP_SCALE 0x1B
#define OP_TRANS 0x1C
#define OP_COLOR 0x20
#define OP_TEXCOORD 0x22
#define OP_VTX16 0x23
#define OP_POLYATTR 0x29
#define OP_TEXIMAGE 0x2A
#define OP_BEGIN 0x40
#define OP_END 0x41
#define OP_SWAP 0x50
#define OP_VIEWPORT 0x60
#define OP_BOX_TEST 0x70
#define OP_POS_TEST 0x71

static const uint32_t ATTR_BOTH = 0xC0 | (31u << 16), ATTR_FRONT = 0x80 | (31u << 16), ATTR_BACK = 0x40 | (31u << 16);

static void g3_setup(void) {
  reset();
  W9(0x04000350, 0);                            /* fundo transparente */
  W9(0x04000354, 0x7FFF);
  G3(OP_MTX_MODE, 0); G3(OP_IDENTITY, 0);       /* projeção */
  G3(OP_MTX_MODE, 2); G3(OP_IDENTITY, 0);       /* posição */
  G3(OP_VIEWPORT, 0 | 0 << 8 | 255 << 16 | 191u << 24);
}
static void vtx(int x, int y, int z) { G3(OP_VTX16, (uint32_t)(x & 0xFFFF) | (uint32_t)(y & 0xFFFF) << 16); G3(OP_VTX16, (uint32_t)(z & 0xFFFF)); }
/* triângulo grande no meio da tela: (-0.5,-0.5), (0.5,-0.5), (0,0.5) com z dado; sentido anti-horário no espaço de recorte = frente */
static void tri(uint32_t attr, uint32_t color, int z, bool reversed) {
  G3(OP_POLYATTR, attr);
  G3(OP_COLOR, color);
  G3(OP_BEGIN, 0);
  vtx(-0x800, -0x800, z);
  if (reversed) { vtx(0, 0x800, z); vtx(0x800, -0x800, z); }
  else { vtx(0x800, -0x800, z); vtx(0, 0x800, z); }
  G3(OP_END, 0);
}
static void g3_next(NDS *n) { g3_vblank(n); g3_start(n); } /* o VBlank e, 22 linhas depois, o desenho */
static void g3_frame(void) { G3(OP_SWAP, 0); g3_next(&G); }
static uint32_t px3(int x, int y) { return G.fb3d[y * 256 + x]; }
static int alpha3(int x, int y) { return (int)(px3(x, y) >> 24); }
/* a saída 3D tem 6 bits por canal; col3 a mostra em 5 bits (o bit baixo some) para comparar com as cores de 15 bits dos testes */
static uint16_t col3(int x, int y) { uint32_t p = px3(x, y); return (uint16_t)(((p & 63) >> 1) | (((p >> 8) & 63) >> 1) << 5 | (((p >> 16) & 63) >> 1) << 10); }
static bool near555(uint16_t a, uint16_t b, int tol) {
  for (int s = 0; s <= 10; s += 5) { int d = (int)((a >> s) & 31) - (int)((b >> s) & 31); if (d < -tol || d > tol) return false; }
  return true;
}
static int pos_test(int x, int y, int z, int out[4]) {
  G3(OP_POS_TEST, (uint32_t)(x & 0xFFFF) | (uint32_t)(y & 0xFFFF) << 16);
  G3(OP_POS_TEST, (uint32_t)(z & 0xFFFF));
  for (int i = 0; i < 4; i++) out[i] = (int32_t)rd9(0x04000620 + 4 * i);
  return out[3];
}

static void gpu3d_tests(void) {
  puts("== 3D: geometria");
  g3_setup();
  int r[4];
  G3(OP_TRANS, 1 << 12); G3(OP_TRANS, 2 << 12); G3(OP_TRANS, 4 << 12);
  G3(OP_SCALE, 2 << 12); G3(OP_SCALE, 2 << 12); G3(OP_SCALE, 2 << 12);
  pos_test(1 << 12, 1 << 12, 1 << 12, r);
  CHECK(r[0] == 3 << 12 && r[1] == 4 << 12 && r[2] == 6 << 12 && r[3] == 1 << 12, "MTX_TRANS seguido de MTX_SCALE: (1,1,1) vira (2,2,2) + (1,2,4) = (3,4,6) (a escala age primeiro)");
  g3_setup();
  G3(OP_TRANS, 1 << 12); G3(OP_TRANS, 0); G3(OP_TRANS, 0);
  G3(OP_PUSH, 0);
  G3(OP_TRANS, 1 << 12); G3(OP_TRANS, 0); G3(OP_TRANS, 0);
  pos_test(0, 0, 0, r);
  CHECK(r[0] == 2 << 12, "duas translações somam");
  G3(OP_POP, 1);
  pos_test(0, 0, 0, r);
  CHECK(r[0] == 1 << 12, "MTX_POP volta à matriz salva por MTX_PUSH");
  CHECK(!(rd9(0x04000600) & 0x8000), "sem erro de pilha até aqui");
  G3(OP_POP, 1);
  CHECK(rd9(0x04000600) & 0x8000, "POP com a pilha vazia liga o erro do GXSTAT (bit 15)");
  G.c9.time += 100000; /* o motor de geometria leva alguns ciclos em cada comando: com o tempo passado a FIFO esvazia */
  CHECK(((rd9(0x04000600) >> 24) & 0xE) == 6, "GXSTAT: FIFO vazia e abaixo da metade (bits 25 e 26) e o motor parado (bit 27) depois que o tempo passa");
  pos_test(1 << 12, 1 << 12, 1 << 12, r);
  CHECK(r[0] == 0 && r[1] == 0 && r[2] == 0 && ((rd9(0x04000600) >> 8) & 31) == 31,
        "o POP sem nada empilhado dá a volta no ponteiro (0 - 1 = 63) e carrega a entrada 31, que ninguém gravou: matriz zerada, ponteiro 31, como na referência");
  g3_setup();
  for (int i = 0; i < 31; i++) G3(OP_PUSH, 0);
  CHECK(!(rd9(0x04000600) & 0x8000) && ((rd9(0x04000600) >> 8) & 31) == 31, "31 PUSH cabem na pilha de posição sem erro");
  G3(OP_PUSH, 0);
  CHECK((rd9(0x04000600) & 0x8000) && ((rd9(0x04000600) >> 8) & 31) == 0, "o 32º PUSH liga o erro e o ponteiro (6 bits) passa de 31 para 32: os 5 de baixo leem 0");
  W9(0x04000600, 0x8000);
  CHECK(!(rd9(0x04000600) & 0x8000), "escrever 1 no bit 15 do GXSTAT reconhece o erro");
  G3(OP_MTX_MODE, 0); G3(OP_PUSH, 0);
  CHECK((rd9(0x04000600) >> 13 & 1) && !(rd9(0x04000600) & 0x8000), "PUSH na projeção: o nível 1 aparece no bit 13 do GXSTAT");
  G3(OP_PUSH, 0);
  CHECK((rd9(0x04000600) & 0x8000) && !(rd9(0x04000600) >> 13 & 1), "um segundo PUSH na projeção liga o erro e o ponteiro de 1 bit volta a 0");
  G3(OP_PUSH, 0); W9(0x04000600, 0x8000);
  CHECK(!(rd9(0x04000600) >> 13 & 1), "reconhecer o erro zera o ponteiro da pilha de projeção");

  g3_setup();
  G3(OP_BOX_TEST, 0xF800u | 0xF800u << 16); G3(OP_BOX_TEST, 0xF800u | 0x1000u << 16); G3(OP_BOX_TEST, 0x1000u | 0x1000u << 16);
  CHECK(rd9(0x04000600) & 2, "BOX_TEST: caixa dentro do volume de visão");
  G3(OP_BOX_TEST, 0x5000u | 0x5000u << 16); G3(OP_BOX_TEST, 0x5000u | 0x1000u << 16); G3(OP_BOX_TEST, 0x1000u | 0x1000u << 16);
  CHECK(!(rd9(0x04000600) & 2), "BOX_TEST: caixa fora do volume");
  G3(OP_BOX_TEST, 0xE000u | 0xE000u << 16); G3(OP_BOX_TEST, 0xE000u | 0x4000u << 16); G3(OP_BOX_TEST, 0x4000u | 0x4000u << 16);
  CHECK(!(rd9(0x04000600) & 2), "BOX_TEST: a caixa que envolve o volume inteiro sem que nenhuma face o toque dá falso (as seis faces são recortadas, como na referência)");

  puts("== 3D: tempo da FIFO de comandos (GXSTAT, interrupção, DMA de modo 7, SWAP_BUFFERS)");
  g3_setup();
  G.c9.time += 100000;
  CHECK((rd9(0x04000600) >> 24 & 0xE) == 6 && (rd9(0x04000600) >> 16 & 0x1FF) == 0, "FIFO vazia: nível 0, bits 25 e 26 ligados, motor livre");
  W9(0x04000400, 0x15151515); /* quatro MTX_IDENTITY (19 ciclos do barramento cada) */
  CHECK(rd9(0x04000600) >> 27 & 1, "logo depois de uma escrita o motor está ocupado (bit 27)");
  CHECK(!(rd9(0x04000600) >> 14 & 1), "MTX_IDENTITY não liga o bit 14 (só MTX_PUSH e MTX_POP)");
  G.c9.time += 1000;
  CHECK(!(rd9(0x04000600) >> 27 & 1) && (rd9(0x04000600) >> 26 & 1), "...e 1000 ciclos depois (4 x 38 + 8) ele terminou e a FIFO está vazia");
  g3_setup();
  G.c9.time += 100000;
  G3(OP_PUSH, 0);
  CHECK(rd9(0x04000600) >> 14 & 1, "MTX_PUSH pendente liga o bit 14 (pilha ocupada)");
  G.c9.time += 1000;
  CHECK(!(rd9(0x04000600) >> 14 & 1), "...e ele cai quando o comando termina");
  g3_setup();
  G.c9.time += 100000;
  for (int i = 0; i < 40; i++) W9(0x04000400, 0x15151515); /* 160 entradas de 38 ciclos do ARM9: a FIFO enche acima de metade */
  { uint32_t st = rd9(0x04000600); uint32_t lv = st >> 16 & 0x1FF;
    CHECK(lv >= 140 && lv <= 160 && !(st >> 25 & 1) && !(st >> 26 & 1), "160 entradas empilhadas: nível entre 140 e 160 (as 4 primeiras estão no PIPE), acima de metade (bit 25 desligado) e não vazia"); }
  G.c9.time += 100000;
  CHECK((rd9(0x04000600) >> 16 & 0x1FF) == 0, "passado o tempo todo a FIFO esvaziou");
  g3_setup();
  G.c9.time = 1000000;
  int64_t t0 = G.c9.time;
  for (int i = 0; i < 120; i++) W9(0x04000400, 0x15151515); /* 480 entradas: passam dos 260 da FIFO com o PIPE, e o processador espera */
  CHECK(G.c9.time - t0 > 7000 && G.c9.time - t0 < 10000, "FIFO cheia: o processador espera pelas vagas (as 220 entradas que não cabem em 260, a 38 ciclos cada, dão uns 8.400 ciclos)");
  CHECK((rd9(0x04000600) >> 16 & 0x1FF) <= 256, "...e o nível nunca passa de 256");

  /* interrupção: nível 2 = vazia */
  g3_setup();
  G.c9.time += 100000;
  G.ie[0] = 1u << IRQ_GXFIFO; G.iflag[0] = 0;
  W9(0x04000600, 0x80000000);
  CHECK(G.iflag[0] >> IRQ_GXFIFO & 1, "modo 2 (vazia) com a FIFO vazia: o pedido sai na hora da escrita");
  G.iflag[0] = 0;
  for (int i = 0; i < 6; i++) W9(0x04000400, 0x15151515);
  W9(0x04000600, 0x80000000);
  CHECK(!(G.iflag[0] >> IRQ_GXFIFO & 1), "modo 2 com a FIFO ainda cheia: sem pedido");
  CHECK(G.ev[EV_GX] != INT64_MAX && G.ev[EV_GX] > G.c9.time, "...e o evento do pedido fica marcado para o instante em que ela esvazia");
  g3_event(&G, G.c9.time + 100000);
  CHECK(G.iflag[0] >> IRQ_GXFIFO & 1, "...e na hora marcada o pedido sai");
  /* modo 1 = abaixo de metade */
  g3_setup();
  G.c9.time += 100000;
  G.iflag[0] = 0;
  for (int i = 0; i < 60; i++) W9(0x04000400, 0x15151515); /* 240 entradas: acima de metade */
  W9(0x04000600, 0x40000000);
  CHECK(!(G.iflag[0] >> IRQ_GXFIFO & 1), "modo 1 (abaixo de metade) com a FIFO acima de metade: sem pedido");
  g3_event(&G, G.c9.time + 20000);
  CHECK(G.iflag[0] >> IRQ_GXFIFO & 1, "...e quando o motor a consome até abaixo de metade o pedido sai");
  W9(0x04000600, 0);

  /* o pedido é de NÍVEL: reconhecê-lo com a condição ainda verdadeira o traz de volta na hora (sem isso, com o tempo do barramento ligado o White parava esperando a interrupção) */
  g3_setup();
  G.c9.time += 100000;
  G.ie[0] = 1u << IRQ_GXFIFO; G.iflag[0] = 0;
  W9(0x04000600, 0x40000000);
  CHECK(G.iflag[0] >> IRQ_GXFIFO & 1, "modo 1 com a FIFO vazia: o pedido sai na hora da escrita");
  W9(0x04000214, 1u << IRQ_GXFIFO);
  CHECK(G.iflag[0] >> IRQ_GXFIFO & 1, "reconhecer o pedido com a condição ainda verdadeira (FIFO abaixo de metade): ele volta na hora");
  W9(0x04000600, 0);
  W9(0x04000214, 1u << IRQ_GXFIFO);
  CHECK(!(G.iflag[0] >> IRQ_GXFIFO & 1), "com o modo 0 (nunca) reconhecer limpa o pedido de vez");
  W9(0x04000600, 0x80000000);
  for (int i = 0; i < 6; i++) W9(0x04000400, 0x15151515);
  G.iflag[0] = 0;
  W9(0x04000214, 1u << IRQ_GXFIFO);
  CHECK(!(G.iflag[0] >> IRQ_GXFIFO & 1), "modo 2 (vazia) com a FIFO ainda cheia: reconhecer não traz o pedido de volta");
  W9(0x04000600, 0);

  /* DMA de modo 7: 112 palavras por vez, só com a FIFO abaixo de metade */
  g3_setup();
  G.c9.time += 100000;
  for (int i = 0; i < 150; i++) bus9_wr32(&G, 0x02000000 + 4 * i, (i % 5) == 0 ? 0x22222222u : 0u); /* TEXCOORD x4 e quatro parâmetros: uma entrada por palavra de parâmetro */
  W9(0x040000D4, 0x02000000); W9(0x040000D8, 0x04000400); W9(0x040000DC, 150 | 2u << 21 | 1u << 26 | 7u << 27 | 1u << 31);
  CHECK(G.dma[0][3].n == 150 - 112 && G.dma[0][3].active, "DMA de modo 7: a primeira rajada leva 112 palavras (restam 38) e o canal fica esperando");
  g3_event(&G, G.c9.time + 100000);
  CHECK(G.dma[0][3].n == 0 && !G.dma[0][3].active, "...e a segunda rajada, quando a FIFO esvazia, leva o resto e termina");
  g3_setup();
  G.c9.time += 100000;
  for (int i = 0; i < 70; i++) W9(0x04000400, 0x15151515); /* 280 entradas: a FIFO passa de metade */
  W9(0x040000D4, 0x02000000); W9(0x040000D8, 0x04000400); W9(0x040000DC, 150 | 2u << 21 | 1u << 26 | 7u << 27 | 1u << 31);
  CHECK(G.dma[0][3].n == 150 && G.dma[0][3].active, "com a FIFO acima de metade o DMA de modo 7 não transfere nada");
  g3_event(&G, G.c9.time + 30000);
  CHECK(G.dma[0][3].n < 150, "...e começa quando o nível cai abaixo de metade");
  G.dma[0][3].active = false; G.dma[0][3].cnt = 0;

  /* SWAP_BUFFERS: o motor para até o VBlank, e o que vem depois já é do quadro seguinte */
  g3_setup();
  G.c9.time += 100000;
  tri(ATTR_BOTH, 0x001F, 0, false); /* triângulo vermelho */
  G3(OP_SWAP, 0);
  for (int i = 0; i < 4; i++) G3(OP_COLOR, 0x03E0);
  G.c9.time += 100000;
  CHECK((rd9(0x04000600) >> 27 & 1) && G.g3.gx_cnt == 4, "depois do SWAP_BUFFERS o motor fica ocupado até o VBlank e as quatro entradas que vieram depois esperam na fila");
  g3_next(&G);
  CHECK(col3(128, 96) == 0x001F, "o triângulo do quadro que acabou de ser trocado é o desenhado");
  G.c9.time += 100000;
  CHECK(!(rd9(0x04000600) >> 27 & 1), "depois do VBlank o motor retira o que esperava e termina");
  g3_setup();
  W9(0x04000350, 0);
  tri(ATTR_BOTH, 0x001F, 0, false);
  G3(OP_SWAP, 0);
  tri(ATTR_BOTH, 0x7C00, 0, false); /* escrito antes do VBlank, mas é do quadro seguinte (no aparelho esperaria na FIFO) */
  g3_next(&G);
  CHECK(col3(128, 96) == 0x001F, "o triângulo escrito depois do SWAP_BUFFERS e antes do VBlank não entra no quadro que está sendo trocado");
  G3(OP_SWAP, 0);
  g3_next(&G);
  CHECK(col3(128, 96) == 0x7C00, "...e aparece no quadro seguinte");

  puts("== 3D: rasterização");
  g3_setup();
  W9(0x04000350, 0x7C00 | (31u << 16));
  g3_frame();
  CHECK(px3(0, 0) >> 24 == 31 && col3(0, 0) == 0x7C00 && col3(255, 191) == 0x7C00, "sem polígonos, a camada 3D é a cor de fundo (alfa 31)");
  g3_setup();
  g3_frame();
  CHECK(alpha3(10, 10) == 0, "fundo com alfa 0 é transparente");

  puts("== turbo: o 3D que ninguém verá não é renderizado");
  g3_setup();
  G.defer_3d = true; G.next_draw = true;
  W9(0x04000350, 0x7C00 | (31u << 16));
  g3_frame();
  CHECK(G.fb3d_valid && !G.fb3d_stale && col3(0, 0) == 0x7C00, "com o quadro seguinte desenhado, o VBlank renderiza o 3D");
  G.next_draw = false;
  W9(0x04000350, 0x03E0 | (31u << 16));
  g3_frame();
  CHECK(G.fb3d_stale && !G.fb3d_valid && col3(0, 0) == 0x7C00, "com o seguinte pulado, o VBlank não renderiza (a camada 3D fica como estava) e marca a imagem como velha");
  G.next_draw = true;
  g3_next(&G);
  CHECK(G.fb3d_valid && !G.fb3d_stale && col3(0, 0) == 0x03E0, "o VBlank seguinte a um pulado renderiza mesmo sem troca de buffers nem de registradores (a imagem de antes não serve)");
  G.next_draw = false; G.cap_recent = 2;
  W9(0x04000350, 0x001F | (31u << 16));
  g3_frame();
  CHECK(G.fb3d_valid && col3(0, 0) == 0x001F && G.cap_recent == 1, "com a captura ligada há pouco o 3D é renderizado sempre, e o prazo corre a cada VBlank");
  G.defer_3d = false; G.cap_recent = 0;

  puts("== o 3D desenha na linha 214: vale a textura que o jogo trocou durante o VBlank");
  for (int volta = 0; volta < 2; volta++) { /* 0: a contagem passa pela linha 214; 1: o jogo escreve no VCOUNT e a pula */
    g3_setup();
    W9(0x04000060, 1);
    W9B(0x04000240, 0x80); W9H(0x06800000, 0x801F); W9B(0x04000240, 0x83); /* textura de um ponto vermelho */
    G3(OP_TEXIMAGE, 7u << 26); G3(OP_TEXCOORD, 0);
    tri(ATTR_BOTH, 0x7FFF, 0, false);
    G3(OP_SWAP, 0);
    G.line = 191; nds_ev_line(&G, G.ev[EV_LINE]);
    bool espera = G.line == 192 && G.fb3d_due == G3_DUE_ALL;
    W9B(0x04000240, 0x80); W9H(0x06800000, 0xFC00); W9B(0x04000240, 0x83); /* no VBlank ela vira azul */
    while (G.line != 213) nds_ev_line(&G, G.ev[EV_LINE]);
    espera &= G.fb3d_due == G3_DUE_ALL;
    if (volta) G.vcount_next = 262 + 1;
    nds_ev_line(&G, G.ev[EV_LINE]);
    CHECK(espera && G.line == (volta ? 0 : 214) && !G.fb3d_due && col3(128, 100) == 0x7C00,
          volta ? "...também se a contagem pular a linha 214: desenha antes da primeira linha visível" : "a cena entregue no VBlank só é desenhada na linha 214, com a textura nova");
  }
  g3_setup();
  G.defer_3d = true; G.next_draw = false; G.skip_draw = true;
  W9(0x04000350, 0x03E0 | (31u << 16)); G3(OP_SWAP, 0);
  G.line = 191; nds_ev_line(&G, G.ev[EV_LINE]);
  while (G.line != 220) nds_ev_line(&G, G.ev[EV_LINE]);
  CHECK(G.fb3d_stale && !G.fb3d_valid, "um quadro que ninguém verá passa da linha 214 sem desenhar");
  nds_set_draw(&G, true, true);
  nds_run_frame(&G);
  CHECK(G.fb3d_valid && col3(0, 0) == 0x03E0, "...e o quadro mostrado depois dele desenha o 3D antes de rodar");
  G.defer_3d = false; G.skip_draw = false;

  g3_setup();
  tri(ATTR_BOTH, 0x001F, 0, false);
  g3_frame();
  CHECK(alpha3(128, 100) == 31 && col3(128, 100) == 0x001F, "triângulo vermelho cobre o centro");
  CHECK(alpha3(70, 60) == 0 && alpha3(60, 140) == 0 && alpha3(128, 150) == 0, "e deixa o resto transparente");
  CHECK(alpha3(70, 140) == 31 && alpha3(185, 140) == 31, "pontos perto da base do triângulo estão dentro");

  g3_setup();
  tri(ATTR_FRONT, 0x001F, 0, false);
  g3_frame();
  CHECK(alpha3(128, 100) == 31, "face da frente (anti-horário no espaço de recorte) é desenhada");
  g3_setup();
  tri(ATTR_FRONT, 0x001F, 0, true);
  g3_frame();
  CHECK(alpha3(128, 100) == 0, "face de trás é descartada quando só a frente é pedida");
  g3_setup();
  tri(ATTR_BACK, 0x001F, 0, true);
  g3_frame();
  CHECK(alpha3(128, 100) == 31, "e desenhada quando só o verso é pedido");
  g3_setup();
  tri(ATTR_BACK, 0x001F, 0, false);
  g3_frame();
  CHECK(alpha3(128, 100) == 0, "verso pedido: a face da frente some");

  g3_setup();
  tri(ATTR_BOTH, 0x001F, 0x800, false);
  tri(ATTR_BOTH, 0x03E0, -0x800, false);
  g3_frame();
  CHECK(col3(128, 100) == 0x03E0, "teste de profundidade: o triângulo mais perto (verde) vence mesmo desenhado depois");
  g3_setup();
  tri(ATTR_BOTH, 0x03E0, -0x800, false);
  tri(ATTR_BOTH, 0x001F, 0x800, false);
  g3_frame();
  CHECK(col3(128, 100) == 0x03E0, "e o mais longe (vermelho) não sobrescreve o que está na frente");

  g3_setup();
  W9(0x04000060, 0x08);                          /* mistura alfa ligada */
  W9(0x04000350, 0x03E0 | (31u << 16));
  tri(0xC0 | (16u << 16), 0x001F, 0, false);
  g3_frame();
  {
    uint16_t c = col3(128, 100);
    CHECK((c & 31) >= 14 && (c & 31) <= 18 && ((c >> 5) & 31) >= 12 && ((c >> 5) & 31) <= 16, "polígono translúcido (alfa 16/31) mistura vermelho com o fundo verde");
  }
  CHECK(alpha3(128, 100) == 31, "e a camada continua opaca onde o fundo era opaco");
  g3_setup();
  W9(0x04000060, 0x08);
  tri(0xC0 | (16u << 16), 0x001F, 0, false);
  g3_frame();
  CHECK(alpha3(128, 100) > 0 && alpha3(128, 100) < 31, "sobre fundo transparente o alfa do polígono fica na camada 3D (para misturar com o 2D)");

  puts("== 3D: texturas e FIFO empacotada");
  g3_setup();
  W9B(0x04000240, 0x80);
  for (int t = 0; t < 8; t++) for (int s = 0; s < 8; s++) W9H(0x06800000 + (t * 8 + s) * 2, s < 4 ? 0x83E0 : 0xFC00);
  W9B(0x04000240, 0x83);
  W9(0x04000060, 0x01);
  G3(OP_TEXIMAGE, 7u << 26);
  G3(OP_POLYATTR, ATTR_BOTH);
  G3(OP_COLOR, 0x7FFF);
  G3(OP_BEGIN, 0);
  G3(OP_TEXCOORD, 0); vtx(-0x800, -0x800, 0);
  G3(OP_TEXCOORD, 128); vtx(0x800, -0x800, 0);
  G3(OP_TEXCOORD, 64u | 128u << 16); vtx(0, 0x800, 0);
  G3(OP_END, 0);
  g3_frame();
  CHECK(near555(col3(90, 140), 0x03E0, 1) && near555(col3(170, 140), 0x7C00, 1), "textura de cor direta 8x8: metade esquerda verde, direita azul, interpolada pelos vértices");
  g3_setup();
  W9(0x04000060, 0x01);
  G3(OP_TEXIMAGE, 7u << 26);
  W9B(0x04000240, 0x80);
  for (int i = 0; i < 64; i++) W9H(0x06800000 + i * 2, 0x03E0);   /* alfa 0: texels transparentes */
  W9B(0x04000240, 0x83);
  tri(ATTR_BOTH, 0x7FFF, 0, false);
  g3_frame();
  CHECK(alpha3(128, 100) == 0, "texel com o bit de alfa zerado não é desenhado");

  g3_setup();
  /* o mesmo triângulo vermelho, mas pela FIFO de comandos empacotados (GXFIFO): 4 comandos por palavra, depois os parâmetros */
  W9(0x04000400, OP_POLYATTR | OP_COLOR << 8 | OP_BEGIN << 16 | (uint32_t)OP_VTX16 << 24);
  W9(0x04000400, ATTR_BOTH); W9(0x04000400, 0x001F); W9(0x04000400, 0);
  W9(0x04000400, 0xF800F800u); W9(0x04000400, 0);
  W9(0x04000400, OP_VTX16 | OP_VTX16 << 8 | OP_END << 16 | (uint32_t)OP_SWAP << 24);
  W9(0x04000400, 0xF8000800u); W9(0x04000400, 0);
  W9(0x04000400, 0x08000000u); W9(0x04000400, 0);
  W9(0x04000400, 0);
  g3_next(&G);
  CHECK(alpha3(128, 100) == 31 && col3(128, 100) == 0x001F, "comandos empacotados: 4 comandos por palavra seguidos dos seus parâmetros");
}

/* ---------------- alta resolução (hires.h) ---------------- */

/* As tarefas em outra thread, de mentira: `begin` só anota e `wait` faz tudo, de trás para a frente. O que muda entre os dois não pode aparecer na imagem. */
static struct { void (*fn)(void *, int); void *ctx; int count, begun; } g_job;
static void job_begin(void (*fn)(void *, int), void *ctx, int count) {
  CHECKQ(!g_job.fn, "um desenho só começa depois de o anterior terminar");
  g_job.fn = fn; g_job.ctx = ctx; g_job.count = count; g_job.begun++;
}
static void job_wait(void) {
  void (*fn)(void *, int) = g_job.fn;
  g_job.fn = NULL;
  for (int i = g_job.count; fn && i-- > 0;) fn(g_job.ctx, i);
}

static uint32_t g_rs = 1;
static uint32_t rn(uint32_t n) { g_rs ^= g_rs << 13; g_rs ^= g_rs >> 17; g_rs ^= g_rs << 5; return g_rs % n; }

/* um quadro como o motor o faz: as 192 linhas (o que o 2D mostra), a imagem do quadro e o VBlank do 3D com a cena que acabou de ser enviada */
static void hr_swap(uint32_t how) { G3(OP_SWAP, how); g3_next(&G); }
static void hr_lines(void) {
  for (int y = 0; y < 192; y++) { ppu_latch_dispcnt(&G); ppu_update_windows(&G, y); ppu_render_line(&G, y); ppu_prerender_objs(&G, y + 1); }
}
static void hr_show(void) { hr_lines(); hires_frame(&G); }

/* a imagem tem de ser a do aparelho com cada pixel repetido k vezes; devolve quantos pixels diferem */
static int hr_diff(const Hires *h, int k) {
  int w = 0, hh = 0, bad = 0;
  const uint32_t *p = hires_image(h, &w, &hh);
  if (!p || w != 256 * k || hh != 192 * k) return -1;
  for (int y = 0; y < hh; y++) for (int x = 0; x < w; x++) bad += p[y * w + x] != G.fb[0][y / k * 256 + x / k];
  return bad;
}

/* pixels exatos: com a projeção identidade, x em 1/32 e y (de 3 em 3) em 1/128 de unidade caem em pixels inteiros */
static void hr_vtx(int px, int py, int z) { vtx((px - 128) * 32, (96 - py) / 3 * 128, z); }
static bool hr_back; /* os vértices na ordem contrária: o verso do polígono */
static void hr_quad(int x0, int y0, int x1, int y1, int z, int s, int t, int step) {
  G3(OP_BEGIN, 1);
  if (hr_back) {
    G3(OP_TEXCOORD, (uint32_t)(s & 0xFFFF) | (uint32_t)(t & 0xFFFF) << 16); hr_vtx(x0, y0, z);
    G3(OP_TEXCOORD, (uint32_t)((s + (x1 - x0) * step) & 0xFFFF) | (uint32_t)(t & 0xFFFF) << 16); hr_vtx(x1, y0, z);
    G3(OP_TEXCOORD, (uint32_t)((s + (x1 - x0) * step) & 0xFFFF) | (uint32_t)((t + (y1 - y0) * step) & 0xFFFF) << 16); hr_vtx(x1, y1, z);
    G3(OP_TEXCOORD, (uint32_t)(s & 0xFFFF) | (uint32_t)((t + (y1 - y0) * step) & 0xFFFF) << 16); hr_vtx(x0, y1, z);
    G3(OP_END, 0);
    return;
  }
  G3(OP_TEXCOORD, (uint32_t)(s & 0xFFFF) | (uint32_t)(t & 0xFFFF) << 16); hr_vtx(x0, y0, z);
  G3(OP_TEXCOORD, (uint32_t)(s & 0xFFFF) | (uint32_t)((t + (y1 - y0) * step) & 0xFFFF) << 16); hr_vtx(x0, y1, z);
  G3(OP_TEXCOORD, (uint32_t)((s + (x1 - x0) * step) & 0xFFFF) | (uint32_t)((t + (y1 - y0) * step) & 0xFFFF) << 16); hr_vtx(x1, y1, z);
  G3(OP_TEXCOORD, (uint32_t)((s + (x1 - x0) * step) & 0xFFFF) | (uint32_t)(t & 0xFFFF) << 16); hr_vtx(x1, y0, z);
  G3(OP_END, 0);
}

/* a cena toda ao acaso: polígonos retos em pixels inteiros, de cor lisa e profundidade constante, com todos os modos; e o 2D com registradores, VRAM, paletas e objetos ao acaso. Nela a alta resolução tem
 * de dar a imagem do aparelho, ponto por ponto */
static void hr_random_scene(void) {
  g3_setup();
  g_rs = g_rs * 2654435761u + 77;
  for (int i = 0; i < 0xA4000; i += 4) { uint32_t v = rn(0xFFFFFFFFu); if (rn(3) == 0) v = 0; memcpy(G.vram + i, &v, 4); }
  for (int i = 0; i < 0x800; i++) { G.pal[i] = (uint8_t)rn(256); G.oam[i] = (uint8_t)rn(256); }
  const uint8_t bank[] = {0x83, rn(2) ? 0x8B : 0x9B, 0x93, 0x81, 0x83}; /* A: texturas 0; B: texturas 1 ou 3; C: texturas 2 (a 2 e a 3 têm a imagem de fundo do 3D); D: fundos; E: paletas de textura */
  for (int i = 0; i < 5; i++) W9B(0x04000240 + i, bank[i]);
  W9B(0x04000245, 0x82);                        /* F: objetos */
  bool edge = rn(2);
  W9(0x04000060, (rn(8) ? 1 : 0) | rn(2) << 1 | rn(2) << 2 | (rn(4) ? 8 : 0) | (edge ? 32 : 0) | rn(2) << 6 | rn(2) << 7 | rn(11) << 8 | (rn(5) == 0 ? 1u << 14 : 0));
  W9(0x04000350, rn(0x8000) | rn(2) << 15 | (rn(3) ? 0 : rn(32)) << 16 | rn(64) << 24);
  W9(0x04000354, (rn(4) ? 0x7FFF : rn(0x8000)) | rn(0x10000) << 16);
  W9(0x04000358, rn(0x8000) | rn(32) << 16);
  W9(0x0400035C, rn(0x8000));
  W9(0x04000340, rn(24));
  for (int i = 0; i < 8; i++) W9(0x04000360 + 4 * i, rn(0xFFFFFFFFu) & 0x7F7F7F7F);
  for (int i = 0; i < 4; i++) W9(0x04000330 + 4 * i, rn(0xFFFFFFFFu));
  for (int i = 0; i < 16; i++) W9(0x04000380 + 4 * i, rn(0xFFFFFFFFu));
  int np = 3 + (int)rn(24);
  for (int i = 0; i < np; i++) {
    int w = 1 + (int)rn(120), h = 3 * (1 + (int)rn(30)), x = (int)rn(257 - (uint32_t)w), y = 3 * (int)rn(65 - (uint32_t)h / 3);
    uint32_t alpha = rn(3) ? 31 : rn(32), mode = rn(4), id = rn(5) * 11;
    if (mode == 3) { alpha = 1 + rn(30); if (rn(2)) id = 0; }            /* sombra (ou a máscara dela), depois dos opacos */
    if (i < 2) { x = y = 0; w = 256; h = 192; alpha = 31; mode = 0; } /* um opaco e uma máscara cobrem a tela: o aparelho só apaga o estêncil de uma linha na primeira máscara depois de outro polígono */
    if (i == 1) { mode = 3; id = 0; alpha = 15; }
    uint32_t eq = edge ? 0 : rn(4) == 0;         /* com profundidade "igual" um ponto mais longe pode ficar na frente, e o contorno do aparelho, que só olha as bordas dos polígonos, não o vê */
    G3(OP_POLYATTR, mode << 4 | 0xC0 | rn(2) << 11 | eq << 14 | rn(2) << 15 | alpha << 16 | id << 24);
    G3(OP_COLOR, rn(0x8000));
    G3(OP_TEXIMAGE, rn(0x4000) | rn(16) << 16 | rn(4) << 20 | rn(4) << 23 | (i > 1 ? rn(8) : 0) << 26 | rn(2) << 29);
    G3(0x2B, rn(0x800));
    static const int STEP[] = {16, 8, 4, 2, 0};  /* de um texel por pixel para cima: os pontos de um pixel caem todos no mesmo texel */
    int st = STEP[rn(5)];
    hr_back = i > 1 && rn(2);
    hr_quad(x, y, x + w, y + h, (int)rn(5) * 0x400 - 0x800 + (int)rn(3) * 16, (int)rn(64) * 16 - 512, (int)rn(64) * 16 - 512, st);
  }
  hr_back = false;
  W9(0x04000000, 0x10000u | 8 | rn(6) | rn(16) << 9 | (rn(10) ? 0x100 : 0) | rn(16) << 12 | rn(2) << 30);
  for (int i = 0x08; i < 0x58; i += 2) W9H(0x04000000 + i, rn(0x10000));
  for (int i = 0; i < 4; i++) if (rn(2)) W9H(0x04000008 + 2 * i, rn(4)); /* prioridades sem mosaico */
  W9H(0x04000010, rn(2) ? 0 : rn(512));
  if (rn(3) == 0) W9H(0x04000050, 0);
  W9H(0x0400006C, rn(3) ? 0 : rn(3) << 14 | rn(20));
  G.powcnt1 = 0x820F;
}

/* a tela só com o 3D, e uma cena pronta para receber polígonos */
static Hires *hr_start(int res, bool aa, double ratio) {
  Hires *h = hires_new();
  g3_setup();
  hires_config(h, res, aa, ratio);
  hires_attach(h, &G);
  W9(0x04000000, 0x00010108);
  hr_lines();
  return h;
}
static void hr_end(Hires *h) { hires_detach(h, &G); hires_free(h); }
static uint32_t hr_px(const Hires *h, int x, int y) { int w = 0, hh = 0; const uint32_t *p = hires_image(h, &w, &hh); return p && x >= 0 && y >= 0 && x < w && y < hh ? p[y * w + x] : 0; }
static int hr_count(const Hires *h, uint32_t c, int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += hr_px(h, x, y) == c; return n; }
static int hr_native(uint32_t c) { int n = 0; for (int i = 0; i < 256 * 192; i++) n += G.fb[0][i] == c; return n; }
static void hr_poly(uint32_t attr, uint32_t color, int n, const int (*v)[2], int z) { /* vértices em unidades de recorte (0x1000 = meia tela) */
  G3(OP_POLYATTR, attr); G3(OP_COLOR, color); G3(OP_BEGIN, n == 4);
  for (int i = 0; i < n; i++) vtx(v[i][0], v[i][1], z);
  G3(OP_END, 0);
}
enum { HR_RED = 0xFFFF0000u, HR_GREEN = 0xFF00FF00u };

static void hires_shape_tests(void) {
  puts("== alta resolução: a forma sem arredondar");
  Hires *h = hr_start(4, false, 4);
  static const int T[3][2] = {{-0x7F5, -0x7FB}, {0x3A7, -0x433}, {0x111, 0x7B9}};
  hr_poly(ATTR_BOTH, 0x001F, 3, T, 0);
  g3_frame(); hr_show();
  {
    double a = fabs((T[1][0] - T[0][0]) * (double)(T[2][1] - T[0][1]) - (T[2][0] - T[0][0]) * (double)(T[1][1] - T[0][1])) / 2 * 128 * 96 / (4096.0 * 4096.0);
    double got = hr_count(h, HR_RED, 0, 0, 1024, 768) / 16.0;
    CHECK(fabs(got - a) < a * 0.004, "a área de um triângulo é a dele, com menos de 0,4% de diferença");
    bool inside = true; /* um ponto é desenhado se, e só se, o centro dele está dentro */
    for (int y = 0; y < 768; y += 7) for (int x = 0; x < 1024; x += 5) {
      double px = ((x + 0.5) / 4 - 128) * 32, py = (96 - (y + 0.5) / 4) * 4096 / 96, m = 1e9;
      for (int i = 0; i < 3; i++) { const int *p = T[i], *q = T[(i + 1) % 3]; double d = ((q[0] - p[0]) * (py - p[1]) - (q[1] - p[1]) * (px - p[0])) / hypot(q[0] - p[0], q[1] - p[1]); if (d < m) m = d; }
      if (fabs(m) > 0.6) inside &= (m > 0) == (hr_px(h, x, y) == HR_RED);
    }
    CHECK(inside, "e cada ponto segue o contorno exato, não o arredondado para pixels inteiros");
  }
  hr_end(h);

  h = hr_start(3, false, 3); /* a emenda de dois triângulos: nem buraco, nem ponto pintado duas vezes */
  W9(0x04000060, 0x08);
  static const int A[3][2] = {{-0xD13, -0xC05}, {0xB3D, -0x9A7}, {-0x455, 0xD09}}, B[3][2] = {{0xB3D, -0x9A7}, {0xA11, 0xE55}, {-0x455, 0xD09}};
  hr_poly(0xC0 | 16u << 16 | 1u << 24, 0x001F, 3, A, 0);
  hr_poly(0xC0 | 16u << 16 | 2u << 24, 0x001F, 3, B, 0);
  W9(0x04000350, 31u << 16);
  g3_frame(); hr_show();
  {
    uint32_t in = hr_px(h, 300, 300);
    int one = hr_count(h, in, 0, 0, 768, 576), none = hr_count(h, BLACK, 0, 0, 768, 576);
    CHECK(in != BLACK && one > 100000 && one + none == 768 * 576, "a emenda de dois polígonos translúcidos não tem buraco nem ponto pintado duas vezes");
  }
  hr_end(h);

  /* polígonos sem área: o aparelho os desenha com um pixel de espessura */
  static const struct { int v[4][2]; int area; const char *msg; } LINE[] = {
    {{{-0x400, 0}, {0x400, 0}, {0x400, 0}, {-0x400, 0}}, 64, "uma linha horizontal aparece com um pixel do aparelho de espessura"},
    {{{0, 0x800}, {0, -0x800}, {0, -0x800}, {0, 0x800}}, 96, "...a vertical também"},
    {{{0x410, 0x410}, {0x410, 0x410}, {0x410, 0x410}, {0x410, 0x410}}, 1, "...e um ponto é um pixel"},
  };
  for (int i = 0; i < 3; i++) {
    h = hr_start(4, false, 4);
    hr_poly(ATTR_BOTH, 0x001F, 4, LINE[i].v, 0);
    g3_frame(); hr_show();
    CHECK(hr_count(h, HR_RED, 0, 0, 1024, 768) == LINE[i].area * 16 && hr_native(0xFFFF0000u) >= LINE[i].area && hr_diff(h, 4) <= 16 * 2, LINE[i].msg);
    hr_end(h);
  }
  h = hr_start(4, false, 4);
  static const int D[4][2] = {{-0x800, -0x800}, {0x800, 0x800}, {0x800, 0x800}, {-0x800, -0x800}};
  hr_poly(ATTR_BOTH, 0x001F, 4, D, 0);
  g3_frame(); hr_show();
  { int n = hr_count(h, HR_RED, 0, 0, 1024, 768); CHECK(n > 128 * 16 - 64 && n < 128 * 16 + 64, "uma linha inclinada também aparece, com a mesma espessura"); }
  hr_end(h);

  h = hr_start(4, false, 4); /* arame */
  static const int Q[4][2] = {{-0x800, 0x800}, {-0x800, -0x800}, {0x800, -0x800}, {0x800, 0x800}};
  hr_poly(0xC0, 0x001F, 4, Q, 0);
  g3_frame(); hr_show();
  CHECK(hr_diff(h, 4) == 0 && hr_px(h, 512, 384) == BLACK, "o polígono de arame só tem as bordas, com um pixel do aparelho de largura");
  hr_end(h);

  h = hr_start(4, true, 4); /* as bordas suavizadas */
  hr_poly(ATTR_BOTH, 0x001F, 3, T, 0);
  g3_frame(); hr_show();
  {
    int full = hr_count(h, HR_RED, 0, 0, 1024, 768), none = hr_count(h, BLACK, 0, 0, 1024, 768), mid = 1024 * 768 - full - none;
    CHECK(mid > 500 && mid < 8000 && full > 50000, "com as bordas suavizadas só os pontos da borda têm cor intermediária");
  }
  hr_end(h);

  puts("== alta resolução: contorno e texturas em perspectiva");
  h = hr_start(4, false, 4);
  W9(0x04000060, 0x20); W9(0x04000330, 0x03E0); /* contorno verde para os IDs 0 a 7 */
  W9(0x04000350, 9u << 24);
  static const int Q2[4][2] = {{-0x555, 0x555}, {-0x555, -0x555}, {0x555, -0x555}, {0x555, 0x555}};
  hr_poly(ATTR_BOTH | 1u << 24, 0x001F, 4, Q2, 0);
  g3_frame(); hr_show();
  {
    int w = 0; /* quantos pontos de contorno a linha do meio atravessa, na borda esquerda */
    for (int x = 0; x < 512; x++) w += hr_px(h, x, 384) == HR_GREEN;
    CHECK(w == 4 && hr_px(h, 512, 384) == HR_RED, "o contorno tem um pixel do aparelho de largura");
  }
  W9(0x04000060, 0x30); g3_next(&G); hr_show(); /* com o anti-serrilhado o contorno se mistura com o que está atrás; atrás aqui não há nada */
  CHECK(hr_count(h, HR_GREEN, 0, 380, 512, 381) == 4, "com o anti-serrilhado e nada atrás, o contorno fica inteiro");
  W9(0x04000350, 0x7FFF | 31u << 16 | 9u << 24); g3_next(&G); hr_show();
  { uint32_t c = hr_px(h, 341, 384); CHECK((c >> 16 & 255) > 100 && (c >> 16 & 255) < 140 && (c >> 8 & 255) == 255, "...e com um fundo atrás dele, mistura 17/32"); }
  hr_end(h);

  h = hr_start(4, false, 4); /* um plano que passa da tela: na beira dela não há vizinho com que misturar o contorno, e ele se mistura com o próprio plano (o preto puro fazia uma moldura) */
  W9(0x04000060, 0x30); W9(0x04000330, 0); W9(0x04000350, 0x7FFF | 31u << 16 | 9u << 24);
  static const int CHEIO[4][2] = {{-0x1000, 0x1000}, {-0x1000, -0x1000}, {0x1000, -0x1000}, {0x1000, 0x1000}};
  hr_poly(ATTR_BOTH | 1u << 24, 0x001F, 4, CHEIO, 0);
  g3_frame(); hr_show();
  {
    static const int P[4][2] = {{0, 384}, {1023, 384}, {512, 0}, {512, 767}};
    bool meio = true;
    for (int i = 0; i < 4; i++) { uint32_t c = hr_px(h, P[i][0], P[i][1]); meio &= (c >> 16 & 255) > 90 && (c >> 16 & 255) < 150 && (c & 0xFFFF) == 0; }
    CHECK(meio && hr_px(h, 5, 384) == HR_RED && hr_px(h, 1018, 384) == HR_RED && hr_px(h, 512, 5) == HR_RED && hr_px(h, 512, 762) == HR_RED, "o contorno na beira da tela é misturado nos quatro lados, com um pixel do aparelho de largura");
  }
  hr_end(h);

  h = hr_start(2, false, 2); /* perspectiva: a textura no meio de um quadrado inclinado não fica no meio da tela */
  W9(0x04000060, 1);
  W9B(0x04000240, 0x80);
  for (int i = 0; i < 64; i++) W9H(0x06800000 + i * 2, i % 8 < 4 ? 0x801F : 0x83E0);
  W9B(0x04000240, 0x83);
  G3(OP_TEXIMAGE, 7u << 26); G3(OP_POLYATTR, ATTR_BOTH); G3(OP_COLOR, 0x7FFF);
  G3(OP_MTX_MODE, 0);
  { static const uint32_t M[16] = {0x1000, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0, 0x1000, 0x1000, 0, 0, 0, 0x2000}; for (int i = 0; i < 16; i++) G3(0x16, M[i]); } /* w = z + 2 */
  G3(OP_MTX_MODE, 2);
  G3(OP_BEGIN, 1);
  G3(OP_TEXCOORD, 0); vtx(-0x1000, 0x1000, -0x1000); G3(OP_TEXCOORD, 0); vtx(-0x1000, -0x1000, -0x1000);
  G3(OP_TEXCOORD, 128); vtx(0x3000, -0x1000, 0x1000); G3(OP_TEXCOORD, 128); vtx(0x3000, 0x1000, 0x1000);
  G3(OP_END, 0);
  g3_frame(); hr_show();
  { /* em x = -1 a 1 (w de 1 a 3), a metade da textura cai onde x/w = 1/2: três quartos da tela */
    int e = 0, n = 0;
    while (e < 512 && (hr_px(h, e, 192) >> 8 & 255) == 0) e++;
    while (n < 256 && (G.fb[0][96 * 256 + n] >> 8 & 255) == 0) n++;
    CHECK(abs(e - 384) <= 1 && abs(n - 192) <= 1, "a textura segue a perspectiva, e muda de texel no mesmo lugar que no aparelho");
  }
  hr_end(h);
}

static void hr_flat(uint32_t color) { W9(0x04000350, color | 31u << 16); g3_frame(); }

static void hires_flow_tests(void) {
  puts("== alta resolução: o quadro, a janela e as threads");
  int w = 0, hh = 0;
  Hires *h = hr_start(0, true, 2.8);
  CHECK(hires_scale(h) == 6 && !hires_image(h, &w, &hh), "automática numa janela de 2,8x: 3x com o dobro de pontos; sem quadro ainda não há imagem");
  hr_flat(0x001F); hr_show();
  CHECK(hires_image(h, &w, &hh) && w == 768 && hh == 576 && hr_px(h, 5, 5) == HR_RED, "a imagem sai com 3x");
  unsigned ser = hires_serial(h);
  hr_flat(0x03E0);
  CHECK(hires_serial(h) == ser && hr_px(h, 5, 5) == HR_RED, "a cena nova não aparece antes de o quadro dela ser montado");
  hr_show();
  CHECK(hires_serial(h) != ser && hr_px(h, 5, 5) == HR_GREEN, "...e aparece no quadro seguinte");
  hires_config(h, 0, true, 4.6);
  CHECK(hires_image(h, &w, &hh) && w == 1280 && hires_scale(h) == 10 && hr_px(h, 1279, 959) == HR_GREEN, "a janela cresceu com o jogo parado: a imagem é refeita na hora");
  static const struct { int res; bool aa; double ratio; int r, o; } C[] = {{0, true, 1, 2, 1}, {0, true, 2.004, 4, 2}, {0, true, 2.1, 6, 3}, {0, true, 0.4, 2, 1}, {0, true, 11, 12, 6}, {0, false, 3, 3, 3},
                                                                       {6, true, 1, 12, 1}, {6, false, 2.5, 6, 3}, {5, false, 2, 5, 5}, {2, true, 5, 4, 4}, {9, false, 2, 2, 2}, {-1, false, 2, 2, 2}};
  bool ok = true;
  for (size_t i = 0; i < sizeof C / sizeof *C; i++) { hires_config(h, C[i].res, C[i].aa, C[i].ratio); if (hires_scale(h) != C[i].r || !hires_image(h, &w, &hh) || w != C[i].o * 256) { ok = false; printf("   caso %d: %d %d\n", (int)i, hires_scale(h), w); } }
  CHECK(ok, "a resolução segue a janela ou o pedido, até 6x, e a imagem nunca é maior que o necessário");
  hires_config(h, 0, true, 0.0 / 1.0);
  CHECK(hires_scale(h) == 2, "uma janela sem tamanho não atrapalha");

  /* a máquina que não acompanha */
  hires_config(h, 0, true, 3);
  for (int i = 0; i < 400; i++) hires_waited(h, 3, 12);
  CHECK(hires_scale(h) == 6, "3 ms de espera por quadro cabem");
  for (int i = 0; i < 40; i++) hires_waited(h, i % 10 ? 1 : 30, i % 10 ? 10 : 39);
  CHECK(hires_scale(h) == 6, "...um engasgo de vez em quando também");
  for (int i = 0; i < 49; i++) hires_waited(h, 9, 18);
  CHECK(hires_scale(h) == 6, "9 ms ainda não");
  hires_waited(h, 9, 18);
  CHECK(hires_scale(h) == 4, "...mas 50 quadros assim tiram um degrau da automática");
  hires_config(h, 0, true, 3);
  CHECK(hires_scale(h) == 4, "...que fica assim enquanto a janela for a mesma");
  for (int i = 0; i < 2000; i++) hires_waited(h, 9, 18);
  CHECK(hires_scale(h) == 2, "...e desce no máximo até 1x");
  hires_config(h, 0, true, 2);
  CHECK(hires_scale(h) == 4, "outra janela: outra chance");
  for (int i = 0; i < 50; i++) hires_waited(h, 8, 11);
  CHECK(hires_scale(h) == 2, "8 ms são demais mesmo com o jogo leve");
  hires_config(h, 0, true, 6);
  for (int i = 0; i < 4; i++) hires_waited(h, 40, 50);
  CHECK(hires_scale(h) == 6, "muito acima do que cabe e o quadro atrasado: em 4 quadros vai direto de 6x a 3x");
  for (int i = 0; i < 600; i++) hires_waited(h, 0, 9);
  CHECK(hires_scale(h) == 8, "...e com folga por dez segundos volta a subir");
  hires_config(h, 3, true, 3);
  for (int i = 0; i < 400; i++) hires_waited(h, 20, 30);
  CHECK(hires_scale(h) == 6, "a resolução escolhida no menu não desce sozinha");
  hr_end(h);

  h = hr_start(2, false, 2); /* quadros que ninguém vê (turbo) */
  hires_set_pool(h, job_begin, job_wait);
  G.defer_3d = true; G.next_draw = true; G.skip_draw = false;
  g_job.begun = 0;
  hr_flat(0x001F);
  CHECK(g_job.begun == 1 && g_job.fn, "num quadro mostrado, o desenho da cena começa na linha 214 e corre por fora");
  hr_show();
  CHECK(hr_px(h, 5, 5) == HR_RED && !g_job.fn, "...e a montagem do quadro espera por ele");
  G.next_draw = false; G.skip_draw = true; G.cap_recent = 100; /* com a captura ligada o motor desenha até os quadros que ninguém vê */
  g_job.begun = 0;
  hr_flat(0x03E0);
  CHECK(g_job.begun == 0, "a cena de um quadro que ninguém verá espera");
  ser = hires_serial(h);
  hr_show();
  CHECK(g_job.begun == 0 && hires_serial(h) == ser && hr_px(h, 5, 5) == HR_RED, "...e a imagem na tela fica como estava");
  G.skip_draw = false; g3_start(&G); g3_start(&G);
  CHECK(g_job.begun == 1, "o desenho começa quando um quadro visível vai rodar, uma vez só");
  hr_show();
  CHECK(hr_px(h, 5, 5) == HR_GREEN, "...e aparece nele");
  G.defer_3d = false; G.cap_recent = 0;
  W9(0x04000000, 0x00010100); for (int i = 0; i < 3; i++) hr_show();
  CHECK(!hires_image(h, &w, &hh), "um quadro sem o 3D na tela não tem imagem: vale a do aparelho");
  W9(0x04000000, 0x00020108); for (int i = 0; i < 3; i++) hr_show();
  CHECK(!hires_image(h, &w, &hh), "...nem o que mostra a VRAM direto");
  W9(0x04000000, 0x00010108); for (int i = 0; i < 3; i++) hr_show();
  CHECK(hires_image(h, &w, &hh), "...e ela volta com o 3D");

  /* o 3D nas duas telas */
  G.powcnt1 ^= 0x8000; hr_show();
  CHECK(hires_image(h, &w, &hh), "o motor A trocou de tela uma vez: continua");
  G.powcnt1 ^= 0x8000; hr_show();
  bool off = !hires_image(h, &w, &hh);
  for (int i = 0; i < 50; i++) { G.powcnt1 ^= 0x8000; hr_show(); off &= !hires_image(h, &w, &hh); }
  CHECK(off, "trocando a cada quadro (3D nas duas telas), as duas ficam na resolução do aparelho");
  for (int i = 0; i < 58; i++) hr_show();
  CHECK(!hires_image(h, &w, &hh), "...por mais um pouco depois da última troca");
  for (int i = 0; i < 4; i++) hr_show();
  CHECK(hires_image(h, &w, &hh), "...e depois a alta resolução volta");
  for (int i = 0; i < 10; i++) hr_show();
  G.powcnt1 ^= 0x8000; hr_show();
  CHECK(hires_image(h, &w, &hh), "uma troca isolada depois disso não a desliga");

  /* ligar e desligar com a cena parada, e outro motor */
  hires_detach(h, &G);
  CHECK(!G.hr && !hires_image(h, &w, &hh), "desligada, o motor não a avisa e a imagem some");
  hr_show(); g3_next(&G);
  hires_attach(h, &G); hires_attach(h, &G);
  g3_next(&G); hr_show();
  CHECK(hires_image(h, &w, &hh) && hr_px(h, 5, 5) == HR_GREEN, "ligada de novo com a cena parada, ela volta no quadro seguinte");
  hr_flat(0x001F); /* há um desenho correndo */
  { /* a cena nova só é escrita depois de o desenho da anterior acabar, também quando a imagem dela não foi pedida (um quadro pulado) */
    hires_set_pool(h, job_begin, job_wait);
    hr_flat(0x001F);
    bool busy = g_job.fn != NULL;
    hires_scene_begin(&G);
    CHECK(busy && !g_job.fn, "a cena nova espera o desenho da anterior");
    hires_set_pool(h, NULL, NULL);
  }
  hr_end(h);
  CHECK(!g_job.fn, "e, ao ser desligada, espera o desenho que estiver correndo");
  hires_config(NULL, 0, true, 1); hires_waited(NULL, 1, 1); hires_free(NULL); hires_attach(NULL, &G); hires_set_pool(NULL, NULL, NULL);
  CHECK(!hires_scale(NULL) && !hires_serial(NULL) && !hires_image(NULL, &w, &hh) && !G.hr, "sem ela (falta de memória), as chamadas não fazem nada");

  /* o conjunto de instruções não muda a imagem: triângulos ao acaso, com tudo ligado */
  setenv("PN_SIMD", "0", 1); Hires *a = hires_new();
  unsetenv("PN_SIMD"); Hires *b = hires_new();
  int diff = 0, lit = 0;
  static uint32_t keep[768 * 576];
  for (int it = 0; it < 30; it++) {
    for (int k = 0; k < 2; k++) {
      g_rs = (uint32_t)it * 104729 + 3;
      hr_random_scene();
      W9(0x04000000, G.dispcnt_eff[0] | 0x10108 | rn(8) << 9);
      for (int i = 0; i < 60; i++) {
        G3(OP_POLYATTR, rn(4) << 4 | 0xC0 | rn(2) << 11 | rn(2) << 14 | rn(2) << 15 | (rn(3) ? 31 : rn(32)) << 16 | rn(64) << 24);
        G3(OP_TEXIMAGE, rn(0x4000) | rn(16) << 16 | rn(4) << 20 | rn(4) << 23 | rn(8) << 26 | rn(2) << 29);
        G3(OP_BEGIN, rn(2));
        for (int v = 0; v < 12; v++) { G3(OP_COLOR, rn(0x8000)); G3(OP_TEXCOORD, rn(0xFFFFFFFFu)); vtx((int)rn(0x2800) - 0x1400, (int)rn(0x2800) - 0x1400, (int)rn(0x2000) - 0x1000); }
        G3(OP_END, 0);
      }
      Hires *q = k ? b : a;
      hires_config(q, 3, it & 1, 3);
      hires_attach(q, &G);
      hr_swap((uint32_t)it & 3);
      hr_show();
      const uint32_t *p = hires_image(q, &w, &hh);
      if (p && !k) memcpy(keep, p, sizeof keep);
      if (p && k) { lit++; diff += memcmp(keep, p, sizeof keep) != 0; }
      hires_detach(q, &G);
    }
  }
  hires_free(a); hires_free(b);
  CHECK(lit > 20 && diff == 0, "a imagem é a mesma com o conjunto de instruções básico e com o AVX2");
}

static void hires_texture_tests(void) {
  puts("== alta resolução: texturas que mudam na VRAM");
  Hires *h = hr_start(1, false, 1);
  W9(0x04000060, 1);
  static const struct { int fmt; const char *name; } F[] = {{1, "A3I5"}, {2, "de 4 cores"}, {3, "de 16 cores"}, {4, "de 256 cores"}, {5, "comprimida"}, {6, "A5I3"}, {7, "de cor direta"}};
  static const int Q[4][2] = {{-0x1000, 0x1000}, {-0x1000, -0x1000}, {0x1000, -0x1000}, {0x1000, 0x1000}};
  G.vramcnt[0] = 0;
  W9B(0x04000240, 0x83); W9B(0x04000241, 0x8B); W9B(0x04000244, 0x83);
  uint8_t *tex = G.vram, *inf = G.vram + 0x20000, *pal = G.vram + 0x80000;
  for (int i = 0; i < 7; i++) {
    const int f = F[i].fmt;
    char msg[160];
    memset(tex, f == 1 ? 0xE1 : f == 6 ? 0xF9 : f == 2 ? 0x55 : f == 3 ? 0x11 : f == 4 ? 1 : f == 5 ? 0x55 : 0, 0x1000);
    if (f == 7) for (int k = 0; k < 64; k++) { tex[2 * k] = 0x1F; tex[2 * k + 1] = 0x80; }
    memset(inf, 0, 0x1000); memset(pal, 0, 0x4000);
    pal[2] = 0x1F;                             /* cor 1: vermelho */
    if (f == 5) for (int k = 0; k < 8; k += 2) { inf[k] = 2; inf[k + 1] = 0x80; pal[10] = 0x1F; pal[14] = 0xE0; pal[15] = 3; } /* os blocos usam a paleta em +8 bytes */
    bool ok = true;
#define SHOT(want) do { G3(OP_TEXIMAGE, (uint32_t)f << 26); hr_poly(ATTR_BOTH, 0x7FFF, 4, Q, 0); g3_frame(); hr_show(); ok &= hr_diff(h, 1) == 0 && hr_px(h, 3, 3) == (want); } while (0)
    SHOT(HR_RED); SHOT(HR_RED);
    if (f != 7) {
      pal[f == 5 ? 10 : 2] = 0xE0; pal[f == 5 ? 11 : 3] = 3; SHOT(HR_GREEN); /* só a paleta muda */
      pal[f == 5 ? 10 : 2] = 0x1F; pal[f == 5 ? 11 : 3] = 0; SHOT(HR_RED);
    }
    if (f == 5) { for (int k = 0; k < 8; k += 2) inf[k] = 3; SHOT(HR_GREEN); } /* só a descrição dos blocos muda */
    else if (f == 7) { for (int k = 0; k < 64; k++) { tex[2 * k] = 0xE0; tex[2 * k + 1] = 0x83; } SHOT(HR_GREEN); }
    else { pal[4] = 0xE0; pal[5] = 3; memset(tex, f == 1 ? 0xE2 : f == 6 ? 0xFA : f == 2 ? 0xAA : f == 3 ? 0x22 : 2, 0x1000); SHOT(HR_GREEN); } /* só a imagem muda */
    snprintf(msg, sizeof msg, "textura %s: a mudança da imagem, da paleta ou dos blocos aparece na cena seguinte", F[i].name);
    CHECK(ok, msg);
#undef SHOT
  }
  W9B(0x04000240, 0); /* a VRAM sai do espaço de texturas: lê zero */
  G3(OP_TEXIMAGE, 4u << 26); hr_poly(ATTR_BOTH, 0x7FFF, 4, Q, 0); g3_frame(); hr_show();
  CHECK(hr_diff(h, 1) == 0, "textura sem banco de VRAM: a cor 0, como no aparelho");
  W9B(0x04000240, 0x83);
  /* mais texturas do que o limite guarda (48 MB): 27 de 512x1024, de 2 MB cada depois de decodificadas, numa cena só, e outra na cena seguinte */
  g_rs = 99;
  for (int i = 0; i < 0x20000; i++) tex[i] = (uint8_t)rn(256);
  for (int i = 0; i < 0x200; i++) pal[i] = (uint8_t)rn(256);
  W9(0x04000060, 1);
  for (int i = 0; i < 27; i++) { G3(OP_TEXIMAGE, (uint32_t)i * 32 | 6u << 20 | 7u << 23 | 2u << 26); G3(OP_POLYATTR, ATTR_BOTH); G3(OP_COLOR, 0x7FFF); hr_quad(i * 9, 0, i * 9 + 9, 192, 0, 0, 0, 16); }
  g3_frame(); hr_show();
  CHECK(hr_diff(h, 1) == 0 && hires_texture_bytes(h) >= 27u << 21, "uma cena com mais texturas do que o limite: todas ficam até o fim dela");
  G3(OP_TEXIMAGE, 0x3000u | 6u << 20 | 7u << 23 | 2u << 26); G3(OP_POLYATTR, ATTR_BOTH); G3(OP_COLOR, 0x7FFF); hr_quad(0, 0, 256, 192, 0, 0, 0, 16);
  g3_frame(); hr_show();
  CHECK(hr_diff(h, 1) == 0 && hires_texture_bytes(h) == 1u << 21, "...e na cena seguinte as que saíram de uso dão lugar à nova");
  hr_end(h);
}

/* ---- o quadro extra ---- */
static void ex_at(double px) { G3(OP_IDENTITY, 0); G3(OP_TRANS, (uint32_t)(int)(px * 32)); G3(OP_TRANS, 0); G3(OP_TRANS, 0); } /* em pixels do aparelho, a partir do meio */
static const int EX_FLOOR[4][2] = {{-0x400, -0x400}, {0x400, -0x400}, {0x400, 0}, {-0x400, 0}}, EX_THING[4][2] = {{-0x80, 0x400}, {0x80, 0x400}, {0x80, 0x600}, {-0x80, 0x600}};
static int ex_more; /* polígonos de um pedaço novo do mapa, fora da vista */
static int ex_groups; /* objetos (cada um com a sua matriz), fora da vista */
static double ex_new = NAN; /* onde aparece uma coisa que não havia: um triângulo azul */
static bool ex_glass; /* um vidro azul na frente do chão, que o jogo manda antes dele */
static const int EX_NEW[3][2] = {{-0xC0, 0x400}, {0xC0, 0x400}, {-0xC0, 0x600}}, EX_GLASS[4][2] = {{-0x80, -0x300}, {0x80, -0x300}, {0x80, -0x200}, {-0x80, -0x200}};
/* um VBlank e o quadro seguinte: `floor` é onde está o chão da cena nova (NAN = o jogo não mandou cena), e a, b são duas coisas iguais por cima. Devolve onde o chão aparece, em pixels do aparelho */
static double ex_tick(Hires *h, double floor, double a, double b) {
  if (!isnan(floor)) {
    if (ex_glass) { ex_at(floor); hr_poly((ATTR_BOTH & ~0x1F0000u) | 16u << 16, 0x7C00, 4, EX_GLASS, -0x100); }
    ex_at(floor); hr_poly(ATTR_BOTH, 0x001F, 4, EX_FLOOR, 0);
    ex_at(a); hr_poly(ATTR_BOTH, 0x03E0, 4, EX_THING, 0);
    ex_at(b); hr_poly(ATTR_BOTH, 0x03E0, 4, EX_THING, 0);
    if (!isnan(ex_new)) { ex_at(ex_new); hr_poly(ATTR_BOTH, 0x7C00, 3, EX_NEW, 0); }
    for (int i = 0; i < ex_groups; i++) { static const int q[4][2] = {{0, 0}, {9, 0}, {9, 9}, {0, 9}}; ex_at(floor + 500); hr_poly(ATTR_BOTH, 0x7C00, 4, q, 0); }
    if (ex_more) { ex_at(floor + 500); for (int i = 0; i < ex_more; i++) { int q[4][2] = {{i, 0}, {i + 9, 0}, {i + 9, 9}, {i, 9}}; hr_poly(ATTR_BOTH, 0x7C00, 4, q, 0); } }
    G3(OP_SWAP, 0);
  }
  g3_next(&G); hr_show();
  for (int x = 0; x < 1024; x++) if (hr_px(h, x, 440) == HR_RED) return x / 4.0 - 96;
  return NAN;
}
static Hires *h_ex;
static double ex_floor(double x) { return ex_tick(h_ex, x, x, x + 40); }
/* a coisa verde de 8 pixels aparece inteira com o meio em x */
static bool ex_seen(double x) {
  const int y = 4 * 66, l = (int)(4 * (x + 124)), r = l + 32;
  return hr_px(h_ex, l + 2, y) == HR_GREEN && hr_px(h_ex, l - 2, y) != HR_GREEN && hr_px(h_ex, r - 2, y) == HR_GREEN && hr_px(h_ex, r + 2, y) != HR_GREEN;
}

static void extra_tests(void) {
  puts("== quadro extra: a cena do meio do caminho");
  Hires *h = h_ex = hr_start(4, false, 4);
  double x = -60, p, last;
  g3_extra(&G, true);
  for (int i = 0; i < 4; i++) { ex_floor(x += 8); last = ex_floor(NAN); }
  CHECK(last == x, "sem cena nova, o caminho termina na de verdade");
  bool half = true, whole = true, native = true;
  for (int i = 0; i < 4; i++) {
    x += 8; half &= ex_floor(x) == x - 4;
    native &= G.fb[0][110 * 256 + (int)x + 96] == HR_RED && G.fb[0][110 * 256 + (int)x + 95] != HR_RED;
    whole &= ex_floor(NAN) == x;
  }
  CHECK(half && whole, "uma cena a cada dois quadros: no primeiro a metade do caminho, no segundo a cena");
  CHECK(native, "a imagem do aparelho é sempre a da cena nova");

  /* cada coisa anda com o seu movimento, mesmo com outra igual por perto */
  x += 8; ex_floor(x); ex_floor(NAN);
  x += 8; ex_tick(h, x, x + 6, x + 34);
  { int y = 4 * 66; double a = x + 128 - 4 + 3, b = x + 128 + 40 - 4 - 3; /* o meio do caminho de cada uma */
    CHECK(hr_px(h, (int)(4 * a), y) == HR_GREEN && hr_px(h, (int)(4 * (a - 4) + 2), y) == HR_GREEN && hr_px(h, (int)(4 * (a - 4) - 2), y) != HR_GREEN && hr_px(h, (int)(4 * (b + 4) - 2), y) == HR_GREEN && hr_px(h, (int)(4 * (b + 4) + 2), y) != HR_GREEN,
          "duas coisas iguais: cada uma casa com a mais perto, e aparece no meio do caminho dela"); }
  ex_floor(NAN);

  /* o jogo carrega mais um pedaço do mapa: ele tem mais polígonos que tudo o que havia, e isso não é outra tela */
  ex_floor(x += 8); ex_floor(NAN);
  ex_more = 60;
  x += 8; CHECK(ex_floor(x) == x - 4, "um pedaço novo do mapa não interrompe o movimento");
  ex_floor(NAN);
  ex_more = 0;
  x += 8; CHECK(ex_floor(x) == x - 4, "...nem um que sai");
  last = ex_floor(NAN);

  /* o jogo atrasa: a imagem não pode parar de repente, nem saltar quando ele volta */
  double lo = 99, hi = 0;
  p = last;
  static const int GAP[] = {5, 2, 2, 2, 2, 2, 2, 2};
  x -= 100; ex_floor(x); ex_floor(NAN); ex_floor(x += 8); ex_floor(NAN); ex_floor(x += 8); p = ex_floor(NAN);
  for (int i = 1; i < 4; i++) { double q = ex_floor(NAN); lo = fmin(lo, q - p); hi = fmax(hi, q - p); p = q; }
  CHECK(p > x, "a cena seguinte atrasou: a imagem segue adiante da última");
  for (size_t i = 1; i < sizeof GAP / sizeof *GAP; i++) for (int k = 0; k < GAP[i]; k++) { double q = ex_floor(k ? NAN : (x += 8)); lo = fmin(lo, q - p); hi = fmax(hi, q - p); p = q; }
  CHECK(lo >= 2.5 && hi <= 4.25, "...mais devagar, sem parar e sem saltar");
  CHECK(p == x, "...e volta ao passo normal");

  /* parado de verdade: o jogo manda a mesma cena */
  ex_floor(x); CHECK(ex_floor(NAN) == x, "a mesma cena de novo não anda");
  for (int i = 0; i < 4; i++) p = ex_floor(NAN);
  CHECK(p == x, "e com o jogo parado a imagem não segue adiante");
  ex_floor(x += 8); ex_floor(NAN);
  CHECK(ex_floor(NAN) == x && ex_floor(NAN) == x, "nem quando o movimento só começou: ainda não se sabe se ele continua");

  x -= 90; CHECK(ex_floor(x) == x, "a câmera mudou de lugar: a cena nova aparece logo, sem caminho até ela");
  for (int i = 0; i < 6; i++) p = ex_floor(x += 4);
  CHECK(p == x, "um jogo que já manda uma cena por quadro não é atrasado");
  g3_extra(&G, false);
  for (int i = 0; i < 6; i++) { ex_floor(x += 8); ex_floor(NAN); }
  x += 8; CHECK(!G.g3.mid && ex_floor(x) == x, "desligado, a cena nova aparece logo");
  g3_extra(&G, true);
  ex_floor(x += 8);
  CHECK(G.g3.mid && ex_floor(NAN) == x, "ligado no meio do jogo, começa pela cena de verdade");

  /* quem é quem, com a câmera andando: cada regra sozinha */
  x = -40;
  for (int i = 0; i < 2; i++) { ex_tick(h, x, x, x + 20); ex_floor(NAN); }
  x += 16; ex_tick(h, x, x, x + 20);
  CHECK(ex_seen(x - 8) && ex_seen(x + 12), "a câmera anda quase a distância entre duas coisas iguais e paradas: cada uma é ela mesma");
  ex_floor(NAN);
  x += 8; ex_tick(h, x, x + 14, x + 20);
  CHECK(ex_seen(x + 3) && ex_seen(x + 16), "uma que anda até perto da outra não toma o lugar da que está parada");
  ex_floor(NAN);
  x += 8; ex_floor(x); ex_floor(NAN);
  x += 8; ex_new = x - 20; ex_floor(x);
  { const int y = 4 * 66 + 20, l = 4 * (int)(x + 128 - 20 - 4 - 6); /* no meio do caminho da câmera */
    int blue = hr_count(h, 0xFF0000FFu, 0, 0, 1024, 768);
    CHECK(hr_px(h, l + 2, y) == 0xFF0000FFu && hr_px(h, l - 2, y) != 0xFF0000FFu, "o que acabou de aparecer anda junto com a câmera");
    CHECK(blue > 950 && blue < 1350, "...e um triângulo continua um triângulo"); }
  ex_new = NAN; ex_floor(NAN);

  /* o vidro que o jogo manda antes do chão: no meio do caminho ele também é pintado depois */
  ex_glass = true; ex_new = x + 20;
  x += 8; ex_floor(x); ex_floor(NAN);
  x += 8; ex_floor(x);
  CHECK(hr_px(h, 4 * (int)(x + 128 - 4), 4 * (96 + 15)) == 0xFF0000FFu, "o vidro na frente do chão continua a aparecer no meio do caminho");
  ex_glass = false; ex_new = NAN; ex_floor(NAN);

  /* cenas que não cabem: a imagem é a de verdade, em vez de uma pela metade */
  x = -40; ex_floor(x); ex_floor(NAN);
  ex_more = 6100; x += 8; CHECK(ex_floor(x) == x, "uma cena com polígonos demais aparece logo, inteira");
  ex_floor(NAN); ex_more = 0; x += 8; CHECK(ex_floor(x) == x, "...e a seguinte não tem de onde vir");
  ex_floor(NAN); x += 8; CHECK(ex_floor(x) == x - 4, "...mas a outra já tem");
  ex_floor(NAN);
  ex_groups = 2100; x += 8; CHECK(ex_floor(x) == x, "o mesmo com objetos demais");
  ex_floor(NAN); ex_groups = 0;

  /* uma cena a cada três quadros: um terço do caminho em cada */
  x = -50; ex_floor(x);
  for (int i = 0; i < 6; i++) { ex_floor(NAN); ex_floor(NAN); ex_floor(x += 9); }
  { bool third = true;
    for (int i = 0; i < 3; i++) { double u = ex_floor(NAN), v = ex_floor(NAN); third &= fabs(u - (x - 3)) <= 0.25 && v == x; x += 9; third &= fabs(ex_floor(x) - (x - 6)) <= 0.25; }
    CHECK(third, "uma cena a cada três quadros: um terço do caminho, dois terços e a cena"); }

  ex_floor(NAN); ex_floor(NAN);
  CHECK(fabs(ex_floor(NAN) - (x + 2.1)) <= 0.25, "...e quando a seguinte atrasa, a imagem segue, mais devagar");

  /* quanto a imagem segue adiante, e como ela volta */
  x = -50; ex_floor(x);
  for (int i = 0; i < 6; i++) { ex_floor(NAN); ex_floor(x += 8); }
  for (int i = 0; i < 9; i++) p = ex_floor(NAN);
  CHECK(p == x + 8, "sem cena nova, a imagem segue adiante no máximo um passo");
  p = ex_floor(x);
  CHECK(p < x + 8 && p > x + 4, "a mesma cena de novo: o jogo parou, e a imagem volta devagar até ela");
  for (int i = 0; i < 3; i++) p = ex_floor(NAN);
  CHECK(p == x, "...e chega");

  /* paradas longas (um menu, uma porta) não são a distância entre as cenas */
  x = -60; ex_floor(x); ex_floor(NAN); ex_floor(x += 8);
  for (int i = 0; i < 6; i++) { for (int k = 0; k < 6; k++) ex_floor(NAN); ex_floor(x += i & 1 ? 8 : 2); }
  ex_floor(NAN);
  x += 2; ex_floor(x); ex_floor(NAN);
  x += 8; CHECK(ex_floor(x) == x - 4, "depois de várias paradas longas, uma cena a cada dois quadros ainda aparece no meio do caminho");
  ex_floor(NAN);

  /* ligado com a cena já mandada pela metade: ela não serve de começo */
  g3_extra(&G, false);
  x = 0; ex_floor(x); ex_floor(NAN);
  x += 8; ex_at(x); hr_poly(ATTR_BOTH, 0x001F, 4, EX_FLOOR, 0);
  g3_extra(&G, true);
  ex_at(x); hr_poly(ATTR_BOTH, 0x03E0, 4, EX_THING, 0); ex_at(x + 40); hr_poly(ATTR_BOTH, 0x03E0, 4, EX_THING, 0); G3(OP_SWAP, 0);
  ex_floor(NAN); ex_floor(NAN);
  x += 8; ex_floor(x);
  CHECK(ex_seen(x) && ex_seen(x + 40), "ligado no meio de uma cena, a metade que chegou não é o começo de um caminho");
  hr_end(h);
  g3_extra(&G, false);
}

/* ---------------- o desenho em faixas (g3_set_parallel) ---------------- */

static int g_bands;
static void bands_back(void (*fn)(void *, int), void *ctx, int count) { g_bands++; for (int i = count; i-- > 0;) fn(ctx, i); } /* de trás para a frente: uma faixa que dependa da anterior sai errada */
#ifdef PN_THREAD_TEST /* threads de verdade: com o ThreadSanitizer, procura corridas entre as faixas */
#include <pthread.h>
typedef struct { void (*fn)(void *, int); void *ctx; int count, next; } ThrJob;
static void *thr_main(void *a) { ThrJob *j = a; for (int i; (i = __atomic_fetch_add(&j->next, 1, __ATOMIC_RELAXED)) < j->count;) j->fn(j->ctx, i); return NULL; }
static void bands_run(void (*fn)(void *, int), void *ctx, int count) {
  pthread_t th[4];
  ThrJob j = {fn, ctx, count, 0};
  g_bands++;
  for (int i = 0; i < 4; i++) pthread_create(&th[i], NULL, thr_main, &j);
  for (int i = 0; i < 4; i++) pthread_join(th[i], NULL);
}
#else
#define bands_run bands_back
#endif

/* polígonos de 3 e 4 lados em qualquer posição e inclinação, com todos os modos, texturas, sombras, contorno, névoa e anti-serrilhado; kind 0: sem sombras, 1: uma máscara cobre a tela, 2: máscaras e sombras soltas */
static void bands_scene(uint32_t seed, int kind) {
  g_rs = seed * 2654435761u + 99;
  hr_random_scene();                                       /* registradores, VRAM e paletas ao acaso; os polígonos dela saem de cena no primeiro SWAP */
  hr_swap(1);
  W9(0x04000060, rd9(0x04000060) | rn(2) << 4);
  G3(OP_MTX_MODE, 2);
  int np = 8 + (int)rn(40);
  for (int i = 0; i < np; i++) {
    uint32_t mode = i == 0 ? 0 : i == 1 && kind == 1 ? 3 : rn(kind ? 4 : 3), alpha = mode == 3 ? 1 + rn(30) : i == 0 || rn(3) ? 31 : rn(32), id = mode == 3 && (i == 1 || rn(2)) ? 0 : 1 + rn(6);
    G3(OP_POLYATTR, mode << 4 | 0xC0 | rn(2) << 11 | (uint32_t)(rn(6) == 0) << 14 | rn(2) << 15 | alpha << 16 | id << 24);
    G3(OP_TEXIMAGE, rn(0x4000) | rn(16) << 16 | rn(4) << 20 | rn(4) << 23 | rn(8) << 26 | rn(2) << 29);
    G3(0x2B, rn(0x800));
    int nv = i < 2 || rn(2) ? 4 : 3, big = rn(4) == 0 ? 0x2800 : 0x900, cx = (int)rn(0x2400) - 0x1200, cy = (int)rn(0x2400) - 0x1200, z = (int)rn(0x1800) - 0xC00;
    static const int DX[] = {-1, -1, 1, 1}, DY[] = {1, -1, -1, 1};
    G3(OP_BEGIN, nv == 4);
    for (int k = 0; k < nv; k++) {
      G3(OP_COLOR, rn(0x8000));
      G3(OP_TEXCOORD, rn(0x10000) | rn(0x10000) << 16);
      if (i < 2 && (kind || !i)) vtx(DX[k] * 0x1000, DY[k] * 0x1000, i ? 0 : 0x800);
      else vtx(cx + DX[k] * (int)rn((uint32_t)big), cy + DY[k] * (int)rn((uint32_t)big), z + (int)rn(0x300));
    }
    G3(OP_END, 0);
  }
  hr_swap(rn(2) | (uint32_t)(rn(4) == 0) << 1);
}

static void bands_tests(void) {
  puts("== o 3D em faixas: a mesma imagem do desenho em ordem");
  enum { NSC = 240 };
  static uint32_t ref[NSC][256 * 192];
  int bad = 0, used[3] = {0}, drawn = 0, tex = 0;
  for (int pass = 0; pass < 3; pass++) { /* em ordem; em faixas; em faixas com as texturas decodificadas pela alta resolução */
    Hires *h = pass == 2 ? hires_new() : NULL;
    if (h) hires_config(h, 1, false, 1);
    g3_set_parallel(NULL);
    bands_scene(1, 1);                                     /* apaga as duas linhas do estêncil: as três passadas partem do mesmo ponto, e cada cena herda o que a anterior deixou */
    for (int i = 0; i < NSC; i++) {
      g3_set_parallel(pass ? bands_run : NULL);
      if (h) hires_attach(h, &G);
      bands_scene(100 + (uint32_t)i, i % 3);
      g_bands = 0;
      G.fb3d_valid = false;
      g3_render(&G);
      if (h) hires_detach(h, &G);
      if (!pass) { memcpy(ref[i], G.fb3d, sizeof ref[i]); int k = 0; for (int p = 1; p < 256 * 192; p++) k += ref[i][p] != ref[i][p - 1]; drawn += k > 2000; }
      else if (memcmp(ref[i], G.fb3d, sizeof ref[i])) { if (pass == 2) tex++; else bad++; }
      if (pass == 1) used[i % 3] += g_bands > 0;
    }
    if (h) hires_free(h);
  }
  CHECK(drawn > NSC * 3 / 4, "as cenas ao acaso enchem a tela");
  CHECK(bad == 0, "em 240 cenas ao acaso, desenhar em faixas dá a imagem do desenho em ordem");
  CHECK(tex == 0, "...e também com as texturas já decodificadas");
  printf("   em faixas: %d de 80 sem sombra, %d com o estêncil apagado em toda a tela, %d com sombras soltas\n", used[0], used[1], used[2]);
  CHECK(used[0] == 80 && used[1] > 30 && used[1] < 80 && used[2] > 0 && used[2] < 40, "a cena vai em faixas, menos quando uma sombra usa o estêncil de outra linha");
  g3_set_parallel(bands_run);
  g3_setup();
  W9(0x04000060, 0);
  g_bands = 0;
  G3(OP_POLYATTR, 0x1F00C0); G3(OP_COLOR, 0x001F); hr_quad(100, 90, 130, 120, 0, 0, 0, 0); hr_swap(1);
  CHECK(g_bands == 0 && col3(110, 100) == 0x001F, "um desenho pequeno não acorda as threads");
  hr_quad(0, 0, 256, 192, 0, 0, 0, 0); hr_swap(1);
  CHECK(g_bands == 1 && col3(5, 5) == 0x001F && col3(250, 190) == 0x001F, "...um grande sim");
  { /* polígono de uma linha só, na primeira linha de uma faixa */
    int ok = 0;
    for (int y = 45; y <= 51; y += 3) { G3(OP_COLOR, 0x001F); hr_quad(0, 0, 256, 192, 0x400, 0, 0, 0); G3(OP_COLOR, 0x7C00); hr_quad(20, y, 120, y, 0, 0, 0, 0); hr_swap(1); ok += col3(60, y) == 0x7C00 && col3(60, y + 1) == 0x001F && col3(60, y - 1) == 0x001F; }
    CHECK(ok == 3, "um polígono de uma linha aparece também na primeira linha de uma faixa");
  }
  { /* uma cena que termina numa máscara deixa a marca e o estêncil para a seguinte: a máscara que a abre não apaga a linha 0, e a sombra aparece só nela */
    uint32_t img[2][2];
    W9(0x04000060, 8);
    for (int k = 0; k < 2; k++) {
      g3_set_parallel(k ? bands_run : NULL);
      G3(OP_POLYATTR, 0x011F00C0); G3(OP_COLOR, 0x001F); hr_quad(0, 0, 256, 192, 0, 0, 0, 0); hr_swap(1); /* um opaco: a marca parte apagada */
      hr_quad(0, 0, 256, 192, 0, 0, 0, 0);
      G3(OP_POLYATTR, 0x000F00F0); hr_quad(0, 0, 256, 192, 0x400, 0, 0, 0);  /* a máscara, atrás do opaco, marca a tela toda */
      g_bands = 0; hr_swap(1);
      CHECK(g_bands == k, "uma máscara depois do opaco em toda linha: a cena vai em faixas");
      hr_quad(0, 0, 256, 192, 0, 0, 0, 0);                                   /* na frente do fundo: não marca nada */
      G3(OP_POLYATTR, 0x050F00F0); G3(OP_COLOR, 0x7FFF); hr_quad(0, 0, 256, 192, 0, 0, 0, 0);
      g_bands = 0; hr_swap(1);
      CHECK(g_bands == 0, "uma sombra que usa o estêncil da cena anterior: em ordem");
      img[k][0] = px3(128, 0); img[k][1] = px3(128, 100);
    }
    CHECK(img[0][0] != img[0][1] && !memcmp(img[0], img[1], sizeof img[0]), "o que uma cena em faixas deixa no estêncil é o que a cena em ordem deixaria");
  }
  g3_set_parallel(NULL);
}

static void hires_tests(void) {
  puts("== alta resolução: a mesma imagem do aparelho onde nada muda");
  { /* a resolução sozinha não pode mudar nada: polígonos retos em pixels inteiros, com tudo o que o 3D e o 2D fazem */
    static const struct { int res; bool aa; double ratio; int out; } CFG[] = {{1, false, 1, 1}, {2, false, 2, 2}, {1, true, 1, 1}, {3, true, 2.5, 3}, {4, true, 1.5, 2}, {5, false, 5, 5}, {6, true, 2.9, 3}};
    int bad = 0, none = 0, native = 0, shown = 0;
    static uint32_t fb[2][256 * 192], fb3[256 * 192];
    for (int it = 0; it < 210; it++) {
      const int c = it % 7;
      Hires *h = hires_new();
      if (it & 1) hires_set_pool(h, job_begin, job_wait);
      g_rs = (uint32_t)it * 7919 + 5;
      hires_config(h, CFG[c].res, CFG[c].aa, CFG[c].ratio);
      hr_random_scene();
      hires_attach(h, &G);
      hr_swap(1 | (it % 4 == 3) << 1); /* ordem manual; uma em quatro com o buffer de W */
      hr_show();
      int d = hr_diff(h, CFG[c].out);
      if (d < 0) none++; else { shown++; if (d) { bad++; printf("   cena %d: %d pontos\n", it, d); } }
      memcpy(fb, G.fb, sizeof fb); memcpy(fb3, G.fb3d, sizeof fb3);
      hires_detach(h, &G);
      hires_free(h);
      g_rs = (uint32_t)it * 7919 + 5; /* de novo, sem ela: o jogo tem de ser o mesmo */
      hr_random_scene();
      hr_swap(1 | (it % 4 == 3) << 1);
      hr_show();
      native += memcmp(fb, G.fb, sizeof fb) || memcmp(fb3, G.fb3d, sizeof fb3);
    }
    CHECK(bad == 0 && shown > 120, "em 210 cenas ao acaso, a imagem é a do aparelho com cada pixel repetido");
    CHECK(none > 10, "e as cenas com o BG0 desligado ficam com a do aparelho");
    CHECK(native == 0, "o que o motor desenha é o mesmo com e sem ela");
  }
  bands_tests();
  hires_shape_tests();
  hires_flow_tests();
  hires_texture_tests();
}

/* ---------------- som ---------------- */

static void spu_setup(void) {
  reset();
  idle_both();
  W7H(0x04000500, 0x807F);                      /* som ligado, volume mestre 127 */
  for (int i = 0; i < 16; i++) W7(0x02000800 + 4 * i, 0);
  static const uint8_t wave[16] = {0x40, 0x40, 0xC0, 0xC0, 0x40, 0x40, 0xC0, 0xC0, 0x40, 0x40, 0xC0, 0xC0, 0x40, 0x40, 0xC0, 0xC0};
  for (int i = 0; i < 16; i++) W7B(0x02000800 + i, wave[i]);
}
static void spu_channel(int ch, uint32_t cnt, uint32_t sad, uint16_t tmr, uint16_t pnt, uint32_t len) {
  uint32_t b = 0x04000400 + 16 * ch;
  W7(b + 4, sad); W7H(b + 8, tmr); W7H(b + 10, pnt); W7(b + 12, len); W7(b, cnt);
}
static int peak(int ch_lr, int from) {
  int p = 0;
  for (int i = from; i < G.spu.nbuf; i++) { int v = G.spu.buf[2 * i + ch_lr]; if (v < 0) v = -v; if (v > p) p = v; }
  return p;
}

static void spu_tests(void) {
  puts("== som (SPU)");
  spu_setup();
  nds_run_frame(&G);
  CHECK(G.spu.nbuf > 0 && peak(0, 0) == 0 && peak(1, 0) == 0, "sem canais tocando: silêncio, mas o mixer produz amostras");
  int silent = G.spu.nbuf;

  spu_setup();
  for (int i = 0; i < 16; i++) W7B(0x02000800 + i, (uint8_t)(int8_t)lrint(100 * sin(i * 6.283185307179586 / 16)));
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  while (G.spu.nbuf < 3300) nds_run_frame(&G);
  { double hiss = tone_residue(G.spu.buf + 400, 3000, 44100, 67027964.0 / 4096 / 16, NULL);
    if (getenv("TOM")) printf("DS tom %.1f\n", hiss);
    CHECK(hiss < -55, "a passagem de 32,7 kHz para 44,1 kHz não acrescenta chiado"); }
  CHECK(silent > 530 && silent < 546, "192 linhas (817920 ciclos = 12,2 ms) produzem cerca de 538 amostras a 44100 Hz");

  spu_setup();
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  int full_l = peak(0, 100), full_r = peak(1, 100);
  CHECK(full_l > 2000 && full_r > 2000 && abs(full_l - full_r) < full_l / 8, "canal PCM8 em loop, pan central: onda quadrada audível e igual nos dois lados");

  /* calibração do tom: o timer do canal conta a 16,757 MHz (metade do clock do ARM7); onda de 4 amostras por ciclo com
   * período de 1024 contagens por amostra = 16756991 / 1024 / 4 = 4091 Hz */
  spu_setup();
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  {
    int cross = 0, first = -1, last = -1;
    for (int i = 100; i + 1 < G.spu.nbuf; i++) {
      int a = G.spu.buf[2 * i], b = G.spu.buf[2 * (i + 1)];
      if ((a < 0) != (b < 0)) { cross++; if (first < 0) first = i; last = i; }
    }
    double hz = cross > 2 ? (cross - 1) / 2.0 * 44100.0 / (last - first) : 0;
    CHECK(hz > 4091 * 0.95 && hz < 4091 * 1.05, "calibração do tom: onda quadrada de 4 amostras por ciclo a 1024 contagens soa a cerca de 4091 Hz");
  }

  spu_setup();
  spu_channel(0, 64 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  int half_l = peak(0, 100);
  CHECK(half_l > full_l * 40 / 100 && half_l < full_l * 60 / 100, "volume 64 de 127 dá cerca de metade da amplitude");

  spu_setup();
  spu_channel(0, 127 | (0u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  CHECK(peak(0, 100) > 2000 && peak(1, 100) < peak(0, 100) / 20, "pan 0: só o lado esquerdo");
  spu_setup();
  spu_channel(0, 127 | (127u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  CHECK(peak(1, 100) > 2000 && peak(0, 100) < peak(1, 100) / 20, "pan 127: só o lado direito");

  spu_setup();
  spu_channel(0, 127 | (64u << 16) | (2u << 27) | (1u << 31), 0x02000800, 0xFFF0, 0, 4);
  nds_run_frame(&G);
  CHECK(!(bus7_rd32(&G, 0x04000400) & 0x80000000u), "no modo de uma execução o canal se desliga sozinho ao fim do dado (bit 31 zera)");
  spu_setup();
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  CHECK(bus7_rd32(&G, 0x04000400) & 0x80000000u, "em loop o bit 31 continua ligado");

  spu_setup();
  W7H(0x04000500, 0x0000);                      /* mestre desligado */
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  CHECK(peak(0, 0) == 0 && peak(1, 0) == 0, "com o bit 15 do SOUNDCNT desligado, nada sai");

  spu_setup();
  spu_channel(8, 127 | (64u << 16) | (4u << 24) | (3u << 29) | (1u << 31), 0, 0xFF00, 0, 0);
  nds_run_frame(&G);
  {
    int pos = 0, neg = 0;
    for (int i = 100; i < G.spu.nbuf; i++) { if (G.spu.buf[2 * i] > 3000) pos++; if (G.spu.buf[2 * i] < -3000) neg++; }
    CHECK(pos > 20 && neg > 20, "canal 8 em modo PSG (onda quadrada, duty 50%): oscila entre positivo e negativo");
  }
  spu_setup();
  W7B(0x02000800, 0); W7B(0x02000801, 0); W7B(0x02000802, 0); W7B(0x02000803, 0);   /* cabeçalho: predição 0, índice 0 */
  for (int i = 0; i < 12; i++) W7B(0x02000804 + i, 0x44);
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (2u << 29) | (1u << 31), 0x02000800, 0xFC00, 1, 4);
  nds_run_frame(&G);
  CHECK(peak(0, 100) > 0, "canal ADPCM com nibbles positivos produz som");

  spu_setup();
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  G.powcnt2 = 0;
  nds_run_frame(&G);
  CHECK(peak(0, 0) == 0 && peak(1, 0) == 0, "alto-falantes desligados (POWCNT2 bit 0): silêncio");
  G.powcnt2 = 1;

  /* canal 1 fora da mistura (bit 12 do SOUNDCNT) só sai pela saída direta (bits 8-9 e 10-11), com o mesmo peso da mistura */
  spu_setup();
  spu_channel(1, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  int mix_l = peak(0, 100);
  spu_setup();
  W7H(0x04000500, 0x807F | 0x1000);
  spu_channel(1, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  CHECK(peak(0, 100) == 0 && peak(1, 100) == 0, "canal 1 fora da mistura e saída pela mistura: silêncio");
  spu_setup();
  W7H(0x04000500, 0x807F | 0x1000 | 0x0100 | 0x0400);
  spu_channel(1, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);
  int dir_l = peak(0, 100), dir_r = peak(1, 100);
  CHECK(dir_l > 0 && dir_r > 0 && dir_l == mix_l, "saída direta do canal 1 (esquerda e direita): o mesmo peso que o canal teria na mistura");

  /* o canal PCM só dá dado depois de 2 passos mudos: com o timer do canal igual ao passo do mixer, os 2 primeiros bytes capturados são 0 */
  spu_setup();
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFE00, 0, 4);
  W7H(0x04000418, 0xFE00);
  W7(0x04000510, 0x02000900);
  W7H(0x04000514, 4);
  for (int i = 0; i < 20; i++) W7B(0x02000900 + i, 0x55);
  W7B(0x04000508, 0x80 | 0x08 | 0x04);
  nds_run_frame(&G);
  CHECK(bus7_rd8(&G, 0x02000900) == 0 && bus7_rd8(&G, 0x02000901) == 0 && bus7_rd8(&G, 0x02000902) == 0x20,
        "partida do canal PCM: os dois primeiros passos são mudos (2 bytes capturados em 0 e o terceiro já é som)");

  /* PSG com razão cíclica de 12,5% (duty 0): sete passos baixos e um alto, nessa ordem (o primeiro passo é baixo) */
  spu_setup();
  spu_channel(8, 127 | (64u << 16) | (3u << 29) | (1u << 31), 0, 0xFE00, 0, 0);
  W7H(0x04000418, 0xFE00);
  W7(0x04000510, 0x02000900);
  W7H(0x04000514, 4);
  for (int i = 0; i < 20; i++) W7B(0x02000900 + i, 0x55);
  W7B(0x04000508, 0x80 | 0x08 | 0x04);
  nds_run_frame(&G);
  { int8_t p[8]; for (int i = 0; i < 8; i++) p[i] = (int8_t)bus7_rd8(&G, 0x02000900 + i);
    CHECK(p[0] < 0 && p[1] < 0 && p[6] < 0 && p[7] > 0, "PSG de 12,5%: sete amostras baixas e depois a alta (o trecho alto fica no fim do período)"); }

  /* captura 0: grava a mistura do lado esquerdo na memória, 8 bits, uma vez só, no ritmo do timer do canal 1 */
  spu_setup();
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  nds_run_frame(&G);                            /* o canal já está tocando (os primeiros passos depois da partida são mudos) */
  W7H(0x04000418, 0xFC00);                      /* timer do canal 1: 1024 contagens por amostra */
  W7(0x04000510, 0x02000900);
  W7H(0x04000514, 4);                           /* 4 palavras */
  for (int i = 0; i < 20; i++) W7B(0x02000900 + i, 0x55);
  W7B(0x04000508, 0x80 | 0x08 | 0x04);          /* liga, 8 bits, uma vez só */
  nds_run_frame(&G);
  bool cap_ok = true, cap_any = false;
  for (int i = 0; i < 16; i++) { uint8_t b = (uint8_t)bus7_rd8(&G, 0x02000900 + i); if (b != 0x20 && b != 0xE0) cap_ok = false; if (b != 0x55) cap_any = true; }
  CHECK(cap_any && cap_ok, "captura de som 8 bits: a mistura do canal (+-8192 com pan central) cai na memória como +-32");
  CHECK(!(bus7_rd8(&G, 0x04000508) & 0x80), "a captura de uma vez só se desliga sozinha ao fim");
  CHECK(bus7_rd8(&G, 0x02000910) == 0x55 && bus7_rd8(&G, 0x02000913) == 0x55, "...e não passa do fim do bloco de 4 palavras");
}

/* ---------------- BIOS simulado ---------------- */

static void swi9(int num, uint32_t r0, uint32_t r1, uint32_t r2) {
  A9->r[0] = r0; A9->r[1] = r1; A9->r[2] = r2;
  bios_swi(A9, num);
}
static void put_bytes(uint32_t a, const uint8_t *p, int n) { for (int i = 0; i < n; i++) W9B(a + i, p[i]); }
static bool bytes_are(uint32_t a, const uint8_t *p, int n) { for (int i = 0; i < n; i++) if (bus9_rd8(&G, a + i) != p[i]) return false; return true; }

static void bios_tests(void) {
  puts("== BIOS simulado: chamadas SWI");
  reset();
  for (int k = 0; k < 2; k++) { /* no GBA uma chamada longa, cobrada de uma vez, deixava as interrupções esperando (N5-23). Aqui a mais longa medida em jogo leva menos de uma linha de vídeo */
    reset();
    Cpu *c = k ? A7 : A9;
    G.bus_timing = 0;
    put_arm(c, 0x02001000, (uint32_t[]){0xEF0B0000, 0xE1A00000, 0xE1A00000, 0xEAFFFFFE}, 4); /* swi CpuSet; nop; nop; b . */
    c->r[0] = 0x02010000; c->r[1] = 0x02100000; c->r[2] = 0x04000400; /* 1024 palavras */
    W9(0x02010FFC, 0); W9(0x02100FFC, 0x9ABCDEF0);
    start(c, 0x02001000, false);
    c->time = 0; step(c, 1);
    CHECK(bus9_rd32(&G, 0x02100FFC) == 0 && c->time < 1065, k ? "ARM7: uma cópia de 4 KB pela BIOS leva menos de um quarto de linha de vídeo" : "ARM9: uma cópia de 4 KB pela BIOS leva menos de um quarto de linha de vídeo");
    c->irq_line = true; step(c, 1);
    CHECK((c->cpsr & 31) == 0x12, k ? "ARM7: ...e a interrupção que chegou nela entra logo depois" : "ARM9: ...e a interrupção que chegou nela entra logo depois");
  }
  reset();
  swi9(0x09, 100, 7, 0);
  CHECK(A9->r[0] == 14 && A9->r[1] == 2 && A9->r[3] == 14, "Div 100 / 7: quociente 14, resto 2, |quociente| em r3");
  swi9(0x09, (uint32_t)-100, 7, 0);
  CHECK((int32_t)A9->r[0] == -14 && (int32_t)A9->r[1] == -2 && A9->r[3] == 14, "Div -100 / 7");
  swi9(0x0D, 144, 0, 0);
  CHECK(A9->r[0] == 12, "Sqrt 144 = 12");
  swi9(0x0D, 0xFFFFFFFFu, 0, 0);
  CHECK(A9->r[0] == 65535, "Sqrt 0xFFFFFFFF = 65535");
  put_bytes(0x02000900, (const uint8_t *)"123456789", 9);
  swi9(0x0E, 0xFFFF, 0x02000900, 9);
  CHECK(A9->r[0] == 0x4B37, "GetCRC16 de '123456789' com semente 0xFFFF = 0x4B37");

  reset();
  for (int i = 0; i < 8; i++) W9(0x02000900 + 4 * i, 0x01010101u * (i + 1));
  swi9(0x0B, 0x02000900, 0x02000A00, 3);
  CHECK(rd9(0x02000A00) == 0x01010101 && bus9_rd16(&G, 0x02000A04) == 0x0202 && rd9(0x02000A08) == 0, "CpuSet 16 bits: 3 meias-palavras");
  swi9(0x0B, 0x02000900, 0x02000B00, 3 | 1u << 26);
  CHECK(rd9(0x02000B00) == 0x01010101 && rd9(0x02000B08) == 0x03030303 && rd9(0x02000B0C) == 0, "CpuSet 32 bits: 3 palavras");
  swi9(0x0B, 0x02000900, 0x02000C00, 4 | 1u << 24 | 1u << 26);
  CHECK(rd9(0x02000C00) == 0x01010101 && rd9(0x02000C0C) == 0x01010101, "CpuSet em modo de preenchimento repete a primeira palavra");
  swi9(0x0C, 0x02000900, 0x02000D00, 5);
  CHECK(rd9(0x02000D00) == 0x01010101 && rd9(0x02000D1C) == 0x08080808, "CpuFastSet arredonda a contagem para múltiplos de 8 palavras");

  puts("== BIOS simulado: descompressão");
  static const uint8_t lz[] = {0x10, 0x08, 0x00, 0x00, 0x20, 'A', 'B', 0x30, 0x01};
  put_bytes(0x02001000, lz, sizeof lz);
  swi9(0x11, 0x02001000, 0x02001100, 0);
  CHECK(bytes_are(0x02001100, (const uint8_t *)"ABABABAB", 8), "LZ77 (WRAM): literais seguidos de cópia sobreposta");
  static const uint8_t lz1[] = {0x10, 0x08, 0x00, 0x00, 0x40, 'A', 0x40, 0x00};
  put_bytes(0x02001200, lz1, sizeof lz1);
  swi9(0x11, 0x02001200, 0x02001300, 0);
  CHECK(bytes_are(0x02001300, (const uint8_t *)"AAAAAAAA", 8), "LZ77 com deslocamento 1 repete o último byte");
  W9B(0x04000240, 0x80);
  swi9(0x12, 0x02001000, 0x06800000, 0);
  CHECK(bytes_are(0x06800000, (const uint8_t *)"ABABABAB", 8), "LZ77 (VRAM, escritas de 16 bits): mesmo resultado");
  swi9(0x12, 0x02001200, 0x06800100, 0);
  CHECK(bytes_are(0x06800100, (const uint8_t *)"AAAAAAAA", 8), "LZ77 (VRAM) com cópia que lê o byte recém-escrito ainda pendente");

  static const uint8_t rl[] = {0x30, 0x08, 0x00, 0x00, 0x82, 'X', 0x02, 'a', 'b', 'c'};
  put_bytes(0x02001400, rl, sizeof rl);
  swi9(0x14, 0x02001400, 0x02001500, 0);
  CHECK(bytes_are(0x02001500, (const uint8_t *)"XXXXXabc", 8), "RLE: sequência repetida e sequência literal");
  swi9(0x15, 0x02001400, 0x06800200, 0);
  CHECK(bytes_are(0x06800200, (const uint8_t *)"XXXXXabc", 8), "RLE (VRAM)");

  static const uint8_t hf[] = {0x28, 0x04, 0x00, 0x00, 0x01, 0xC0, 'A', 'B', 0x00, 0x00, 0x00, 0x60};
  put_bytes(0x02001600, hf, sizeof hf);
  swi9(0x13, 0x02001600, 0x02001700, 0);
  CHECK(rd9(0x02001700) == 0x41424241, "Huffman de 8 bits com árvore de dois símbolos: bits 0110 -> A B B A");

  static const uint8_t bu[] = {0xB1, 0, 0, 0, 0x01, 0x00, 0x01, 0x04, 0, 0, 0, 0};
  put_bytes(0x02001800, bu, 1);
  put_bytes(0x02001810, bu + 4, 8);
  swi9(0x10, 0x02001800, 0x02001900, 0x02001810);
  CHECK(rd9(0x02001900) == 0x10110001, "BitUnPack 1 -> 4 bits por elemento");

  static const uint8_t df[] = {0x81, 0x04, 0x00, 0x00, 1, 1, 1, 1};
  put_bytes(0x02001A00, df, sizeof df);
  swi9(0x16, 0x02001A00, 0x02001B00, 0);
  CHECK(rd9(0x02001B00) == 0x04030201, "Diff8 (WRAM): soma acumulada 1,2,3,4");
  swi9(0x17, 0x02001A00, 0x06800300, 0);
  CHECK(bus9_rd16(&G, 0x06800300) == 0x0201 && bus9_rd16(&G, 0x06800302) == 0x0403, "Diff8 (VRAM)");
  static const uint8_t d16[] = {0x82, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01};
  put_bytes(0x02001C00, d16, sizeof d16);
  swi9(0x18, 0x02001C00, 0x02001D00, 0);
  CHECK(rd9(0x02001D00) == 0x02000100, "Diff16: soma acumulada em meias-palavras");

  puts("== BIOS simulado: tabelas do som (ARM7)");
  A7->r[0] = 0;
  bios_swi(A7, 0x1A);
  CHECK(A7->r[0] == 0, "GetSineTable(0) = 0");
  A7->r[0] = 1;
  bios_swi(A7, 0x1A);
  CHECK(A7->r[0] == 0x324, "GetSineTable(1) = 0x324");
  A7->r[0] = 0;
  bios_swi(A7, 0x1B);
  CHECK(A7->r[0] == 0, "GetPitchTable(0) = 0");
  A7->r[0] = 723;
  bios_swi(A7, 0x1C);
  CHECK(A7->r[0] == 127, "GetVolumeTable no topo da curva = 127");
  A7->r[0] = 0;
  bios_swi(A7, 0x1C);
  CHECK(A7->r[0] == 0, "GetVolumeTable(0) = 0 (silêncio)");
  A7->r[0] = 3;
  bios_swi(A7, 0x1A);
  CHECK(A7->r[0] == 0x96A, "GetSineTable(3) = 0x96A (32767 * sen, arredondado)");
  /* a tabela é a mantissa do volume: o driver de som divide por 1, 2, 4 ou 16 conforme a faixa do índice, em passos de 0,1 dB (6 dB = 60 passos = metade) */
  static const struct { int idx, val; } VT[] = {{1, 1}, {482, 127}, {483, 32}, {500, 39}, {600, 124}, {602, 126}, {603, 64}, {663, 64}, {700, 98}, {722, 126}, {723, 127}};
  bool vt_ok = true;
  for (unsigned i = 0; i < sizeof VT / sizeof VT[0]; i++) {
    A7->r[0] = VT[i].idx;
    bios_swi(A7, 0x1C);
    if (A7->r[0] != (uint32_t)VT[i].val) { vt_ok = false; printf("  GetVolumeTable(%d) = %u, esperado %d\n", VT[i].idx, A7->r[0], VT[i].val); }
  }
  CHECK(vt_ok, "GetVolumeTable: mantissa por faixa (a cada 60 passos a amplitude cai à metade e o divisor dobra)");
}

/* ---------------- revisão: falhas encontradas lendo o código e rodando com ASan/UBSan ---------------- */

static long file_size(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) return -1;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fclose(f);
  return n;
}

static void review_tests(void) {
  puts("== 3D: recorte e limite de polígonos");
  g3_setup();
  for (int i = 0; i < 2100; i++) { /* terreno fora da tela: recortado pelos seis planos, não ocupa vaga na lista de 2.048 polígonos */
    G3(OP_POLYATTR, ATTR_BOTH);
    G3(OP_COLOR, 0x03E0);
    G3(OP_BEGIN, 0);
    vtx(0x7000, 0, 0); vtx(0x7800, 0, 0); vtx(0x7400, 0x800, 0);
    G3(OP_END, 0);
  }
  tri(ATTR_BOTH, 0x001F, 0, false);
  g3_frame();
  CHECK(alpha3(128, 100) == 31 && col3(128, 100) == 0x001F, "2100 polígonos fora da tela não enchem a lista: o triângulo enviado depois aparece");
  CHECK(!(G.g3.disp3dcnt & (1u << 13)), "e o excesso de polígonos/vértices (bit 13 do DISP3DCNT) não foi ligado");
  g3_setup();
  G3(OP_POLYATTR, ATTR_BOTH);
  G3(OP_COLOR, 0x001F);
  G3(OP_BEGIN, 0);
  vtx(-0x800, -0x800, 0); vtx(0x6000, -0x800, 0); vtx(0, 0x800, 0); /* cruza o plano da direita: o pedaço de dentro é desenhado */
  G3(OP_END, 0);
  g3_frame();
  CHECK(alpha3(128, 100) == 31, "polígono que cruza um plano lateral é recortado e a parte visível aparece");

  puts("== 3D: contorno de aresta enorme");
  g3_setup();
  G3(OP_SCALE, 0x7FFFFFFF); G3(OP_SCALE, 0x1000); G3(OP_SCALE, 0x1000); /* x vezes 524288: as arestas saem muito além da tela */
  G3(OP_POLYATTR, 0xC0);                                              /* alfa 0 = só o contorno */
  G3(OP_COLOR, 0x7FFF);
  G3(OP_BEGIN, 0);
  vtx(-0x800, 0, 0); vtx(0x800, 0, 0); vtx(0, 0x800, 0);
  G3(OP_END, 0);
  g3_frame();
  CHECK(alpha3(10, 95) == 31 && alpha3(128, 95) == 31 && alpha3(250, 95) == 31, "aresta horizontal que atravessa a tela e passa de milhões de pixels: depois do recorte a linha (a última linha do polígono, y = 95) é desenhada inteira, sem buracos");

  puts("== registradores escritos por 8 ou 16 bits");
  reset();
  W9H(0x04000380, 0x0001); W9H(0x04000382, 0x0002); W9H(0x04000384, 0x0003);
  CHECK(G.g3.toon[0] == 1 && G.g3.toon[1] == 2 && G.g3.toon[2] == 3, "tabela do toon em 16 bits: cada entrada fica com o seu valor (escrever uma não zera a vizinha)");
  W9H(0x04000330, 0x1111); W9H(0x04000332, 0x2222);
  CHECK(G.g3.edge[0] == 0x1111 && G.g3.edge[1] == 0x2222, "cores de borda em 16 bits: idem");
  W9(0x04000360, 0x04030201); W9B(0x04000361, 9);
  CHECK(G.g3.fog_table[0] == 1 && G.g3.fog_table[1] == 9 && G.g3.fog_table[2] == 3 && G.g3.fog_table[3] == 4, "tabela de neblina: escrita de 1 byte muda só aquele byte");
  W9(0x04000354, 0x7FFF); W9H(0x04000356, 0x1234);
  CHECK(G.g3.clear_depth == 0x7FFF, "escrever a outra metade (CLRIMAGE_OFFSET) não zera o CLEAR_DEPTH");
  g3_setup();
  G3(OP_MTX_MODE, 2);
  W9H(0x04000440, 0);
  G3(OP_TRANS, 1 << 12); G3(OP_TRANS, 0); G3(OP_TRANS, 0);
  int r[4];
  pos_test(0, 0, 0, r);
  CHECK(r[0] == 1 << 12, "a porta de comando só aceita palavra inteira: escrita de 16 bits em MTX_MODE é ignorada (o modo seguiu em 2)");
  G3(0x72, 0x040);
  CHECK((rd9(0x04000630) & 0xFFFF) == 512, "VEC_TEST pela porta direta 0x040005C8: (64,0,0) com a matriz de vetores identidade dá 512");
  G3(OP_MTX_MODE, 2); G3(OP_IDENTITY, 0);
  G3(0x1A, 2 << 12); for (int i = 0; i < 3; i++) G3(0x1A, 0);
  G3(0x1A, 2 << 12); for (int i = 0; i < 3; i++) G3(0x1A, 0);
  G3(0x1A, 2 << 12);
  G3(0x72, 0x1FF);
  CHECK((rd9(0x04000630) & 0xFFFF) == 0xFFF0, "VEC_TEST fora de -1,0..1,0: com o bit 12 ligado os três de cima também ligam (0x1FF0 vira 0xFFF0, como na referência)");

  reset();
  W9H(0x04000180, 0x0500);
  CHECK((bus7_rd16(&G, 0x04000180) & 0xF) == 5, "IPCSYNC: o ARM9 escreve 5 nos bits de saída");
  W9B(0x04000180, 0x00);
  CHECK((bus7_rd16(&G, 0x04000180) & 0xF) == 5, "escrita de 1 byte na metade baixa (só leitura) não apaga os bits de saída");
  W9H(0x04000184, 0x0004);
  W9B(0x04000185, 0x80);
  CHECK((G.fifocnt[0] & 4) && (G.fifocnt[0] & 0x8000), "IPCFIFOCNT: ligar a FIFO por byte (bit 15) mantém o bit 2 já ligado");
  reset();
  auxspi_ctrl(&G, 0xA040);
  W9B(0x040001A1, 0xA0);
  CHECK(G.aux_spicnt & 0x40, "AUXSPICNT: escrever só o byte alto não apaga o bit de retenção (bit 6)");

  reset();
  W9H(0x04000204, 0xE880);
  W9B(0x04000205, 0xE8);
  CHECK((G.exmem & 0xFF) == 0x80, "EXMEMCNT: escrever só o byte alto não apaga o byte baixo");
  W7H(0x040001C0, 0x8900);
  W7B(0x040001C0, 0x01);
  CHECK((G.spicnt & 0x8900) == 0x8900, "SPICNT: escrever só o byte baixo (velocidade) não desliga a interface, a retenção nem o dispositivo");
  reset();
  G.powcnt2 = 3;
  W7H(0x04804000, 0x1234);
  W7B(0x04804000, 0xAB);
  CHECK(bus7_rd16(&G, 0x04804000) == 0x12AB, "Wi-Fi: escrita de 8 bits na RAM do chip junta com o conteúdo da RAM");

  puts("== teclado: IRQ só na borda");
  reset();
  W9H(0x04000132, 0x4000 | KEY_A);
  nds_set_keys(&G, KEY_A);
  CHECK(G.iflag[0] & (1u << IRQ_KEYPAD), "apertar a tecla da máscara dispara a IRQ");
  G.iflag[0] = 0;
  nds_set_keys(&G, KEY_A);
  nds_set_keys(&G, KEY_A | KEY_B);
  CHECK(!(G.iflag[0] & (1u << IRQ_KEYPAD)), "a tecla segue apertada nos quadros seguintes: sem nova IRQ");
  nds_set_keys(&G, 0);
  nds_set_keys(&G, KEY_A);
  CHECK(G.iflag[0] & (1u << IRQ_KEYPAD), "soltar e apertar de novo dispara outra vez");
  reset();
  nds_set_keys(&G, KEY_A);
  W9H(0x04000132, 0x4000 | KEY_A);
  CHECK(G.iflag[0] & (1u << IRQ_KEYPAD), "ligar a IRQ com a tecla já apertada dispara na hora");

  puts("== save com tamanho inválido");
  char path[512], aside[600];
  tmp_path(path, sizeof path, "estranho.sav");
  snprintf(aside, sizeof aside, "%s.invalido", path);
  uint8_t *odd = malloc(0x8007A);
  memset(odd, 0x11, 0x8007A);
  write_file(path, odd, 0x8007A); /* 512 KB + o rodapé de 122 bytes que o DeSmuME põe nos seus .sav */
  free(odd);
  reset();
  snprintf(G.sav_path, sizeof G.sav_path, "%s", path);
  cart_init(&G);
  CHECK(G.save_size == 0x80000 && G.save[0] == 0xFF && G.save_type == SAVE_FLASH, "tamanho que o DS não tem: o jogo começa com um save vazio de 512 KB");
  CHECK(access(path, F_OK) != 0 && file_size(aside) == 0x8007A, "e o arquivo original foi guardado ao lado, inteiro, em vez de apagado");
  sv_wren(); sv_cmd3(0x0A, 0x10, true); sv(0x42, false);
  save_flush(&G);
  CHECK(file_size(path) == 0x80000 && file_size(aside) == 0x8007A, "o save novo vai para o caminho de sempre e o guardado continua intacto");
  CHECK(strstr(G.warn, aside) && strstr(G.warn, "começa com um save vazio"), "o usuário é avisado de onde o original foi parar");
  free(G.save);

  {
    /* os 100 nomes .invalido, .invalido1 ... .invalido99 já existem: nenhum backup pode ser sobrescrito, então o jogo roda sem gravar */
    char many[600];
    uint8_t mark = 0x77;
    for (int i = 0; i < 100; i++) {
      if (i) snprintf(many, sizeof many, "%s.invalido%d", path, i); else snprintf(many, sizeof many, "%s.invalido", path);
      write_file(many, &mark, 1);
    }
    uint8_t *odd2 = malloc(0x1234);
    memset(odd2, 0x22, 0x1234);
    write_file(path, odd2, 0x1234);
    free(odd2);
    reset();
    snprintf(G.sav_path, sizeof G.sav_path, "%s", path);
    cart_init(&G);
    snprintf(many, sizeof many, "%s.invalido99", path);
    CHECK(file_size(path) == 0x1234 && file_size(many) == 1, "com os 100 nomes ocupados, o save de tamanho inválido fica onde está e nenhum backup é sobrescrito");
    CHECK(!G.sav_path[0] && strstr(G.warn, "sem gravar") && strstr(G.warn, "100 cópias"), "...o jogo roda sem gravar e o usuário é avisado do motivo");
    sv_wren(); sv_cmd3(0x0A, 0x10, true); sv(0x42, false);
    save_flush(&G);
    CHECK(file_size(path) == 0x1234 && !G.save_failed, "...e o arquivo continua intacto depois de o jogo escrever no save");
    free(G.save);
    for (int i = 0; i < 100; i++) {
      if (i) snprintf(many, sizeof many, "%s.invalido%d", path, i); else snprintf(many, sizeof many, "%s.invalido", path);
      remove(many);
    }
    remove(path);
  }

  puts("== cabeçalho da ROM");
  {
    static NDS X;
    char p[512];
    tmp_path(p, sizeof p, "cabecalho.nds");
    uint8_t *m = calloc(1, 0x4000);
    m[0x21] = 0x02; m[0x27] = 0x02; m[0x2B] = 0x02; m[0x2C] = 0x10; /* ARM9: 16 bytes em 0x200, vai para 0x02000000 */
    m[0x31] = 0x50; m[0x3C] = 4;                                   /* ARM7: 4 bytes em 0x5000, fora do arquivo de 0x4000 bytes */
    write_file(p, m, 0x4000);
    CHECK(!nds_load(&X, p, "") && !X.rom && strstr(X.warn, "ARM7"), "um ARM7 que passa do fim do arquivo é recusado, com aviso para o usuário");
    m[0x3C] = m[0x3D] = m[0x3E] = m[0x3F] = 0xFF; m[0x31] = 0x20; /* ARM7 de 4 GB em 0x2000: antes a carga não terminava */
    write_file(p, m, 0x4000);
    CHECK(!nds_load(&X, p, ""), "um ARM7 de 4 GB é recusado na hora");
    m[0x3C] = 4; m[0x3D] = m[0x3E] = m[0x3F] = 0;
    write_file(p, m, 0x4000);
    CHECK(nds_load(&X, p, ""), "um ARM7 que cabe no arquivo abre");
    nds_free(&X);
    free(m);
    remove(p);
  }

  puts("== duas janelas com o mesmo save");
  {
    static NDS A, B;
    tmp_path(path, sizeof path, "minimo.nds");
    uint8_t *mini = calloc(1, 0x4000);
    mini[0x21] = 0x02; mini[0x24] = 0x00; mini[0x27] = 0x02; mini[0x2B] = 0x02; mini[0x2C] = 0x10; /* ARM9: 16 bytes em 0x200, vai para 0x02000000 */
    write_file(path, mini, 0x4000);
    free(mini);
    char sv_file[600];
    tmp_path(sv_file, sizeof sv_file, "dupla.sav");
    g3_free(&G);
    memset(&G, 0, sizeof G);
    CHECK(nds_load(&A, path, sv_file), "a primeira janela abre o jogo");
    CHECK(!nds_load(&B, path, sv_file), "a segunda, com o mesmo save, é recusada (o progresso de uma não apaga o da outra)");
    CHECK(B.lock_busy, "e fica marcada como ocupada, para a casca mostrar o aviso");
    char sv2[600];
    tmp_path(sv2, sizeof sv2, "dupla-perfil2.sav");
    CHECK(nds_load_profile(&B, path, sv2, 2), "um save de outro perfil abre ao mesmo tempo");
    CHECK(B.fw[0x3B] == 2 && nds_crc16(B.fw + 0x2C, 0x138, 0) == (B.fw[0x2A] | B.fw[0x2B] << 8), "o perfil 2 muda o último byte do MAC e o CRC do firmware continua certo");
    nds_free(&B);
    CHECK(A.fw[0x3B] == 1 && A.fw[0x39] == nds_mac_game_byte(A.rom_hdr), "o perfil 1 tem o último byte 1 e o byte do jogo no quarto");
    nds_free(&A);
    CHECK(nds_load(&B, path, sv_file), "com a primeira fechada, o save fica livre");
    nds_free(&B);
    CHECK(nds_load_profile(&B, path, sv2, 9) && B.fw[0x3B] == 1, "perfil fora de 1 a 4 vira 1");
    nds_free(&B);
    if (geteuid() != 0) { /* R2: a trava não pôde ser criada (pasta sem escrita): o jogo abre sem trava e o usuário é avisado */
      char dir[600], sv3[700];
      tmp_path(dir, sizeof dir, "semtrava");
      mkdir(dir, 0700);
      snprintf(sv3, sizeof sv3, "%s/x.sav", dir);
      pn_dir_lock(dir);
      CHECK(nds_load(&B, path, sv3) && B.lock_fd < 0 && !B.lock_busy && strstr(B.warn, "travar o save"), "sem poder criar a trava (pasta sem escrita), o jogo abre e o usuário é avisado (R2)");
      nds_free(&B);
      pn_dir_unlock(dir);
      remove(sv3); strcat(sv3, ".lock"); remove(sv3);
      rmdir(dir);
    }
  }

  puts("== ROM e chamadas do BIOS com dados fora do esperado");
  tmp_path(path, sizeof path, "cabecalho.nds");
  uint8_t *hdr = calloc(1, 0x4000);
  hdr[0x20] = 0xF0; hdr[0x21] = 0xFF; hdr[0x22] = 0xFF; hdr[0x23] = 0xFF; /* ARM9 em 0xFFFFFFF0 */
  hdr[0x2C] = 0x20;                                                        /* com 0x20 bytes: a soma dá a volta em 32 bits */
  write_file(path, hdr, 0x4000);
  free(hdr);
  g3_free(&G); /* nds_load começa zerando a máquina inteira: libera antes o que reset() alocou */
  CHECK(!nds_load(&G, path, "/dev/null"), "cabeçalho cujo ARM9 passa do fim do arquivo (a soma dá a volta em 32 bits) é recusado");

  reset();
  for (int i = 0; i < 16; i++) W9B(0x02000900 + i, 0xAA);
  W9H(0x02000F00, 4); W9B(0x02000F02, 0); W9B(0x02000F03, 8); W9(0x02000F04, 0);
  swi9(0x10, 0x02000900, 0x02001000, 0x02000F00);
  CHECK(bus9_rd32(&G, 0x02001000) == 0, "BitUnPack com largura de origem 0 volta sem travar e sem escrever");
  W9(0x02001000, 0xAAAAAAAA); W9(0x02001100, 0xBBBBBBBB);
  W9(0x02001200, 0x00000020 | (16u << 8)); /* Huffman: tipo 2, tamanho 16, 0 bits por dado */
  swi9(0x13, 0x02001200, 0x02001300, 0);
  CHECK(bus9_rd32(&G, 0x02001300) == 0, "Huffman com 0 bits por dado volta sem travar e sem escrever");

  /* árvore sem nenhuma folha, numa memória toda zerada: nenhum nó por onde o laço passe marca uma folha, então sem limite ele não termina */
  reset();
  W9(0x02001400, 0x00000028 | (1u << 8)); /* Huffman: tipo 2, 8 bits por dado, 1 byte de saída */
  W9B(0x02001404, 1);                     /* árvore de (1+1)*2 = 4 bytes, todos zero */
  swi9(0x13, 0x02001400, 0x02001500, 0);
  CHECK(bus9_rd32(&G, 0x02001500) == 0 && A9->r[0] - 0x02001400 < 400, "Huffman cuja árvore não tem folha alcançável desiste logo (poucas palavras lidas) em vez de varrer a memória inteira");

  reset();
  uint64_t before = (uint64_t)G.now;
  swi9(0x00, 0, 0, 0);
  CHECK(G.reset_requested, "SWI 0 (SoftReset) pede o reinício da máquina");
  nds_run_frame(&G);
  CHECK((uint64_t)G.now == before, "com o pedido de reinício pendente o quadro não anda (quem roda o jogo reinicia)");

  puts("== vídeo 2D: camada 3D e mistura");
  /* camada 3D opaca sobre um alvo 2 com coeficiente 0: o pixel 3D opaco fica como está (a mistura vale o alfa do pixel 3D, 31 = opaco) */
  ppu_reset();
  fill_tile4(0x06000000, 1, 2);                   /* a camada de baixo é verde */
  for (int i = 0; i < 32; i++) W9H(0x06000800 + 2 * i, 1);
  W9(0x04000000, 0x00010100 | 0x08 | 0x200);     /* BG0 é o 3D, BG1 é de texto */
  W9H(0x0400000A, 0x0100);                        /* BG1: mapa em 0x800 */
  W9H(0x04000008, 0x0000);
  for (int x = 0; x < 256; x++) G.fb3d[x] = (31u << 24) | 63u;       /* 3D: vermelho opaco na linha 0 */
  G.fb3d_valid = true;
  W9H(0x04000050, 0x0001 | 0x0040 | 0x0200);      /* BG0 alvo 1, alfa, BG1 alvo 2 */
  W9H(0x04000052, 0 | (16 << 8));                 /* EVA = 0, EVB = 16 */
  line_of(0);
  CHECK(PIX(0, 0, 0) == 0xFFFF0000, "3D opaco sobre alvo 2 com EVA = 0 continua vermelho (a mistura vale o alfa 31 do pixel 3D, não o BLDALPHA)");
  for (int x = 0; x < 256; x++) G.fb3d[x] = (15u << 24) | 63u;       /* alfa 15: mistura 16/32 com o fundo de texto */
  line_of(0);
  CHECK(PIX(0, 0, 0) == 0xFF827D00, "3D com alfa 15 sobre alvo 2: (63 * 16 + 0 * 16 + 16) >> 5 = 32 de vermelho e 31 de verde, a mistura com a camada de baixo");

  puts("== vídeo 2D: bit 15 da cor de paleta");
  ppu_reset();
  fill_tile4(0x06000000, 1, 1);
  W9H(0x06000800, 1);
  W9(0x04000000, 0x00010100);
  W9H(0x04000008, 0x0100);
  W9H(0x05000002, 0x8000);
  line_of(0);
  CHECK(PIX(0, 0, 0) == 0xFF000400, "cor 0x8000 numa paleta é opaca (verde de 6 bits = 1 pelo bit 15, que vira o bit baixo do verde), não a marca de transparente que mostraria o pano de fundo");

  puts("== som: fundo de escala depois de uma média negativa");
  spu_setup();
  for (int i = 0; i < 8; i++) W7H(0x02000800 + 2 * i, 0x8000);
  spu_channel(0, 127 | (64u << 16) | (1u << 27) | (1u << 29) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  spu_channel(1, 127 | (64u << 16) | (1u << 27) | (1u << 29) | (1u << 31), 0x02000800, 0xFC00, 0, 4);
  for (int f = 0; f < 6; f++) { nds_run_frame(&G); G.spu.nbuf = 0; }
  for (int i = 0; i < 8; i++) W7H(0x02000800 + 2 * i, 0x7FFF);
  nds_run_frame(&G);
  int hi = -32768, worst_drop = 0;
  for (int i = 0; i < G.spu.nbuf; i++) {
    int v = G.spu.buf[2 * i];
    if (v > hi) hi = v;
    if (i && G.spu.buf[2 * (i - 1)] - v > worst_drop) worst_drop = G.spu.buf[2 * (i - 1)] - v;
  }
  if (getenv("TOM")) printf("DS queda %d\n", worst_drop);
  /* um salto do fundo ao topo balança um pouco ao chegar, porque sai sem o que passa de 15 kHz; dar a volta seria uma queda de 65.000 */
  CHECK(hi == 32767 && worst_drop < 8000, "a saída é presa em 16 bits em vez de dar a volta (estalo) quando o sinal salta de -fundo para +fundo");
}

/* ---- temporização do barramento (DS-27, opção nds->bus_timing): cada número foi medido no melonDS, instrução por instrução, pelo diferencial de docs/analise-referencias-2026-10-18/cpu/ds ---- */

/* custo (ciclos do ARM9) da instrução `insn` (ARM) em `addr`, executada depois de um NOP, com os registradores `r` já postos */
static int64_t tcost(Cpu *c, uint32_t addr, uint32_t insn, const uint32_t *regs, int nregs) {
  uint32_t prog[8] = {0xE1A00000, insn, 0xE1A00000, 0xE1A00000, 0xE1A00000, 0xE1A00000, 0xE1A00000, 0xE1A00000};
  put_arm(c, addr, prog, 8);
  for (int i = 0; i < nregs; i++) c->r[i] = regs[i];
  start(c, addr, false);
  c->time = 0;
  step(c, 1);
  int64_t t0 = c->time;
  step(c, 1);
  return c->time - t0;
}

static void timing_reset(void) {
  reset();
  G.bus_timing = 1;
  G.wramcnt = 0;               /* os 32 KB da WRAM compartilhada ficam com o ARM9 */
  A9->cp_ctrl &= ~0x1005u;     /* sem caches e sem unidade de proteção */
  cpu9_cp15_changed(A9);
  A7->cpsr = MODE_SYS;
}

static void timing_tests(void) {
  printf("== temporização do barramento (ARM9)\n");
  const uint32_t MAIN = 0x02001000, MAIN2 = 0x02002000, WRAM = 0x03004000, WRAM2 = 0x03005000;
  uint32_t r1[2] = {0, 0};
  timing_reset();
  CHECK(tcost(A9, MAIN, 0xE1A00000, r1, 0) == 18, "ARM9: uma instrução sem acesso a dados na memória principal, sem cache, custa 18 ciclos (N16 + S16 do barramento)");
  CHECK(tcost(A9, WRAM, 0xE1A00000, r1, 0) == 8, "ARM9: na WRAM compartilhada, 8 ciclos");
  r1[0] = 0; r1[1] = MAIN2;
  CHECK(tcost(A9, MAIN, 0xE5911000, r1, 2) == 30, "ARM9: LDR da memória principal com o código na memória principal: 18 + 18 - 6 = 30");
  CHECK(tcost(A9, WRAM, 0xE5911000, r1, 2) == 20, "ARM9: LDR da memória principal com o código na WRAM: max(8 + 18 - 6, 18) = 20");
  r1[1] = WRAM2;
  CHECK(tcost(A9, MAIN, 0xE5811000, r1, 2) == 20, "ARM9: STR para a WRAM com o código na memória principal: 18 + 8 - 6 = 20");
  r1[1] = MAIN2;
  CHECK(tcost(A9, MAIN, 0xE891003C, r1, 2) == 42, "ARM9: LDM de 4 registradores da memória principal (N32 + 3 S32 = 30 ciclos) com o código na memória principal: 18 + 30 - 6 = 42");
  CHECK(tcost(A9, MAIN, 0xE0050796, r1, 2) == 19, "ARM9: MUL custa um ciclo a mais que a busca (19 na memória principal)");
  CHECK(tcost(A9, MAIN, 0xE1B01211, r1, 2) == 19, "ARM9: deslocamento por registrador custa um ciclo a mais");
  CHECK(tcost(A9, MAIN, 0xEA000008, r1, 0) == 36, "ARM9: um desvio custa a busca de duas palavras do destino (36 na memória principal)");
  CHECK(tcost(A9, WRAM, 0xEA000008, r1, 0) == 16, "ARM9: ...e 16 na WRAM");
  r1[0] = MAIN + 0x40; r1[1] = MAIN2;
  CHECK(tcost(A9, MAIN, 0xE1A0F000, r1, 2) == 54, "ARM9: MOV pc,r0 custa a busca da instrução mais o reenchimento (18 + 36)");
  CHECK(tcost(A9, MAIN, 0xE12FFF10, r1, 2) == 36, "ARM9: BX custa só o reenchimento");
  r1[0] = 0;
  CHECK(tcost(A9, MAIN, 0xEE110F10, r1, 0) == 21 && tcost(A9, MAIN, 0xEE070F9A, r1, 0) == 20, "ARM9: MRC custa 3 ciclos além da busca e MCR, 2");
  CHECK(tcost(A9, MAIN, 0x01A00000, r1, 0) == 18, "ARM9: uma instrução cuja condição falha custa só a busca");
  {
    uint16_t th[8] = {0x46C0, 0x46C0, 0x46C0, 0x46C0, 0x46C0, 0x46C0, 0x46C0, 0x46C0};
    uint16_t ld[8] = {0x46C0, 0x6808, 0x46C0, 0x46C0, 0x46C0, 0x46C0, 0x46C0, 0x46C0};
    put_thumb(A9, MAIN, th, 8);
    start(A9, MAIN, true);
    A9->time = 0; cpu_run(A9, 36);
    CHECK(A9->time == 36 && A9->pc == MAIN + 6, "ARM9, Thumb: a segunda instrução de cada palavra já veio na busca e não custa nada (3 instruções em 36 ciclos)");
    int64_t a;
    put_thumb(A9, MAIN, ld, 8);
    A9->r[1] = MAIN2;
    start(A9, MAIN, true);
    A9->time = 0; step(A9, 1);
    a = A9->time; step(A9, 1);
    CHECK(A9->time - a == 18, "ARM9, Thumb: um LDR na metade ímpar custa só o acesso a dados (18)");
  }
  /* caches: a unidade de proteção diz o que é cacheável (região 1 = memória principal, 4 MB) */
  timing_reset();
  A9->cp_ctrl |= 0x1005u;
  A9->cp_region[0] = 0x3F; A9->cp_region[1] = 0x0200002B;
  A9->cp_dcache = 2; A9->cp_icache = 2;
  r1[0] = 0; r1[1] = MAIN2;
  CHECK(tcost(A9, MAIN, 0xE1A00000, r1, 0) == 1 && tcost(A9, MAIN + 0x1C, 0xE1A00000, r1, 0) == 1, "ARM9, I-cache: dentro de uma linha de 32 bytes a busca custa 1 ciclo");
  CHECK(tcost(A9, MAIN + 0x14, 0xE1A00000, r1, 0) == 3, "ARM9, I-cache: a primeira palavra de uma linha (aqui a que será buscada) custa 3");
  CHECK(tcost(A9, MAIN, 0xE5911000, r1, 2) == 3, "ARM9, D-cache: um LDR de uma região cacheável custa 3 ciclos");
  A9->cp_ctrl &= ~4u;
  CHECK(tcost(A9, MAIN, 0xE5911000, r1, 2) == 18, "ARM9: com o D-cache desligado o LDR volta ao custo do barramento (o código vem da I-cache: max(1 + 18 - 6, 18) = 18)");
  printf("== temporização do barramento (ARM7)\n");
  timing_reset();
  r1[0] = 0; r1[1] = MAIN2;
  CHECK(tcost(A7, MAIN, 0xE1A00000, r1, 0) == 4, "ARM7: instrução sem acesso a dados na memória principal: 2 ciclos do ARM7 (S32), 4 do ARM9");
  CHECK(tcost(A7, MAIN, 0xE1B01211, r1, 2) == 20, "ARM7: com deslocamento por registrador a busca seguinte é não sequencial: 1 + 9 ciclos do ARM7");
  CHECK(tcost(A7, MAIN, 0xE5911000, r1, 2) == 36, "ARM7: LDR da memória principal com o código na memória principal: 18 ciclos do ARM7");
  CHECK(tcost(A7, 0x03800100, 0xE5911000, r1, 2) == 18, "ARM7: LDR da memória principal com o código na WRAM do ARM7: 9 ciclos do ARM7");
  r1[1] = 0x03800800;
  CHECK(tcost(A7, 0x03800100, 0xE5911000, r1, 2) == 6, "ARM7: LDR da WRAM com o código na WRAM: 3 ciclos do ARM7 (1 + 1 + 1)");
  CHECK(tcost(A7, 0x03800100, 0xE1A00000, r1, 0) == 2, "ARM7: um MOV na WRAM: 1 ciclo do ARM7");
  printf("== temporização do barramento (chamadas do BIOS)\n");
  timing_reset();
  {
    /* totais do melonDS (BIOS executado de verdade) somando o tempo de cada instrução, da SWI até o retorno; código e dados na WRAM compartilhada (depois da DTCM) */
    const uint32_t CODE = 0x03004000, SRC = 0x03005000, DST = 0x03006000;
    uint32_t rg[3] = {100, 0, 0};
    CHECK(tcost(A9, CODE, 0xEF030000, rg, 1) == 2624, "BIOS ARM9, WaitByLoop(100): 208 + 24 por volta, mais a leitura do número da chamada e o reenchimento do retorno na WRAM (2.624 ciclos)");
    CHECK(tcost(A9, MAIN, 0xEF030000, rg, 1) == 2652, "BIOS ARM9, WaitByLoop(100) chamado da memória principal: o número da chamada (+10) e o reenchimento (+34) custam mais (2.652)");
    rg[0] = SRC; rg[1] = DST; rg[2] = 8 | (1u << 26);
    CHECK(tcost(A9, CODE, 0xEF0B0000, rg, 3) == 648, "BIOS ARM9, CpuSet de 8 palavras: 280 + 40 por palavra, mais 2 por acesso (os 16 acessos na WRAM) e a volta (648)");
    rg[2] = 8 | (1u << 24);
    CHECK(tcost(A9, CODE, 0xEF0C0000, rg, 3) == 562, "BIOS ARM9, CpuFastSet preenchendo 8 palavras: 272 + 32 por palavra (562)");
    rg[0] = 0xFFFF; rg[1] = SRC; rg[2] = 2;
    CHECK(tcost(A9, CODE, 0xEF0E0000, rg, 3) == 566, "BIOS ARM9, GetCRC16 de 2 bytes: 276 + 136 por byte, e uma leitura de meia palavra por volta (566)");
    rg[0] = 144;
    CHECK(tcost(A9, CODE, 0xEF0D0000, rg, 1) == 1272, "BIOS ARM9, Sqrt: 1.256 ciclos (1.272 na WRAM)");
    rg[0] = 100; rg[1] = 7;
    CHECK(tcost(A9, CODE, 0xEF090000, rg, 2) == 792, "BIOS ARM9, Div 100 / 7: 392 + 96 por bit do quociente (14 tem 4 bits): 776 mais a volta");
    rg[0] = 0x7FFFFFFF; rg[1] = 3;
    CHECK(tcost(A9, CODE, 0xEF090000, rg, 2) == 3288, "BIOS ARM9, Div 0x7FFFFFFF / 3: o quociente tem 30 bits (3.288)");
    {
      static const uint8_t rl[] = {0x30, 0x11, 0, 0, 0x87, 0x01, 0x06, 0, 1, 2, 3, 4, 5, 6};   /* 17 bytes: uma corrida de 10 e 7 literais */
      for (size_t i = 0; i < sizeof rl; i++) bus9_wr8(&G, SRC + i, rl[i]);
      rg[0] = SRC; rg[1] = DST;
      CHECK(tcost(A9, CODE, 0xEF140000, rg, 2) == 1248, "BIOS ARM9, RLE: 192 + 56 por corrida + 48 por byte repetido + 56 por bloco literal + 56 por byte literal (1.248 com a volta)");
      for (size_t i = 0; i < sizeof rl; i++) bus9_wr8(&G, MAIN2 + i, rl[i]);
      rg[0] = MAIN2; rg[1] = 0x02003000;
      CHECK(tcost(A9, CODE, 0xEF150000, rg, 2) == 1474, "BIOS ARM9, RLE (a variante para a VRAM grava byte a byte no BIOS do melonDS) da memória principal para a memória principal: +10 por acesso (1.474)");
    }
    {
      static const uint8_t lz[] = {0x10, 0x13, 0, 0, 0x40, 7, 0xF0, 0};   /* um literal e uma cópia de 18 bytes */
      for (size_t i = 0; i < sizeof lz; i++) bus9_wr8(&G, SRC + i, lz[i]);
      rg[0] = SRC; rg[1] = DST;
      int64_t t = tcost(A9, CODE, 0xEF110000, rg, 2);
      CHECK(t >= 1492 - 10 && t <= 1492 + 10, "BIOS ARM9, LZ77: 193 + 80 por literal + 95 por cópia + 56 por byte copiado + 26 por byte de flags (o ajuste linear erra até 8 ciclos: 1.492 no melonDS)");
    }
    CHECK(tcost(A9, CODE, 0xEF0A0000, rg, 0) == 216 && tcost(A9, CODE, 0xEF0F0000, rg, 0) == 240, "BIOS ARM9, uma chamada sem corpo: 200 ciclos (224 a IsDebugger) mais a volta na WRAM");
    /* ARM7: ciclos do ARM7 vezes 2; código na WRAM do ARM7, dados na memória principal */
    CHECK(tcost(A7, 0x03800100, 0xEF0A0000, rg, 0) == 86 && tcost(A7, 0x03800100, 0xEF080000, rg, 0) == 108, "BIOS ARM7, uma chamada sem corpo: 43 ciclos do ARM7 (54 a SoundBias)");
    rg[0] = 100;
    CHECK(tcost(A7, 0x03800100, 0xEF030000, rg, 1) == 688, "BIOS ARM7, WaitByLoop(100): 44 + 3 por volta (344 ciclos do ARM7)");
    rg[0] = MAIN2; rg[1] = 0x02003000; rg[2] = 8 | (1u << 26);
    CHECK(tcost(A7, 0x03800100, 0xEF0B0000, rg, 3) == 442, "BIOS ARM7, CpuSet de 8 palavras da memória principal para a memória principal: 53 + 8 por palavra, mais 6 por leitura e 7 por escrita (221 ciclos do ARM7)");
    rg[0] = 144;
    CHECK(tcost(A7, 0x03800100, 0xEF0D0000, rg, 1) == 350, "BIOS ARM7, Sqrt: 175 ciclos do ARM7");
    rg[0] = 100;
    CHECK(tcost(A7, 0x03800100, 0xEF1B0000, rg, 1) == 104, "BIOS ARM7, GetPitchTable: 52 ciclos do ARM7");
  }
  printf("== temporização do barramento (DMA, SPI e cartucho)\n");
  timing_reset();
  {
    /* DMA imediato de 16 palavras da WRAM para a WRAM: o custo da instrução que o liga vira a duração do DMA (3 ticks por palavra) */
    uint32_t regs[6] = {0, 0, 0, 0, 0x040000B8, 0x84000010};
    bus9_wr32(&G, 0x040000B0, WRAM); bus9_wr32(&G, 0x040000B4, WRAM2);
    CHECK(tcost(A9, MAIN, 0xE5845000, regs, 6) == 96, "DMA do ARM9, WRAM para WRAM, 16 palavras: 48 ticks (96 ciclos), no lugar do custo da instrução");
    bus9_wr32(&G, 0x040000B0, MAIN2); bus9_wr32(&G, 0x040000B4, 0x02003000);
    regs[5] = 0x84000010;
    CHECK(tcost(A9, MAIN, 0xE5845000, regs, 6) == 576, "DMA do ARM9, memória principal para memória principal, 16 palavras de 32 bits: 288 ticks (18 por palavra: os acessos alternam e são não sequenciais)");
    bus9_wr32(&G, 0x040000B0, MAIN2); bus9_wr32(&G, 0x040000B4, WRAM2);
    regs[5] = 0x84000010;
    CHECK(tcost(A9, MAIN, 0xE5845000, regs, 6) == 80, "DMA do ARM9, memória principal para WRAM, 16 palavras: 40 ticks");
    bus9_wr32(&G, 0x040000B0, WRAM); bus9_wr32(&G, 0x040000B4, WRAM2);
    regs[5] = 0x80000010;
    CHECK(tcost(A9, MAIN, 0xE5845000, regs, 6) == 96, "DMA do ARM9, WRAM para WRAM, 16 meias palavras: 48 ticks (3 por unidade: 1 + 1 e mais 1 por serem a mesma memória)");
    bus9_wr32(&G, 0x040000B0, MAIN2); bus9_wr32(&G, 0x040000B4, 0x02003000);
    regs[5] = 0x80000010;
    CHECK(tcost(A9, MAIN, 0xE5845000, regs, 6) == 512, "DMA do ARM9, memória principal para memória principal, 16 meias palavras: 256 ticks (16 por unidade)");
    bus9_wr32(&G, 0x040000B0, WRAM); bus9_wr32(&G, 0x040000B4, MAIN2);
    regs[5] = 0x80400010;   /* destino fixo: cada escrita na memória principal é não sequencial */
    CHECK(tcost(A9, MAIN, 0xE5845000, regs, 6) == 256, "DMA do ARM9, WRAM para memória principal com destino fixo, 16 meias palavras: 128 ticks (8 por unidade)");
  }
  {
    G.c7.time = 1000; G.now = 0;
    bus7_wr16(&G, 0x040001C0, 0x8100 | 1);   /* firmware, 2 MHz */
    bus7_wr16(&G, 0x040001C2, 0x05);
    CHECK((G.spicnt & 0x80) && G.ev[EV_SPI] == 1000 + 256, "SPI: um byte leva 64 ticks por 1 << taxa (2 MHz: 128 ticks = 256 ciclos) e o bit de ocupado fica ligado");
    spi_done(&G);
    CHECK(!(G.spicnt & 0x80), "SPI: ao fim da transferência o bit de ocupado cai");
    G.c7.time = 5000;
    bus7_wr16(&G, 0x040001C0, 0x8100 | 3);   /* 512 kHz */
    bus7_wr16(&G, 0x040001C2, 0x05);
    CHECK(G.ev[EV_SPI] == 5000 + 1024, "SPI a 512 kHz: 512 ticks (1.024 ciclos) por byte");
  }
  {
    timing_reset();
    G.c9.time = 700; G.now = 0; G.exmem = 0x6000;
    bus9_wr16(&G, 0x040001A0, 0xA000 | 2);   /* memória de backup ligada, 1 MHz */
    bus9_wr16(&G, 0x040001A2, 0x05);
    CHECK((G.aux_spicnt & 0x80) && G.ev[EV_AUXSPI] == 700 + 512, "SPI da memória de backup: um byte a 1 MHz leva 256 ticks (512 ciclos) e o bit de ocupado liga");
    auxspi_done(&G);
    CHECK(!(G.aux_spicnt & 0x80), "SPI da memória de backup: o bit de ocupado cai no fim");
  }
  {
    timing_reset();
    G.now = 0; G.c9.time = 500;
    G.exmem = 0x6000;
    bus9_wr16(&G, 0x040001A0, 0x8000);
    for (int i = 0; i < 8; i++) bus9_wr8(&G, 0x040001A8 + i, i == 0 ? 0xB7 : 0);
    bus9_wr32(&G, 0x040001A4, 0xA1586000);
    CHECK(G.ev[EV_CART] == 500 + 2 * 5 * (8 + 0 + 0x18 + 4), "cartucho: a primeira palavra sai depois do comando e dos intervalos (5 ticks por ciclo do cartucho, 8 com o bit 27)");
    CHECK(G.card_busy && G.card_total == 0x200, "cartucho: o ROMCTRL com o bloco de 0x200 bytes começa a transferência");
    cart_event_at(&G, 10000);
    CHECK(G.ev[EV_CART] == 10000 + 42, "cartucho: uma palavra a cada 21 ticks (42 ciclos) com o relógio de 6,7 MHz");
    for (int i = 0; i < 126; i++) { cart_data_read(&G); cart_event_at(&G, G.ev[EV_CART]); }
    cart_data_read(&G);
    int64_t before = G.ev[EV_CART];
    cart_event_at(&G, before);
    CHECK(G.card_prod == 0x200, "cartucho: o bloco de 0x200 bytes sai em 128 palavras");
    cart_data_read(&G); cart_data_read(&G);
    CHECK(G.card_busy == false || G.card_prod >= 0x200, "cartucho: com 0x200 bytes pedidos a transferência acaba depois da última palavra");
    timing_reset();
    G.now = 0; G.c9.time = 0; G.exmem = 0x6000;
    bus9_wr16(&G, 0x040001A0, 0x8000);
    bus9_wr32(&G, 0x040001A4, 0xA2000000 | (1u << 27) | 0x10000 * 3);   /* 0x400 bytes, relógio de 4,2 MHz, gap2 = 3 */
    cart_event_at(&G, 1000);
    CHECK(G.ev[EV_CART] == 1000 + 65, "cartucho: com o bit 27 a palavra leva 65 ciclos (32,5 ticks)");
    {
      int64_t w = 0;
      for (int i = 0; i < 127; i++) { cart_data_read(&G); w = G.ev[EV_CART]; cart_event_at(&G, w); }
      CHECK(G.card_prod == 0x200 && G.ev[EV_CART] == w + 65 + 2 * 8 * 3, "cartucho: depois do bloco de 0x200 bytes a próxima palavra espera também o gap2 (3 ciclos de 8 ticks)");
    }
  }
}


/* O ar do Wi-Fi sobre o link (wifi_ar.c): o que sai do chip vai ao par com os campos certos, o que chega é conferido (canal, taxa, tipo, preâmbulo, duração, comprimento) e o que não faz sentido é
 * ignorado sem derrubar a conexão; o MAC repetido derruba; o limite de tempo (lockstep). Um par de sockets Unix de verdade; o outro lado é um DsLink cru. */
static void ar_send(DsLink *p, int canal, int taxa, int tipo, int pre, uint32_t dur, uint32_t c, const uint8_t *d, uint32_t n) {
  dslink_send_payload(p, DSLINK_WIFI_TX, 5000, (uint32_t)canal | (uint32_t)taxa << 8 | (uint32_t)tipo << 16 | (uint32_t)pre << 24, dur, c, d, n);
}

/* ---------------- slot 2: cartucho de GBA (Pal Park) ---------------- */
static void flash_cmd(uint8_t cmd) { W9B(0x0A005555, 0xAA); W9B(0x0A002AAA, 0x55); W9B(0x0A005555, cmd); } /* os três passos da Flash, pelo ARM9 */
static uint32_t rom32(const uint8_t *r, size_t o) { return (uint32_t)(r[o] | r[o + 1] << 8 | r[o + 2] << 16 | (uint32_t)r[o + 3] << 24); }
static bool arquivo_igual(const char *p, const uint8_t *d, size_t n) {
  FILE *f = fopen(p, "rb");
  if (!f) return false;
  static uint8_t buf[S2_FLASH_SIZE + 16];
  size_t got = fread(buf, 1, sizeof buf, f);
  fclose(f);
  return got == n && !memcmp(buf, d, n);
}

/* ---- o cliente do Download Play (dlplay.c) contra um distribuidor de mentira: os formatos são os do GBATEK e os que o Black e o White 2 mandaram de verdade (docs/plano-conexao-ds-2026-11-17.md, F6.1) ---- */
enum { DLT_MAX = 64 };
typedef struct { WifiAirFrame f[DLT_MAX]; int n; } DlSink;
static void dlt_sink(void *ctx, const WifiAirFrame *f) { DlSink *s = ctx; if (s->n < DLT_MAX) s->f[s->n++] = *f; }
static const uint8_t DLT_HOST[6] = {0x00, 0x09, 0xBF, 0x00, 0x00, 0x01}, DLT_ME[6] = {0x00, 0x09, 0xBF, 0x00, 0x00, 0x02}, DLT_CMD[6] = {0x03, 0x09, 0xBF, 0x00, 0x00, 0x00}, DLT_REPLY[6] = {0x03, 0x09, 0xBF, 0x00, 0x00, 0x10};
static int64_t dlt_us(uint64_t us) { return (int64_t)((us * (uint64_t)ARM9_HZ + 999999u) / 1000000u); }
enum { DLT_GGID = 0x1380, DLT_TGID = 0x0039, DLT_PSIZE = 250 };

/* o FCS por conta própria (a tabela de bits, escrita aqui de novo para o teste não depender do código que confere) */
static uint32_t dlt_crc(const uint8_t *p, unsigned n) {
  uint32_t c = 0xFFFFFFFFu;
  for (unsigned i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1; }
  return ~c;
}

/* um quadro IEEE: cabeçalho de 24 bytes, o corpo e o FCS; t0 = o começo do preâmbulo (curto, 96 µs) a 2 Mbit/s */
static void dlt_frame(WifiAirFrame *f, int64_t t0, unsigned fc, const uint8_t *a1, const uint8_t *a2, const uint8_t *a3, const uint8_t *body, unsigned blen) {
  memset(f, 0, sizeof *f);
  f->data[0] = (uint8_t)fc; f->data[1] = (uint8_t)(fc >> 8);
  memcpy(f->data + 4, a1, 6); memcpy(f->data + 10, a2, 6); memcpy(f->data + 16, a3, 6);
  memcpy(f->data + 24, body, blen);
  uint32_t c = dlt_crc(f->data, 24 + blen);
  for (int i = 0; i < 4; i++) f->data[24 + blen + i] = (uint8_t)(c >> (8 * i));
  f->len = (uint16_t)(24 + blen + 4); f->t0 = t0; f->channel = 7; f->rate = 2; f->preamble_us = 96; f->dur_us = 96 + (uint32_t)f->len * 4;
}
static int64_t dlt_end(const WifiAirFrame *f) { return f->t0 + dlt_us(f->dur_us); }

/* o beacon de multiboot do Poké Transfer: trecho `snip` (0 a 9, o 9 é a lista de jogadores), ou o "vazio" (sem informação do usuário) */
static void dlt_beacon(WifiAirFrame *f, int64_t t0, int snip, int bad_sum, const uint8_t *ad) {
  uint8_t b[12 + 4 + 3 + 2 + 7 + 2 + 136], *p = b;
  memset(b, 0, sizeof b);
  p += 8; *p++ = 211; *p++ = 0; *p++ = 0x21; *p++ = 0;                 /* carimbo de tempo, intervalo (211 TU), capacidade */
  *p++ = 1; *p++ = 2; *p++ = 0x82; *p++ = 0x84;                         /* taxas */
  *p++ = 3; *p++ = 1; *p++ = 7;                                         /* canal 7 */
  *p++ = 5; *p++ = 5; *p++ = 0; *p++ = 2; *p++ = 0; *p++ = 0; *p++ = 0;   /* TIM: período 2 */
  *p++ = 0xDD; *p++ = snip < 0 ? 0x18 : 0x88;
  uint8_t *v = p;
  v[0] = 0x00; v[1] = 0x09; v[2] = 0xBF; v[3] = 0x00; v[4] = 0x0A;
  v[8] = 1; v[10] = 1;                                                  /* "Fixed ID": 0x00010001 (número mágico 1, versão 1) */
  v[12] = (uint8_t)DLT_GGID; v[13] = (uint8_t)(DLT_GGID >> 8);
  v[16] = (uint8_t)DLT_TGID; v[17] = (uint8_t)(DLT_TGID >> 8);
  v[18] = snip < 0 ? 0 : 0x70; v[19] = snip < 0 ? 0 : 0x03;             /* o tipo 3: aceita entrada e multiboot */
  v[20] = (uint8_t)(DLT_PSIZE + 6); v[21] = (uint8_t)((DLT_PSIZE + 6) >> 8);   /* o tamanho do CMD (0x100 = 256) */
  v[22] = 8;
  if (snip >= 0) {
    v[24] = (uint8_t)DLT_GGID; v[25] = (uint8_t)(DLT_GGID >> 8);
    v[0x1C] = snip == 9 ? 2 : 0; v[0x1F] = (uint8_t)snip;
    v[0x22] = (uint8_t)snip; v[0x23] = 9; v[0x24] = snip < 8 ? 0x62 : snip == 8 ? 0x48 : 0x0F;
    if (ad) memcpy(v + 0x26, ad, snip < 8 ? 0x62 : snip == 8 ? 0x48 : 0);
    uint32_t s = 0;
    for (unsigned i = 0x22; i < 0x88; i += 2) s += (uint32_t)(v[i] | v[i + 1] << 8);
    uint16_t chk = (uint16_t)~(s + (s >> 16));
    if (bad_sum) chk ^= 0x0101;
    v[0x20] = (uint8_t)chk; v[0x21] = (uint8_t)(chk >> 8);
  }
  p += snip < 0 ? 0x18 : 0x88;
  dlt_frame(f, t0, 0x0080, (const uint8_t[6]){0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, DLT_HOST, DLT_HOST, b, (unsigned)(p - b));
}

/* o CMD do pai (FromDS): Tc, máscara dos filhos, tamanho em meias-palavras, flags 0x11 e o comando; `payload` entra depois do comando */
static void dlt_cmd(WifiAirFrame *f, int64_t t0, unsigned tc, unsigned mask, unsigned cmd, const uint8_t *payload, unsigned plen, unsigned size) {
  uint8_t b[600] = {0};
  b[0] = (uint8_t)tc; b[1] = (uint8_t)(tc >> 8); b[2] = (uint8_t)mask; b[3] = (uint8_t)(mask >> 8);
  b[4] = (uint8_t)size; b[5] = 0x11; b[6] = (uint8_t)cmd;
  if (plen) memcpy(b + 7, payload, plen);
  dlt_frame(f, t0, 0x0228, DLT_CMD, DLT_HOST, DLT_HOST, b, 7 + plen + 2);
}

static unsigned dlt_pkt(WifiAirFrame *f, int64_t t0, unsigned pkt, const uint8_t *data, unsigned n) {
  uint8_t pl[2 + 2 + DLT_PSIZE + 1] = {0};
  pl[2] = (uint8_t)pkt; pl[3] = (uint8_t)(pkt >> 8);
  memcpy(pl + 4, data, n);
  dlt_cmd(f, t0, 262, 0x0002, 4, pl, sizeof pl, (DLT_PSIZE + 6) / 2);
  return pkt;
}

/* uma resposta do cliente: confere o cabeçalho (FC 0118, para o pai, de nós, com o endereço de resposta) e devolve o tipo */
static int dlt_reply_type(const WifiAirFrame *f) {
  const uint8_t *b = f->data;
  if (f->len != 38 || b[0] != 0x18 || b[1] != 0x01 || memcmp(b + 4, DLT_HOST, 6) || memcmp(b + 10, DLT_ME, 6) || memcmp(b + 16, DLT_REPLY, 6)) return -1;
  uint32_t c = dlt_crc(b, 34);
  if (memcmp(b + 34, &c, 4) && !(b[34] == (uint8_t)c && b[35] == (uint8_t)(c >> 8) && b[36] == (uint8_t)(c >> 16) && b[37] == (uint8_t)(c >> 24))) return -2;
  return b[26];
}

static void dlplay_tests(void) {
  puts("== Download Play: o cliente (dlplay.c) contra um distribuidor de mentira");
  CHECK(dlplay_crc32((const uint8_t *)"123456789", 9) == 0xCBF43926u, "dlplay: o CRC-32 do FCS (o vetor padrão 123456789 dá CBF43926)");
  static DlSink sk; static DlPlay d; static WifiAirFrame f;
  static uint8_t ad[10][0x62], hdr[300], a9[600], a7[250];
  for (int s = 0; s < 10; s++) for (int i = 0; i < 0x62; i++) ad[s][i] = (uint8_t)(s * 16 + i);
  for (int i = 0; i < 300; i++) hdr[i] = (uint8_t)(i * 3 + 1);
  for (int i = 0; i < 600; i++) a9[i] = (uint8_t)(i * 5 + 2);
  for (int i = 0; i < 250; i++) a7[i] = (uint8_t)(i * 7 + 3);
  uint8_t name[20] = {'P', 0, 'l', 0, 'a', 0, 'y', 0, 'e', 0, 'r', 0};
  memset(&sk, 0, sizeof sk);
  dlplay_init(&d, DLT_ME, name, 6, 3, dlt_sink, &sk);
  int64_t t = 1000000;
  /* beacons: o vazio e o de soma errada não contam; só o beacon com os 10 trechos certos liga a autenticação */
  dlt_beacon(&f, t, -1, 0, NULL); dlplay_rx(&d, &f); t += dlt_us(216000);
  CHECK(d.state == DL_SCAN && !d.have_host, "dlplay: o beacon vazio (sem informação do usuário) é ignorado");
  dlt_beacon(&f, t, 0, 1, ad[0]); dlplay_rx(&d, &f); t += dlt_us(216000);
  CHECK(d.state == DL_SCAN && !(d.snippets & 1), "dlplay: um trecho com a soma de verificação errada não conta");
  for (int s = 0; s < 10; s++) { dlt_beacon(&f, t, s, 0, ad[s]); dlplay_rx(&d, &f); if (s < 9) CHECK(d.state == DL_SCAN && sk.n == 0, "dlplay: antes da lista completa nada sai"); t += dlt_us(216000); }
  CHECK(d.state == DL_AUTH && d.snippets == 0x3FF && d.host.ggid == DLT_GGID && d.host.tgid == DLT_TGID && d.host.channel == 7 && d.host.cmd_size == DLT_PSIZE + 6 && d.host.listen == 2, "dlplay: dez trechos certos: o distribuidor é reconhecido (ggid, tgid, canal, tamanho do CMD, período do TIM)");
  CHECK(!memcmp(d.ad, ad[0], 0x62) && !memcmp(d.ad + 8 * 0x62, ad[8], 0x48), "dlplay: a propaganda é remontada (trechos de 0x62 bytes e o 8 de 0x48)");
  CHECK(sk.n == 1 && sk.f[0].len == 34 && sk.f[0].data[0] == 0xB0 && sk.f[0].data[1] == 0 && !memcmp(sk.f[0].data + 4, DLT_HOST, 6) && !memcmp(sk.f[0].data + 10, DLT_ME, 6) && !memcmp(sk.f[0].data + 16, DLT_HOST, 6), "dlplay: o pedido de autenticação sai para o distribuidor, do nosso endereço");
  static const uint8_t auth_body[6] = {0, 0, 1, 0, 0, 0};
  CHECK(!memcmp(sk.f[0].data + 24, auth_body, 6) && sk.f[0].channel == 7 && sk.f[0].rate == 2 && sk.f[0].preamble_us == 96 && sk.f[0].dur_us == 96 + 34u * 4, "dlplay: sistema aberto, passo 1, canal 7, 2 Mbit/s, o preâmbulo do distribuidor e a duração certa");
  { uint32_t c = dlt_crc(sk.f[0].data, 30); CHECK(!memcmp(sk.f[0].data + 30, &c, 4) || (sk.f[0].data[30] == (uint8_t)c && sk.f[0].data[31] == (uint8_t)(c >> 8) && sk.f[0].data[32] == (uint8_t)(c >> 16) && sk.f[0].data[33] == (uint8_t)(c >> 24)), "dlplay: o FCS do quadro de autenticação confere"); }
  CHECK(sk.f[0].t0 == dlt_end(&f) + dlt_us(300), "dlplay: a autenticação sai 300 µs depois do fim do último beacon");
  /* a resposta: estado 0 -> associação (pedida no beacon seguinte) */
  { static const uint8_t b[6] = {0, 0, 2, 0, 0, 0}; dlt_frame(&f, t, 0x00B0, DLT_ME, DLT_HOST, DLT_HOST, b, 6); dlplay_rx(&d, &f); }
  CHECK(d.state == DL_ASSOC && sk.n == 1, "dlplay: a resposta da autenticação leva ao estado de associação (o pedido espera o próximo beacon)");
  { static const uint8_t b[6] = {0, 0, 2, 0, 0, 0}; uint8_t outro[6] = {0, 9, 0xBF, 0, 0, 7}; dlt_frame(&f, t, 0x00B0, DLT_ME, outro, outro, b, 6); dlplay_rx(&d, &f); }
  CHECK(d.state == DL_ASSOC, "dlplay: resposta de outro emissor é ignorada");
  dlt_beacon(&f, t, 3, 0, ad[3]); dlplay_rx(&d, &f); t += dlt_us(216000);
  CHECK(sk.n == 2 && sk.f[1].data[0] == 0x00 && sk.f[1].data[1] == 0 && sk.f[1].len == 24 + 4 + 34 + 4 + 4, "dlplay: o pedido de associação sai no beacon seguinte (FC 0000, 70 bytes)");
  CHECK(sk.f[0].data[22] == 0x00 && sk.f[0].data[23] == 0 && sk.f[1].data[22] == 0x10 && sk.f[1].data[23] == 0, "dlplay: o número de sequência (12 bits, nos bits altos do campo) anda de 1 em 1: 0, depois 1");
  { const uint8_t *b = sk.f[1].data + 24;
    CHECK(b[0] == 0x21 && b[1] == 0 && b[2] == 2 && b[4] == 0 && b[5] == 32 && b[6] == (uint8_t)DLT_GGID && b[7] == (uint8_t)(DLT_GGID >> 8) && b[8] == 0 && b[10] == (uint8_t)DLT_TGID && b[11] == 0 && b[12] == 0 && b[37] == 0, "dlplay: o SSID da associação é o ggid, o código de fluxo e zeros até 32 bytes");
    CHECK(b[38] == 1 && b[39] == 2 && b[40] == 0x82 && b[41] == 0x84, "dlplay: ...e as taxas de 1 e 2 Mbit/s"); }
  { const uint8_t b[10] = {0x21, 0, 0, 0, 0x00, 0xC0, 1, 2, 0x82, 0x84}; dlt_frame(&f, t, 0x0010, DLT_ME, DLT_HOST, DLT_HOST, b, 10); dlplay_rx(&d, &f); }
  CHECK(d.state == DL_ASSOC, "dlplay: uma associação com AID 0 não vale");
  { const uint8_t b[10] = {0x21, 0, 0, 0, 0x01, 0xC0, 1, 2, 0x82, 0x84}; dlt_frame(&f, t, 0x0010, DLT_ME, DLT_HOST, DLT_HOST, b, 10); dlplay_rx(&d, &f); }
  CHECK(d.state == DL_RUN && d.aid == 1, "dlplay: a resposta da associação dá o AID (1) e o estado de recebimento");
  /* NameRequest: o nome em cinco trechos */
  int n0 = sk.n;
  for (int s = 0; s < 5; s++) {
    dlt_cmd(&f, t, 262, 0x0002, 1, NULL, 0, 3); dlplay_rx(&d, &f);
    const WifiAirFrame *r = &sk.f[sk.n - 1];
    CHECK(sk.n == n0 + s + 1 && dlt_reply_type(r) == 7 && r->data[27] == s, "dlplay: NameRequest: resposta de nome, trecho em ordem");
    if (s == 0) CHECK(r->data[28] == (uint8_t)DLT_GGID && r->data[29] == (uint8_t)(DLT_GGID >> 8) && r->data[32] == 3 && r->data[33] == 6, "dlplay: trecho 0: o ID do jogo, a cor favorita (3) e o tamanho do nome (6)");
    if (s == 1) CHECK(r->data[28] == 'P' && r->data[30] == 'l' && r->data[32] == 'a', "dlplay: trecho 1: as letras 0 a 2 do nome");
    if (s == 2) CHECK(r->data[28] == 'y' && r->data[30] == 'e' && r->data[32] == 'r', "dlplay: trecho 2: as letras 3 a 5");
    if (s == 4) CHECK(r->data[28] == 0 && r->data[30] == 1 && r->data[31] == 0, "dlplay: trecho 4: a letra 9 e o marcador 0001");
    CHECK(r->t0 == dlt_end(&f) + dlt_us(16), "dlplay: a resposta sai 16 µs depois do fim do CMD (a conta do chip de um filho de AID 1)");
    t += dlt_us(2400);
  }
  dlt_cmd(&f, t, 262, 0x0002, 1, NULL, 0, 3); dlplay_rx(&d, &f);
  CHECK(dlt_reply_type(&sk.f[sk.n - 1]) == 7 && sk.f[sk.n - 1].data[27] == 0, "dlplay: depois do trecho 4 o nome recomeça no 0");
  n0 = sk.n;
  dlt_cmd(&f, t, 262, 0x0004, 1, NULL, 0, 3); dlplay_rx(&d, &f);
  CHECK(sk.n == n0, "dlplay: um CMD para o AID 2 (a máscara não tem o nosso bit) não recebe resposta");
  dlt_cmd(&f, t, 300, 0x0006, 1, NULL, 0, 3); dlplay_rx(&d, &f);
  CHECK(sk.n == n0 + 1 && sk.f[n0].t0 == dlt_end(&f) + dlt_us(16), "dlplay: com os AIDs 1 e 2 na máscara, o AID 1 responde primeiro (16 µs)");
  dlt_cmd(&f, t, 300, 0x0006, 0, NULL, 0, 3);
  { DlPlay d2 = d; d2.aid = 2; sk.n = 0; dlplay_rx(&d2, &f);
    CHECK(sk.n == 1 && sk.f[0].t0 == dlt_end(&f) + dlt_us(16 + 310), "dlplay: o AID 2 espera a vez do AID 1: 16 + (10 + Tc) µs"); }
  sk.n = 0;
  dlt_cmd(&f, t, 262, 0x0002, 0, NULL, 0, 3); dlplay_rx(&d, &f);
  CHECK(sk.n == 1 && dlt_reply_type(&sk.f[0]) == 0, "dlplay: o comando vazio (NameDone) recebe a resposta vazia");
  /* RSA: o mapa de destinos */
  uint8_t rsa[0xE4] = {0};
  #define W32(o, v) do { uint32_t x_ = (v); rsa[o] = (uint8_t)x_; rsa[(o) + 1] = (uint8_t)(x_ >> 8); rsa[(o) + 2] = (uint8_t)(x_ >> 16); rsa[(o) + 3] = (uint8_t)(x_ >> 24); } while (0)
  W32(0x00, 0x02004000); W32(0x04, 0x02380000); W32(0x0C, 0x027FFE00); W32(0x10, 0x027FFE00); W32(0x14, 300);
  W32(0x1C, 0x02004000); W32(0x20, 0x02004000); W32(0x24, 600); W32(0x2C, 0x02300000); W32(0x30, 0x02380000); W32(0x34, 250);
  /* RSA ruim: tamanho de ARM9 zero (nada alocado) */
  { uint8_t ruim[0xE4]; memcpy(ruim, rsa, sizeof ruim); ruim[0x24] = ruim[0x25] = 0; sk.n = 0;
    dlt_cmd(&f, t, 262, 0x0002, 3, ruim, sizeof ruim, 0x74); dlplay_rx(&d, &f);
    CHECK(!d.have_rsa && sk.n == 1 && dlt_reply_type(&sk.f[0]) == 0, "dlplay: um quadro RSA com tamanho zero é recusado (resposta vazia, nada alocado)");
    memcpy(ruim, rsa, sizeof ruim); ruim[0x27] = 0x20; sk.n = 0;           /* ARM9 de 512 MiB */
    dlt_cmd(&f, t, 262, 0x0002, 3, ruim, sizeof ruim, 0x74); dlplay_rx(&d, &f);
    CHECK(!d.have_rsa && dlt_reply_type(&sk.f[0]) == 0, "dlplay: um ARM9 maior que a memória principal é recusado"); }
  sk.n = 0;
  dlt_cmd(&f, t, 262, 0x0002, 3, rsa, sizeof rsa, 0x74); dlplay_rx(&d, &f);
  CHECK(d.have_rsa && d.rsa.a9_dest == 0x02004000 && d.rsa.a7_dest == 0x02380000 && d.rsa.hdr_dest == 0x027FFE00 && d.rsa.entry9 == 0x02004000 && d.rsa.entry7 == 0x02380000, "dlplay: o quadro RSA dá os destinos e as entradas");
  CHECK(d.psize == DLT_PSIZE && d.n_hdr == 2 && d.n9 == 3 && d.n7 == 1 && d.n_packets == 6 && dlt_reply_type(&sk.f[0]) == 8, "dlplay: pacotes de (CMD - 6) bytes: 2 de cabeçalho, 3 de ARM9 e 1 de ARM7; a resposta é a do RSA");
  /* um segundo quadro RSA com outros tamanhos (achado pelo fuzz sob o ASan: o quadro novo reescrevia o mapa, e o último pacote do ARM9 passava do buffer alocado com os tamanhos do primeiro) */
  { uint8_t outro[0xE4]; memcpy(outro, rsa, sizeof outro); outro[0x24] = 0; outro[0x25] = 0; outro[0x26] = 0x20; outro[0x27] = 0;   /* ARM9 de 2 MiB */
    outro[0x14] = 0xFF; outro[0x15] = 0x01; sk.n = 0;                                                                                  /* cabeçalho de 511 bytes */
    dlt_cmd(&f, t, 262, 0x0002, 3, outro, sizeof outro, 0x74); dlplay_rx(&d, &f);
    CHECK(d.rsa.a9_size == 600 && d.rsa.hdr_size == 300 && d.n_packets == 6 && dlt_reply_type(&sk.f[0]) == 8, "dlplay: um segundo quadro RSA com outros tamanhos não reescreve o mapa (os buffers já foram alocados com os do primeiro)"); }
  /* pacotes fora de ordem, repetidos e um fora de faixa */
  uint8_t chunk[DLT_PSIZE];
  #define PKT(k, src, off, nb) do { memset(chunk, 0, sizeof chunk); memcpy(chunk, (src) + (off), (nb)); dlt_pkt(&f, t, (k), chunk, DLT_PSIZE); sk.n = 0; dlplay_rx(&d, &f); } while (0)
  PKT(1, hdr, 250, 50);
  CHECK(dlt_reply_type(&sk.f[0]) == 9 && sk.f[0].data[27] == 0 && sk.f[0].data[29] == 1, "dlplay: o pacote 1 antes do 0: o próximo pedido continua sendo o 0, com 1 pacote recebido");
  PKT(0, hdr, 0, 250);
  CHECK(dlt_reply_type(&sk.f[0]) == 9 && sk.f[0].data[27] == 2 && sk.f[0].data[29] == 2, "dlplay: com o 0 e o 1, o próximo é o 2 (2 recebidos)");
  PKT(0, hdr, 0, 250);
  CHECK(d.dup_packets == 1 && sk.f[0].data[29] == 2, "dlplay: o pacote repetido não conta");
  { memset(chunk, 0xEE, sizeof chunk); dlt_pkt(&f, t, 99, chunk, DLT_PSIZE); sk.n = 0; dlplay_rx(&d, &f); CHECK(d.n_got == 2 && dlt_reply_type(&sk.f[0]) == 9, "dlplay: um pacote fora da faixa é ignorado");
    dlt_pkt(&f, t, 6, chunk, DLT_PSIZE); sk.n = 0; dlplay_rx(&d, &f); CHECK(d.n_got == 2, "dlplay: o pacote de número igual ao total (um além do último) também é ignorado"); }
  PKT(5, a7, 0, 250);
  PKT(2, a9, 0, 250); PKT(3, a9, 250, 250);
  CHECK(d.n_got == 5 && dlt_reply_type(&sk.f[0]) == 9 && sk.f[0].data[27] == 4, "dlplay: faltando só o 4, é ele o pedido");
  PKT(4, a9, 500, 100);
  CHECK(d.n_got == 6 && dlt_reply_type(&sk.f[0]) == 10, "dlplay: o último pacote que falta recebe \"recebi tudo\" (GotAll)");
  sk.n = 0; dlt_cmd(&f, t, 262, 0x0002, 0, NULL, 0, 3); dlplay_rx(&d, &f);
  CHECK(dlt_reply_type(&sk.f[0]) == 10, "dlplay: com tudo recebido, o comando vazio também recebe GotAll (o estado persiste)");
  CHECK(d.state == DL_RUN, "dlplay: ainda não terminou: falta o Final");
  sk.n = 0; dlt_cmd(&f, t, 262, 0x0002, 5, NULL, 0, 3); dlplay_rx(&d, &f);
  CHECK(sk.n == 2 && dlt_reply_type(&sk.f[0]) == 11 && d.state == DL_DONE && dlplay_done(&d), "dlplay: o Final recebe a resposta final e termina");
  CHECK(sk.f[1].len == 24 + 2 + 4 && sk.f[1].data[0] == 0xC0 && sk.f[1].data[1] == 0 && sk.f[1].data[24] == 3 && !memcmp(sk.f[1].data + 4, DLT_HOST, 6) && sk.f[1].t0 > sk.f[0].t0, "dlplay: depois da resposta final sai a desautenticação com a razão 3");
  CHECK(!memcmp(dlplay_header(&d), hdr, 300) && !memcmp(dlplay_arm9(&d), a9, 600) && !memcmp(dlplay_arm7(&d), a7, 250), "dlplay: o cabeçalho, o ARM9 e o ARM7 recebidos são byte a byte os enviados");
  sk.n = 0; dlt_cmd(&f, t, 262, 0x0002, 1, NULL, 0, 3); dlplay_rx(&d, &f);
  CHECK(sk.n == 0, "dlplay: depois de pronto o cliente não responde mais");
  dlplay_free(&d);
  /* pela rede local (adianta) o pedido leva vários ciclos: cada resposta pede um pacote diferente, em volta, sem pedir o que já tem */
  memset(&sk, 0, sizeof sk);
  dlplay_init(&d, DLT_ME, name, 6, 3, dlt_sink, &sk);
  d.state = DL_RUN; d.aid = 1; d.host.cmd_size = DLT_PSIZE + 6; memcpy(d.host.bssid, DLT_HOST, 6); d.host.channel = 7; d.have_host = true; d.adianta = true;
  dlt_cmd(&f, t, 262, 0x0002, 3, rsa, sizeof rsa, 0x74); dlplay_rx(&d, &f);
  { static const uint8_t pede[7] = {1, 2, 3, 4, 5, 1, 3}; int certos = 0;
    for (int k = 0; k < 6; k++) { PKT(0, hdr, 0, 250); certos += dlt_reply_type(&sk.f[0]) == 9 && sk.f[0].data[27] == pede[k]; }
    PKT(2, a9, 0, 250); certos += dlt_reply_type(&sk.f[0]) == 9 && sk.f[0].data[27] == pede[6];
    CHECK(certos == 7, "dlplay: pela rede local pede 1 a 5 sem esperar, recomeça no primeiro que falta e pula o que já tem"); }
  PKT(1, hdr, 250, 50); PKT(3, a9, 250, 250); PKT(4, a9, 500, 100); PKT(5, a7, 0, 250);
  CHECK(d.n_got == 6 && dlt_reply_type(&sk.f[0]) == 10 && !memcmp(dlplay_arm9(&d), a9, 600), "dlplay: ...e o programa chega inteiro");
  dlplay_free(&d);
  /* um Final antes de tudo chegar não termina */
  memset(&sk, 0, sizeof sk);
  dlplay_init(&d, DLT_ME, name, 6, 3, dlt_sink, &sk);
  d.state = DL_RUN; d.aid = 1; d.host.cmd_size = DLT_PSIZE + 6; memcpy(d.host.bssid, DLT_HOST, 6); d.host.channel = 7; d.have_host = true;
  dlt_cmd(&f, t, 262, 0x0002, 5, NULL, 0, 3); dlplay_rx(&d, &f);
  CHECK(d.state == DL_RUN && !dlplay_done(&d) && dlt_reply_type(&sk.f[0]) == 11, "dlplay: o Final sem o programa inteiro não termina");
  dlplay_free(&d);
  /* a autenticação sem resposta: de novo a cada 6 beacons, e desiste na quinta */
  memset(&sk, 0, sizeof sk);
  dlplay_init(&d, DLT_ME, name, 6, 3, dlt_sink, &sk);
  for (int s = 0; s < 10; s++) { dlt_beacon(&f, t, s, 0, ad[s]); dlplay_rx(&d, &f); t += dlt_us(216000); }
  CHECK(d.state == DL_AUTH && sk.n == 1, "dlplay: (sem resposta) a primeira autenticação saiu");
  for (int i = 0; i < 24; i++) { dlt_beacon(&f, t, i % 10, 0, ad[i % 10]); dlplay_rx(&d, &f); t += dlt_us(216000); }
  CHECK(d.state == DL_AUTH && sk.n == 5 && d.tries == 5, "dlplay: sem resposta, o pedido se repete a cada 6 beacons (5 no total)");
  for (int i = 0; i < 6; i++) { dlt_beacon(&f, t, i, 0, ad[i]); dlplay_rx(&d, &f); t += dlt_us(216000); }
  CHECK(d.state == DL_FAIL && dlplay_failed(&d), "dlplay: sem resposta à quinta tentativa, desiste");
  dlplay_free(&d);
  /* o distribuidor desautentica antes do fim */
  memset(&sk, 0, sizeof sk);
  dlplay_init(&d, DLT_ME, name, 6, 3, dlt_sink, &sk);
  d.state = DL_RUN; d.aid = 1; memcpy(d.host.bssid, DLT_HOST, 6); d.host.channel = 7; d.have_host = true;
  { static const uint8_t b[2] = {3, 0}; dlt_frame(&f, t, 0x00C0, DLT_ME, DLT_HOST, DLT_HOST, b, 2); dlplay_rx(&d, &f); }
  CHECK(d.state == DL_FAIL, "dlplay: a desautenticação do distribuidor no meio do download é falha");
  dlplay_free(&d);
  /* dois distribuidores: fica com o primeiro */
  memset(&sk, 0, sizeof sk);
  dlplay_init(&d, DLT_ME, name, 6, 3, dlt_sink, &sk);
  dlt_beacon(&f, t, 0, 0, ad[0]); dlplay_rx(&d, &f);
  { WifiAirFrame g; dlt_beacon(&g, t, 1, 0, ad[1]); g.data[16 + 5] = 9; g.data[10 + 5] = 9; dlplay_rx(&d, &g); }
  CHECK(d.snippets == 1 && !memcmp(d.host.bssid, DLT_HOST, 6), "dlplay: um segundo distribuidor não se mistura com o primeiro");
  dlplay_free(&d);
}

/* o logotipo da Nintendo na BIOS do ARM9 (mem.c): o NitroSDK o copia de 0xFFFF0020 e o ARM7 confere o logotipo do cartucho de GBA contra essa cópia; sem ele o Pal Park nem aparece */
static void bios9_logo_tests(void) {
  puts("== BIOS do ARM9: o logotipo da Nintendo em 0xFFFF0020 (leitura de dados)");
  reset();
  for (int i = 0; i < 156; i++) G.rom_hdr[0xC0 + i] = (uint8_t)(i * 3 + 1);
  CHECK(bus9_rd8(&G, 0xFFFF0020) == G.rom_hdr[0xC0] && bus9_rd8(&G, 0xFFFF00BB) == G.rom_hdr[0xC0 + 155], "BIOS9: de 0xFFFF0020 a 0xFFFF00BB (156 bytes) a leitura devolve o logotipo do cabeçalho do jogo");
  CHECK(bus9_rd16(&G, 0xFFFF0030) == (uint32_t)(G.rom_hdr[0xC0 + 0x10] | G.rom_hdr[0xC0 + 0x11] << 8), "BIOS9: leitura de 16 bits no logotipo");
  CHECK(rd9(0xFFFF0040) == (uint32_t)(G.rom_hdr[0xC0 + 0x20] | G.rom_hdr[0xC0 + 0x21] << 8 | G.rom_hdr[0xC0 + 0x22] << 16 | (uint32_t)G.rom_hdr[0xC0 + 0x23] << 24), "BIOS9: leitura de 32 bits no logotipo");
  CHECK(rd9(0xFFFF00B8) == (uint32_t)(G.rom_hdr[0xC0 + 152] | G.rom_hdr[0xC0 + 153] << 8 | G.rom_hdr[0xC0 + 154] << 16 | (uint32_t)G.rom_hdr[0xC0 + 155] << 24), "BIOS9: a última palavra do logotipo (0xFFFF00B8) ainda é do logotipo");
  CHECK(bus9_rd8(&G, 0xFFFF001F) == G.bios9[0x1F] && bus9_rd8(&G, 0xFFFF00BC) == G.bios9[0xBC] && rd9(0xFFFF0018) == (uint32_t)(G.bios9[0x18] | G.bios9[0x19] << 8 | G.bios9[0x1A] << 16 | (uint32_t)G.bios9[0x1B] << 24), "BIOS9: fora da faixa do logotipo (antes de 0x20 e a partir de 0xBC) a leitura é a da BIOS simulada");
  CHECK(G.bios9[0x20] != G.rom_hdr[0xC0] || G.bios9[0x21] != G.rom_hdr[0xC1], "BIOS9: a rotina de IRQ continua em 0x18..0x3B (a busca de instrução não vê o logotipo, que só vale na leitura de dados)");
}

static void slot2_tests(void) {
  puts("== slot 2: cartucho de GBA (slot2.c)");
  static uint8_t rom[0xC0000];                                      /* 768 KiB: não é potência de 2, então a capacidade é 1 MiB */
  for (size_t i = 0; i < sizeof rom; i++) rom[i] = (uint8_t)(i * 7 + 3);
  char rom_p[300], sav_p[300], bak_p[320], orig_p[320], lock_p[320];
  tmp_path(rom_p, sizeof rom_p, "slot2_teste.gba"); tmp_path(sav_p, sizeof sav_p, "slot2_teste.sav");
  snprintf(bak_p, sizeof bak_p, "%s.bak", sav_p); snprintf(orig_p, sizeof orig_p, "%s.orig", sav_p); snprintf(lock_p, sizeof lock_p, "%s.lock", sav_p);
  write_file(rom_p, rom, sizeof rom);
  remove(sav_p); remove(bak_p); remove(orig_p);

  reset();
  CHECK(G.s2.rom == NULL && rd9(0x08000000) == 0xFFFFFFFF && rd7(0x08000000) == 0xFFFFFFFF && bus9_rd8(&G, 0x0A000000) == 0xFF && bus7_rd8(&G, 0x0A000000) == 0xFF, "slot 2 sem cartucho: o barramento vazio de sempre, para as duas CPUs");

  reset();
  CHECK(nds_slot2_attach(&G, rom_p, 0, 0, sav_p), "slot 2: a ROM e o save (inexistente) carregam");
  G.exmem = 0x0080;                                                 /* os direitos do slot com o ARM7 (o valor de depois do boot é 0xE880) */
  CHECK(rd9(0x08000000) == 0 && bus9_rd8(&G, 0x0A000000) == 0 && rd7(0x08000000) == rom32(rom, 0), "slot 2: com os direitos no ARM7, ele lê a ROM e o ARM9 lê zero");
  G.exmem = 0x0000;                                                 /* com o ARM9 */
  CHECK(rd7(0x08000000) == 0 && bus7_rd8(&G, 0x0A000000) == 0 && rd9(0x08000000) == rom32(rom, 0), "slot 2: com os direitos no ARM9, ele lê a ROM e o ARM7 lê zero");
  CHECK(bus9_rd8(&G, 0x08000005) == rom[5] && bus9_rd16(&G, 0x08000004) == (uint32_t)(rom[4] | rom[5] << 8) && rd9(0x08001000) == rom32(rom, 0x1000), "slot 2: leituras de 8, 16 e 32 bits da ROM (pequeno-endian)");
  CHECK(rd9(0x08100000) == rd9(0x08000000) && rd9(0x09100000) == rd9(0x08000000), "slot 2: a ROM se espelha pela capacidade do chip (1 MiB para 768 KiB)");
  CHECK(bus9_rd8(&G, 0x080C0000) == 0xFF && rd9(0x080FFFFC) == 0xFFFFFFFF, "slot 2: dentro da capacidade mas depois do fim do arquivo o chip não responde (0xFF)");
  W9(0x08000000, 0xDEADBEEF); W9B(0x08000010, 0x55);
  CHECK(rd9(0x08000000) == rom32(rom, 0) && bus9_rd8(&G, 0x08000010) == rom[0x10], "slot 2: a ROM não grava");

  /* a Flash de 128 KiB (GBATEK, "GBA Cart Backup Flash ROM") */
  CHECK(bus9_rd8(&G, 0x0A000000) == 0xFF && bus9_rd8(&G, 0x0A00FFFF) == 0xFF && bus9_rd8(&G, 0x0A0A0000) == 0xFF, "slot 2: Flash sem save: apagada (0xFF) e repetida de 64 em 64 KiB");
  flash_cmd(0x90);
  CHECK(bus9_rd8(&G, 0x0A000000) == 0x62 && bus9_rd8(&G, 0x0A000001) == 0x13 && bus9_rd16(&G, 0x0A000000) == 0x6262, "slot 2: modo de identificação: fabricante 0x62 e dispositivo 0x13 (Sanyo de 128 KiB)");
  flash_cmd(0xF0);
  CHECK(bus9_rd8(&G, 0x0A000000) == 0xFF && bus9_rd8(&G, 0x0A000001) == 0xFF, "slot 2: AA, 55, F0 encerra o modo de identificação");
  flash_cmd(0x90); W9B(0x0A000000, 0xF0);
  CHECK(bus9_rd8(&G, 0x0A000000) == 0xFF, "slot 2: um F0 sozinho também encerra o modo (o \"terminar\" dos chips Macronix)");
  flash_cmd(0xA0); W9B(0x0A001234, 0x5A);
  CHECK(bus9_rd8(&G, 0x0A001234) == 0x5A && bus9_rd8(&G, 0x0A011234) == 0x5A && G.s2.dirty, "slot 2: gravar um byte (AA, 55, A0, dado) suja a Flash, e a janela se repete de 64 em 64 KiB");
  flash_cmd(0xA0); W9B(0x0A001234, 0xA5);
  CHECK(bus9_rd8(&G, 0x0A001234) == 0x00, "slot 2: gravar de novo sem apagar só zera bits (0x5A e 0xA5 dão 0x00)");
  flash_cmd(0xA0); W9B(0x0A001240, 0x5A);
  CHECK(bus9_rd16(&G, 0x0A001240) == 0x5A5A && rd9(0x0A001240) == 0x5A5A5A5A, "slot 2: leitura larga da Flash repete o byte");
  flash_cmd(0xA0); W9(0x0A001238, 0x11223344);
  CHECK(bus9_rd8(&G, 0x0A001238) == 0x44 && bus9_rd8(&G, 0x0A001239) == 0xFF, "slot 2: o barramento é de 8 bits: de uma escrita larga só o byte do endereço chega");
  W9B(0x0A003000, 0x11);                                            /* sem o comando, escrever não grava */
  CHECK(bus9_rd8(&G, 0x0A003000) == 0xFF, "slot 2: escrever sem o comando de gravação não muda a Flash");
  flash_cmd(0xA0); W9B(0x0A002000, 0x77);
  W9B(0x0A005555, 0xAA); W9B(0x0A001111, 0x55); W9B(0x0A005555, 0xA0); W9B(0x0A003000, 0x12);
  CHECK(bus9_rd8(&G, 0x0A003000) == 0xFF, "slot 2: o 55 fora de 2AAA desfaz a sequência (nada é gravado)");
  flash_cmd(0x80); W9B(0x0A005555, 0xAA); W9B(0x0A002AAA, 0x55); W9B(0x0A001111, 0x10);
  CHECK(bus9_rd8(&G, 0x0A002000) == 0x77 && bus9_rd8(&G, 0x0A001234) == 0x00, "slot 2: o 10 fora de 5555 não apaga o chip");
  flash_cmd(0x80); W9B(0x0A005555, 0xAA); W9B(0x0A002AAA, 0x55); W9B(0x0A001000, 0x30);   /* apagar setor: o 30 vai ao endereço do setor */
  CHECK(bus9_rd8(&G, 0x0A001234) == 0xFF && bus9_rd8(&G, 0x0A001238) == 0xFF && bus9_rd8(&G, 0x0A001240) == 0xFF && bus9_rd8(&G, 0x0A002000) == 0x77, "slot 2: apagar o setor de 4 KiB (0x1000 a 0x1FFF) deixa o vizinho como está");
  flash_cmd(0xB0); W9B(0x0A000000, 1);                              /* trocar de banco */
  CHECK(bus9_rd8(&G, 0x0A002000) == 0xFF, "slot 2: o banco 1 é outro: o 0x77 do banco 0 não aparece");
  flash_cmd(0xA0); W9B(0x0A000042, 0x33);
  flash_cmd(0xB0); W9B(0x0A000000, 0);
  CHECK(bus9_rd8(&G, 0x0A000042) == 0xFF && bus9_rd8(&G, 0x0A002000) == 0x77, "slot 2: de volta ao banco 0: o byte do banco 1 não aparece");
  flash_cmd(0xB0); W9B(0x0A000000, 3);
  CHECK(bus9_rd8(&G, 0x0A000042) == 0x33, "slot 2: o número do banco usa só o bit 0 (3 é o banco 1)");
  flash_cmd(0x80); flash_cmd(0x10);
  CHECK(bus9_rd8(&G, 0x0A000042) == 0xFF, "slot 2: apagar o chip (80, depois 10 em 5555) apaga o banco 1");
  flash_cmd(0xB0); W9B(0x0A000000, 0);
  CHECK(bus9_rd8(&G, 0x0A002000) == 0xFF, "slot 2: ...e o banco 0");
  nds_free(&G);
  remove(sav_p); remove(bak_p);                                     /* o nds_free gravou a Flash apagada: recomeçar sem arquivo nenhum */

  /* o save no disco: gravação atômica, cópia de segurança do original, trava */
  static uint8_t orig[S2_FLASH_SIZE], depois[S2_FLASH_SIZE];
  for (size_t i = 0; i < sizeof orig; i++) orig[i] = (uint8_t)(i * 13 + 5);
  write_file(sav_p, orig, sizeof orig);
  reset();
  CHECK(nds_slot2_attach(&G, rom_p, 0, 0, sav_p), "slot 2: o save existente carrega");
  G.exmem = 0;
  CHECK(bus9_rd8(&G, 0x0A000007) == orig[7] && bus9_rd8(&G, 0x0A010007) == orig[0x10007] && !G.s2.dirty, "slot 2: a Flash começa com o save (os dois bancos) e não está suja");
  Slot2 outro;
  CHECK(!slot2_load(&outro, rom_p, 0, 0, sav_p) && outro.lock_busy, "slot 2: o mesmo save em outra janela é recusado (trava)");
  slot2_free(&outro);
  flash_cmd(0x80); W9B(0x0A005555, 0xAA); W9B(0x0A002AAA, 0x55); W9B(0x0A000000, 0x30); /* apaga o setor 0 */
  CHECK(G.s2.dirty, "slot 2: apagar suja a Flash");
  nds_save(&G);
  memcpy(depois, orig, sizeof depois); memset(depois, 0xFF, S2_SECTOR);
  CHECK(!G.s2.dirty && arquivo_igual(sav_p, depois, sizeof depois), "slot 2: nds_save grava a Flash inteira (131072 bytes) no arquivo e a deixa limpa");
  CHECK(arquivo_igual(bak_p, orig, sizeof orig), "slot 2: antes da primeira gravação o save original é guardado em <save>.bak");
  flash_cmd(0xA0); W9B(0x0A000010, 0x00);
  nds_save(&G);
  CHECK(arquivo_igual(bak_p, orig, sizeof orig), "slot 2: a cópia de segurança não é refeita nas gravações seguintes");
  nds_free(&G);
  reset();
  CHECK(nds_slot2_attach(&G, rom_p, 0, 0, sav_p), "slot 2: nds_free soltou a trava: o mesmo save carrega de novo");
  G.exmem = 0;
  CHECK(bus9_rd8(&G, 0x0A000010) == 0x00 && bus9_rd8(&G, 0x0A000000) == 0xFF && bus9_rd8(&G, 0x0A000FFF) == 0xFF && bus9_rd8(&G, 0x0A001000) == orig[0x1000], "slot 2: o save gravado volta com o que o jogo apagou e escreveu");
  remove(sav_p); nds_save(&G);
  CHECK(!G.s2.dirty && access(sav_p, F_OK) != 0, "slot 2: com a Flash limpa nds_save não regrava o arquivo (só grava quando o jogo mudou algo)");
  nds_free(&G);
  /* tamanho errado: o original é guardado e a Flash começa apagada */
  write_file(sav_p, orig, 1000);
  reset();
  CHECK(nds_slot2_attach(&G, rom_p, 0, 0, sav_p) && G.s2.warn[0] && G.warn[0] && access(orig_p, F_OK) == 0, "slot 2: save de tamanho errado: aviso e o original guardado em <save>.orig");
  G.exmem = 0;
  CHECK(bus9_rd8(&G, 0x0A000007) == 0xFF, "slot 2: ...e a Flash começa apagada");
  nds_free(&G);
  /* sem --slot2-save: a Flash começa apagada e nunca vai para o disco */
  reset();
  CHECK(nds_slot2_attach(&G, rom_p, 0, 0, NULL), "slot 2: sem save: carrega");
  G.exmem = 0;
  flash_cmd(0xA0); W9B(0x0A000001, 0x00);
  CHECK(G.s2.dirty && !G.s2.sav_path[0], "slot 2: sem save a Flash fica suja mas sem caminho");
  nds_save(&G);
  CHECK(G.s2.dirty && !G.s2.failed, "slot 2: sem save nds_save não grava nada e não acusa falha");
  nds_free(&G);
  /* ROM inválida */
  write_file(rom_p, rom, 100);
  reset();
  CHECK(!nds_slot2_attach(&G, rom_p, 0, 0, NULL) && G.s2.warn[0], "slot 2: ROM de 100 bytes é recusada com aviso");
  CHECK(!nds_slot2_attach(&G, "/nao/existe/x.gba", 0, 0, NULL), "slot 2: arquivo inexistente é recusado");
  /* faixa do arquivo (executável com a ROM embutida): a ROM começa no meio */
  { static uint8_t emb[0x300 + sizeof rom]; memset(emb, 0xEE, 0x300); memcpy(emb + 0x300, rom, sizeof rom);
    char emb_p[300]; tmp_path(emb_p, sizeof emb_p, "slot2_embutida.bin"); write_file(emb_p, emb, sizeof emb);
    reset();
    CHECK(nds_slot2_attach(&G, emb_p, 0x300, sizeof rom, NULL), "slot 2: a ROM numa faixa do arquivo carrega");
    G.exmem = 0;
    CHECK(bus9_rd8(&G, 0x08000009) == rom[9] && bus9_rd8(&G, 0x080BFFFF) == rom[0xBFFFF], "slot 2: ...e começa no deslocamento dado");
    nds_free(&G);
    remove(emb_p); }
  remove(rom_p); remove(sav_p); remove(bak_p); remove(orig_p); remove(lock_p);
}

/* o receptor do Poké Transfer (nds_dl_start) tem endereço MAC próprio: o distribuidor, de outro jogo, pode estar no mesmo perfil, e dois aparelhos com o mesmo endereço se recusam (o
 * launcher abre o jogo de geração 4 no perfil escolhido e o de geração 5 noutro processo, os dois muitas vezes no perfil 1, onde está o save de verdade de cada um) */
static void dl_mac_tests(void) {
  puts("== o receptor do Poké Transfer tem endereço próprio (wifi_ar.c, nds_dl_start)");
  uint8_t perfil[6] = {0x00, 0x09, 0xBF, 0x00, 0x00, 0x01};
  for (int p = 1; p <= 4; p++) {
    reset();
    G.profile = (uint8_t)p; fw_init(&G);
    perfil[3] = nds_mac_game_byte(G.rom_hdr);
    CHECK(!memcmp(&G.fw[0x36], perfil, 5) && G.fw[0x3B] == p, "o endereço de um aparelho que joga é 00:09:BF:<jogo>:00:<perfil>");
    uint8_t antes[6]; memcpy(antes, &G.fw[0x36], 6);
    nds_dl_start(&G);
    CHECK(G.fw[0x3A] == 0x01 && G.fw[0x3B] == p && !memcmp(&G.fw[0x36], antes, 4), "receptor, perfil: o quinto byte do endereço vira 01 e o resto (inclusive o perfil no último byte) fica");
    CHECK(memcmp(&G.fw[0x36], antes, 6) != 0, "...e então é diferente do endereço que o mesmo perfil tem num jogo que não recebe");
    CHECK(!memcmp(G.dl.mac, &G.fw[0x36], 6), "...e é o endereço que o cliente do Download Play usa na autenticação e na associação");
    CHECK(G.dl_on && G.c9.halted && G.c7.halted, "...com as CPUs paradas e o cliente ligado");
    CHECK(nds_crc16(&G.fw[0x2C], 0x138, 0) == (uint16_t)(G.fw[0x2A] | G.fw[0x2B] << 8), "...e o CRC16 do bloco de Wi-Fi do firmware (onde o MAC está) fecha: a biblioteca WL confere e, com ele errado, o jogo mostra erro de comunicação");
  }
}

/* o endereço MAC por jogo e perfil (D3 do plano de até 4 janelas): o perfil é o save do jogo, então dois jogos diferentes no perfil 1 não podem ter o mesmo endereço */
static void mac_game_tests(void) {
  puts("== o endereço MAC por jogo e perfil (cart.c, nds_mac_game_byte)");
  static const char *const jogos[9] = {"ADAE", "APAE", "CPUE", "IPKE", "IPGE", "IRBO", "IRAO", "IREO", "IRDO"}; /* Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2, White 2 */
  static uint8_t mac[9 * 4 * 2][6];
  int n = 0, crc_ok = 1, forma_ok = 1;
  for (int j = 0; j < 9; j++)
    for (int p = 1; p <= 4; p++)
      for (int papel = 0; papel < 2; papel++) {
        reset();
        memcpy(G.rom_hdr + 0x0C, jogos[j], 4);
        G.profile = (uint8_t)p; fw_init(&G);
        if (papel) nds_dl_start(&G);
        memcpy(mac[n++], &G.fw[0x36], 6);
        if (nds_crc16(&G.fw[0x2C], 0x138, 0) != (uint16_t)(G.fw[0x2A] | G.fw[0x2B] << 8)) crc_ok = 0;
        if (G.fw[0x36] != 0x00 || G.fw[0x37] != 0x09 || G.fw[0x38] != 0xBF || G.fw[0x39] != j + 1 || G.fw[0x3A] != papel || G.fw[0x3B] != p) forma_ok = 0;
      }
  int iguais = 0;
  for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) if (!memcmp(mac[a], mac[b], 6)) iguais++;
  CHECK(n == 72 && iguais == 0, "os 9 jogos x 4 perfis x 2 papéis dão 72 endereços, todos diferentes");
  CHECK(forma_ok, "cada endereço é 00:09:BF:<jogo 1 a 9>:<papel>:<perfil>");
  CHECK(crc_ok, "o CRC16 do bloco de Wi-Fi do firmware fecha em todos os 72 (a biblioteca WL confere)");
  reset(); memcpy(G.rom_hdr + 0x0C, "ADAE", 4); uint8_t us = nds_mac_game_byte(G.rom_hdr);
  memcpy(G.rom_hdr + 0x0C, "ADAP", 4);
  CHECK(nds_mac_game_byte(G.rom_hdr) == us, "a região (a quarta letra do código) não muda o byte do jogo: é o mesmo jogo");
  memcpy(G.rom_hdr + 0x0C, "SOLO", 4); uint8_t d1 = nds_mac_game_byte(G.rom_hdr);
  memcpy(G.rom_hdr + 0x0C, "ZULU", 4); uint8_t d2 = nds_mac_game_byte(G.rom_hdr);
  CHECK(d1 >= 0x80 && d2 >= 0x80 && d1 != d2, "um código fora da tabela cai em 0x80 ou mais (longe dos nove jogos) e códigos diferentes dão bytes diferentes");
  memcpy(G.rom_hdr + 0x0C, "IPKE", 4); G.profile = 1; fw_init(&G); uint8_t hg[6]; memcpy(hg, &G.fw[0x36], 6);
  memcpy(G.rom_hdr + 0x0C, "IPGE", 4); fw_init(&G);
  CHECK(memcmp(hg, &G.fw[0x36], 6) != 0, "HeartGold no perfil 1 e SoulSilver no perfil 1 (os saves de verdade) têm endereços diferentes e podem se ligar");
}

/* a fila de recepção do chip com vários emissores (plano de até 4 janelas, F3.1): ordem por (início, emissor), 16 lugares e o que se perde é contado */
static void fila_tests(void) {
  puts("== a fila de recepção: ordem por início e emissor, 16 quadros, perdidos contados (wifi_mac.c, wifi_air_rx)");
  WifiAirFrame f;
  rx_up(M_MY, M_BSS, 0x0080, 0x0008);
  W7H(0x048080BC, 7);
  G.wifi.mac.rxq_n = 0; G.wifi.mac.rxq_max = G.wifi.mac.rxq_lost = 0;
  static const uint32_t quem[3] = {30, 10, 20};
  for (int i = 0; i < 3; i++) { rx_frame(&f, 1000000, 0x0108, M_BSS, M_MY, M_REP, 40, 0); f.from = quem[i]; wifi_air_rx(&G, &f); }
  CHECK(G.wifi.mac.rxq_n == 3 && G.wifi.mac.rxq[0].f.from == 10 && G.wifi.mac.rxq[1].f.from == 20 && G.wifi.mac.rxq[2].f.from == 30, "três quadros que começam juntos entram ordenados pelo emissor (10, 20, 30), não pela ordem de chegada (30, 10, 20)");
  rx_frame(&f, 500000, 0x0108, M_BSS, M_MY, M_REP, 40, 0); f.from = 99; wifi_air_rx(&G, &f);
  CHECK(G.wifi.mac.rxq_n == 4 && G.wifi.mac.rxq[0].f.from == 99 && G.wifi.mac.rxq[1].f.from == 10, "um quadro que começa antes vai para a frente, seja qual for o emissor");
  G.wifi.mac.rxq_n = 0; G.wifi.mac.rxq_max = G.wifi.mac.rxq_lost = 0;
  static const struct { int64_t t0; uint32_t from; } ov[4] = {{4000010, 40}, {4000000, 30}, {4000010, 10}, {4000000, 20}};   /* TM-OVL: quatro emissores, dois a dois começando juntos e sobrepostos (a duração de cada quadro passa das poucas unidades de diferença) */
  for (int i = 0; i < 4; i++) { rx_frame(&f, ov[i].t0, 0x0108, M_BSS, M_MY, M_REP, 40, 0); f.from = ov[i].from; wifi_air_rx(&G, &f); }
  CHECK(G.wifi.mac.rxq_n == 4 && G.wifi.mac.rxq[0].f.from == 20 && G.wifi.mac.rxq[1].f.from == 30 && G.wifi.mac.rxq[2].f.from == 10 && G.wifi.mac.rxq[3].f.from == 40 && G.wifi.mac.rxq_lost == 0,
        "quatro emissores sobrepostos entram ordenados pelo início e, no mesmo início, pelo emissor (20, 30, 10, 40), sem perda");
  G.wifi.mac.rxq_n = 0;
  for (int i = 0; i < 3; i++) { rx_frame(&f, 2000000, 0x0108, M_BSS, M_MY, M_REP, 40, 0); f.data[30] = (uint8_t)(0x40 + i); f.from = 0; wifi_air_rx(&G, &f); }
  CHECK(G.wifi.mac.rxq[0].f.data[30] == 0x40 && G.wifi.mac.rxq[1].f.data[30] == 0x41 && G.wifi.mac.rxq[2].f.data[30] == 0x42, "no par de sempre (emissor 0 em todos) o desempate continua sendo a ordem de chegada");
  G.wifi.mac.rxq_n = 0; G.wifi.mac.rxq_max = G.wifi.mac.rxq_lost = 0;
  for (int i = 0; i < WIFI_RXQ; i++) { rx_frame(&f, 3000000 + 10 * i, 0x0108, M_BSS, M_MY, M_REP, 40, 0); f.from = (uint32_t)i; wifi_air_rx(&G, &f); }
  CHECK(G.wifi.mac.rxq_n == WIFI_RXQ && G.wifi.mac.rxq_max == WIFI_RXQ && G.wifi.mac.rxq_lost == 0, "a fila guarda WIFI_RXQ quadros e anota o máximo que já teve");
  rx_frame(&f, 3000500, 0x0108, M_BSS, M_MY, M_REP, 40, 0); wifi_air_rx(&G, &f);
  CHECK(G.wifi.mac.rxq_n == WIFI_RXQ && G.wifi.mac.rxq_lost == 1, "o seguinte não cabe: some, mas agora é contado (rxq_lost)");
  G.wifi.mac.rxq_n = 0;
  /* pela rede quem manda não sente o meio daqui: o quadro que não cabe entre o que o programa ainda não leu, ou que acha o chip ocupado, espera a vez (wifi_mac.c, lan_adia) */
  for (int lan = 0; lan < 2; lan++) {
    rx_up(M_MY, M_BSS, 0x0000, 0x0008);
    wifi_lan_set(&G, lan);
    W7H(0x04808050, 0x4C00); W7H(0x04808052, 0x4E00); W7H(0x04808056, 0x600); W7H(0x04808030, 0x8001); W7H(0x0480805A, 0x600);   /* 256 meias-palavras: cabem 4 quadros de 56 */
    int ok = 0;
    for (int i = 0; i < 4; i++) ok += rx_go(10000 + i * 200000, 0x0080, M_BC, M_BSS, M_BSS, 100, i << 4) & 1;
    unsigned wr = wr16(0x04808054);
    rx_frame(&f, 1000000, 0x0080, M_BC, M_BSS, M_BSS, 100, 0x40);
    W7H(0x04808010, 0xFFFF); wifi_air_rx(&G, &f);
    for (int i = 0; i < 40 && G.ev[EV_WIFI] != INT64_MAX; i++) wifi_event(&G, G.ev[EV_WIFI]);
    bool cheio = ok == 4 && wr16(0x04808054) == wr && !(wr16(0x04808010) & 1);
    W7H(0x0480805A, 0x600 + 56);                                    /* o programa leu o primeiro */
    for (int i = 0; i < 40 && G.ev[EV_WIFI] != INT64_MAX; i++) wifi_event(&G, G.ev[EV_WIFI]);
    if (!lan) CHECK(cheio && !(wr16(0x04808010) & 1), "entre janelas: com o anel cheio o quadro se perde, como no aparelho");
    else CHECK(cheio && (wr16(0x04808010) & 1) && wr16(0x04808054) != wr && G.wlan.adiados >= 40, "pela rede: ele espera o programa ler e entra em seguida");
    if (!lan) continue;
    wr = wr16(0x04808054);
    rx_frame(&f, 9000000, 0x0080, M_BC, M_BSS, M_BSS, 100, 0x50); wifi_air_rx(&G, &f);
    int n = 0;
    while (n < 5000 && G.wifi.mac.rxq_n) { wifi_event(&G, G.ev[EV_WIFI]); n++; }
    CHECK(n > 1900 && n < 2100 && wr16(0x04808054) == wr, "...mas não para sempre: depois de 200 ms sem ninguém ler, ele se perde");
  }
  wifi_lan_set(&G, false);
}

/* a ligação começa no VCOUNT 0 mais recente de cada janela: com as duas em fase, o trabalho de fim de quadro de uma não trava a outra em série (Black 2 x White 2: 50% das rodadas
 * com 17,9 ms por quadro e ~200 faltas de som, as que tinham a base fora do começo do quadro; todas as outras, 16,7 ms e poucas faltas) */
static void link_align_tests(void) {
  puts("== a ligação começa no VCOUNT 0 (wifi_ar.c, align_link)");
  static DsLink P;
  reset();
  nds_link_init(&G, "nds4", "Teste A", 2048, NULL, false);
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  dslink_init(&P, "nds4", "Teste B", 2, 2048);
  G.now = 3 * (int64_t)FRAME_CYCLES + 5 * LINE_CYCLES + 1234; /* no meio da linha 5 do quarto quadro */
  G.line = 5; G.line_start = 3 * (int64_t)FRAME_CYCLES + 5 * LINE_CYCLES;
  dslink_attach(&G.link, sv[0], (uint64_t)G.now, true);
  dslink_attach(&P, sv[1], 0, false);
  for (int i = 0; i < 6; i++) { nds_link_poll(&G); dslink_poll(&P, 0); }
  CHECK(dslink_connected(&G.link) && dslink_connected(&P), "align: o par conecta");
  CHECK(G.link.base == 3 * (uint64_t)FRAME_CYCLES, "align: a base da ligação é o começo do quadro de vídeo (VCOUNT 0), não a linha nem o instante do HELLO");
  CHECK(dslink_time(&G.link, (uint64_t)G.now) == 5 * (uint64_t)LINE_CYCLES + 1234, "align: o tempo do link começa no que já tinha passado do quadro");
  dslink_close(&G.link, NULL); dslink_close(&P, NULL);
}

static void wifi_ar_tests(void) {
  puts("== ar do Wi-Fi sobre o link (wifi_ar.c)");
  static DsLink P;
  static uint8_t quadro[WIFI_AIR_MAXLEN + 8];
  for (unsigned i = 0; i < sizeof quadro; i++) quadro[i] = (uint8_t)(i * 7 + 3);
  reset();
  static const uint8_t mac[6] = {0x00, 0x09, 0xBF, 0x12, 0x34, 0x56};
  memcpy(G.fw + 0x36, mac, 6);
  nds_link_init(&G, "nds4", "Teste A", 2048, NULL, false);
  CHECK(G.wifi.mac.air_tx != NULL, "ar: nds_link_init liga a saída do chip ao link");
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  dslink_init(&P, "nds4", "Teste B", 2, 2048);
  dslink_attach(&G.link, sv[0], 0, true);
  dslink_attach(&P, sv[1], 0, false);
  for (int i = 0; i < 6; i++) { nds_link_poll(&G); dslink_poll(&P, 0); }
  CHECK(dslink_connected(&G.link) && dslink_connected(&P), "ar: o par conecta (HELLO trocado)");

  /* saída: o quadro que o chip transmitiu vai ao par, com o instante em tempo do link e a carga intacta */
  WifiAirFrame f;
  memset(&f, 0, sizeof f);
  f.t0 = 123456; f.channel = 7; f.rate = 2; f.kind = AIR_CMD; f.preamble_us = 96; f.len = 34; f.dur_us = 96 + 34 * 4;
  memcpy(f.data, quadro, f.len);
  G.wifi.mac.air_tx(G.wifi.mac.air_ctx, &f);
  dslink_poll(&P, 0);
  DsLinkMsg m; static uint8_t dados[DSLINK_MAX_PAYLOAD];
  bool got = dslink_pop(&P, &m, dados);
  CHECK(got && m.type == DSLINK_WIFI_TX, "ar saída: o quadro chega ao par como WIFI_TX");
  CHECK(got && m.t == 123456 && m.c == 34 && m.len == 34 && m.b == f.dur_us, "ar saída: instante em tempo do link, comprimento e duração");
  CHECK(got && m.a == (7u | 2u << 8 | (uint32_t)AIR_CMD << 16 | 96u << 24), "ar saída: canal, taxa, tipo e preâmbulo empacotados");
  CHECK(got && memcmp(dados, quadro, 34) == 0, "ar saída: a carga é o quadro sem o cabeçalho de hardware");
  f.len = 0;
  G.wifi.mac.air_tx(G.wifi.mac.air_ctx, &f);
  dslink_poll(&P, 0);
  CHECK(!dslink_pop(&P, &m, dados), "ar saída: quadro vazio não sai");

  /* entrada válida */
  int antes = G.wifi.mac.rxq_n;
  ar_send(&P, 1, 2, AIR_CMD, 96, 96 + 34 * 4, 34, quadro, 34);
  nds_link_poll(&G);
  CHECK(G.wifi.mac.rxq_n == antes + 1, "ar entrada: um quadro válido vai para a fila de recepção do chip");
  ar_send(&P, 14, 1, AIR_COMMON, 192, 192 + 60 * 8, 60, quadro, 60);
  nds_link_poll(&G);
  CHECK(G.wifi.mac.rxq_n == antes + 2, "ar entrada: canal 14, 1 Mbit/s e preâmbulo longo também valem");

  /* entrada inválida: ignorada, a conexão fica */
  int base = G.wifi.mac.rxq_n;
  ar_send(&P, 0, 2, AIR_CMD, 96, 96 + 34 * 4, 34, quadro, 34);      nds_link_poll(&G);
  ar_send(&P, 15, 2, AIR_CMD, 96, 96 + 34 * 4, 34, quadro, 34);     nds_link_poll(&G);
  ar_send(&P, 1, 3, AIR_CMD, 96, 96 + 34 * 4, 34, quadro, 34);      nds_link_poll(&G);
  ar_send(&P, 1, 0, AIR_CMD, 96, 96 + 34 * 4, 34, quadro, 34);      nds_link_poll(&G);
  ar_send(&P, 1, 2, AIR_ACK + 1, 96, 96 + 34 * 4, 34, quadro, 34); nds_link_poll(&G);
  ar_send(&P, 1, 2, AIR_CMD, 100, 100 + 34 * 4, 34, quadro, 34);   nds_link_poll(&G);
  ar_send(&P, 1, 2, AIR_CMD, 96, 96 + 34 * 4 + 1, 34, quadro, 34); nds_link_poll(&G);
  ar_send(&P, 1, 2, AIR_CMD, 96, 96 + 34 * 4, 35, quadro, 34);     nds_link_poll(&G);
  ar_send(&P, 1, 2, AIR_CMD, 96, 96, 0, quadro, 0);                 nds_link_poll(&G);
  ar_send(&P, 1, 2, AIR_CMD, 96, 96 + (WIFI_AIR_MAXLEN + 1) * 4, WIFI_AIR_MAXLEN + 1, quadro, WIFI_AIR_MAXLEN + 1); nds_link_poll(&G);
  CHECK(G.wifi.mac.rxq_n == base, "ar entrada: canal 0 ou 15, taxa 0 ou 3, tipo inválido, preâmbulo 100, duração ou comprimento que não batem, vazio e grande demais são ignorados");
  CHECK(dslink_connected(&G.link), "ar entrada: mensagem sem sentido não derruba a conexão");

  /* MAC: diferente fica, igual derruba */
  dslink_send(&P, DSLINK_WIFI_MAC, 0, 0x11223344u, 0x5566u, 0);
  nds_link_poll(&G);
  CHECK(dslink_connected(&G.link), "ar MAC: outro endereço é aceito");
  dslink_send(&P, DSLINK_WIFI_MAC, 0, (uint32_t)(mac[0] | mac[1] << 8 | mac[2] << 16 | (uint32_t)mac[3] << 24), (uint32_t)(mac[4] | mac[5] << 8), 0);
  nds_link_poll(&G);
  CHECK(!dslink_connected(&G.link) && strstr(G.link.notice, "same address"), "ar MAC: o mesmo endereço (o mesmo perfil) derruba a conexão");

  /* sem conexão: a saída some em silêncio e o limite não restringe */
  f.len = 34;
  G.wifi.mac.air_tx(G.wifi.mac.air_ctx, &f);
  CHECK(!dslink_connected(&G.link), "ar sem conexão: transmitir não faz nada (o quadro some, como um aparelho sozinho)");
  G.now = 1000;
  CHECK(nds_link_limit(&G, 9999) == 9999 && !G.link_waiting, "ar sem conexão: o limite não restringe o alvo");
  dslink_close(&P, NULL);

  /* lockstep: o alvo é limitado pelo tempo do par + W; passando disso o motor espera */
  {
    static DsLink Q;
    reset();
    memcpy(G.fw + 0x36, mac, 6);
    nds_link_init(&G, "nds4", "Teste A", 2048, NULL, false);
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
    dslink_init(&Q, "nds4", "Teste B", 2, 2048);
    dslink_attach(&G.link, sv[0], 0, true);
    dslink_attach(&Q, sv[1], 0, false);
    for (int i = 0; i < 6; i++) { nds_link_poll(&G); dslink_poll(&Q, 0); }
    G.now = 1000;
    dslink_publish(&Q, 5000, true);
    nds_link_poll(&G);
    int64_t lim = nds_link_limit(&G, 5000 + 2048);
    CHECK(lim == 5000 + 2048 && !G.link_waiting, "ar lockstep: o alvo até o tempo do par + W passa inteiro");
    lim = nds_link_limit(&G, 5000 + 2048 + 128);
    CHECK(lim == G.now && G.link_waiting, "ar lockstep: um alvo além do tempo do par + W bloqueia (o motor espera o par)");
    G.link_waiting = false;
    dslink_publish(&Q, 6000, true);
    nds_link_poll(&G);
    lim = nds_link_limit(&G, 5000 + 2048 + 128);
    CHECK(lim == 5000 + 2048 + 128 && !G.link_waiting, "ar lockstep: quando o par avança o mesmo alvo passa");
    dslink_close(&Q, NULL);
    nds_link_close(&G);
  }

  /* a base da conexão: o link conta o tempo a partir do instante em que conectou (aqui 1.000.000), e o quadro que entra ou sai troca de um tempo para o outro somando ou tirando essa base */
  {
    static DsLink R;
    reset();
    memcpy(G.fw + 0x36, mac, 6);
    nds_link_init(&G, "nds4", "Teste A", 2048, NULL, false);
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
    dslink_init(&R, "nds4", "Teste B", 2, 2048);
    G.now = 1000000; G.line_start = 1000000; G.line = 0;            /* no começo de um quadro de vídeo (VCOUNT 0): a base da conexão é o próprio instante (a base cai sempre no começo do quadro, ver link_align_tests) */
    dslink_attach(&G.link, sv[0], 0, true);
    dslink_attach(&R, sv[1], 0, false);
    for (int i = 0; i < 6; i++) { nds_link_poll(&G); dslink_poll(&R, 0); }
    CHECK(dslink_connected(&G.link) && dslink_connected(&R) && G.link.base == 1000000, "ar base: o par conecta com o motor já em 1.000.000 e a base da conexão é esse instante");
    ar_send(&R, 1, 2, AIR_CMD, 96, 96 + 34 * 4, 34, quadro, 34);        /* ar_send marca 5.000 no tempo do link */
    nds_link_poll(&G);
    CHECK(G.wifi.mac.rxq_n == 1 && G.wifi.mac.rxq[0].f.t0 == 1000000 + 5000, "ar base, entrada: o instante do quadro no motor é o do link somado à base da conexão");
    WifiAirFrame g;
    memset(&g, 0, sizeof g);
    g.t0 = 1000000 + 777; g.channel = 3; g.rate = 2; g.kind = AIR_CMD; g.preamble_us = 96; g.len = 34; g.dur_us = 96 + 34 * 4;
    memcpy(g.data, quadro, g.len);
    G.wifi.mac.air_tx(G.wifi.mac.air_ctx, &g);
    dslink_poll(&R, 0);
    DsLinkMsg mm; static uint8_t dd[DSLINK_MAX_PAYLOAD];
    bool ok = dslink_pop(&R, &mm, dd);
    CHECK(ok && mm.type == DSLINK_WIFI_TX && mm.t == 777, "ar base, saída: o instante enviado ao par é o do motor menos a base da conexão");

    /* infravermelho sobre o link: o quadro que o jogo escreve vai ao par em tempo do link; o que o par escreve entra na fila depois do tempo no ar (5.818 ciclos por byte, nunca menos que 2W) */
    G.save_ir = true;
    G.now = 1000000 + 900;
    irsv(0x02, true); irsv(0x56, true); irsv(0xFC, false);
    dslink_poll(&R, 0);
    ok = dslink_pop(&R, &mm, dd);
    CHECK(ok && mm.type == DSLINK_IR_TX && mm.t == 900 && mm.len == 2 && mm.c == 2 && dd[0] == 0x56 && dd[1] == 0xFC, "ir saída: o quadro escrito vai ao par como IR_TX, com o instante em tempo do link e os bytes intactos");
    static const uint8_t qa[3] = {0xDE, 0xAD, 0x01};
    dslink_send_payload(&R, DSLINK_IR_TX, 2000, 0, 0, 3, qa, 3);
    nds_link_poll(&G);
    CHECK(G.ir_qn == 1 && G.ir_q[0].n == 3 && G.ir_q[0].d[0] == 0xDE && G.ir_q[0].d[2] == 0x01 && G.ir_q[0].t == 1000000 + 2000 + 3 * IR_CICLOS_BYTE, "ir entrada: o quadro do par fica disponível depois do tempo no ar (3 bytes) a partir da base da conexão");
    G.ir_qn = 0;
    G.link.window = 4096;                                          /* 2W = 8.192 passa de um byte no ar (5.818): vale o piso */
    dslink_send_payload(&R, DSLINK_IR_TX, 3000, 0, 0, 1, qa, 1);
    nds_link_poll(&G);
    CHECK(G.ir_qn == 1 && G.ir_q[0].t == 1000000 + 3000 + 2 * 4096, "ir entrada: o tempo no ar nunca é menor que 2W (aqui W = 4.096)");
    G.link.window = 2048; G.ir_qn = 0;
    dslink_send_payload(&R, DSLINK_IR_TX, 4000, 0, 0, 5, qa, 3);   /* comprimento que não bate com a carga */
    dslink_send_payload(&R, DSLINK_IR_TX, 4000, 0, 0, 0, qa, 0);   /* quadro vazio */
    nds_link_poll(&G);
    CHECK(G.ir_qn == 0 && dslink_connected(&G.link), "ir entrada: quadro vazio ou com comprimento que não bate é ignorado, sem derrubar a conexão");
    G.save_ir = false;
    dslink_send_payload(&R, DSLINK_IR_TX, 5000, 0, 0, 3, qa, 3);
    nds_link_poll(&G);
    CHECK(G.ir_qn == 0, "ir entrada: cartucho sem infravermelho não guarda quadro");
    dslink_close(&R, NULL);
    nds_link_close(&G);
  }
}


/* Canal do chip (ficha 3.h, passo 6): o chip não tem registrador de canal, o canal é o que a WM programou no rádio; o firmware traz, por canal, os dados dos dois índices do rádio. */
static void rf_grava(unsigned idx, unsigned dado) { W7H(0x0480817E, (uint16_t)(idx << 8 | dado)); W7H(0x0480817C, 0x0005); }  /* como a WM: DATA1 = índice e dado, DATA2 = comando 5 (gravar) */
static void wifi_canal_tests(void) {
  puts("== canal do chip do Wi-Fi (passo 6)");
  reset();
  const uint8_t *f = G.fw;
  unsigned crc = nds_crc16(f + 0x2C, 0x138, 0);
  CHECK(f[0x40] == 3 && f[0x42] == 0x29 && f[0x43] == 2 && f[0xCE + 0x29] == 2 && crc == (unsigned)(f[0x2A] | f[0x2B] << 8), "firmware: rádio tipo 3 com 41 valores iniciais, 2 índices de banda-base e 2 de rádio por canal, e o CRC do bloco confere");
  unsigned rf0 = 0xCE + 0x29 + 1 + 2 * 15;
  bool distintos = true;
  for (int a = 0; a < 14; a++) for (int b = a + 1; b < 14; b++) for (unsigned k = 0; k < 2; k++) if (f[rf0 + 15 * k + 1 + a] == f[rf0 + 15 * k + 1 + b]) distintos = false;
  CHECK(distintos, "firmware: cada um dos dois índices de rádio tem um dado diferente em cada um dos 14 canais");
  bool ok = true;
  for (int c = 1; c <= 14; c++) { reset(); prog_canal(&G, c); if (wifi_channel(&G) != c) ok = false; }
  CHECK(ok, "dedução: a dupla de cada canal de 1 a 14 dá esse canal");
  reset(); memset(G.wifi.rf, 0, sizeof G.wifi.rf);
  CHECK(wifi_channel(&G) == 0, "dedução: rádio ainda não programado não é canal nenhum (0, desconhecido)");
  reset(); prog_canal(&G, 7); G.wifi.rf[f[rf0 + 15] & 0x3F] = 0x00050000u | (unsigned)(f[rf0 + 15] << 8) | (unsigned)(f[rf0 + 15 + 1 + 8] ^ 0x01);
  CHECK(wifi_channel(&G) == 0, "dedução: só um dos dois índices bate (o outro com dado de fora) = canal 0");
  reset(); prog_canal(&G, 3); G.wifi.rf[f[rf0] & 0x3F] = 0x00050000u | (unsigned)(f[rf0] << 8) | f[rf0 + 1 + 12];   /* o primeiro índice no canal 13 e o segundo no 3 */
  CHECK(wifi_channel(&G) == 0, "dedução: índices de canais diferentes = canal 0");
  reset(); G.powcnt2 = 3;
  rf_grava(f[rf0] & 0x3F, f[rf0 + 1 + 6]); rf_grava(f[rf0 + 15] & 0x3F, f[rf0 + 15 + 1 + 6]);
  CHECK(wifi_channel(&G) == 7, "dedução pelos registradores: W_RF_DATA1 e W_RF_DATA2 (comando 5) nos dois índices do canal 7 = canal 7");
  rf_grava(f[rf0] & 0x3F, f[rf0 + 1 + 12]);
  CHECK(wifi_channel(&G) == 0, "dedução pelos registradores: trocar só um índice passa por canal nenhum (0) até o outro chegar");
  rf_grava(f[rf0 + 15] & 0x3F, f[rf0 + 15 + 1 + 12]);
  CHECK(wifi_channel(&G) == 13, "dedução pelos registradores: os dois no canal 13 = canal 13");
  rf_grava(0x0A, 0x55);
  CHECK(wifi_channel(&G) == 13, "dedução: gravar em outro índice do rádio não muda o canal");
  reset(); G.fw[0x43] = 0;
  CHECK(wifi_channel(&G) == 1, "dedução: firmware sem índices de rádio por canal (só de teste) vale canal 1");

  /* canal 0: a máquina de transmissão anda, mas nada vai ao ar */
  wifi_up(); memset(G.wifi.rf, 0, sizeof G.wifi.rf); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080BC, 7); W7H(0x04808012, 0x0082); G.c7.time = 5000;
  W7H(0x048080A0, 0x8100); W7H(0x048080AE, 0x0001);
  CHECK(g_ncap == 0, "canal 0: a transmissão de LOC1 não vai ao ar");
  CHECK(wr16(0x04808214) == 3 && G.ev[EV_WIFI] == 5000 + W_US2C(96), "canal 0: mesmo assim o preâmbulo corre (W_RF_STATUS 3) e a próxima fase fica agendada");
  rx_run();
  CHECK((wr16(0x04808010) & 0x0080) && wr16(0x048080B8) == 0x0001, "canal 0: IRQ07 e o fim da transmissão (W_TXSTAT 0001) acontecem normalmente");
  /* canal 0: não ouve */
  rx_up(M_MY, M_BSS, 0x0000, 0x0008); memset(G.wifi.rf, 0, sizeof G.wifi.rf);
  CHECK(rx_go(20000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0) == 0, "canal 0: um quadro que chega não é ouvido");
  /* canal 7 programado: quadro no canal 1 não é ouvido, no 7 é */
  rx_up(M_MY, M_BSS, 0x0000, 0x0008); prog_canal(&G, 7);
  CHECK(rx_go(20000, 0x0080, M_BC, M_BSS, M_BSS, 40, 0) == 0, "canal 7: um quadro do canal 1 não é ouvido");
  { WifiAirFrame fr; rx_frame(&fr, 30000, 0x0080, M_BC, M_BSS, M_BSS, 40, 1); fr.channel = 7; W7H(0x04808010, 0xFFFF); wifi_air_rx(&G, &fr); rx_run();
    CHECK((wr16(0x04808010) & 0x0041) == 0x0041, "canal 7: um quadro do canal 7 é ouvido e guardado"); }
  /* canal 13 programado: a transmissão sai com o canal 13 */
  wifi_up(); prog_canal(&G, 13); put_tx(0x100, 32, 0x14, 0x10); W7H(0x048080BC, 7); W7H(0x04808012, 0x0082); G.c7.time = 5000;
  W7H(0x048080A0, 0x8100); W7H(0x048080AE, 0x0001);
  CHECK(g_ncap == 1 && g_cap[0].channel == 13, "canal 13: o quadro transmitido vai ao ar no canal 13");
}

/* ---- F7.3: fuzz com semente fixa (as mesmas entradas em toda execução; o valor está em rodar sob ASan, UBSan e LSan: nenhum acesso fora dos limites, nenhum overflow, nenhum vazamento) ---- */
static uint64_t fz_rs = 88172645463325252ull;
static uint32_t fz(void) { fz_rs ^= fz_rs << 13; fz_rs ^= fz_rs >> 7; fz_rs ^= fz_rs << 17; return (uint32_t)(fz_rs >> 11); }
static void fz_bytes(uint8_t *p, size_t n) { for (size_t i = 0; i < n; i++) p[i] = (uint8_t)fz(); }

/* o chip do Wi-Fi: o ARM7 escreve e lê registradores e a RAM do chip em qualquer largura, pede transmissões, o tempo anda aos saltos e do ar chegam quadros de lixo ou quase certos */
static void fuzz_wifi_tests(void) {
  puts("== fuzz: o chip do Wi-Fi com acessos e quadros aleatórios");
  fz_rs = 0x9E3779B97F4A7C15ull;
  static WifiAirFrame af;
  static const uint16_t FCS[] = {0x0080, 0x0208, 0x0228, 0x0118, 0x00D4, 0x0010, 0x00B0, 0x0040, 0x0000, 0xFFFF};
  int ok = 1; unsigned acessos = 0, quadros = 0, avancos = 0;
  for (int rodada = 0; rodada < 80; rodada++) {
    wifi_up();
    for (int k = 0; k < 500; k++) {
      uint32_t r = fz() % 14, reg = 0x04808000u + (fz() % 0x180) * 2u;
      switch (r) {
        case 0: case 1: case 2: W7H(reg, (uint16_t)fz()); acessos++; break;
        case 3: W7(reg & ~3u, fz()); acessos++; break;
        case 4: W7B(reg + (fz() & 1), fz()); acessos++; break;
        case 5: (void)bus7_rd16(&G, reg); (void)bus7_rd32(&G, reg & ~3u); (void)bus7_rd8(&G, reg + 1); acessos += 3; break;
        case 6: W7H(0x04804000u + (fz() % 0x1000) * 2u, (uint16_t)fz()); acessos++; break;      /* a RAM do chip */
        case 7: W7H(0x048080AE, (uint16_t)(1u << (fz() % 4))); acessos++; break;                 /* W_TXREQ_SET: pede a transmissão de um dos slots */
        case 8: W7H(0x048080D0, (uint16_t)fz()); W7H(0x048080E0, (uint16_t)fz()); acessos += 2; break;   /* filtros de recepção */
        case 9: case 10: {                                                                       /* um quadro do ar */
          memset(&af, 0, sizeof af);
          af.t0 = G.c7.time + (int64_t)(fz() % 60000) - 1000; af.channel = (uint8_t)(fz() % 16); af.rate = (uint8_t)(fz() % 4); af.kind = (uint8_t)(fz() % 5);
          af.preamble_us = (fz() & 1) ? 96 : 192; af.dur_us = fz() % 12000;
          af.len = (uint16_t)(fz() % (WIFI_AIR_MAXLEN + 1));
          fz_bytes(af.data, af.len);
          if ((fz() & 1) && af.len >= 24) { uint16_t fc = FCS[fz() % (sizeof FCS / sizeof *FCS)]; af.data[0] = (uint8_t)fc; af.data[1] = (uint8_t)(fc >> 8); if (fz() & 1) memcpy(af.data + 4, M_MY, 6); }
          wifi_air_rx(&G, &af); quadros++; break;
        }
        default: {                                                                               /* o tempo anda: o próximo evento do chip e às vezes um salto */
          if (fz() & 1) G.c7.time += (int64_t)(fz() % 150000);
          for (int i = 0; i < 3 && G.ev[EV_WIFI] != INT64_MAX; i++) { if (G.c7.time < G.ev[EV_WIFI]) G.c7.time = G.ev[EV_WIFI]; wifi_event(&G, G.ev[EV_WIFI]); avancos++; }
        }
      }
      if (G.wifi.mac.rxq_n < 0 || G.wifi.mac.rxq_n > WIFI_RXQ || G.wifi.mac.tx_phase < 0 || G.wifi.mac.tx_phase > 2) ok = 0;
    }
  }
  CHECK(ok, "fuzz do chip: 80 rodadas de acessos (8, 16 e 32 bits), quadros e saltos de tempo: nenhuma queda e a fila de recepção e a fase de transmissão ficam em faixa");
  printf("   (%u acessos, %u quadros do ar, %u eventos)\n", acessos, quadros, avancos);
}

/* o cliente do Download Play: quadros aleatórios antes e depois de o distribuidor ser aceito; o programa baixado nunca passa do que foi alocado */
static void fuzz_dlplay_tests(void) {
  puts("== fuzz: o cliente do Download Play com quadros aleatórios");
  fz_rs = 0xD1B54A32D192ED03ull;
  static DlSink sk; static DlPlay d; static WifiAirFrame f;
  static uint8_t ad[10][0x62], pl[0x300], chunk[DLT_PSIZE];
  uint8_t name[20] = {'P', 0, 'l', 0, 'a', 0, 'y', 0, 'e', 0, 'r', 0};
  int ok = 1, concluiu = 0; unsigned quadros = 0, em_run = 0, com_rsa = 0;
  for (int rodada = 0; rodada < 150; rodada++) {
    memset(&sk, 0, sizeof sk);
    dlplay_init(&d, DLT_ME, name, 6, 3, dlt_sink, &sk);
    int64_t t = 1000000;
    for (int s = 0; s < 10; s++) fz_bytes(ad[s], sizeof ad[s]);
    if (fz() % 10 < 8) {                                                    /* o começo certo: os 10 trechos, a autenticação e a associação aceitas */
      for (int s = 0; s < 10; s++) { dlt_beacon(&f, t, s, 0, ad[s]); dlplay_rx(&d, &f); t += dlt_us(216000); quadros++; }
      { static const uint8_t b[6] = {0, 0, 2, 0, 0, 0}; dlt_frame(&f, t, 0x00B0, DLT_ME, DLT_HOST, DLT_HOST, b, 6); dlplay_rx(&d, &f); }
      { uint8_t b[10] = {0x21, 0, 0, 0, 0x00, 0xC0, 1, 2, 0x82, 0x84}; b[4] = (uint8_t)((fz() % 8 == 0) ? fz() % 4 : 1); b[5] = 0xC0;   /* o AID (1 é o certo; 0 é inválido) */ dlt_frame(&f, t, 0x0010, DLT_ME, DLT_HOST, DLT_HOST, b, 10); dlplay_rx(&d, &f); }
      quadros += 2;
    }
    if (d.state == DL_RUN) em_run++;
    for (int k = 0; k < 220; k++) {
      uint32_t r = fz() % 9;
      t += (fz() % 8 == 0) ? -(int64_t)dlt_us(fz() % 5000) : dlt_us(fz() % 400000);   /* o tempo às vezes anda para trás */
      switch (r) {
        case 0: dlt_beacon(&f, t, (int)(fz() % 11) - 1, (int)(fz() % 4 == 0), ad[fz() % 10]); break;
        case 1: case 2: {                                                   /* quadro comum: FC, três endereços e um corpo aleatórios */
          uint8_t a1[6], a2[6], a3[6]; fz_bytes(a1, 6); fz_bytes(a2, 6); fz_bytes(a3, 6);
          if (fz() & 1) memcpy(a1, DLT_ME, 6);
          if (fz() & 1) memcpy(a2, DLT_HOST, 6);
          if (fz() & 1) memcpy(a3, (fz() & 1) ? DLT_CMD : DLT_HOST, 6);
          unsigned blen = fz() % 320; fz_bytes(pl, blen);
          static const unsigned FC[] = {0x0080, 0x00B0, 0x0010, 0x00C0, 0x00A0, 0x0228, 0x0218, 0x0208};
          dlt_frame(&f, t, (fz() & 3) ? FC[fz() % (sizeof FC / sizeof *FC)] : (fz() & 0xFFFF), a1, a2, a3, pl, blen); break;
        }
        case 3: case 4: {                                                   /* CMD do pai com comando, máscara e tamanhos aleatórios */
          unsigned plen = (fz() & 1) ? fz() % 0x200 : fz() % 8; fz_bytes(pl, plen);
          dlt_cmd(&f, t, 200 + fz() % 200, (fz() & 3) ? 0x0002 : (fz() & 0xFFFF), fz() % 16, pl, plen, (fz() & 3) ? 3 + fz() % 0x80 : fz() % 0x100); break;
        }
        case 5: {                                                           /* o quadro RSA com destinos e tamanhos que cabem, que não cabem e que estouram */
          uint8_t rsa[0xE4]; fz_bytes(rsa, sizeof rsa);
          #define FZ32(o, v) do { uint32_t x_ = (v); rsa[o] = (uint8_t)x_; rsa[(o) + 1] = (uint8_t)(x_ >> 8); rsa[(o) + 2] = (uint8_t)(x_ >> 16); rsa[(o) + 3] = (uint8_t)(x_ >> 24); } while (0)
          uint32_t base = 0x02000000u + (fz() % 0x300000u), tam = (fz() % 3 == 0) ? fz() : fz() % 6000;
          FZ32(0x00, base); FZ32(0x04, base + 0x1000); FZ32(0x0C, base); FZ32(0x10, (fz() & 3) ? 0x027FFE00u : fz()); FZ32(0x14, (fz() & 3) ? 0x100 + fz() % 0x100 : fz());
          FZ32(0x1C, base); FZ32(0x20, (fz() & 3) ? base : fz()); FZ32(0x24, tam);
          FZ32(0x2C, base); FZ32(0x30, (fz() & 3) ? base + 0x1000 : fz()); FZ32(0x34, (fz() % 3 == 0) ? fz() : fz() % 4000);
          #undef FZ32
          dlt_cmd(&f, t, 262, 0x0002, 3, rsa, sizeof rsa, 0x74); break;
        }
        default: {                                                          /* pacote de dados: número dentro da faixa, logo além e qualquer um de 16 bits */
          unsigned n = d.have_rsa ? d.n_packets : 8;
          unsigned pkt = (fz() & 3) ? fz() % (n + 3) : (fz() & 0xFFFF);
          fz_bytes(chunk, sizeof chunk); dlt_pkt(&f, t, pkt, chunk, DLT_PSIZE); break;
        }
      }
      if (fz() % 16 == 0) {                                                 /* de vez em quando o quadro cru: comprimento e conteúdo aleatórios, com o FCS certo ou errado */
        memset(&f, 0, sizeof f);
        f.t0 = t; f.channel = (uint8_t)(fz() % 16); f.rate = (uint8_t)(fz() % 4); f.preamble_us = 96; f.dur_us = fz() % 12000;
        f.len = (uint16_t)(fz() % (WIFI_AIR_MAXLEN + 1)); fz_bytes(f.data, f.len);
        if ((fz() & 1) && f.len >= 28) { uint32_t c = dlt_crc(f.data, (unsigned)f.len - 4u); for (int i = 0; i < 4; i++) f.data[f.len - 4 + i] = (uint8_t)(c >> (8 * i)); }
      }
      sk.n = 0; dlplay_rx(&d, &f); quadros++;
      if (d.state < DL_SCAN || d.state > DL_FAIL || sk.n < 0 || sk.n > DLT_MAX) ok = 0;
      if (d.have_rsa && (d.n_got > d.n_packets || d.n_hdr + d.n9 + d.n7 != d.n_packets)) ok = 0;
    }
    if (d.have_rsa) com_rsa++;
    if (dlplay_done(&d)) { concluiu++; if (!dlplay_header(&d) || !dlplay_arm9(&d) || !dlplay_arm7(&d)) ok = 0; }
    dlplay_free(&d);
  }
  CHECK(ok, "fuzz do dlplay: 150 rodadas de quadros aleatórios (beacons, comuns, CMD, RSA, pacotes, crus): nenhuma queda, o estado fica em faixa e o mapa de pacotes nunca passa do total");
  printf("   (%u quadros; %u rodadas começaram aceitas no distribuidor, %u aceitaram um quadro RSA, %d chegaram ao fim)\n", quadros, em_run, com_rsa, concluiu);
  CHECK(em_run > 60 && com_rsa > 20 && concluiu > 0, "fuzz do dlplay: o fuzz chega ao estado de recepção e a um RSA aceito (não fica só nos quadros recusados)");
}

/* o slot 2: leituras e escritas aleatórias nas duas CPUs, com e sem o direito do slot, comandos de Flash certos e quebrados, e carregar a ROM com faixas absurdas do arquivo */
static void fuzz_slot2_tests(void) {
  puts("== fuzz: o slot 2 (cartucho de GBA) com acessos aleatórios");
  fz_rs = 0xA24BAED4963EE407ull;
  static uint8_t rom[0x30000];
  fz_bytes(rom, sizeof rom);
  char rom_p[300], sav_p[300], bak_p[320], orig_p[320], lock_p[320];
  tmp_path(rom_p, sizeof rom_p, "slot2_fuzz.gba"); tmp_path(sav_p, sizeof sav_p, "slot2_fuzz.sav");
  snprintf(bak_p, sizeof bak_p, "%s.bak", sav_p); snprintf(orig_p, sizeof orig_p, "%s.orig", sav_p); snprintf(lock_p, sizeof lock_p, "%s.lock", sav_p);
  write_file(rom_p, rom, sizeof rom); remove(sav_p); remove(bak_p); remove(orig_p);
  int rom_ok = 1, dono_ok = 1, banco_ok = 1, save_ok = 1; unsigned ops = 0;
  for (int rodada = 0; rodada < 16; rodada++) {
    reset();
    if (!nds_slot2_attach(&G, rom_p, 0, 0, (rodada & 1) ? sav_p : NULL)) { rom_ok = 0; break; }
    for (int k = 0; k < 3000; k++) {
      uint32_t dono7 = fz() & 1, a = 0x08000000u + fz() % 0x03000000u, w = 1u << (fz() % 3);
      G.exmem = dono7 ? 0x0080 : 0x0000;
      bool cpu7 = fz() & 1;                                                  /* quem acessa: pode ser o dono do slot ou não */
      switch (fz() % 10) {
        case 0: case 1: case 2: {                                            /* leitura: quem não tem o direito lê 0 */
          uint32_t v = cpu7 ? (w == 1 ? bus7_rd8(&G, a) : w == 2 ? bus7_rd16(&G, a & ~1u) : bus7_rd32(&G, a & ~3u)) : (w == 1 ? bus9_rd8(&G, a) : w == 2 ? bus9_rd16(&G, a & ~1u) : bus9_rd32(&G, a & ~3u));
          if (cpu7 != (bool)dono7 && v != 0) dono_ok = 0;
          break;
        }
        case 3: case 4: if (cpu7) { if (w == 1) bus7_wr8(&G, a, fz()); else if (w == 2) bus7_wr16(&G, a & ~1u, fz()); else bus7_wr32(&G, a & ~3u, fz()); }
                else        { if (w == 1) bus9_wr8(&G, a, fz()); else if (w == 2) bus9_wr16(&G, a & ~1u, fz()); else bus9_wr32(&G, a & ~3u, fz()); } break;
        case 5: { static const uint8_t C[] = {0x90, 0xF0, 0xA0, 0x80, 0xB0, 0x10}; G.exmem = 0; flash_cmd((fz() & 3) ? C[fz() % sizeof C] : (uint8_t)fz()); break; }
        case 6: G.exmem = 0; flash_cmd(0xA0); W9B(0x0A000000u + (fz() % 0x10000), fz()); break;                         /* grava um byte */
        case 7: G.exmem = 0; flash_cmd(0x80); W9B(0x0A005555, 0xAA); W9B(0x0A002AAA, 0x55); W9B(0x0A000000u + (fz() % 16) * 0x1000u, (fz() & 3) ? 0x30 : (uint8_t)fz()); break;   /* apaga um setor */
        case 8: G.exmem = 0; flash_cmd(0xB0); W9B(0x0A000000, fz()); break;                                               /* troca de banco (o valor é qualquer um) */
        default: G.exmem = 0; W9B(0x0A005555, (fz() & 1) ? 0xAA : fz()); W9B(0x0A002AAA, (fz() & 1) ? 0x55 : fz()); W9B(0x0A005555, fz()); break;   /* sequência quebrada */
      }
      ops++;
      if (G.s2.bank > 1) banco_ok = 0;
    }
    G.exmem = 0;
    if (memcmp(G.s2.rom, rom, sizeof rom) != 0) rom_ok = 0;                  /* a ROM não grava, qualquer que seja a escrita */
    nds_save(&G);
    if ((rodada & 1) && access(sav_p, F_OK) == 0) { FILE *fp = fopen(sav_p, "rb"); if (fp) { fseek(fp, 0, SEEK_END); if (ftell(fp) != S2_FLASH_SIZE) save_ok = 0; fclose(fp); } }
    nds_free(&G);
  }
  CHECK(rom_ok && banco_ok, "fuzz do slot 2: 16 rodadas (48.000 acessos) com os dois CPUs, comandos de Flash certos e quebrados: a ROM nunca muda e o banco da Flash fica em 0 ou 1");
  CHECK(dono_ok, "fuzz do slot 2: quem não tem os direitos do EXMEMCNT lê sempre 0, em qualquer endereço e largura");
  CHECK(save_ok, "fuzz do slot 2: o save gravado depois do fuzz tem sempre 131072 bytes");
  printf("   (%u acessos)\n", ops);
  /* carregar a ROM com faixas absurdas do arquivo (o executável do jogo de GBA embute a ROM; o deslocamento e o tamanho vêm do trailer) */
  static const uint64_t OFF[] = {0, 1, 0xC0, 0x1000, 0x2FFFF, 0x30000, 0x30001, 0xFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFF00ull, 0x7FFFFFFFFFFFFFFFull};
  static const uint64_t TAM[] = {0, 1, 0xBF, 0xC0, 0x100, 0x2F000, 0x30000, 0x30001, 0x2000000, 0x2000001, 0xFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFF00ull, 0x8000000000000000ull};
  int carga_ok = 1; unsigned aceitas = 0, recusadas = 0;
  for (unsigned i = 0; i < sizeof OFF / sizeof *OFF; i++)
    for (unsigned j = 0; j < sizeof TAM / sizeof *TAM; j++) {
      static Slot2 s;
      bool r = slot2_load(&s, rom_p, OFF[i], TAM[j], NULL);
      if (r) {
        aceitas++;
        if (s.rom_size < S2_ROM_MIN || s.rom_size > S2_ROM_MAX || s.rom_cap < s.rom_size || OFF[i] >= 0x30000) carga_ok = 0;
        else if (OFF[i] + s.rom_size > sizeof rom || memcmp(s.rom, rom + OFF[i], s.rom_size) != 0) carga_ok = 0;
      } else recusadas++;
      slot2_free(&s);
    }
  CHECK(carga_ok && aceitas > 0 && recusadas > 0, "fuzz do slot 2: carregar a ROM com 154 combinações de deslocamento e tamanho (inclusive 2^64-1 e somas que estouram): nenhuma queda; o que é aceito é exatamente a faixa pedida, dentro do arquivo");
  printf("   (%u aceitas, %u recusadas)\n", aceitas, recusadas);
  remove(rom_p); remove(sav_p); remove(bak_p); remove(orig_p); remove(lock_p);
}

int main(void) {
  cpu_tests();
  memory_tests();
  empty_list_tests();
  core_tests();
  irq_ipc_tests();
  timer_dma_tests();
  math_input_tests();
  rtc_spi_tests();
  spi_tests();
  wifi_tests();
  save_tests();
  cart_tests();
  timing_tests();
  boot_tests();
  ppu_tests();
  ppu_other_tests();
  gpu3d_tests();
  hires_tests();
  extra_tests();
  spu_tests();
  bios_tests();
  review_tests();
  wifi_canal_tests();
  wifi_ar_tests();
  link_align_tests();
  dl_mac_tests();
  mac_game_tests();
  fila_tests();
  bios9_logo_tests();
  slot2_tests();
  dlplay_tests();
  fuzz_wifi_tests();
  fuzz_dlplay_tests();
  fuzz_slot2_tests();
  if (G.g3.vram[0]) g3_free(&G); /* o último reset() deixa o 3D alocado: libera para o LeakSanitizer não apontar o teste */
  if (tmpdir[0]) { char cmd[300]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", tmpdir); if (system(cmd) != 0) perror("rm"); }
  printf(fails ? "\n%d FALHA(S)\n" : "\ntodos os testes passaram\n", fails);
  return fails != 0;
}
