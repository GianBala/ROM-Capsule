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
typedef struct { TexU tu[3]; uint32_t frags; uint64_t ns; } Worker; /* ns: o tempo da última faixa (--tempos) */

/* uma unidade de shader (a de vértices e a de geometria são iguais): programa, descritores de operando, uniformes e o estado das escritas que os carregam */
typedef struct {
  uint32_t code[4096], desc[128];
  float fconst[96][4];            /* uniformes de ponto flutuante c0..c95 */
  uint32_t bools, ints[4], entry;
  uint32_t fu_idx, fu_n, fu_buf[4], code_idx, desc_idx;
  bool fu_f32;
} ShUnit;

/* os parâmetros de uma luz já decodificados dos registradores (pica_light_prepare), para não refazer a conversão de ponto flutuante a cada fragmento */
typedef struct {
  int num;                        /* o número da luz (o registrador de permutação 0x1D9 diz qual vem em cada posição) */
  bool dir, two, geo0, geo1, dist_off;
  float lv[3], da[2], spot[3], c0[3], c1[3], cd[3], ca[3]; /* posição ou direção, atenuação (deslocamento e escala), direção do spot e as quatro cores */
} LightC;

typedef struct Pica {
  uint32_t regs[0x300];           /* registradores internos do GPU, escritos pelas listas de comandos */
  ShUnit vs, gs;                  /* o shader de vértices (registradores 0x2B0 a 0x2DD) e o de geometria (0x280 a 0x2AD) */
  float fixed[12][4], imm[4];     /* atributos fixos e o modo imediato */
  float imm_attr[16][4];          /* modo imediato: os atributos do vértice que está chegando, pelos registradores 0x232 (índice 15) e 0x233 a 0x235 */
  float imm_cv[3][36];            /* e os últimos vértices já processados (o tamanho de um CV de pica.c) */
  int imm_cnt, imm_nv, imm_tri;   /* atributos recebidos do vértice atual, vértices guardados e triângulos já emitidos na tira */
  uint32_t fixed_idx, fixed_n, fixed_buf[3];
  uint32_t rt_lo[16], rt_hi[16];  /* intervalos de VRAM física já usados como alvo de renderização (cor e profundidade): um endereço dentro deles é VRAM, nunca virtual linear */
  int rt_n;
  bool jump;                      /* escreveram em CMDBUF_JUMP: o executor de listas troca para o buffer em jump_pa (físico) com jump_size bytes */
  uint32_t jump_pa, jump_size;
  TexU tu[3];                     /* preparadas no início de cada desenho */
  bool tev_skip[6];               /* estágios que só repassam o resultado do anterior */
  TevCfg tev[6];
  uint8_t tex_used;               /* bits das unidades de textura que algum estágio ativo lê */
  uint8_t tev_fast;               /* 0 = geral; 1 = só a textura 0; 2 = textura 0 vezes a cor do vértice; 3 = só a cor do vértice (os casos dos desenhos de interface) */
  Worker wk[PICA_MAX_WORKERS];
  void *tris;                     /* triângulos recortados do desenho atual (SV, em pica.c) */
  uint32_t ntris, tris_cap;
  uint32_t light_lut[24][256];    /* tabelas da iluminação por fragmento (pica_light.c): D0, D1, Fresnel, reflexão RGB, spot e atenuação de cada luz */
  bool light_on;                  /* iluminação por fragmento ligada neste desenho */
  LightC lc[8];                   /* os parâmetros das luzes deste desenho, na ordem de uso */
  int lc_n;
  float lc_ga[3];                 /* a cor ambiente global */
  bool blend_std;                 /* mistura padrão (alfa da fonte e 1 - alfa, equação soma) ligada: permite atalhos para alfa 0 e 255 */
  uint32_t frags; /* estatísticas desde a última transferência de exibição (traço) */
  uint64_t tot_frags, tot_draws; /* totais da execução (--tempos) */
} Pica;

float f24_to_f32(uint32_t v);
/* iluminação por fragmento (pica_light.c): ligada, escrita das tabelas e as cores difusa (out[0..3]) e especular (out[4..7]) de um fragmento */
bool pica_light_enabled(const Pica *g);
void pica_light_prepare(Pica *g); /* decodifica os registradores das luzes: chamar antes de pica_light_frag e depois de mudar qualquer registrador de luz */
void pica_light_lut_write(Pica *g, uint32_t val);
void pica_light_frag(const Pica *g, const float quat[4], const float view[3], uint8_t out[8]);
float f31_to_f32(uint32_t v);
/* para os testes: roda o shader de vértices (programa, descritores e uniformes em g->vs) com as entradas v0..v15 e devolve as saídas o0..o15 */
void pica_run_vs(Pica *g, const float in[16][4], float out[16][4]);
#endif
