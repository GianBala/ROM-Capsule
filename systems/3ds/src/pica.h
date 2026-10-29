/* Estado interno da GPU (PICA200) em software; só pica.c e pica_light.c enxergam isto. */
#ifndef PICA_H
#define PICA_H
#include "n3ds.h"

/* uma unidade de textura já resolvida para o desenho atual (endereço no host, formato, repetição) e o último bloco ETC1 decodificado */
typedef struct { const uint8_t *base; int w, h, fmt, ws, wt; bool linear; uint32_t border, ekey, ecol[16]; } TexU;

/* um estágio do combinador de textura já decodificado dos registradores */
typedef struct { uint8_t rs[3], as[3], ro[3], ao[3], rop, aop, rscale, ascale, cst[4]; bool updc, upda; } TevCfg;

typedef struct Pica {
  uint32_t regs[0x300];           /* registradores internos do GPU, escritos pelas listas de comandos */
  uint32_t vcode[512], vdesc[128]; /* programa e descritores de operando do shader de vértices */
  float fconst[96][4];            /* uniformes de ponto flutuante c0..c95 */
  float fixed[12][4], imm[4];     /* atributos fixos e o modo imediato */
  uint32_t vbool, vint[4], entry;
  uint32_t fu_idx, fu_n, fu_buf[4], code_idx, desc_idx, fixed_idx, fixed_n, fixed_buf[3];
  bool fu_f32;
  TexU tu[3];                     /* preparadas no início de cada desenho */
  bool tev_skip[6];               /* estágios que só repassam o resultado do anterior */
  TevCfg tev[6];
  uint8_t tex_used;               /* bits das unidades de textura que algum estágio ativo lê */
  uint32_t frags, tris; /* estatísticas desde a última transferência de exibição (traço) */
} Pica;

float f24_to_f32(uint32_t v);
float f31_to_f32(uint32_t v);
#endif
