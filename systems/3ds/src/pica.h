/* Estado interno da GPU (PICA200) em software; só pica.c e pica_light.c enxergam isto. */
#ifndef PICA_H
#define PICA_H
#include "n3ds.h"

/* uma textura já decodificada para RGBA; vale enquanto o conteúdo da memória tiver o mesmo resumo (hash), conferido uma vez por lista de comandos */
typedef struct { const uint8_t *base; uint32_t bytes; int w, h, fmt, levels; uint64_t hash; uint32_t epoch, texels; uint32_t *pix; } TexEnt;

/* um estágio do combinador de textura já decodificado dos registradores */
typedef struct { uint8_t rs[3], as[3], ro[3], ao[3], rop, aop, rscale, ascale, cst[4], nin; bool updc, upda; } TevCfg; /* nin: quantos operandos as operações leem */

enum { PICA_MAX_STRIPS = 64, PICA_TEX_SLOTS = 2048 };
typedef struct { uint32_t frags; uint64_t ns; } Worker; /* de uma faixa de linhas: fragmentos escritos e o tempo (--tempos) */

/* uma instrução de shader já decodificada: cada operando com o registrador, o índice relativo, a permutação dos componentes e o sinal */
typedef struct { uint8_t reg, idx, sw[4]; bool plain; uint32_t neg; } ShSrc; /* plain: xyzw, sem permutação */
typedef struct { uint8_t op, dst, kind, num; uint16_t to; bool full; uint8_t wm; uint32_t ins; int32_t mask[4]; ShSrc s[3]; } ShOp; /* wm: a máscara de escrita, com x no bit 0 */

/* Um programa de shader decodificado. Os jogos trocam de programa dezenas de vezes por cena, sempre entre os mesmos: cada um é decodificado uma vez e fica guardado pelo resumo do conteúdo. */
typedef struct { uint64_t key; uint32_t top, cap, used, held; ShOp *ops; } ShProg; /* top: uma posição depois da última instrução; used: a última vez em que foi pedido; held: a rodada que o segura (sh_release) */

/* uma unidade de shader (a de vértices e a de geometria são iguais): programa, descritores de operando, uniformes e o estado das escritas que os carregam */
typedef struct { float fconst[96][4]; uint32_t bools, ints[4], entry; } ShUni; /* os uniformes de ponto flutuante c0..c95, os booleanos, os inteiros e o ponto de entrada: o que muda de um desenho para outro */
typedef struct {
  uint32_t code[4096], desc[128];
  union { struct { float fconst[96][4]; uint32_t bools, ints[4], entry; }; ShUni uni; };
  uint32_t fu_idx, fu_n, fu_buf[4], code_idx, desc_idx;
  bool fu_f32, dirty;             /* dirty: o programa ou os descritores mudaram desde a última decodificação */
  uint32_t code_top;              /* uma posição depois da última instrução já escrita */
  const ShProg *prog; uint64_t key; /* o programa atual (sh_prepare) */
} ShUnit;

/* os parâmetros de uma luz já decodificados dos registradores (pica_light_prepare), para não refazer a conversão de ponto flutuante a cada fragmento */
typedef struct {
  int num;                        /* o número da luz (o registrador de permutação 0x1D9 diz qual vem em cada posição) */
  bool dir, two, geo0, geo1, dist_off, spot_on, shadow;
  float lv[3], da[2], spot[3], c0[3], c1[3], cd[3], ca[3]; /* posição ou direção, atenuação (deslocamento e escala), direção do spot e as quatro cores */
} LightC;

typedef struct { bool on, abs; int in; float scale; } LutUse; /* como uma tabela é consultada: qual produto escalar a indexa, se só pela parte positiva, e a escala do resultado */

/* tudo o que a iluminação de um desenho usa */
typedef struct {
  int n, config;
  LightC c[8];
  float ga[3];                    /* a cor ambiente global */
  LutUse d0, d1, fr, rr, rg, rb, sp;
  bool fr_d, fr_s, hi_clamp;      /* o Fresnel no alfa da difusa e no da especular; sem brilho onde a luz não bate */
  int bump, bump_tex, sh_tex;     /* 0 = sem mapa, 1 = de normais, 2 = de tangentes; as unidades de textura do mapa e da sombra */
  bool renorm, shadow, sh_pri, sh_sec, sh_inv, sh_alpha;
  const float (*lut)[256][2];     /* as 24 tabelas: valor e diferença até a próxima entrada */
} LightS;

/* a textura procedural (registradores 0xA8 a 0xB7) */
typedef struct {
  uint32_t cfg;
  int coord, filter, width, offset;
  float amp[2], phase[2], freq[2], noise[128][2], cmap[128][2], amap[128][2];
  uint32_t color[256], diff[256];
} ProcS;

typedef struct Pica {
  uint32_t regs[0x300];           /* registradores internos do GPU, escritos pelas listas de comandos */
  ShUnit vs, gs;                  /* o shader de vértices (registradores 0x2B0 a 0x2DD) e o de geometria (0x280 a 0x2AD) */
  float fixed[12][4], imm[4];     /* atributos fixos e o modo imediato */
  float imm_attr[16][4];          /* modo imediato: os atributos do vértice que está chegando, pelos registradores 0x232 (índice 15) e 0x233 a 0x235 */
  float imm_cv[3][36];            /* e os últimos vértices já processados (cabe um CV de pica.c) */
  int imm_cnt, imm_nv, imm_tri;   /* atributos recebidos do vértice atual, vértices guardados e triângulos já emitidos na tira */
  uint32_t fixed_idx, fixed_n, fixed_buf[3];
  bool jump;                      /* escreveram em CMDBUF_JUMP: o executor de listas troca para o buffer em jump_pa (físico) com jump_size bytes */
  uint32_t jump_pa, jump_size;
  uint32_t *vmap, vgen;           /* desenhos com índices: em que posição cada vértice já foi processado (marca do desenho e posição) */
  Worker wk[PICA_MAX_STRIPS];
  struct Mid *mid;                /* o quadro extra: as duas últimas cenas (pica_mid.h) */
  uint8_t extra;                  /* n->hr_extra nesta lista */
  struct RQueue *q;               /* os desenhos à espera de rasterização (pica_rast.h) */
  TexEnt *tex;                    /* o cache de texturas: PICA_TEX_SLOTS posições, por espalhamento */
  uint32_t tex_n, epoch;          /* posições em uso e a lista de comandos atual */
  size_t tex_texels;
  bool light_dirty, lut_dirty, fog_dirty, proc_dirty; /* mudou desde a última cópia para a fila */
  uint32_t fog_raw[128], pt_noise[128], pt_cmap[128], pt_amap[128], pt_color[256], pt_diff[256]; /* tabelas da névoa e da textura procedural, como o jogo as escreveu */
  uint32_t light_lut[24][256];    /* tabelas da iluminação por fragmento (pica_light.c): D0, D1, Fresnel, reflexão RGB, spot e atenuação de cada luz */
  bool light_on;                  /* iluminação por fragmento ligada neste desenho */
  LightS ls;                      /* a iluminação decodificada dos registradores (pica_light_prepare) */
  float lutf[24][256][2];         /* e as tabelas dela, já em ponto flutuante */
  uint32_t frags; /* estatísticas desde a última transferência de exibição (traço) */
  uint64_t tot_frags, tot_draws; /* totais da execução (--tempos) */
  bool hires;                     /* há um espelho em alta resolução (n->hr): os triângulos que não cobrem nenhum centro de pixel também vão para a fila */
} Pica;

float f24_to_f32(uint32_t v);
void pica_tex_decode(const N3DS *n, const uint8_t *src, int w, int h, int fmt, uint32_t *dst); /* uma textura em RGBA, a linha 0 embaixo; as grandes são repartidas entre as threads */
uint64_t pica_mem_hash(const uint8_t *p, uint32_t n); /* o resumo com que o cache de texturas confere a memória */
float f16_to_f32(uint32_t v);
/* iluminação por fragmento (pica_light.c): ligada, escrita das tabelas e as cores difusa (out[0..3]) e especular (out[4..7]) de um fragmento */
bool pica_light_enabled(const Pica *g);
void pica_light_prepare(Pica *g); /* decodifica os registradores das luzes: chamar antes de pica_light_frag e depois de mudar qualquer registrador de luz */
void pica_light_lut_write(Pica *g, uint32_t val);
void pica_light_frag(const Pica *g, const float quat[4], const float view[3], uint8_t out[8]);
float f31_to_f32(uint32_t v);
/* para os testes: roda o shader de vértices (programa, descritores e uniformes em g->vs) com as entradas v0..v15 e devolve as saídas o0..o15 */
void pica_run_vs(Pica *g, const float in[16][4], float out[16][4]);
#endif
