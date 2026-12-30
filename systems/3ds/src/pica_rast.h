/* O que a montagem de primitivas (pica.c) entrega ao rasterizador (pica_rast.inc): cada desenho vira um estado autossuficiente e os triângulos dele já projetados; os desenhos de um mesmo
 * alvo se acumulam numa fila, e as faixas de linhas rodam todos eles, na ordem, cada uma numa thread. */
#ifndef PICA_RAST_H
#define PICA_RAST_H
#include "pica_sh.h"

typedef struct { uint8_t *color, *depth; uint32_t w, h; int cfmt, dfmt, cbytes; bool flip; } FB;

/* os atributos interpolados, nesta ordem em Tri.a0/d1/d2 (os dois últimos são só para fechar grupos de 4) */
enum { A_COL = 0, A_T0 = 4, A_T1 = 6, A_T2 = 8, A_TW = 10, A_Q = 11, A_V = 15, A_N = 20 };

/* uma unidade de textura do desenho: a imagem já decodificada (RGBA, R no byte baixo, linha 0 = a de baixo), com os níveis um depois do outro */
typedef struct {
  const uint32_t *pix[6];         /* a imagem; no mapa cúbico, as seis faces (+x, -x, +y, -y, +z, -z) */
  uint32_t border, off[8];        /* o começo de cada nível, em texels */
  int w, h, ws, wt, type;         /* type: 0 = 2D, 1 = cubo, 2 = sombra 2D, 3 = projeção, 4 = sombra em cubo, 5 = desligada */
  int lmin, lmax;                 /* níveis que o desenho pode usar */
  bool mag, min, mip;             /* filtro linear na ampliação, na redução e entre níveis */
  float bias;                     /* deslocamento do nível */
  const uint8_t *src; uint64_t hash; uint32_t bytes; int fmt, nlev; /* de onde a imagem (a face 0) veio, o resumo dela e quantos níveis tem: só o espelho em alta resolução usa */
} RTex;

typedef struct {
  FB fb;
  RTex tex[3];
  TevCfg tev[6];
  bool tev_skip[6];
  uint32_t tev_buf;               /* a cor inicial do buffer do combinador */
  uint8_t tex_used;               /* bits 0-2: as unidades que alguém lê; bit 3: a textura procedural */
  uint8_t coord2;                 /* qual coordenada a unidade 2 usa (1 ou 2) */
  bool need_col, light_on, wbuf, zfloat; /* zfloat: a profundidade do fragmento é usada (teste, escrita, névoa ou sombra) */
  const LightS *light;
  const ProcS *proc;
  const float (*fog)[2];          /* NULL = sem névoa */
  bool fog_flip;
  uint32_t fog_col;
  bool shadow_out;                /* o alvo é um mapa de sombras (0x100, modo 3) */
  float sh_const, sh_lin;
  int32_t sh_bias;
  bool sh_ortho;
  bool at_on, dt_on, st_on, wdepth, wsten, blend, blend_std, scis_out;
  uint8_t at_f, at_ref, dt_f, st_f, st_ref, st_rm, st_wm, st_op[3];
  uint8_t bf[4], beq[2], logic;   /* bf: fator da fonte e do destino da cor, e os do alfa */
  uint32_t bconst, cmask;         /* a cor constante e a máscara de escrita (um byte por canal) */
  int ex0, ey0, ex1, ey1;         /* o retângulo que o recorte "só fora" deixa de fora */
  int cx0, cy0, cx1, cy1;         /* os pixels que o desenho pode tocar (alvo, janela e recorte) */
} RState;

/* A posição dos vértices é arredondada para 1/SUBPX de pixel. Com 1/16, onde um vértice de uma malha cai no meio da aresta de outra, o arredondamento abria frestas: pontinhos escuros nas emendas do
 * chão do Sun e do Ultra Sun. Mais que isto não cabe: num triângulo de 1026 x 1026 pixels a função de aresta chega a 2^30. */
enum { SUBPX_BITS = 10, SUBPX = 1 << SUBPX_BITS };
typedef struct {
  int32_t x[3], y[3];             /* em 1/SUBPX de pixel */
  float fx[3], fy[3];             /* a posição sem arredondar, em pixels (alta resolução) */
  int16_t x0, x1, y0, y1;         /* os pixels que a caixa cobre, já cortada pelo alvo, pela janela e pelo recorte */
  uint32_t st;                    /* o estado, na fila */
  float inv;                      /* SUBPX / (dobro da área) */
  float z[3], w[3];               /* profundidade e 1/w */
  bool persp, flat;               /* precisa de correção de perspectiva; a cor é a mesma nos três vértices */
  float a0[A_N], d1[A_N], d2[A_N]; /* os atributos no vértice 0 e as diferenças para os outros dois */
} Tri;

/* uma lista de triângulos que cresce, e um trecho de uma */
typedef struct { Tri *t; uint32_t n, cap; uint64_t area; } TriList;
typedef struct { const Tri *t; uint32_t n; } TriSeg;

/* um vértice em coordenadas de recorte com os atributos na ordem acima, a projeção na tela e os planos de que está fora (bits PL_*; o bit PL_N marca uma projeção sem uso) */
typedef struct { float p[4], a[A_N], x, y; uint32_t out; } CV;

/* os desenhos à espera de rasterização */
typedef struct RQueue {
  RState *st;
  Tri *tri;
  uint32_t nst, cst, ntri, ctri;
  /* os mesmos desenhos no meio do caminho até a cena anterior (pica_mid.h), quando `extra`: só o espelho em alta resolução os usa. Um trecho por desenho, na ordem deles; `nmid`: a soma */
  bool extra;
  TriSeg *mid; uint32_t nseg, nmid;
  struct MidJob *job; uint32_t njob, cjob; /* o que falta montar: queue_flush monta todos de uma vez, repartidos entre as threads */
  uint64_t area;                  /* a soma das áreas das caixas: o trabalho estimado */
  /* os desenhos cujos vértices ainda não foram processados (vtx_run, em pica.c), na ordem deles; os índices de todos ficam em `vidx` */
  struct VtxDraw *vd; uint32_t nvd, cvd, vtri; /* vtri: quantos triângulos eles podem dar */
  uint32_t *vidx; uint32_t nvidx, cvidx;
  CV *vcv; uint32_t cvcv;
  struct VtxPart *part; uint32_t cpart;
  TriList *vout; uint32_t cvout;
  Tri *old; uint32_t cold;        /* a lista que `tri` substituiu: a memória serve à próxima */
  int16_t (*rows)[2]; uint32_t nrows, crows; /* as linhas (y0, y1) dos primeiros `nrows` triângulos: cada faixa procura os seus aqui, sem passar pela lista, 60 vezes maior */
  LightS **light; uint32_t nlight, clight;
  float (**lut)[256][2]; uint32_t nlut, clut;
  ProcS **proc; uint32_t nproc, cproc;
  float (**fog)[2]; uint32_t nfog, cfog;
} RQueue;

/* ------------------------------------------------------------------ vértices */
/* o que a projeção usa dos registradores, decodificado uma vez por desenho */
typedef struct { float hw, hh, vx, vy, zs, zo, user[4]; int x0, y0, x1, y1, cull; bool uclip; uint32_t st; } Asm;
enum { PL_W, PL_NEAR, PL_FAR, PL_USER, PL_X0, PL_X1, PL_Y0, PL_Y1, PL_N };
/* de onde sai cada um dos 24 primeiros valores de um CV: o componente (registrador de saída * 4 + componente) do shader, ou as constantes 1 e 0 */
enum { CV_ONE = 64, CV_ZERO = 65 };
typedef struct { uint8_t src[24]; } CvMap;

typedef struct {
  void (*strip)(const RQueue *q, int y0, int y1, Worker *w); /* rasteriza as linhas y0 a y1 - 1 de todos os triângulos da fila */
  void (*light1)(const LightS *l, const float quat[4], const float view[3], uint8_t out[8]);
  /* o shader de vértices de 8 vértices de uma vez, [registrador][componente][vértice] (alinhados em 32 bytes); false = os vértices tomaram caminhos diferentes e `out` não vale */
  bool (*sh8)(const ShProg *p, const ShUni *c, const float in[16][4][8], float out[16][4][8]);
  void (*cv8)(const CvMap *m, const Asm *a, const float out[16][4][8], CV *cv, int n); /* as saídas de sh8 viram n vértices prontos para a montagem */
  const char *name;
} RastOps;

extern const RastOps pica_rast_base;
extern const RastOps *const pica_rast_avx2; /* NULL quando o compilador ou o processador alvo não o têm */
const RastOps *pica_rast_ops(void);
void pica_out_cv(const Pica *g, const Asm *a, const float out[16][4], CV *cv, CvMap *m); /* só para os testes (pica.c) */
#endif
