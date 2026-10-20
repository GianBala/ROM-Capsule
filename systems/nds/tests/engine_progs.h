/* Gerado por scripts/gen-test-progs.py a partir de tests/engine_progs.txt. Não editar. */

/* clz, ARM em 0x02000000:
 *   clz r0, r1
 *   clz r2, r3
 *   clz r4, r5
 *   b .
 */
static const uint32_t P_clz[] = {0xE16F0F11, 0xE16F2F13, 0xE16F4F15, 0xEAFFFFFE};

/* qarith, ARM em 0x02000000:
 *   mov r8, #0
 *   msr cpsr_f, r8
 *   qadd r0, r1, r2
 *   mrs r9, cpsr
 *   qsub r3, r4, r5
 *   qdadd r6, r10, r11
 *   mrs r12, cpsr
 *   b .
 */
static const uint32_t P_qarith[] = {0xE3A08000, 0xE128F008, 0xE1020051, 0xE10F9000, 0xE1253054, 0xE14B605A, 0xE10FC000, 0xEAFFFFFE};

/* smul, ARM em 0x02000000:
 *   smulbb r0, r1, r2
 *   smulbt r3, r1, r2
 *   smultb r4, r1, r2
 *   smultt r5, r1, r2
 *   smulwb r6, r7, r8
 *   smlawb r9, r7, r8, r10
 *   b .
 */
static const uint32_t P_smul[] = {0xE1600281, 0xE16302C1, 0xE16402A1, 0xE16502E1, 0xE12608A7, 0xE129A887, 0xEAFFFFFE};

/* smla_q, ARM em 0x02000000:
 *   mov r0, #0
 *   msr cpsr_f, r0
 *   smlabb r0, r1, r2, r3
 *   mrs r4, cpsr
 *   smlalbb r5, r6, r7, r8
 *   b .
 */
static const uint32_t P_smla_q[] = {0xE3A00000, 0xE128F000, 0xE1003281, 0xE10F4000, 0xE1465887, 0xEAFFFFFE};

/* ldrd, ARM em 0x02000000:
 *   ldr r4, =0x02000800
 *   mov r2, #0x11
 *   mov r3, #0x22
 *   strd r2, [r4]
 *   ldrd r6, [r4]
 *   b .
 *   .ltorg
 */
static const uint32_t P_ldrd[] = {0xE59F4010, 0xE3A02011, 0xE3A03022, 0xE1C420F0, 0xE1C460D0, 0xEAFFFFFE, 0x02000800};

/* blx_reg, ARM em 0x02000000:
 *   ldr r3, =0x02000101
 *   blx r3
 *   mov r1, #5
 *   b .
 *   .ltorg
 */
static const uint32_t P_blx_reg[] = {0xE59F3008, 0xE12FFF33, 0xE3A01005, 0xEAFFFFFE, 0x02000101};

/* blx_reg_thumb, Thumb em 0x02000100:
 *   movs r0, #7
 *   bx lr
 */
static const uint16_t P_blx_reg_thumb[] = {0x2007, 0x4770};

/* blx_imm, ARM em 0x02000000:
 *   blx 0x02000100
 *   mov r1, #9
 *   b .
 */
static const uint32_t P_blx_imm[] = {0xFA00003E, 0xE3A01009, 0xEAFFFFFE};

/* blx_thumb_to_arm, Thumb em 0x02000000:
 *   blx 0x02000100
 *   movs r2, #3
 *   here:
 *   b here
 */
static const uint16_t P_blx_thumb_to_arm[] = {0xF000, 0xE87E, 0x2203, 0xE7FE};

/* blx_thumb_to_arm_target, ARM em 0x02000100:
 *   mov r0, #42
 *   bx lr
 */
static const uint32_t P_blx_thumb_to_arm_target[] = {0xE3A0002A, 0xE12FFF1E};

/* ldr_pc, ARM em 0x02000000:
 *   ldr r0, =0x02000800
 *   ldr pc, [r0]
 *   .ltorg
 */
static const uint32_t P_ldr_pc[] = {0xE59F0000, 0xE590F000, 0x02000800};

/* thumb_pop_pc, Thumb em 0x02000000:
 *   ldr r0, =0x02000800
 *   mov sp, r0
 *   pop {pc}
 *   .ltorg
 */
static const uint16_t P_thumb_pop_pc[] = {0x4801, 0x4685, 0xBD00, 0xBF00, 0x0800, 0x0200};

/* arm_target, ARM em 0x02000200:
 *   mov r5, #77
 *   b .
 */
static const uint32_t P_arm_target[] = {0xE3A0504D, 0xEAFFFFFE};

/* ldm_wb, ARM em 0x02000000:
 *   ldr r0, =0x02000800
 *   .word 0xE8B00003
 *   b .
 *   .ltorg
 */
static const uint32_t P_ldm_wb[] = {0xE59F0004, 0xE8B00003, 0xEAFFFFFE, 0x02000800};

/* stm_wb, ARM em 0x02000000:
 *   ldr r1, =0x02000800
 *   mov r0, #0x55
 *   stmia r1!, {r0, r1}
 *   mov r2, r1
 *   b .
 *   .ltorg
 */
static const uint32_t P_stm_wb[] = {0xE59F100C, 0xE3A00055, 0xE8A10003, 0xE1A02001, 0xEAFFFFFE, 0x02000800};

/* ldrh_odd, ARM em 0x02000000:
 *   ldr r4, =0x02000801
 *   ldrh r0, [r4]
 *   ldrsh r1, [r4]
 *   b .
 *   .ltorg
 */
static const uint32_t P_ldrh_odd[] = {0xE59F4008, 0xE1D400B0, 0xE1D410F0, 0xEAFFFFFE, 0x02000801};

/* add_loop, ARM em 0x02000000:
 *   mov r0, #0
 *   mov r1, #10
 *   loop:
 *   add r0, r0, r1
 *   subs r1, r1, #1
 *   bne loop
 *   b .
 */
static const uint32_t P_add_loop[] = {0xE3A00000, 0xE3A0100A, 0xE0800001, 0xE2511001, 0x1AFFFFFC, 0xEAFFFFFE};

/* cp15_tcm, ARM em 0x02000000:
 *   ldr r0, =0x0080000a
 *   mcr p15, 0, r0, c9, c1, 0
 *   mov r0, #0x20
 *   mcr p15, 0, r0, c9, c1, 1
 *   mrc p15, 0, r1, c9, c1, 0
 *   mrc p15, 0, r2, c0, c0, 0
 *   b .
 *   .ltorg
 */
static const uint32_t P_cp15_tcm[] = {0xE59F0014, 0xEE090F11, 0xE3A00020, 0xEE090F31, 0xEE191F11, 0xEE102F10, 0xEAFFFFFE, 0x0080000A};

/* wfi, ARM em 0x02000000:
 *   mov r0, #0
 *   mcr p15, 0, r0, c7, c0, 4
 *   mov r1, #1
 *   b .
 */
static const uint32_t P_wfi[] = {0xE3A00000, 0xEE070F90, 0xE3A01001, 0xEAFFFFFE};

/* irq_handler, ARM em 0x02000400:
 *   mov r1, #1
 *   ldr r2, =0x02000F00
 *   ldr r3, [r2]
 *   add r3, r3, r1
 *   str r3, [r2]
 *   ldr r0, =0x04000214
 *   mov r1, #1
 *   str r1, [r0]
 *   bx lr
 *   .ltorg
 */
static const uint32_t P_irq_handler[] = {0xE3A01001, 0xE59F2018, 0xE5923000, 0xE0833001, 0xE5823000, 0xE59F000C, 0xE3A01001, 0xE5801000, 0xE12FFF1E, 0x02000F00, 0x04000214};

/* idle, ARM em 0x02000000:
 *   mov r0, #0
 *   b .
 */
static const uint32_t P_idle[] = {0xE3A00000, 0xEAFFFFFE};

/* swi_intrwait, ARM em 0x02000000:
 *   mov r0, #1
 *   mov r1, #1
 *   swi #0x040000
 *   mov r5, #99
 *   b .
 */
static const uint32_t P_swi_intrwait[] = {0xE3A00001, 0xE3A01001, 0xEF040000, 0xE3A05063, 0xEAFFFFFE};

/* boot9, ARM em 0x02000800:
 *   ldr r0, =0x02000F00
 *   ldr r1, =0x12345678
 *   str r1, [r0]
 *   b .
 *   .ltorg
 */
static const uint32_t P_boot9[] = {0xE59F0008, 0xE59F1008, 0xE5801000, 0xEAFFFFFE, 0x02000F00, 0x12345678};

/* boot7, ARM em 0x02380000:
 *   ldr r0, =0x02000F04
 *   ldr r1, =0x9ABCDEF0
 *   str r1, [r0]
 *   b .
 *   .ltorg
 */
static const uint32_t P_boot7[] = {0xE59F0008, 0xE59F1008, 0xE5801000, 0xEAFFFFFE, 0x02000F04, 0x9ABCDEF0};

/* ldm_empty, ARM em 0x02000000:
 *   ldr r2, =0x02000A00
 *   .word 0xE8B20000
 *   mov r5, #1
 *   b .
 *   .ltorg
 */
static const uint32_t P_ldm_empty[] = {0xE59F2008, 0xE8B20000, 0xE3A05001, 0xEAFFFFFE, 0x02000A00};

/* stm_empty, ARM em 0x02000000:
 *   ldr r2, =0x02000B00
 *   .word 0xE8A20000
 *   b .
 *   .ltorg
 */
static const uint32_t P_stm_empty[] = {0xE59F2004, 0xE8A20000, 0xEAFFFFFE, 0x02000B00};
