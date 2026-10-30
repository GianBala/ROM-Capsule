/* Estado interno da GPU (PICA200) em software; só pica.c e pica_light.c enxergam isto. */
#ifndef PICA_H
#define PICA_H
#include "n3ds.h"

/* uma unidade de textura já resolvida para o desenho atual (endereço no host, formato, repetição) e o último bloco ETC1 decodificado */
typedef struct { const uint8_t *base; int w, h, fmt, ws, wt; bool linear; uint32_t border, ekey, ecol[16]; uint32_t *pix; uint8_t *tvalid; uint32_t pix_cap, tv_cap; } TexU; /* pix/tvalid: cache de blocos 8x8 já decodificados para RGBA */

/* um estágio do combinador de textura já decodificado dos registradores */
typedef struct { uint8_t rs[3], as[3], ro[3], ao[3], rop, aop, rscale, ascale, cst[4]; bool updc, upda; } TevCfg;

enum { PICA_MAX_WORKERS = 8 };
/* o estado mutável de uma thread de rasterização: o cache de texturas e a contagem de fragmentos */
typedef struct { TexU tu[3]; uint32_t frags; } Worker;

typedef struct Pica {
  uint32_t regs[0x300];           /* registradores internos do GPU, escritos pelas listas de comandos */
  uint32_t vcode[512], vdesc[128]; /* programa e descritores de operando do shader de vértices */
  float fconst[96][4];            /* uniformes de ponto flutuante c0..c95 */
  float fixed[12][4], imm[4];     /* atributos fixos e o modo imediato */
  float imm_attr[16][4];          /* modo imediato: os atributos do vértice que está chegando, pelos registradores 0x232 (índice 15) e 0x233 a 0x235 */
  float imm_cv[3][36];            /* e os últimos vértices já processados (o tamanho de um CV de pica.c) */
  int imm_cnt, imm_nv, imm_tri;   /* atributos recebidos do vértice atual, vértices guardados e triângulos já emitidos na tira */
  uint32_t vbool, vint[4], entry;
  uint32_t fu_idx, fu_n, fu_buf[4], code_idx, desc_idx, fixed_idx, fixed_n, fixed_buf[3];
  bool fu_f32;
  TexU tu[3];                     /* preparadas no início de cada desenho */
  bool tev_skip[6];               /* estágios que só repassam o resultado do anterior */
  TevCfg tev[6];
  uint8_t tex_used;               /* bits das unidades de textura que algum estágio ativo lê */
  uint8_t tev_fast;               /* 0 = geral; 1 = só a textura 0; 2 = textura 0 vezes a cor do vértice; 3 = só a cor do vértice (os casos dos desenhos de interface) */
  Worker wk[PICA_MAX_WORKERS];
  void *tris;                     /* triângulos recortados do desenho atual (SV, em pica.c) */
  uint32_t ntris, tris_cap;
  bool blend_std;                 /* mistura padrão (alfa da fonte e 1 - alfa, equação soma) ligada: permite atalhos para alfa 0 e 255 */
  uint32_t frags; /* estatísticas desde a última transferência de exibição (traço) */
} Pica;

float f24_to_f32(uint32_t v);
float f31_to_f32(uint32_t v);
#endif
