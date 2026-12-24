/* O que o motor e hires.c entregam ao desenho em alta resolução (hires_rast.inc): a cena, os planos de pontos e o que o 2D anotou de cada linha. */
#ifndef HIRES_RAST_H
#define HIRES_RAST_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { HR_MAX_POLYS = 2048, HR_MAX_R = 12 }; /* HR_MAX_R: 6x com as bordas suavizadas */

typedef struct { double x, y, z; float iw, a[5]; } HrVtx; /* posição em pixels do aparelho, sem arredondar; z: a profundidade (com o buffer de W, 1/w); a: cor (3) e textura (2) divididas por w */

typedef struct {
  HrVtx v[10];
  int nv;
  double ymin, ymax;
  uint32_t attr;                 /* os atributos do ponto opaco: ID, névoa e o lado (os bits de gpu3d.c) */
  const uint32_t *tex;           /* a textura decodificada (R, G, B de 6 bits e alfa de 5), NULL = sem textura */
  int tw, th;                    /* log2 da largura e da altura */
  uint8_t ws, wt;                /* 0 prende, 1 repete, 2 espelha */
  uint8_t mode, alpha;           /* o modo de mistura (0 modulação, 1 e 3 decalque, 2 toon) e o alfa do polígono */
  uint8_t depth;                 /* teste de profundidade: 0 menor, 1 menor de frente, 2 igual em Z, 3 igual em W */
  bool mask, shadow, wbuf, zwrite, wire;
} HrPoly;

typedef struct {
  HrPoly *poly;
  int npoly;
  uint32_t disp, aref;           /* DISP3DCNT e a referência do teste de alfa */
  uint32_t clear_c, clear_z, clear_a, border_z, border_a; /* o fundo; border: o que há fora da tela, para o contorno */
  bool clear_img;                /* o fundo é uma imagem: um valor por pixel do aparelho */
  uint32_t *img_c, *img_z, *img_a;
  uint32_t toon[32], edge[8], fog_c, fog_a, fog_off;
  int32_t fog_tab[34];
} HrScene;

/* Um ponto da cena em cada posição: cor, profundidade e atributos. Os bits dos atributos são os de gpu3d.c (o 0 marca a borda de um polígono); o 31, que lá não é usado, é o estêncil das sombras. */
typedef struct { int R, W, H; uint32_t *c, *z, *a; } HrPlanes;

/* O que o 2D faz com o ponto do 3D em cada pixel de uma linha. `under` é a cor quando o 3D é transparente ali; quando não é: */
enum { HL_CONST,                 /* a cor é x, qualquer que seja a do 3D */
       HL_COPY,                  /* a do 3D */
       HL_ALPHA,                 /* a do 3D misturada com x pelo alfa do 3D */
       HL_UP, HL_DOWN,           /* a do 3D clareada ou escurecida por evy */
       HL_BLEND };               /* x misturada com a do 3D pelos coeficientes ea e eb */
typedef struct {
  bool used;                     /* a linha tem a camada 3D; sem ela vale a do aparelho */
  uint16_t hofs;                 /* deslocamento horizontal do BG0 */
  uint8_t ops, evy;              /* ops: um bit por operação presente na linha */
  uint8_t mbright, mfactor;      /* brilho mestre: 1 clareia, 2 escurece */
  uint32_t under[256], x[256];
  uint8_t op[256], ea[256], eb[256];
} HrLine;

typedef struct { const HrScene *sc; const HrPlanes *pl; const HrLine *line; const uint32_t *fb; uint32_t *out; int O; } HrFinal; /* fb: a imagem do aparelho; O: pixels da imagem por pixel do aparelho */

typedef struct {
  void (*raster)(const HrScene *sc, const HrPlanes *pl, int row0, int row1); /* a cena toda, só nas linhas de pontos [row0, row1) */
  void (*final)(const HrFinal *f, int y0, int y1);                         /* contorno, névoa, camadas 2D e redução, nas linhas [y0, y1) do aparelho */
  const char *name;
} HrOps;
extern const HrOps hires_ops_base;
extern const HrOps *const hires_ops_avx2; /* NULL quando o compilador ou o processador alvo não o têm */
const HrOps *hires_ops(void);

struct Hires;
HrLine *hires_line_slot(struct Hires *h, int y); /* onde ppu.c anota a linha y */
size_t hires_texture_bytes(const struct Hires *h); /* as texturas decodificadas que estão guardadas, em bytes (para os testes) */
/* gpu3d.c, para as texturas: um texel (s e t em pixels, dentro da imagem) e uma cor da memória de paletas */
struct NDS;
void g3_texel(struct NDS *n, uint32_t texparam, uint32_t pltt, int s, int t, uint16_t *color, uint8_t *alpha);
uint16_t g3_palette(struct NDS *n, uint32_t off);
/* hires.c, para gpu3d.c montar a cena */
HrScene *hires_scene_begin(struct NDS *n);
const uint32_t *hires_texture(struct NDS *n, uint32_t texparam, uint32_t pltt);
void hires_scene_end(struct NDS *n);
#endif
