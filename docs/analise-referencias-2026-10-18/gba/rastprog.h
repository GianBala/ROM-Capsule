/* Programa de efeito raster do GBA, compartilhado pelo executor do mGBA e pelo do nosso motor (mesmo código de máquina, mesma IWRAM).
 * Roda a partir de 0x03000040, depois de um trenó de 16 NOPs em 0x03000000 (ARM, 1 ciclo por busca; RASPH_M e RASPH_O escolhem quantos NOPs executar antes, para alinhar a fase do laço dos dois lados): espera VCOUNT mudar, gasta X ciclos no temporizador 0 (16,78 MHz) e escreve linha*K em ENDEREÇO
 * (meia-palavra, ou palavra com RAST_WORD). Valor escrito = ((linha*K) & M) | C. Parâmetros em 0x03000100: [0]=ENDEREÇO, [4]=K, [8]=X, [12]=M, [16]=C. O resultado é o que o jogo veria com uma escrita feita
 * X ciclos depois do começo de cada linha: a imagem mostra em qual linha cada escrita passou a valer. */
#ifndef RASTPROG_H
#define RASTPROG_H
#include <stdint.h>
#include <stdlib.h>
#define RAST_PARAMS 0x03000100u
#define RAST_WORD 1
static int rast_prog(uint32_t *w, int flags) {
  int n = 0, wl, ww, bwl, bww;
  w[n++] = 0xE3A00404;                 /* mov r0,#0x04000000 */
  w[n++] = 0xE3A09404; w[n++] = 0xE2899C01; /* mov r9,#0x04000000 ; add r9,r9,#0x100  (TM0CNT_L) */
  w[n++] = 0xE3A06403; w[n++] = 0xE2866C01; /* mov r6,#0x03000000 ; add r6,r6,#0x100  (parâmetros) */
  w[n++] = 0xE5965000;                 /* ldr r5,[r6]      endereço */
  w[n++] = 0xE596B004;                 /* ldr r11,[r6,#4]  K */
  w[n++] = 0xE596A008;                 /* ldr r10,[r6,#8]  X */
  w[n++] = 0xE596C00C;                 /* ldr r12,[r6,#12] M */
  w[n++] = 0xE596E010;                 /* ldr r14,[r6,#16] C */
  w[n++] = 0xE3A01080;                 /* mov r1,#0x80 */
  w[n++] = 0xE1C910B2;                 /* strh r1,[r9,#2]  temporizador 0 ligado, prescaler 1 */
  w[n++] = 0xE1D020B6;                 /* ldrh r2,[r0,#6]  VCOUNT */
  wl = n; w[n++] = 0xE1D010B6;         /* wl: ldrh r1,[r0,#6] */
  w[n++] = 0xE1510002;                 /* cmp r1,r2 */
  bwl = n; w[n++] = 0;                 /* beq wl */
  w[n++] = 0xE1D930B0;                 /* ldrh r3,[r9] */
  w[n++] = 0xE1A02001;                 /* mov r2,r1 */
  ww = n; w[n++] = 0xE1D970B0;         /* ww: ldrh r7,[r9] */
  w[n++] = 0xE0478003;                 /* sub r8,r7,r3 */
  w[n++] = 0xE1A08808; w[n++] = 0xE1A08828; /* mov r8,r8,lsl#16 ; mov r8,r8,lsr#16 */
  w[n++] = 0xE1580000 | 10;            /* cmp r8,r10 */
  bww = n; w[n++] = 0;                 /* bcc ww */
  w[n++] = 0xE0040B91;                 /* mul r4,r1,r11 */
  w[n++] = 0xE004400C;                 /* and r4,r4,r12 */
  w[n++] = 0xE184400E;                 /* orr r4,r4,r14 */
  w[n++] = (flags & RAST_WORD) ? 0xE5854000 : 0xE1C540B0; /* str r4,[r5]  ou  strh r4,[r5] */
  { int b = n++; w[b] = 0xEA000000 | (((wl - (b + 2)) & 0xFFFFFF)); }      /* b wl */
  w[bwl] = 0x0A000000 | (((wl - (bwl + 2)) & 0xFFFFFF));                   /* beq wl */
  w[bww] = 0x3A000000 | (((ww - (bww + 2)) & 0xFFFFFF));                   /* bcc ww */
  return n;
}
#endif
