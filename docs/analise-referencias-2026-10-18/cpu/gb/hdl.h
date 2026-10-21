/* Progresso de um HDMA de HBlank linha a linha, compartilhado pelo executor do mGBA e pelo do nosso motor. Um programa em WRAM (0xC800) configura a fonte (0xC000, blocos de 16
 * bytes com o valor k+1) e o destino (0x9800, banco 0), espera LY == HD_L e escreve HDMA5 = 0x80 | (HD_N - 1) (HD_HB=0: transferência geral); depois só gira num laço. O harness anda
 * por instrução e, a cada mudança de LY, anota LY, o valor de HDMA5 e quantos blocos já chegaram à VRAM. */
#ifndef HDL_H
#define HDL_H
#include <stdint.h>
#include <stdlib.h>
static int hd_prog(uint8_t *p, int l, int n, int hb) {
  int i = 0;
  p[i++] = 0x3E; p[i++] = 0xC0; p[i++] = 0xE0; p[i++] = 0x51;   /* ld a,0xC0 ; ldh (51),a */
  p[i++] = 0x3E; p[i++] = 0x00; p[i++] = 0xE0; p[i++] = 0x52;   /* ld a,0 ; ldh (52),a */
  p[i++] = 0x3E; p[i++] = 0x98; p[i++] = 0xE0; p[i++] = 0x53;   /* ld a,0x98 ; ldh (53),a */
  p[i++] = 0x3E; p[i++] = 0x00; p[i++] = 0xE0; p[i++] = 0x54;   /* ld a,0 ; ldh (54),a */
  int w = i;
  p[i++] = 0xF0; p[i++] = 0x44;                                 /* wait: ldh a,(44) */
  p[i++] = 0xFE; p[i++] = (uint8_t)l;                           /* cp l */
  p[i++] = 0x20; p[i++] = (uint8_t)(w - (i + 1));               /* jr nz,wait */
  p[i++] = 0x3E; p[i++] = (uint8_t)((hb ? 0x80 : 0) | (n - 1)); p[i++] = 0xE0; p[i++] = 0x55; /* ld a,mode|n-1 ; ldh (55),a */
  int e = i; p[i++] = 0x18; p[i++] = (uint8_t)(e - (i + 1));    /* end: jr end */
  return i;
}
#endif
