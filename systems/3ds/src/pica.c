/* PICA200 em software: lista de comandos, registradores, carregador de atributos, interpretador de shader de vértices, decodificação das texturas (todos os formatos, ETC1 incluso), o
 * estado de cada desenho, montagem de primitivas com recorte e a fila de desenhos. O que é feito a cada pixel (texturas, iluminação, combinadores, testes e mistura) fica em pica_rast.inc.
 * Mapa de registradores, formatos e instruções da documentação pública (3dbrew: GPU/Internal Registers, GPU/Shader Instruction Set); a ordem dos
 * componentes nas escritas de uniformes e a convenção de profundidade (z de recorte entre -w e 0) foram conferidas contra o que os jogos enviam. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__SSE2__)
#include <emmintrin.h>
#endif
#include "pica_rast.h"
#include "pica_mid.h"
#include "pica_sh.h"


/* ------------------------------------------------------------------ ponto flutuante de 24 e 31 bits */
/* float para int sem o comportamento indefinido de C (NaN, infinito e valores enormes): satura em +-2^24, muito além de qualquer alvo (até 4095); NaN vira 0 */
static inline int f2i(float v) { return v != v ? 0 : v < -16777216.0f ? -16777216 : v > 16777216.0f ? 16777216 : (int)v; }
static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }

float f24_to_f32(uint32_t v) {
  v &= 0xFFFFFF;
  uint32_t sign = v >> 23, exp = (v >> 16) & 0x7F, man = v & 0xFFFF;
  if (!exp && !man) return 0.0f;
  uint32_t bits;
  if (exp == 0x7F) bits = (sign << 31) | 0x7F800000u | (man << 7);
  else if (!exp) return 0.0f; /* desnormais viram zero */
  else bits = (sign << 31) | ((exp - 63 + 127) << 23) | (man << 7);
  float f; memcpy(&f, &bits, 4); return f;
}
float f31_to_f32(uint32_t v) { /* float1.7.23 nos bits 1-31 do registrador */
  v >>= 1;
  uint32_t sign = (v >> 30) & 1, exp = (v >> 23) & 0x7F, man = v & 0x7FFFFF;
  if (!exp) return 0.0f;
  uint32_t bits = (sign << 31) | ((exp == 0x7F ? 0xFFu : exp - 63 + 127) << 23) | man;
  float f; memcpy(&f, &bits, 4); return f;
}
/* ------------------------------------------------------------------ memória física */
/* Os registradores da GPU só guardam endereços físicos: VRAM em 0x18000000 e FCRAM em 0x20000000. Quem converte é o jogo, com o deslocamento que o kernel informa (GetProcessInfo 20). */
static uint8_t *phys(N3DS *n, uint32_t pa, uint32_t len) {
  if (pa >= 0x18000000u && (uint64_t)pa + len <= 0x18000000u + VRAM_SIZE) return n->vram + (pa - 0x18000000u);
  if (pa >= PA_FCRAM && (uint64_t)pa - PA_FCRAM + len <= FCRAM_SIZE) return n->fcram + (pa - PA_FCRAM);
  return NULL;
}

/* ------------------------------------------------------------------ texturas */
static uint32_t morton8(uint32_t x, uint32_t y) { return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3); }
static const uint8_t MORTON_XY[64] = { /* o inverso: linha e coluna (y * 8 + x) do pixel i do bloco */
  0, 1, 8, 9, 2, 3, 10, 11, 16, 17, 24, 25, 18, 19, 26, 27,
  4, 5, 12, 13, 6, 7, 14, 15, 20, 21, 28, 29, 22, 23, 30, 31,
  32, 33, 40, 41, 34, 35, 42, 43, 48, 49, 56, 57, 50, 51, 58, 59,
  36, 37, 44, 45, 38, 39, 46, 47, 52, 53, 60, 61, 54, 55, 62, 63,
};

static int tex_bpp_x2(int fmt) { /* meio byte por pixel */
  switch (fmt) {
  case 0: return 8; case 1: return 6; case 2: case 3: case 4: case 5: case 6: return 4;
  case 7: case 8: case 9: return 2; case 0xA: case 0xB: return 1;
  case 0xC: return 1; case 0xD: return 2;
  default: return 8;
  }
}

static const int ETC_MOD[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
static int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

/* decodifica um bloco ETC1 de 4x4 (8 bytes na ordem da memória do 3DS: invertidos) para 16 cores RGBA (R no byte baixo); pixel (x, y) em [x * 4 + y] */
static void etc1_block(const uint8_t *m, uint32_t *out) {
  uint8_t b[8];
  for (int i = 0; i < 8; i++) b[i] = m[7 - i];
  int diff = (b[3] >> 1) & 1, flip = b[3] & 1, t1 = (b[3] >> 5) & 7, t2 = (b[3] >> 2) & 7;
  int r1, g1, b1, r2, g2, b2;
  if (diff) {
    int r = b[0] >> 3, g = b[1] >> 3, bl = b[2] >> 3;
    int dr = ((int)(b[0] & 7) ^ 4) - 4, dg = ((int)(b[1] & 7) ^ 4) - 4, db = ((int)(b[2] & 7) ^ 4) - 4;
    r1 = (r << 3) | (r >> 2); g1 = (g << 3) | (g >> 2); b1 = (bl << 3) | (bl >> 2);
    r = r + dr; g = g + dg; bl = bl + db;
    r2 = ((r & 31) << 3) | ((r & 31) >> 2); g2 = ((g & 31) << 3) | ((g & 31) >> 2); b2 = ((bl & 31) << 3) | ((bl & 31) >> 2);
  } else {
    r1 = (b[0] >> 4) * 17; g1 = (b[1] >> 4) * 17; b1 = (b[2] >> 4) * 17;
    r2 = (b[0] & 15) * 17; g2 = (b[1] & 15) * 17; b2 = (b[2] & 15) * 17;
  }
  uint32_t msb = (b[4] << 8) | b[5], lsb = (b[6] << 8) | b[7];
  for (int x = 0; x < 4; x++) {
    for (int y = 0; y < 4; y++) {
      int idx = x * 4 + y, sub = flip ? (y >= 2) : (x >= 2);
      int tbl = sub ? t2 : t1;
      int sel = ((msb >> idx) & 1) << 1 | ((lsb >> idx) & 1);
      int mod = ETC_MOD[tbl][sel & 1] * ((sel & 2) ? -1 : 1);
      int rr = sub ? r2 : r1, gg = sub ? g2 : g1, bb = sub ? b2 : b1;
      out[idx] = (uint32_t)clamp255(rr + mod) | ((uint32_t)clamp255(gg + mod) << 8) | ((uint32_t)clamp255(bb + mod) << 16) | 0xFF000000u;
    }
  }
}

/* o texel `i` (na ordem de Morton) de um bloco 8x8, nos formatos sem compressão */
static uint32_t texel_at(const uint8_t *t, int fmt, uint32_t i) {
  switch (fmt) {
  case 0: { const uint8_t *p = t + i * 4; return p[3] | (p[2] << 8) | (p[1] << 16) | ((uint32_t)p[0] << 24); }
  case 1: { const uint8_t *p = t + i * 3; return p[2] | (p[1] << 8) | (p[0] << 16) | 0xFF000000u; }
  case 2: case 3: case 4: case 5: case 6: {
    const uint8_t *p = t + i * 2; uint32_t v = p[0] | (p[1] << 8), r, g, b, a = 255;
    if (fmt == 2) { r = (v >> 11) & 31; g = (v >> 6) & 31; b = (v >> 1) & 31; a = (v & 1) ? 255 : 0; r = (r << 3) | (r >> 2); g = (g << 3) | (g >> 2); b = (b << 3) | (b >> 2); }
    else if (fmt == 3) { r = (v >> 11) & 31; g = (v >> 5) & 63; b = v & 31; r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2); }
    else if (fmt == 4) { r = ((v >> 12) & 15) * 17; g = ((v >> 8) & 15) * 17; b = ((v >> 4) & 15) * 17; a = (v & 15) * 17; }
    else if (fmt == 5) { r = g = b = p[1]; a = p[0]; }
    else { r = p[1]; g = p[0]; b = 0; } /* HILO8 */
    return r | (g << 8) | (b << 16) | (a << 24);
  }
  case 7: { uint32_t v = t[i]; return v | (v << 8) | (v << 16) | 0xFF000000u; }
  case 8: return (uint32_t)t[i] << 24;
  case 9: { uint32_t v = t[i], l = (v >> 4) * 17, a = (v & 15) * 17; return l | (l << 8) | (l << 16) | (a << 24); }
  case 0xA: { uint32_t v = t[i >> 1], l = ((i & 1) ? v >> 4 : v & 15) * 17; return l | (l << 8) | (l << 16) | 0xFF000000u; }
  case 0xB: { uint32_t v = t[i >> 1], a = ((i & 1) ? v >> 4 : v & 15) * 17; return a << 24; }
  default: return 0xFFFF00FFu;
  }
}

/* ------------------------------------------------------------------ shader de vértices */
/* executa o shader de vértices para o vértice em s->in (os atributos já permutados nos registradores de entrada v0..v15); o programa já foi decodificado */
static void run_vertex_shader(const Pica *g, ShState *s) {
  memset((uint8_t *)s + offsetof(ShState, out), 0, sizeof *s - offsetof(ShState, out));
  s->p = g->vs.prog; s->c = &g->vs.uni;
  sh_run(s);
}

void pica_run_vs(Pica *g, const float in[16][4], float out[16][4]) {
  ShState s;
  g->vs.dirty = true; /* os testes escrevem o programa direto em g->vs */
  g->vs.code_top = 4096;
  sh_prepare(&g->vs);
  memcpy(s.in, in, sizeof s.in);
  run_vertex_shader(g, &s);
  memcpy(out, s.out, sizeof s.out);
}

/* ------------------------------------------------------------------ atributos de vértice */
static float read_attr_comp(const uint8_t *p, int type) {
  switch (type) {
  case 0: return (float)(int8_t)p[0];
  case 1: return (float)p[0];
  case 2: return (float)(int16_t)(p[0] | (p[1] << 8));
  default: { uint32_t v = p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); float f; memcpy(&f, &v, 4); return f; }
  }
}

static uint32_t attr_base(Pica *g) { return (g->regs[0x200] & 0x0FFFFFFFu) << 3; }

/* permutação: o atributo j entra no registrador de entrada indicado */
static void permute_inputs(const Pica *g, const V4 *attr, V4 *in) {
  uint32_t pl = g->regs[0x2BB], ph = g->regs[0x2BC];
  for (int i = 0; i < 16; i++) { in[i].v[0] = in[i].v[1] = in[i].v[2] = 0; in[i].v[3] = 1; }
  int nattr = (int)(g->regs[0x242] & 15) + 1;
  for (int j = 0; j < nattr && j < 16; j++) {
    uint32_t reg = j < 8 ? (pl >> (4 * j)) & 15 : (ph >> (4 * (j - 8))) & 15;
    in[reg] = attr[j];
  }
}

/* de onde vem cada atributo de um desenho, resolvido uma vez */
typedef struct { uint8_t attr, reg, type, comps; uint8_t buf; uint16_t pos; } VFetch;
typedef struct {
  V4 init[16];                    /* os registradores de entrada antes dos buffers: atributos fixos e (0, 0, 0, 1) */
  VFetch f[12 * 12];
  int nf, nb;
  struct { uint32_t addr, stride, len; const uint8_t *p; } b[12]; /* p: o começo do buffer no host quando todos os vértices do desenho estão num trecho contínuo; senão cada vértice resolve o endereço */
} VPlan;

static void vplan_make(N3DS *n, Pica *g, VPlan *v, uint32_t vmin, uint32_t vmax) {
  uint32_t base = attr_base(g), low = g->regs[0x201], high = g->regs[0x202], pl = g->regs[0x2BB], ph = g->regs[0x2BC];
  int nattr = (int)(g->regs[0x242] & 15) + 1;
  V4 attr[16];
  for (int i = 0; i < 16; i++) attr[i] = (V4){{0, 0, 0, 1}};
  for (int i = 0; i < 12; i++) if ((high >> (16 + i)) & 1) memcpy(&attr[i], g->fixed[i], sizeof attr[i]);
  permute_inputs(g, attr, v->init);
  v->nf = v->nb = 0;
  int8_t last[16];                /* qual atributo ficou com cada registrador de entrada: com a permutação repetida vale o último */
  memset(last, -1, sizeof last);
  for (int j = 0; j < nattr; j++) last[j < 8 ? (pl >> (4 * j)) & 15 : (ph >> (4 * (j - 8))) & 15] = (int8_t)j;
  for (int b = 0; b < 12; b++) {
    uint32_t off = g->regs[0x203 + 3 * b], c1 = g->regs[0x204 + 3 * b], c2 = g->regs[0x205 + 3 * b];
    int count = (int)(c2 >> 28), pos = 0;
    if (!count) continue;
    uint32_t stride = (c2 >> 16) & 0xFF;
    for (int k = 0; k < count && k < 12; k++) {
      uint32_t sel = k < 8 ? (c1 >> (4 * k)) & 15 : (c2 >> (4 * (k - 8))) & 15;
      if (sel >= 12) { pos = ((pos + 3) & ~3) + 4 * (int)(sel - 11); continue; } /* um enchimento de 4, 8, 12 ou 16 bytes, a partir de um múltiplo de 4 */
      uint32_t fmt = sel < 8 ? (low >> (4 * sel)) & 15 : (high >> (4 * (sel - 8))) & 15;
      int type = (int)(fmt & 3), comps = (int)((fmt >> 2) & 3) + 1, tsz = type == 3 ? 4 : type == 2 ? 2 : 1;
      pos = (pos + tsz - 1) & ~(tsz - 1);     /* cada atributo começa num múltiplo do tamanho do seu elemento, contado do início do vértice */
      for (int r = 0; r < 16; r++) if (last[r] == (int)sel && !((high >> (16 + sel)) & 1)) v->f[v->nf++] = (VFetch){(uint8_t)sel, (uint8_t)r, (uint8_t)type, (uint8_t)comps, (uint8_t)v->nb, (uint16_t)pos};
      pos += comps * tsz;
    }
    uint32_t addr = base + (off & 0x0FFFFFFF), len = stride > (uint32_t)pos ? stride : pos ? (uint32_t)pos : 1;
    const uint8_t *p = phys(n, addr + stride * vmin, stride * (vmax - vmin) + len);
    v->b[v->nb].addr = addr; v->b[v->nb].stride = stride; v->b[v->nb].len = len; v->b[v->nb].p = p ? p - (size_t)stride * vmin : NULL;
    v->nb++;
  }
}

static bool load_vertex(N3DS *n, const VPlan *v, uint32_t index, V4 *in) {
  const uint8_t *bp[12];
  for (int b = 0; b < v->nb; b++) {
    bp[b] = v->b[b].p ? v->b[b].p + (size_t)v->b[b].stride * index : phys(n, v->b[b].addr + v->b[b].stride * index, v->b[b].len);
    if (!bp[b]) return false;
  }
  memcpy(in, v->init, sizeof v->init);
  for (int i = 0; i < v->nf; i++) {
    const VFetch *f = &v->f[i];
    const uint8_t *p = bp[f->buf] + f->pos;
    float *o = in[f->reg].v;
    if (f->type == 3) memcpy(o, p, 4u * f->comps);
    else for (int c = 0; c < f->comps; c++) o[c] = read_attr_comp(p + c * (f->type == 2 ? 2 : 1), f->type);
  }
  return true;
}

/* os atributos de `m` vértices nas posições 0 a m - 1 de um grupo (as que sobram repetem o último); só com todos os buffers num trecho contínuo do host */
static void load8(const VPlan *v, const uint32_t *uniq, uint32_t first, int m, float in[16][4][8]) {
  uint32_t vi[8];
  for (int l = 0; l < 8; l++) { uint32_t k = (uint32_t)(l < m ? l : m - 1); vi[l] = uniq ? uniq[k] : first + k; }
  for (int i = 0; i < v->nf; i++) {
    const VFetch *f = &v->f[i];
    const uint8_t *base = v->b[f->buf].p + f->pos;
    size_t st = v->b[f->buf].stride;
    float (*o)[8] = in[f->reg];
    for (int c = 0; c < f->comps; c++) switch (f->type) {
      case 0: for (int l = 0; l < 8; l++) o[c][l] = (float)(int8_t)base[st * vi[l] + (size_t)c]; break;
      case 1: for (int l = 0; l < 8; l++) o[c][l] = (float)base[st * vi[l] + (size_t)c]; break;
      case 2: for (int l = 0; l < 8; l++) { const uint8_t *p = base + st * vi[l] + (size_t)c * 2; o[c][l] = (float)(int16_t)(p[0] | (p[1] << 8)); } break;
      default: for (int l = 0; l < 8; l++) memcpy(&o[c][l], base + st * vi[l] + (size_t)c * 4, 4); break;
    }
  }
}

/* ------------------------------------------------------------------ montagem e rasterização */

static void cv_lerp(const CV *a, const CV *b, float t, CV *o) {
  for (int i = 0; i < 4; i++) o->p[i] = a->p[i] + (b->p[i] - a->p[i]) * t;
  for (int i = 0; i < A_N; i++) o->a[i] = a->a[i] + (b->a[i] - a->a[i]) * t;
}

/* As saídas ligadas na máscara do shader (0x2BD na unidade de vértices, 0x28D na de geometria) é que saem dele, uma atrás da outra: a i-ésima ligada é o atributo i de 0x50 a 0x56 ou da entrada
 * do shader de geometria. Além da última ligada vale o próprio número (nenhum jogo pede mais atributos do que liga). */
static void out_regs(uint32_t mask, uint8_t r[16]) {
  int n = 0;
  for (int i = 0; i < 16; i++) if ((mask >> i) & 1) r[n++] = (uint8_t)i;
  for (; n < 16; n++) r[n] = (uint8_t)n;
}

/* distribui as saídas do shader pela semântica que 0x50 a 0x56 dão a cada componente; o que ninguém escreve vale 1 */
static const uint8_t CV_SEM[A_V + 3] = {8, 9, 10, 11, 12, 13, 14, 15, 22, 23, 16, 4, 5, 6, 7, 18, 19, 20};
static void vtx_to_cv(const Pica *g, const uint8_t *r, const V4 *v, CV *o) {
  float s[32];
  for (int i = 0; i < 32; i++) s[i] = 1.0f;
  int total = (int)(g->regs[0x04F] & 7);
  for (int i = 0; i < total; i++) {
    uint32_t m = g->regs[0x050 + i];
    for (int c = 0; c < 4; c++) s[(m >> (8 * c)) & 0x1F] = v[r[i]].v[c];
  }
  memcpy(o->p, s, sizeof o->p);
  for (int i = 0; i < A_V + 3; i++) o->a[i] = s[CV_SEM[i]];
  o->a[A_V + 3] = o->a[A_V + 4] = 0;
  for (int i = 0; i < 4; i++) { float c = fabsf(o->a[A_COL + i]); o->a[A_COL + i] = c < 1.0f ? c : 1.0f; } /* a cor do vértice entra na interpolação em módulo e já saturada */
}

/* o mesmo mapa, resolvido uma vez por desenho (cv_map e a versão de 8 vértices, cv8) */
static void cvmap_make(const Pica *g, const uint8_t *r, CvMap *m) {
  uint8_t s[32];
  memset(s, CV_ONE, sizeof s);
  int total = (int)(g->regs[0x04F] & 7);
  for (int i = 0; i < total; i++) for (int c = 0; c < 4; c++) s[(g->regs[0x050 + i] >> (8 * c)) & 0x1F] = (uint8_t)(4 * r[i] + c);
  memcpy(m->src, s, 4);
  for (int i = 0; i < A_V + 3; i++) m->src[4 + i] = s[CV_SEM[i]];
  m->src[4 + A_V + 3] = m->src[4 + A_V + 4] = CV_ZERO;
}
static void cv_map(const CvMap *m, const V4 *v, CV *o) {
  float s[4 + A_N];
  _Static_assert(4 + A_N == sizeof m->src, "um valor por posição do mapa");
  for (int i = 0; i < 4 + A_N; i++) s[i] = m->src[i] == CV_ONE ? 1.0f : m->src[i] == CV_ZERO ? 0.0f : v[m->src[i] >> 2].v[m->src[i] & 3];
  memcpy(o->p, s, sizeof o->p);
  memcpy(o->a, s + 4, sizeof o->a);
  for (int i = 0; i < 4; i++) { float c = fabsf(o->a[A_COL + i]); o->a[A_COL + i] = c < 1.0f ? c : 1.0f; }
}

/* ------------------------------------------------------------------ shader de geometria */
/* O shader de geometria recebe as saídas do shader de vértices e monta as primitivas com SETEMIT/EMIT: o EMIT guarda as saídas atuais numa das três posições de vértice
 * (a do último SETEMIT) e, se o SETEMIT pediu primitiva, entrega o triângulo das três posições; o bit de inversão troca as duas primeiras (o sentido da face). */
typedef struct GsEmit {
  const Pica *g;
  V4 buf[3][16];
  int vid;
  bool prim, inv;
  uint8_t r[16];                  /* as saídas ligadas (out_regs) */
  CV (*tri)[3];
  uint32_t nt, cap;
} GsEmit;

static void gs_set_emit(ShState *s, uint32_t ins) {
  GsEmit *e = s->ctx;
  e->inv = (ins >> 22) & 1;
  e->prim = (ins >> 23) & 1;
  e->vid = (int)((ins >> 24) & 3);
  if (e->vid > 2) e->vid = 2;
}

static void gs_emit(ShState *s) {
  GsEmit *e = s->ctx;
  memcpy(e->buf[e->vid], s->out, sizeof s->out);
  if (!e->prim) return;
  if (e->nt >= (1u << 20)) return; /* um shader que não para: o desenho se perde, mas não a memória */
  if (e->nt == e->cap) {
    uint32_t nc = e->cap ? e->cap * 2 : 64;
    void *p = realloc(e->tri, (size_t)nc * sizeof *e->tri);
    if (!p) return;
    e->tri = p; e->cap = nc;
  }
  static const int ORD[2][3] = {{0, 1, 2}, {1, 0, 2}};
  for (int k = 0; k < 3; k++) vtx_to_cv(e->g, e->r, e->buf[ORD[e->inv][k]], &e->tri[e->nt][k]);
  e->nt++;
}

/* uma execução do shader de geometria; `attr` são os `na` atributos de entrada em ordem, que a permutação (0x28B/0x28C) distribui pelos registradores de entrada. O uniforme booleano 15 fica
 * verdadeiro depois dela: o programa que o recebeu falso sabe assim qual é a primeira do desenho. */
static void gs_run(Pica *g, GsEmit *e, const V4 *attr, int na) {
  ShState s;
  memset(&s, 0, sizeof s);
  s.p = g->gs.prog; s.c = &g->gs.uni; s.ctx = e; s.emit = gs_emit; s.set_emit = gs_set_emit;
  for (int i = 0; i < 16; i++) s.in[i].v[3] = 1;
  uint32_t pl = g->regs[0x28B], ph = g->regs[0x28C];
  for (int j = 0; j < na && j < 16; j++) s.in[j < 8 ? (pl >> (4 * j)) & 15 : (ph >> (4 * (j - 8))) & 15] = attr[j];
  sh_run(&s);
  g->gs.bools |= 0x8000;
}

/* ------------------------------------------------------------------ cache de texturas */
/* A imagem de cada textura é decodificada uma vez para RGBA linear (linha 0 = a de baixo, como as coordenadas) e fica guardada. O jogo pode trocar o conteúdo sem avisar, então a primeira
 * vez que uma lista de comandos usa a textura o resumo (hash) da memória é conferido; dentro da lista só a própria GPU escreve, e queue_flush marca o que ela tocou. */
uint64_t pica_mem_hash(const uint8_t *p, uint32_t n) {
  /* 16 contas independentes de 64 bits, cada uma "parte baixa x K + parte alta" (multiplicação com vai um): a ordem dos dados conta, e o processador faz duas por instrução. */
  enum { L = 16 };
  const uint32_t K = 0xFFFFFF4Du;
  uint64_t h[L];
  uint32_t i = 0;
  for (int k = 0; k < L; k++) h[k] = 0x9E3779B97F4A7C15ull * (uint64_t)(k + 1);
#if defined(__SSE2__)
  __m128i v[L / 2], m = _mm_set1_epi64x(K);
  for (int k = 0; k < L / 2; k++) v[k] = _mm_loadu_si128((const __m128i *)(const void *)&h[2 * k]);
#define STEP(k) do { __m128i x = _mm_xor_si128(v[k], _mm_loadu_si128((const __m128i *)(const void *)(p + i + 16 * (k)))); v[k] = _mm_add_epi64(_mm_mul_epu32(x, m), _mm_srli_epi64(x, 32)); } while (0)
  for (; i + 8 * L <= n; i += 8 * L) { STEP(0); STEP(1); STEP(2); STEP(3); STEP(4); STEP(5); STEP(6); STEP(7); }
#undef STEP
  for (int k = 0; k < L / 2; k++) _mm_storeu_si128((__m128i *)(void *)&h[2 * k], v[k]);
#else
  for (; i + 8 * L <= n; i += 8 * L) for (int k = 0; k < L; k++) { uint64_t w; memcpy(&w, p + i + 8 * k, 8); w ^= h[k]; h[k] = (w & 0xFFFFFFFFu) * K + (w >> 32); }
#endif
  for (int k = 0; i < n; i += 8, k++) { uint64_t w = 0; memcpy(&w, p + i, n - i < 8 ? n - i : 8); w ^= h[k]; h[k] = (w & 0xFFFFFFFFu) * K + (w >> 32); }
  uint64_t r = n;
  for (int k = 0; k < L; k++) { r = (r ^ h[k]) * 0x9FB21C651E98DF25ull; r ^= r >> 32; }
  return r;
}

/* blocos 8x8 que uma imagem de w por h ocupa (a linha de blocos tem w / 8, sem arredondar: larguras que não são múltiplas de 8 não existem em jogo nenhum, mas não podem ler fora) */
static uint32_t tex_tiles(int w, int h) { return (uint32_t)(((h + 7) >> 3) - 1) * (uint32_t)(w >> 3) + (uint32_t)((w + 7) >> 3); }

typedef struct { const uint8_t *src; int w, h, fmt; uint32_t *dst; } TexJob;
enum { TEX_JOB_ROWS = 2, TEX_JOB_MIN = 64 * 64 }; /* linhas de blocos por tarefa, e a área a partir da qual acordar as threads compensa */

/* o formato chega constante a cada cópia desta função: a escolha dele sai de dentro do laço dos pixels */
static inline __attribute__((always_inline)) void tex_rows(const TexJob *j, int fmt, int ty0, int ty1) {
  const uint8_t *src = j->src;
  const int w = j->w, h = j->h;
  uint32_t *dst = j->dst;
  uint32_t tb = 32u * (uint32_t)tex_bpp_x2(fmt);
  for (int ty = ty0; ty < ty1; ty += 8) for (int tx = 0; tx < w; tx += 8) {
    const uint8_t *t = src + ((uint32_t)(ty >> 3) * (uint32_t)(w >> 3) + (uint32_t)(tx >> 3)) * tb;
    uint32_t px[8][8];
    if (fmt == 0xC || fmt == 0xD) { /* cada bloco 8x8 tem 4 blocos ETC1 de 4x4; no 0xD cada um vem depois dos 8 bytes de alfa dele */
      for (int b = 0; b < 4; b++) {
        const uint8_t *q = t + b * (fmt == 0xC ? 8 : 16);
        uint32_t c[16];
        etc1_block(q + (fmt == 0xD ? 8 : 0), c);
        for (int i = 0; i < 16; i++) {
          uint32_t v = c[i];
          if (fmt == 0xD) v = (v & 0xFFFFFF) | ((((uint32_t)q[i >> 1] >> ((i & 1) * 4)) & 15) * 17u) << 24;
          px[(b >> 1) * 4 + (i & 3)][(b & 1) * 4 + (i >> 2)] = v;
        }
      }
    } else for (uint32_t i = 0; i < 64; i++) px[MORTON_XY[i] >> 3][MORTON_XY[i] & 7] = texel_at(t, fmt, i);
    if (w - tx >= 8 && h - ty >= 8) for (int y = 0; y < 8; y++) memcpy(dst + (size_t)(h - 1 - ty - y) * (size_t)w + tx, px[y], sizeof px[y]); /* a imagem está guardada de cabeça para baixo */
    else for (int y = 0; y < 8 && ty + y < h; y++) memcpy(dst + (size_t)(h - 1 - ty - y) * (size_t)w + tx, px[y], sizeof(uint32_t) * (size_t)(w - tx < 8 ? w - tx : 8));
  }
}

static void tex_part(void *p, int i) {
  const TexJob *j = p;
  int a = i * TEX_JOB_ROWS * 8, b = a + TEX_JOB_ROWS * 8;
  if (b > j->h) b = j->h;
  switch (j->fmt) {
#define F(k) case k: tex_rows(j, k, a, b); break;
  F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7) F(8) F(9) F(10) F(11) F(12) F(13)
#undef F
  default: tex_rows(j, j->fmt, a, b); break;
  }
}

void pica_tex_decode(const N3DS *n, const uint8_t *src, int w, int h, int fmt, uint32_t *dst) {
  TexJob j = {src, w, h, fmt, dst};
  int parts = (h + TEX_JOB_ROWS * 8 - 1) / (TEX_JOB_ROWS * 8);
  if (n->parallel_for && n->nthreads > 1 && parts > 1 && w * h >= TEX_JOB_MIN) n->parallel_for(tex_part, &j, parts);
  else for (int i = 0; i < parts; i++) tex_part(&j, i);
}

static void tex_cache_clear(Pica *g, bool all) {
  if (!g->tex) return;
  TexEnt *old = g->tex;
  g->tex = calloc(PICA_TEX_SLOTS, sizeof *g->tex);
  g->tex_n = 0; g->tex_texels = 0;
  for (int i = 0; i < PICA_TEX_SLOTS; i++) if (old[i].pix) {
    TexEnt *e = &old[i];
    if (all || !g->tex || e->epoch + 4 < g->epoch) { free(e->pix); continue; } /* sem uso nas últimas listas */
    uint32_t k = (uint32_t)(((uintptr_t)e->base >> 7) * 0x9E3779B1u) >> 21;
    while (g->tex[k].pix) k = (k + 1) % PICA_TEX_SLOTS;
    g->tex[k] = *e;
    g->tex_n++; g->tex_texels += e->texels;
  }
  free(old);
}

/* a imagem decodificada de uma textura (todos os níveis, um depois do outro), ou NULL sem memória */
static const uint32_t *tex_get(const N3DS *n, Pica *g, const uint8_t *base, uint32_t bytes, int w, int h, int fmt, int levels, uint64_t *hash) {
  if (!g->tex && !(g->tex = calloc(PICA_TEX_SLOTS, sizeof *g->tex))) return NULL;
  uint32_t k = (uint32_t)(((uintptr_t)base >> 7) * 0x9E3779B1u) >> 21;
  TexEnt *e;
  for (;; k = (k + 1) % PICA_TEX_SLOTS) {
    e = &g->tex[k];
    if (!e->pix || (e->base == base && e->w == w && e->h == h && e->fmt == fmt && e->levels == levels)) break;
  }
  if (e->pix && e->epoch == g->epoch) { *hash = e->hash; return e->pix; }
  uint64_t hs = *hash = pica_mem_hash(base, bytes);
  if (e->pix && e->hash == hs) { e->epoch = g->epoch; return e->pix; }
  if (!e->pix) {
    uint32_t texels = 0;
    for (int l = 0; l < levels; l++) texels += (uint32_t)(w >> l) * (uint32_t)(h >> l);
    uint32_t *p = malloc((size_t)texels * 4);
    if (!p) return NULL;
    *e = (TexEnt){base, bytes, w, h, fmt, levels, 0, 0, texels, p};
    g->tex_n++; g->tex_texels += texels;
  }
  const uint8_t *s = base;
  uint32_t *d = e->pix;
  for (int l = 0; l < levels; l++) {
    pica_tex_decode(n, s, w >> l, h >> l, fmt, d);
    s += tex_tiles(w >> l, h >> l) * 32u * (uint32_t)tex_bpp_x2(fmt);
    d += (size_t)(w >> l) * (size_t)(h >> l);
  }
  e->hash = hs; e->epoch = g->epoch;
  return e->pix;
}

/* ------------------------------------------------------------------ alvo */
static uint32_t fb_index(uint32_t x, uint32_t y, uint32_t w) { return (y >> 3) * (w >> 3) * 64 + (x >> 3) * 64 + morton8(x, y); }

static int fb_dbytes(const FB *f) { return f->dfmt == 0 ? 2 : f->dfmt == 2 ? 3 : 4; }
static uint32_t fb_pixels(const FB *f) { return tex_tiles((int)f->w, (int)f->h) * 64u; }

static bool fb_setup(N3DS *n, Pica *g, FB *f) {
  memset(f, 0, sizeof *f);
  uint32_t dim = g->regs[0x11E];
  f->w = dim & 0x7FF; f->h = ((dim >> 12) & 0x3FF) + 1;
  f->cfmt = (int)((g->regs[0x117] >> 16) & 7);
  f->dfmt = (int)(g->regs[0x116] & 3);
  f->cbytes = f->cfmt == 0 ? 4 : f->cfmt == 1 ? 3 : 2; /* RGBA8, RGB8 (B, G, R) e os de 16 bits */
  f->flip = (dim >> 24) & 1; /* com o bit ligado a imagem fica de cabeça para baixo na memória: a linha 0 da tela é a última do buffer (as telas) */
  if (!f->w) return false;
  uint32_t cl = (g->regs[0x11D] & 0x0FFFFFFF) << 3, dl = (g->regs[0x11C] & 0x0FFFFFFF) << 3, px = fb_pixels(f);
  f->color = phys(n, cl, px * (uint32_t)f->cbytes);
  f->depth = phys(n, dl, px * (uint32_t)fb_dbytes(f));
  return f->color != NULL;
}

static uint32_t fb_read_color(const FB *f, uint32_t x, uint32_t y) { /* só para os diagnósticos */
  if (f->flip) y = f->h - 1 - y;
  const uint8_t *p = f->color + (size_t)fb_index(x, y, f->w) * f->cbytes;
  return texel_at(p, f->cfmt, 0); /* os formatos de cor 0 a 4 são os mesmos das texturas */
}

/* ------------------------------------------------------------------ fila de desenhos */
static void mid_run(N3DS *n, Pica *g);
static void vtx_run(N3DS *n, Pica *g);
static bool overlap(const uint8_t *a, size_t an, const uint8_t *b, size_t bn) { return a && b && a < b + bn && b < a + an; }

typedef struct { N3DS *n; Pica *g; const RastOps *ops; int y0, y1; } RasterJob; /* `ops` é escolhido por quem dispara as threads: a escolha guarda o resultado numa variável comum */
enum { STRIP_ROWS = 16, RASTER_AREA_MIN = 4096 }; /* linhas por faixa; e a área de caixas (pixels) abaixo da qual acordar as threads custa mais do que rasterizar */

/* garante lugar para `need` elementos num vetor que só cresce; false sem memória */
static bool grow(void *v, uint32_t *cap, uint32_t need, size_t size) {
  if (need <= *cap) return true;
  uint32_t c = *cap ? *cap : 64;
  while (c < need) c *= 2;
  void *p = realloc(*(void **)v, (size_t)c * size);
  if (!p) return false;
  *(void **)v = p; *cap = c;
  return true;
}

static void raster_strip(void *p, int i) {
  RasterJob *j = p;
  uint64_t t0 = j->n->clock_ns ? j->n->clock_ns() : 0;
  int a = (j->y0 / STRIP_ROWS + i) * STRIP_ROWS, b = a + STRIP_ROWS;
  j->ops->strip(j->g->q, a < j->y0 ? j->y0 : a, b > j->y1 ? j->y1 : b, &j->g->wk[i]);
  if (j->n->clock_ns) j->g->wk[i].ns = j->n->clock_ns() - t0;
}

/* rasteriza os desenhos acumulados. As faixas de 16 linhas são independentes: cada pixel só é tocado por uma thread, na ordem dos desenhos; quem termina uma pega a próxima, e o trabalho
 * se equilibra sozinho mesmo com quase tudo numa parte da tela */
static void queue_flush(N3DS *n, Pica *g) {
  RQueue *q = g->q;
  if (!q || !q->nst) return;
  vtx_run(n, g);
  uint64_t t0 = n->clock_ns ? n->clock_ns() : 0;
  const FB *f = &q->st[0].fb;
  mid_run(n, g);
  if (n->between) n->between();
  if (g->hires && (q->ntri || q->nmid)) n->hr->flush(q); /* antes: o espelho pode precisar da memória como ela estava */
  if (n->between) n->between();
  if (q->ntri) {
    int y0 = (int)f->h, y1 = 0;
    if (!grow(&q->rows, &q->crows, q->ntri, sizeof *q->rows)) abort(); /* 4 bytes por triângulo */
    for (uint32_t i = q->nrows; i < q->ntri; i++) { q->rows[i][0] = q->tri[i].y0; q->rows[i][1] = q->tri[i].y1; }
    for (uint32_t i = 0; i < q->ntri; i++) { if (q->rows[i][0] < y0) y0 = q->rows[i][0]; if (q->rows[i][1] >= y1) y1 = q->rows[i][1] + 1; }
    int strips = (y1 - 1) / STRIP_ROWS - y0 / STRIP_ROWS + 1;
    RasterJob j = {n, g, pica_rast_ops(), y0, y1};
    for (int i = 0; i < strips; i++) g->wk[i] = (Worker){0, 0};
    if (n->parallel_for && n->nthreads > 1 && strips > 1 && q->area >= RASTER_AREA_MIN) n->parallel_for(raster_strip, &j, strips);
    else for (int i = 0; i < strips; i++) raster_strip(&j, i);
    uint64_t sum = 0, mx = 0;
    for (int i = 0; i < strips; i++) { g->frags += g->wk[i].frags; g->tot_frags += g->wk[i].frags; sum += g->wk[i].ns; if (g->wk[i].ns > mx) mx = g->wk[i].ns; }
    n->prof_pica_ns[3] += sum; n->prof_pica_ns[4] += mx;
    /* o que foi desenhado pode ser lido depois como textura: a imagem guardada precisa ser conferida */
    size_t cl = (size_t)fb_pixels(f) * (size_t)f->cbytes, dl = (size_t)fb_pixels(f) * (size_t)fb_dbytes(f);
    if (g->tex) for (int i = 0; i < PICA_TEX_SLOTS; i++) { TexEnt *e = &g->tex[i]; if (e->pix && (overlap(e->base, e->bytes, f->color, cl) || overlap(e->base, e->bytes, f->depth, dl))) e->epoch = 0; }
  }
  q->nst = q->ntri = q->nrows = q->nmid = q->nseg = q->nlight = q->nlut = q->nproc = q->nfog = 0;
  q->area = 0;
  g->light_dirty = g->lut_dirty = g->fog_dirty = g->proc_dirty = true;
  if (n->clock_ns) n->prof_pica_ns[2] += n->clock_ns() - t0;
}

/* a posição `*n` de um vetor de ponteiros que só cresce: os blocos são reaproveitados de uma fila para a outra */
static void *pool_next(void ***v, uint32_t *n, uint32_t *cap, size_t size) {
  if (*n == *cap) {
    uint32_t nc = *cap ? *cap * 2 : 16;
    void **p = realloc(*v, nc * sizeof *p);
    if (!p) return NULL;
    memset(p + *cap, 0, (nc - *cap) * sizeof *p);
    *v = p; *cap = nc;
  }
  if (!(*v)[*n] && !((*v)[*n] = malloc(size))) return NULL;
  return (*v)[(*n)++];
}

/* ------------------------------------------------------------------ o estado de um desenho */
static const int TEV_BASE_REGS[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
static const int TEX_REGS[3] = {0x82, 0x92, 0x9A};

static void tev_setup(const Pica *g, RState *s) {
  static const uint8_t NIN[16] = {1, 2, 2, 2, 3, 2, 2, 2, 3, 3, 1, 1, 1, 1, 1, 1};
  uint32_t upd = g->regs[0xE0];
  s->tev_buf = g->regs[0xFD];
  for (int st = 0; st < 6; st++) {
    uint32_t b = (uint32_t)TEV_BASE_REGS[st], src = g->regs[b], opr = g->regs[b + 1], cmb = g->regs[b + 2], scl = g->regs[b + 4], c = g->regs[b + 3];
    TevCfg *t = &s->tev[st];
    for (int i = 0; i < 3; i++) {
      t->rs[i] = (uint8_t)((src >> (4 * i)) & 15); t->as[i] = (uint8_t)((src >> (16 + 4 * i)) & 15);
      t->ro[i] = (uint8_t)((opr >> (4 * i)) & 15); t->ao[i] = (uint8_t)((opr >> (12 + 4 * i)) & 7);
    }
    if (st == 0) for (int i = 0; i < 2; i++) if (t->rs[i] == 15) t->rs[i] = t->rs[2]; /* o primeiro estágio não tem anterior: os operandos de cor 1 e 2 que o pedem recebem o terceiro */
    t->rop = (uint8_t)(cmb & 15); t->aop = (uint8_t)((cmb >> 16) & 15);
    t->rscale = (uint8_t)(scl & 3); t->ascale = (uint8_t)((scl >> 16) & 3);
    if (t->rscale == 3) t->rscale = 0;
    if (t->ascale == 3) t->ascale = 0;
    if (t->rop > 9) t->rop = 0;
    if (t->aop > 9 || t->aop == 6 || t->aop == 7) t->aop = 0;
    t->nin = NIN[t->rop] > NIN[t->aop] ? NIN[t->rop] : NIN[t->aop];
    for (int k = 0; k < 4; k++) t->cst[k] = (uint8_t)(c >> (8 * k));
    t->updc = st < 4 && ((upd >> (8 + st)) & 1); t->upda = st < 4 && ((upd >> (12 + st)) & 1);
    /* os estágios que só repassam o anterior (e não atualizam o buffer) são pulados */
    s->tev_skip[st] = !t->rop && !t->aop && t->rs[0] == 15 && t->as[0] == 15 && !t->ro[0] && !t->ao[0] && !t->rscale && !t->ascale && !t->updc && !t->upda;
    if (s->tev_skip[st]) continue;
    for (int i = 0; i < t->nin; i++) for (int k = 0; k < 2; k++) {
      if (i >= NIN[k ? t->aop : t->rop]) continue;
      int e = k ? t->as[i] : t->rs[i];
      if (e == 0) s->need_col = true; else if (e >= 3 && e <= 6) s->tex_used |= (uint8_t)(1u << (e - 3));
    }
  }
}

/* o endereço da textura no host e o número de níveis que cabem na memória; NULL se não há textura */
static const uint8_t *tex_src(N3DS *n, uint32_t addr, int w, int h, int fmt, int *levels, uint32_t *bytes) {
  for (int l = *levels; l >= 1; l = l > 1 ? 1 : 0) {
    uint32_t b = 0;
    for (int i = 0; i < l; i++) b += tex_tiles(w >> i, h >> i) * 32u * (uint32_t)tex_bpp_x2(fmt);
    const uint8_t *p = phys(n, addr, b);
    if (p) { *levels = l; *bytes = b; return p; }
  }
  return NULL;
}

static void tex_setup(N3DS *n, Pica *g, RState *s, int u) {
  RTex *t = &s->tex[u];
  uint32_t dim = g->regs[TEX_REGS[u]], par = g->regs[TEX_REGS[u] + 1], lod = g->regs[TEX_REGS[u] + 2];
  t->w = (int)((dim >> 16) & 0x7FF); t->h = (int)(dim & 0x7FF);
  t->mag = (par >> 1) & 1; t->min = (par >> 2) & 1; t->mip = (par >> 24) & 1;
  t->wt = (int)((par >> 8) & 7); t->ws = (int)((par >> 12) & 7);
  t->type = u ? 0 : (int)((par >> 28) & 7);
  if (t->type > 5) t->type = 5;
  t->border = g->regs[TEX_REGS[u] - 1];
  int fmt = (int)(g->regs[u == 0 ? 0x8E : u == 1 ? 0x96 : 0x9E] & 15);
  uint32_t a = g->regs[TEX_REGS[u] + 3] & 0x0FFFFFFF;
  t->bias = (float)((int32_t)(lod << 19) >> 19) / 256.0f;
  t->lmax = (int)((lod >> 16) & 15); t->lmin = (int)((lod >> 24) & 15);
  if (t->type == 5) return;
  /* endereço nulo: o X e o Y desenham assim dois quadrados nas bochechas do personagem, por engano. No aparelho a unidade repete a última cor lida e eles somem na pele; aqui a textura fica
   * transparente, que dá o mesmo resultado (é uma aproximação: a última cor lida depende da ordem interna do rasterizador) */
  if (!a) { t->border = 0; return; }
  if (!t->w || !t->h || (uint32_t)t->w * (uint32_t)t->h > (1u << 20)) { t->border = t->w && t->h ? 0 : 0xFF000000u; return; } /* sem dimensões: preto opaco; maiores que 1024x1024 não existem no hardware */
  int lv = t->type ? 1 : t->lmax + 1, m = t->w < t->h ? t->w : t->h, lim = 1;
  while (lim < 8 && (m >> lim) >= 8) lim++;
  if (lv > lim) lv = lim;
  bool cube = t->type == 1 || t->type == 4;
  for (int f = 0; f < (cube ? 6 : 1); f++) {
    if (f) a = (a & ~0x3FFFFFu) | (g->regs[0x85 + f] & 0x3FFFFFu); /* as outras faces trocam só os 22 bits de baixo do endereço */
    uint32_t bytes = 0;
    int l = lv;
    const uint8_t *p = tex_src(n, a << 3, t->w, t->h, fmt, &l, &bytes);
    if (!p) { t->border = 0; continue; }
    /* uma textura que é um alvo ainda na fila: primeiro se desenha */
    if (g->q->nst > 1 || g->q->ntri || g->q->nvd) {
      const FB *fb = &g->q->st[0].fb;
      size_t px = fb_pixels(fb);
      if (overlap(p, bytes, fb->color, px * (size_t)fb->cbytes) || overlap(p, bytes, fb->depth, px * (size_t)fb_dbytes(fb))) queue_flush(n, g);
    }
    uint64_t hs = 0;
    t->pix[f] = tex_get(n, g, p, bytes, t->w, t->h, fmt, l, &hs);
    if (!f) { t->src = p; t->hash = hs; t->bytes = bytes; t->fmt = fmt; }
    lv = l;
  }
  uint32_t off = 0;
  for (int l = 0; l < lv; l++) { t->off[l] = off; off += (uint32_t)(t->w >> l) * (uint32_t)(t->h >> l); }
  t->nlev = lv;
  if (t->lmax > lv - 1) t->lmax = lv - 1;
  if (t->lmin > t->lmax) t->lmin = t->lmax;
}

/* as tabelas e parâmetros grandes vão para a fila só quando mudam de um desenho para o outro */
static bool light_setup(Pica *g, RState *s) {
  RQueue *q = g->q;
  if (g->light_dirty || g->lut_dirty || !q->nlight) {
    pica_light_prepare(g);
    if (g->lut_dirty || !q->nlut) {
      void *p = pool_next((void ***)&q->lut, &q->nlut, &q->clut, sizeof g->lutf);
      if (!p) return false;
      memcpy(p, g->lutf, sizeof g->lutf);
    }
    LightS *l = pool_next((void ***)&q->light, &q->nlight, &q->clight, sizeof *l);
    if (!l) return false;
    *l = g->ls;
    l->lut = (const float (*)[256][2])q->lut[q->nlut - 1];
    g->light_dirty = g->lut_dirty = false;
  }
  s->light = q->light[q->nlight - 1];
  s->light_on = true;
  if (s->light->bump) s->tex_used |= (uint8_t)(1u << s->light->bump_tex);
  if (s->light->shadow) s->tex_used |= (uint8_t)(1u << s->light->sh_tex);
  return true;
}

static void pt_table(const uint32_t *raw, float (*o)[2]) {
  for (int i = 0; i < 128; i++) { o[i][0] = (float)(raw[i] & 0xFFF) / 4095.0f; o[i][1] = (float)((int32_t)(raw[i] << 8) >> 20) / 4095.0f; }
}

static bool proc_setup(Pica *g, RState *s) {
  RQueue *q = g->q;
  if (g->proc_dirty || !q->nproc) {
    ProcS *p = pool_next((void ***)&q->proc, &q->nproc, &q->cproc, sizeof *p);
    if (!p) return false;
    const uint32_t *r = g->regs;
    p->cfg = r[0xA8]; p->filter = (int)(r[0xAC] & 7); p->width = (int)((r[0xAC] >> 11) & 0xFF); p->offset = (int)(r[0xAD] & 0xFF);
    p->coord = (int)((r[0x80] >> 8) & 3);
    for (int k = 0; k < 2; k++) { p->amp[k] = (float)(int16_t)r[0xA9 + k] / 4095.0f; p->phase[k] = f16_to_f32(r[0xA9 + k] >> 16); p->freq[k] = f16_to_f32((r[0xAB] >> (16 * k)) & 0xFFFF); }
    pt_table(g->pt_noise, p->noise); pt_table(g->pt_cmap, p->cmap); pt_table(g->pt_amap, p->amap);
    memcpy(p->color, g->pt_color, sizeof p->color); memcpy(p->diff, g->pt_diff, sizeof p->diff);
    g->proc_dirty = false;
  }
  s->proc = q->proc[q->nproc - 1];
  return true;
}

static bool fog_setup(Pica *g, RState *s) {
  RQueue *q = g->q;
  if (g->fog_dirty || !q->nfog) {
    float (*p)[2] = pool_next((void ***)&q->fog, &q->nfog, &q->cfog, sizeof(float[128][2]));
    if (!p) return false;
    for (int i = 0; i < 128; i++) { uint32_t v = g->fog_raw[i]; p[i][0] = (float)((v >> 13) & 0x7FF) / 2047.0f; p[i][1] = (float)((int32_t)(v << 19) >> 19) / 2047.0f; }
    g->fog_dirty = false;
  }
  s->fog = (const float (*)[2])q->fog[q->nfog - 1];
  s->fog_flip = (g->regs[0xE0] >> 16) & 1;
  s->fog_col = g->regs[0xE1];
  return true;
}

/* abre na fila o estado do desenho atual, a partir dos registradores; NULL se não há o que desenhar */
static RState *state_begin(N3DS *n, Pica *g) {
  FB fb;
  if (!fb_setup(n, g, &fb)) { if (n->trace_services) fprintf(stderr, "[gpu] framebuffer invalido\n"); return NULL; }
  if (!g->q) { if (!(g->q = calloc(1, sizeof *g->q))) return NULL; g->q->extra = g->extra > 1; }
  RQueue *q = g->q;
  if (q->nst && (memcmp(&q->st[0].fb, &fb, sizeof fb) || q->ntri + q->vtri > (1u << 17))) queue_flush(n, g); /* outro alvo */
  if (g->tex_n > PICA_TEX_SLOTS / 2 || g->tex_texels > (64u << 20)) { queue_flush(n, g); tex_cache_clear(g, false); if (g->tex_n > PICA_TEX_SLOTS / 2 || g->tex_texels > (64u << 20)) tex_cache_clear(g, true); }
  const uint32_t *r = g->regs;
  RState s;
  memset(&s, 0, sizeof s);
  s.fb = fb;
  tev_setup(g, &s);
  bool light = pica_light_enabled(g);
  if (light && !light_setup(g, &s)) return NULL;
  s.tex_used &= (uint8_t)((r[0x80] & 7) | (((r[0x80] >> 10) & 1) << 3)); /* unidades desligadas valem zero */
  s.coord2 = (r[0x80] >> 13) & 1 ? 1 : 2;
  if (!q->nst) { if (!q->cst) { q->st = malloc(64 * sizeof *q->st); if (!q->st) return NULL; q->cst = 64; } q->st[0].fb = fb; }
  uint32_t had = q->nst;
  for (int u = 0; u < 3; u++) if ((s.tex_used >> u) & 1) tex_setup(n, g, &s, u);
  if (had && !q->nst) { /* a textura era o alvo: a fila foi esvaziada, e com ela as tabelas da luz */
    q->st[0].fb = fb;
    if (light && !light_setup(g, &s)) return NULL;
  }
  if ((s.tex_used & 8) && !proc_setup(g, &s)) return NULL;
  if ((r[0xE0] & 7) == 5 && !fog_setup(g, &s)) return NULL;
  s.shadow_out = (r[0x100] & 3) == 3 && fb.cbytes == 4;
  s.sh_const = f16_to_f32(r[0x130] & 0xFFFF); s.sh_lin = f16_to_f32(r[0x130] >> 16);
  s.sh_ortho = r[0x8B] & 1; s.sh_bias = (int32_t)(r[0x8B] & 0xFFFFFE);
  uint32_t at = r[0x104], st = r[0x105], so = r[0x106], dcm = r[0x107];
  s.at_on = at & 1; s.at_f = (at >> 4) & 7; s.at_ref = (uint8_t)(at >> 8);
  s.st_on = (st & 1) && fb.dfmt == 3 && fb.depth;
  s.st_f = (st >> 4) & 7; s.st_wm = (uint8_t)(st >> 8); s.st_ref = (uint8_t)(st >> 16); s.st_rm = (uint8_t)(st >> 24);
  for (int k = 0; k < 3; k++) s.st_op[k] = (so >> (4 * k)) & 7;
  s.dt_on = (dcm & 1) && fb.depth; s.dt_f = (dcm >> 4) & 7;
  s.wdepth = ((dcm >> 12) & 1) && (r[0x115] & 2) && fb.depth;
  s.wsten = s.st_on && (r[0x115] & 1);
  s.wbuf = !(r[0x6D] & 1);
  s.zfloat = s.dt_on || s.wdepth || s.st_on || s.fog || s.shadow_out;
  uint32_t bf = r[0x101], cw = (r[0x113] & 15) ? (dcm >> 8) & 15 : 0;
  if (cw && (fb.cfmt == 1 || fb.cfmt == 3)) cw |= 8; /* sem alfa no alvo não há o que preservar */
  for (int k = 0; k < 4; k++) if ((cw >> k) & 1) s.cmask |= 0xFFu << (8 * k);
  s.blend = (r[0x100] >> 8) & 1;
  s.beq[0] = bf & 7; s.beq[1] = (bf >> 8) & 7;
  for (int k = 0; k < 4; k++) s.bf[k] = (bf >> (16 + 4 * k)) & 15;
  s.blend_std = s.blend && (bf & 0xFFFF0707) == 0x76760000u;
  s.logic = s.blend ? 3 : r[0x102] & 15;
  s.bconst = r[0x103];
  s.scis_out = (r[0x65] & 3) == 1;
  s.ex0 = (int)(r[0x66] & 0x3FF); s.ey0 = (int)((r[0x66] >> 16) & 0x3FF); s.ex1 = (int)(r[0x67] & 0x3FF); s.ey1 = (int)((r[0x67] >> 16) & 0x3FF);
  if (q->nst == q->cst) { RState *p = realloc(q->st, q->cst * 2 * sizeof *p); if (!p) return NULL; q->st = p; q->cst *= 2; }
  q->st[q->nst] = s;
  return &q->st[q->nst++];
}

/* ------------------------------------------------------------------ montagem dos triângulos */

static void asm_begin(const Pica *g, Asm *a) {
  const uint32_t *r = g->regs;
  RState *s = &g->q->st[g->q->nst - 1];
  a->hw = f24_to_f32(r[0x41]); a->hh = f24_to_f32(r[0x43]);
  int vx = (int)((r[0x68] & 0x3FF) << 22) >> 22, vy = (int)(((r[0x68] >> 16) & 0x3FF) << 22) >> 22;
  a->vx = (float)vx; a->vy = (float)vy;
  a->zs = f24_to_f32(r[0x4D]); a->zo = f24_to_f32(r[0x4E]);
  a->uclip = r[0x47] & 1;
  for (int k = 0; k < 4; k++) a->user[k] = f24_to_f32(r[0x48 + k]);
  a->cull = (int)(r[0x40] & 3);
  a->st = g->q->nst - 1;
  /* os pixels que o desenho pode tocar: o alvo, a janela (o que passa dela seria cortado pelos planos laterais) e o recorte */
  float ex = a->vx + 2 * a->hw, ey = a->vy + 2 * a->hh;
  a->x0 = vx > 0 ? vx : 0; a->y0 = vy > 0 ? vy : 0;
  a->x1 = (int)s->fb.w - 1; a->y1 = (int)s->fb.h - 1;
  if (ex < 4096) a->x1 = imin(a->x1, f2i(ceilf(ex - 0.5f)) - 1);
  if (ey < 4096) a->y1 = imin(a->y1, f2i(ceilf(ey - 0.5f)) - 1);
  if ((r[0x65] & 3) == 3) { a->x0 = imax(a->x0, s->ex0); a->y0 = imax(a->y0, s->ey0); a->x1 = imin(a->x1, s->ex1); a->y1 = imin(a->y1, s->ey1); }
  s->cx0 = a->x0; s->cy0 = a->y0; s->cx1 = a->x1; s->cy1 = a->y1;
}

/* distância de um vértice a cada plano de corte: positiva = dentro. A tolerância em z segura as peças de interface desenhadas exatamente sobre o plano. */
static inline float plane(const Asm *a, const CV *v, int k) {
  const float *p = v->p;
  switch (k) {
  case PL_W: return p[3] - 1e-5f; case PL_NEAR: return p[2] + p[3] + 1e-8f; case PL_FAR: return 1e-8f - p[2];
  case PL_USER: return a->user[0] * p[0] + a->user[1] * p[1] + a->user[2] * p[2] + a->user[3] * p[3];
  case PL_X0: return p[0] + p[3]; case PL_X1: return p[3] - p[0]; case PL_Y0: return p[1] + p[3]; default: return p[3] - p[1];
  }
}

static int clip_poly(const Asm *a, CV *v, int cnt, int k) { /* Sutherland-Hodgman contra um plano */
  CV o[16];
  int c = 0;
  for (int i = 0; i < cnt && c < 14; i++) {
    const CV *p = &v[i], *q = &v[(i + 1) % cnt];
    float dp = plane(a, p, k), dq = plane(a, q, k);
    bool ip = dp >= 0, iq = dq >= 0;
    if (ip) o[c++] = *p;
    if (ip != iq) cv_lerp(p, q, dp / (dp - dq), &o[c++]);
  }
  memcpy(v, o, (size_t)c * sizeof *v);
  return c;
}

/* a posição na tela e os planos de que o vértice está fora (bits PL_*; o bit PL_N marca uma projeção sem uso) */
static void project(const Asm *a, CV *v) {
  v->out = 0;
  for (int k = 0; k < PL_N; k++) if ((k != PL_USER || a->uclip) && !(plane(a, v, k) >= 0)) v->out |= 1u << k; /* fora também com NaN */
  float iw = 1.0f / v->p[3];
  v->x = (v->p[0] * iw + 1.0f) * a->hw + a->vx; v->y = (v->p[1] * iw + 1.0f) * a->hh + a->vy;
  if (!(fabsf(v->x) < 8192.0f && fabsf(v->y) < 8192.0f)) v->out |= 1u << PL_N;
}

/* só para os testes: o vértice de um conjunto de saídas pelo caminho de um por um, e o mapa que cv8 usa */
void pica_out_cv(const Pica *g, const Asm *a, const float out[16][4], CV *cv, CvMap *m) {
  uint8_t r[16];
  out_regs(g->regs[0x2BD], r);
  vtx_to_cv(g, r, (const V4 *)out, cv);
  project(a, cv);
  cvmap_make(g, r, m);
}

/* o triângulo vai para a fila, ou para `to` (o quadro extra, montado em várias threads: aí nada de `g` pode mudar) */
static void emit_tri(Pica *g, TriList *to, const Asm *a, const CV *v0, const CV *v1, const CV *v2) {
  RQueue *q = g->q;
  int32_t x[3] = {(int32_t)lrintf(v0->x * SUBPX), (int32_t)lrintf(v1->x * SUBPX), (int32_t)lrintf(v2->x * SUBPX)}, y[3] = {(int32_t)lrintf(v0->y * SUBPX), (int32_t)lrintf(v1->y * SUBPX), (int32_t)lrintf(v2->y * SUBPX)};
  int64_t area = (int64_t)(x[2] - x[0]) * (y[1] - y[0]) - (int64_t)(y[2] - y[0]) * (x[1] - x[0]);
  /* area > 0 é sentido HORÁRIO com y para cima. 1 = manter horário, 2 = manter anti-horário (medido: com os sentidos ao contrário todo modelo 3D com culling sumia e só ficavam as peças
   * sem culling, como a bola e os logotipos) */
  bool tiny = false; /* só a alta resolução o vê */
  if (!area && g->hires) { /* pequeno demais em 1/SUBPX de pixel: o sentido sai da posição exata */
    float fa = (v2->x - v0->x) * (v1->y - v0->y) - (v2->y - v0->y) * (v1->x - v0->x);
    area = fa > 0 ? 1 : fa < 0 ? -1 : 0;
    tiny = true;
  }
  if (!area || (a->cull == 1 && area < 0) || (a->cull == 2 && area > 0)) return;
  if (area < 0) { const CV *t = v1; v1 = v2; v2 = t; int32_t k = x[1]; x[1] = x[2]; x[2] = k; k = y[1]; y[1] = y[2]; y[2] = k; area = -area; }
  int mnx = imin(x[0], imin(x[1], x[2])), mxx = imax(x[0], imax(x[1], x[2])), mny = imin(y[0], imin(y[1], y[2])), mxy = imax(y[0], imax(y[1], y[2]));
  if (mxx - mnx > 1026 * SUBPX || mxy - mny > 1026 * SUBPX) return; /* maior que qualquer janela: as contas das arestas passariam de 32 bits */
  int x0 = imax((mnx + SUBPX / 2 - 1) >> SUBPX_BITS, a->x0), x1 = imin((mxx - SUBPX / 2) >> SUBPX_BITS, a->x1), y0 = imax((mny + SUBPX / 2 - 1) >> SUBPX_BITS, a->y0), y1 = imin((mxy - SUBPX / 2) >> SUBPX_BITS, a->y1);
  if (tiny || x0 > x1 || y0 > y1) { /* nenhum centro de pixel na caixa */
    if (!g->hires || a->x0 > a->x1 || a->y0 > a->y1 || mxx < a->x0 * SUBPX || mxy < a->y0 * SUBPX || mnx > (a->x1 + 1) * SUBPX || mny > (a->y1 + 1) * SUBPX) return;
    x0 = y0 = INT16_MAX; x1 = y1 = -1; /* nenhuma faixa de linhas o encontra */
  }
  if (to ? to->n == to->cap : q->ntri == q->ctri) {
    uint32_t c = to ? to->cap : q->ctri, nc = c ? c * 2 : to ? 64 : 1024;
    void *p = realloc(to ? to->t : q->tri, (size_t)nc * sizeof *q->tri);
    if (!p) return;
    if (to) { to->t = p; to->cap = nc; } else { q->tri = p; q->ctri = nc; }
  }
  Tri *t = to ? &to->t[to->n++] : &q->tri[q->ntri++];
  memcpy(t->x, x, sizeof x); memcpy(t->y, y, sizeof y);
  t->x0 = (int16_t)x0; t->x1 = (int16_t)x1; t->y0 = (int16_t)y0; t->y1 = (int16_t)y1;
  t->fx[0] = v0->x; t->fx[1] = v1->x; t->fx[2] = v2->x; t->fy[0] = v0->y; t->fy[1] = v1->y; t->fy[2] = v2->y;
  t->st = a->st;
  t->inv = (float)SUBPX / (float)area;
  const CV *v[3] = {v0, v1, v2};
  for (int i = 0; i < 3; i++) { t->w[i] = 1.0f / v[i]->p[3]; t->z[i] = v[i]->p[2] * t->w[i] * a->zs + a->zo; }
  t->persp = fabsf(t->w[1] - t->w[0]) > 1e-6f * t->w[0] || fabsf(t->w[2] - t->w[0]) > 1e-6f * t->w[0];
  for (int k = 0; k < A_N; k++) { t->a0[k] = v0->a[k]; t->d1[k] = v1->a[k] - v0->a[k]; t->d2[k] = v2->a[k] - v0->a[k]; }
  /* q e -q são a mesma rotação: com os sinais trocados a média passaria por zero */
  for (int j = 1; j < 3; j++) {
    const float *qa = v0->a + A_Q, *qb = v[j]->a + A_Q;
    if (qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3] < 0) for (int k = 0; k < 4; k++) (j == 1 ? t->d1 : t->d2)[A_Q + k] = -qb[k] - qa[k];
  }
  t->flat = true;
  for (int k = 0; k < 4; k++) if (t->d1[A_COL + k] != 0 || t->d2[A_COL + k] != 0) t->flat = false;
  if (x1 >= x0) *(to ? &to->area : &q->area) += (uint64_t)(x1 - x0 + 1) * (uint64_t)(y1 - y0 + 1);
}

/* recorta o triângulo e o põe na fila. Os planos laterais só são aplicados quando a projeção sai grande demais: nos outros casos o limite de pixels da janela dá o mesmo resultado. */
static void draw_triangle(Pica *g, TriList *to, const Asm *a, const CV *v0, const CV *v1, const CV *v2) {
  unsigned any = v0->out | v1->out | v2->out;
  if (!any) { emit_tri(g, to, a, v0, v1, v2); return; }
  if (v0->out & v1->out & v2->out & ((1u << PL_N) - 1)) return; /* os três fora do mesmo plano */
  if (!(any & 15) && !(any >> PL_N)) {
    float dx = fmaxf(v0->x, fmaxf(v1->x, v2->x)) - fminf(v0->x, fminf(v1->x, v2->x)), dy = fmaxf(v0->y, fmaxf(v1->y, v2->y)) - fminf(v0->y, fminf(v1->y, v2->y));
    if (dx <= 1024 && dy <= 1024) { emit_tri(g, to, a, v0, v1, v2); return; }
  }
  CV v[16] = {*v0, *v1, *v2};
  int cnt = 3;
  for (int k = 0; k < PL_N; k++) if ((any >> k) & 1 && (cnt = clip_poly(a, v, cnt, k)) < 3) return;
  for (int i = 0; i < cnt; i++) { project(a, &v[i]); if (v[i].out >> PL_N) return; }
  for (int i = 1; i + 1 < cnt; i++) emit_tri(g, to, a, &v[0], &v[i], &v[i + 1]);
}

/* o programa e os uniformes de uma unidade de shader, para quem for decifrar um desenho */
static void trace_unit(const ShUnit *u, const char *head, const char *code, const char *desc, const char *unif) {
  fprintf(stderr, "[%s] entrada=%03X bool=%04X int=%08X,%08X,%08X,%08X\n", head, u->entry, u->bools, u->ints[0], u->ints[1], u->ints[2], u->ints[3]);
  uint32_t last = 4095;
  while (last > u->entry && !u->code[last]) last--;
  for (uint32_t pc = 0; pc <= last; pc++) fprintf(stderr, "[%s] %03X %08X\n", code, pc, u->code[pc]);
  for (int i = 0; i < 128; i++) if (u->desc[i]) fprintf(stderr, "[%s] %02X %08X\n", desc, i, u->desc[i]);
  for (int i = 0; i < 96; i++) { const float *f = u->fconst[i]; if (f[0] != 0 || f[1] != 0 || f[2] != 0 || f[3] != 0) fprintf(stderr, "[%s] c%d = %g %g %g %g\n", unif, i, f[0], f[1], f[2], f[3]); }
}

/* O estágio de geometria de um desenho: `vso` são as saídas ligadas do shader de vértices de cada entrada, das quais valem as `nv` primeiras (0x24A). O registrador 0x252 diz como elas chegam ao
 * shader de geometria:
 *   0, ponto: nos registradores de entrada; ele roda quando os 0x289 + 1 estão cheios, o que pode juntar mais de um vértice;
 *   1, primitiva variável: nos uniformes; no lugar do primeiro índice de cada primitiva vem o número de vértices, que vai para c0, e os vértices entram de c1 em diante: os 0x254 + 1 primeiros com
 *      todos os atributos e os outros só com o primeiro;
 *   2, primitiva fixa: nos uniformes, a partir do registrador do campo de 0x252, um número fixo de vértices por execução. */
static void gs_stage(N3DS *n, Pica *g, const Asm *as, V4 (*vso)[16], const uint32_t *slot, const uint32_t *uniq, uint32_t count) {
  GsEmit e;
  memset(&e, 0, sizeof e);
  e.g = g;
  out_regs(g->regs[0x28D], e.r);
  if (g->gs.dirty && sh_full()) vtx_run(n, g);
  sh_prepare(&g->gs);
  const uint32_t cfg = g->regs[0x252];
  const int nv = (int)(g->regs[0x24A] & 15) + 1, in = (int)(g->regs[0x289] & 15) + 1, mode = (int)(cfg & 3);
  if (n->trace_gpu) fprintf(stderr, "[gs] modo=%d (%08X) entrada=%03X atributos por vertice=%d de entrada=%d bool=%04X int=%08X,%08X,%08X,%08X\n", mode, cfg, g->gs.entry, nv, in, g->gs.bools, g->gs.ints[0], g->gs.ints[1], g->gs.ints[2], g->gs.ints[3]);
  V4 attr[32];
  if (mode == 0) {
    int na = 0;
    for (uint32_t i = 0; i < count; i++) {
      memcpy(attr + na, vso[slot ? slot[i] : i], sizeof(V4) * (size_t)nv);
      na += nv;
      if (na >= in) { gs_run(g, &e, attr, in); na = 0; }
    }
  } else {
    uint32_t main_n = (g->regs[0x254] & 15) + 1, left = 0, k = 0, at = 0;
    for (uint32_t i = 0; i < count; i++) {
      if (!left) { /* começa uma primitiva */
        k = 0; at = 1; left = ((cfg >> 8) & 15) + 1;
        if (mode == 1) {
          left = slot ? uniq[slot[i]] : 0;
          if (!left) break; /* sem índices, ou uma primitiva vazia: não há o que montar */
          for (int c = 0; c < 4; c++) g->gs.fconst[0][c] = (float)left;
          continue;
        }
        at = (cfg >> 16) & 0xFF;
      }
      uint32_t m = mode == 1 && k >= main_n ? 1 : (uint32_t)nv;
      for (uint32_t j = 0; j < m; j++, at++) if (at < 96) memcpy(g->gs.fconst[at], vso[slot ? slot[i] : i][j].v, sizeof(V4));
      k++;
      if (!--left) gs_run(g, &e, NULL, 0);
    }
  }
  if (n->trace_gpu) fprintf(stderr, "[gs] triangulos emitidos=%u\n", e.nt);
  for (uint32_t t = 0; t < e.nt; t++) for (int k = 0; k < 3; k++) project(as, &e.tri[t][k]);
  for (uint32_t t = 0; t < e.nt; t++) draw_triangle(g, NULL, as, &e.tri[t][0], &e.tri[t][1], &e.tri[t][2]);
  free(e.tri);
}

/* quantos triângulos há nas listas, tiras e leques de um desenho, e a montagem dos de número t0 a t1 - 1; `slot` diz onde está o vértice de cada índice */
static uint32_t tri_count(uint32_t count, int topo) { return topo == 0 || topo == 3 ? count / 3 : count > 2 ? count - 2 : 0; }
static void assemble_part(Pica *g, TriList *to, const Asm *a, const CV *cv, const uint32_t *slot, uint32_t t0, uint32_t t1, int topo) {
#define AT(i) (&cv[slot ? slot[i] : (i)])
  if (topo == 0 || topo == 3) { for (uint32_t i = 3 * t0; i < 3 * t1; i += 3) draw_triangle(g, to, a, AT(i), AT(i + 1), AT(i + 2)); }
  else if (topo == 1) { for (uint32_t i = t0; i < t1; i++) draw_triangle(g, to, a, AT(i + (i & 1)), AT(i + 1 - (i & 1)), AT(i + 2)); }
  else { for (uint32_t i = t0 + 1; i < t1 + 1; i++) draw_triangle(g, to, a, AT(0), AT(i), AT(i + 1)); }
#undef AT
}
static void assemble(Pica *g, TriList *to, const Asm *a, const CV *cv, const uint32_t *slot, uint32_t count, int topo) { assemble_part(g, to, a, cv, slot, 0, tri_count(count, topo), topo); }

/* ------------------------------------------------------------------ o quadro extra (pica_mid.h) */
/* um desenho a montar no meio do caminho: `v` são os vértices dele (de `s[cur]` da Mid) e `from` os do par; sem par, valem os triângulos dele na fila, de t0 a t1 */
typedef struct MidJob { const CV *from, *v; uint32_t *slot, nv, count, t0, t1; int topo; Asm a; TriList out; CV *tmp; uint32_t ctmp; bool same, persp; } MidJob;

static void mid_job(void *p, int i) {
  Pica *g = p;
  MidJob *j = &g->q->job[i];
  j->out.n = 0;
  if (j->from && j->nv > j->ctmp) { free(j->tmp); j->tmp = malloc(sizeof *j->tmp * j->nv); j->ctmp = j->tmp ? j->nv : 0; }
  CV *o = j->from ? j->tmp : NULL;
  j->same = !o || !mid_mix(j->from, j->v, j->nv, o);
  if (!j->same) {
    if (j->persp) mid_parts(j->from, j->v, j->nv, j->slot, j->count, j->topo, &g->mid->now, g->mid->exact, o);
    for (uint32_t k = 0; k < j->nv; k++) project(&j->a, &o[k]);
    assemble(g, &j->out, &j->a, o, j->slot, j->count, j->topo);
  }
}

/* os triângulos do meio de todos os desenhos da fila, na ordem deles */
static void mid_run(N3DS *n, Pica *g) {
  RQueue *q = g->q;
  q->nseg = q->nmid = 0;
  if (!q->njob) return;
  if (g->mid) { /* a cena atual já diz como ela andou */
    g->mid->exact = mid_fit(&g->mid->s[g->mid->cur], &g->mid->now);
    if (!g->mid->exact) g->mid->now = g->mid->go;
  }
  if (n->parallel_for && n->nthreads > 1 && q->njob > 1) n->parallel_for(mid_job, g, (int)q->njob); else for (uint32_t i = 0; i < q->njob; i++) mid_job(g, (int)i);
  for (uint32_t i = 0; i < q->njob; i++) {
    MidJob *j = &q->job[i];
    TriSeg s = j->same ? (TriSeg){q->tri + j->t0, j->t1 - j->t0} : (TriSeg){j->out.t, j->out.n};
    if (s.n) { q->mid[q->nseg++] = s; q->nmid += s.n; }
    free(j->slot);
  }
  q->njob = 0;
}
static void mid_jobs_free(RQueue *q) {
  for (uint32_t i = 0; i < q->cjob; i++) { free(q->job[i].out.t); free(q->job[i].tmp); }
  free(q->job); free(q->mid);
}

/* mais um desenho na lista, com os triângulos que já estão na fila de `t0` em diante; NULL sem memória */
static MidJob *mid_add(Pica *g, uint32_t t0) {
  RQueue *q = g->q;
  if (q->njob == q->cjob) {
    uint32_t nc = q->cjob ? q->cjob * 2 : 256;
    MidJob *p = realloc(q->job, nc * sizeof *p);
    if (!p) return NULL;
    memset(p + q->cjob, 0, (nc - q->cjob) * sizeof *p);
    q->job = p;
    TriSeg *m = realloc(q->mid, nc * sizeof *m);
    if (!m) return NULL;
    q->mid = m; q->cjob = nc;
  }
  MidJob *j = &q->job[q->njob++];
  *j = (MidJob){.t0 = t0, .t1 = q->ntri, .out = j->out, .tmp = j->tmp, .ctmp = j->ctmp}; /* as listas de antes são reaproveitadas */
  return j;
}

/* o par do desenho atual, com os vértices em `cv` (de mid_room), e o que falta para montar o meio; `slot` passa a ser da lista, e fica NULL aqui */
static void mid_draw(Pica *g, const Asm *a, const CV *cv, uint32_t nv, uint32_t **slot, uint32_t count, int topo, uint32_t t0) {
  const uint32_t *r = g->regs;
  static const uint16_t KEY[] = {0x200, 0x203, 0x227, 0x228, 0x22A, 0x25E, 0x85, 0x95, 0x9D, 0x82, 0x2BA, 0x11D, 0x68, 0x41, 0x43, 0x40, 0x101, 0x107};
  uint64_t key = mid_part(g->mid); /* a mesma malha no mesmo lugar da outra tela é outro desenho (o retângulo que escurece cada uma) */
  for (size_t i = 0; i < sizeof KEY / sizeof *KEY; i++) key = mid_hash(key, r[KEY[i]]);
  const CV *from = mid_push(g->mid, key, cv, nv);
  MidJob *j = g->extra > 1 ? mid_add(g, t0) : NULL;
  if (!j || !from) return;
  j->from = from; j->v = cv; j->nv = nv; j->count = count; j->topo = topo; j->a = *a;
  j->slot = *slot; *slot = NULL;
  const MidScene *s = &g->mid->s[g->mid->cur];
  j->persp = s->d[s->n - 1].persp; /* o que mid_push acabou de guardar */
}

void pica_mid_screen(N3DS *n, int screen) { if (n->gpu && n->gpu->mid) mid_next(n->gpu->mid, screen); }
bool pica_mid_cut(const N3DS *n) { return !n->gpu || !n->gpu->mid || n->gpu->mid->cut; }

/* o laço de vértices de um desenho: carrega, roda o shader e linearização; os blocos [count*k/chunks, count*(k+1)/chunks) são independentes */
enum { VTX_PER_CHUNK = 192 }; /* vértices por bloco: abaixo disso acordar uma thread custa mais do que o shader */
typedef struct { N3DS *n; Pica *g; const VPlan *vp; const Asm *as; const ShProg *prog; const ShUni *uni; const RastOps *ops; const CvMap *map; uint8_t r[16]; CV *cv; V4 (*vso)[16]; const uint32_t *uniq; uint32_t count, first; int chunks; } VtxJob;

static void vtx_range(const VtxJob *j, uint32_t i0, uint32_t i1) {
  N3DS *n = j->n;
  Pica *g = j->g;
  ShState s;
  /* em grupos de 8, completando o último com cópias; um grupo que se separa num desvio cai no laço de um por um, e depois de alguns seguidos nem se tenta mais */
  bool wide = !n->trace_gpu;
  for (int b = 0; b < j->vp->nb; b++) wide = wide && j->vp->b[b].p;
  _Alignas(32) float in8[16][4][8], out8[16][4][8];
  if (wide) for (int r = 0; r < 16; r++) for (int c = 0; c < 4; c++) for (int l = 0; l < 8; l++) in8[r][c][l] = j->vp->init[r].v[c];
  int split = 0;
  for (uint32_t i = i0; i < i1; i++) {
    if (wide && split < 4 && (i - i0) % 8 == 0) {
      int m = (int)(i1 - i < 8 ? i1 - i : 8);
      load8(j->vp, j->uniq ? j->uniq + i : NULL, j->first + i, m, in8);
      if (j->ops->sh8(j->prog, j->uni, (const float (*)[4][8])in8, out8)) {
        split = 0;
        if (j->vso) for (int l = 0; l < m; l++) for (int r = 0; r < 16; r++) for (int c = 0; c < 4; c++) j->vso[i + (uint32_t)l][r].v[c] = out8[j->r[r]][c][l];
        else j->ops->cv8(j->map, j->as, (const float (*)[4][8])out8, &j->cv[i], m);
        i += (uint32_t)m - 1;
        continue;
      }
      split++;
    }
    uint32_t vi = j->uniq ? j->uniq[i] : j->first + i;
    CV *c = &j->cv[i];
    if (!load_vertex(n, j->vp, vi, s.in)) { memset(c, 0, sizeof *c); c->out = ~0u; if (j->vso) memset(j->vso[i], 0, sizeof j->vso[i]); continue; }
    memset((uint8_t *)&s + offsetof(ShState, out), 0, sizeof s - offsetof(ShState, out));
    s.p = j->prog; s.c = j->uni;
    sh_run(&s);
    if (j->vso) { for (int r = 0; r < 16; r++) j->vso[i][r] = s.out[j->r[r]]; if (!n->trace_gpu) continue; }
    cv_map(j->map, s.out, c); /* e não os registradores: os de um desenho que esperou já são de outro */
    project(j->as, c);
    if (n->trace_gpu) fprintf(stderr, "[vtx] i=%u in0=(%g %g %g %g) out0=(%g %g %g %g) clip=(%g %g %g %g) outmap0=%08X total=%u v3=(%g %g %g %g) cor=(%g %g %g %g)\n", vi, s.in[0].v[0], s.in[0].v[1], s.in[0].v[2], s.in[0].v[3], s.out[0].v[0], s.out[0].v[1], s.out[0].v[2], s.out[0].v[3], c->p[0], c->p[1], c->p[2], c->p[3], g->regs[0x50], g->regs[0x4F], s.in[3].v[0], s.in[3].v[1], s.in[3].v[2], s.in[3].v[3], c->a[A_COL], c->a[A_COL + 1], c->a[A_COL + 2], c->a[A_COL + 3]);
  }
}

static void vtx_chunk(void *p, int k) {
  const VtxJob *j = p;
  vtx_range(j, (uint32_t)((uint64_t)j->count * (uint32_t)k / (uint32_t)j->chunks), (uint32_t)((uint64_t)j->count * (uint32_t)(k + 1) / (uint32_t)j->chunks));
}

/* ------------------------------------------------------------------ os vértices de uma fila inteira */
/* Uma cena tem de 100 a 300 desenhos, quase todos com poucos vértices: repartir cada um entre as threads custa mais em acordá-las do que o trabalho, e a montagem dos triângulos ficava com uma thread só.
 * Aqui o desenho só guarda o que os vértices dele usam (os registradores, os uniformes e os índices; a memória dos atributos não muda durante uma lista), e queue_flush processa todos de uma vez, em duas
 * passadas: os vértices, e depois os triângulos, que por fim são juntados. A lista que sai é a mesma, na mesma ordem. */
typedef struct VtxDraw { VPlan vp; const ShProg *prog; ShUni uni; Asm as; CvMap map; uint32_t first, nv, count, slot, cv, at; int topo; bool idx; } VtxDraw; /* slot: onde os índices começam em `vidx` (e, depois dos `count` deles, os vértices); at: quantos triângulos `tri` tinha */
typedef struct VtxPart { uint32_t d, a, b; } VtxPart;
enum { VTX_PART_V = 128, VTX_PART_T = 128, VTX_FEW = 256, TRI_FEW = 1024 }; /* os FEW: até aqui acordar as threads custa mais que o trabalho */
typedef struct { N3DS *n; Pica *g; const RastOps *ops; } VtxRun;
typedef struct { Tri *to; const Tri *from; int16_t (*rows)[2]; uint32_t n; } TriCopy;

static void vd_shade(void *p, int i) {
  const VtxRun *r = p;
  const RQueue *q = r->g->q;
  const VtxPart *t = &q->part[i];
  const VtxDraw *d = &q->vd[t->d];
  VtxJob j = {.n = r->n, .g = r->g, .vp = &d->vp, .as = &d->as, .prog = d->prog, .uni = &d->uni, .ops = r->ops, .map = &d->map, .cv = q->vcv + d->cv, .uniq = d->idx ? q->vidx + d->slot + d->count : NULL, .first = d->first};
  vtx_range(&j, t->a, t->b);
}
static void vd_assemble(void *p, int i) {
  const VtxRun *r = p;
  const RQueue *q = r->g->q;
  const VtxPart *t = &q->part[i];
  const VtxDraw *d = &q->vd[t->d];
  TriList *o = &q->vout[i];
  o->n = 0; o->area = 0;
  assemble_part(r->g, o, &d->as, q->vcv + d->cv, d->idx ? q->vidx + d->slot : NULL, t->a, t->b, d->topo);
}
static void vd_copy(void *p, int i) {
  const TriCopy *c = (const TriCopy *)p + i;
  memcpy(c->to, c->from, c->n * sizeof(Tri));
  for (uint32_t k = 0; k < c->n; k++) { c->rows[k][0] = c->from[k].y0; c->rows[k][1] = c->from[k].y1; }
}

static uint32_t vd_parts(RQueue *q, bool tris, uint32_t size) { /* os pedaços de todos os desenhos; 0 sem memória */
  uint32_t np = 0;
  for (uint32_t d = 0; d < q->nvd; d++) {
    uint32_t n = tris ? tri_count(q->vd[d].count, q->vd[d].topo) : q->vd[d].nv;
    if (!grow(&q->part, &q->cpart, np + n / size + 1, sizeof *q->part)) return 0;
    for (uint32_t a = 0; a < n; a += size) q->part[np++] = (VtxPart){d, a, a + size < n ? a + size : n};
  }
  return np;
}

static void vd_for(N3DS *n, bool few, void (*f)(void *, int), void *p, uint32_t k) {
  if (few || k < 2) { for (uint32_t i = 0; i < k; i++) f(p, (int)i); } else n->parallel_for(f, p, (int)k);
}
static void vtx_run(N3DS *n, Pica *g) {
  RQueue *q = g->q;
  if (!q || !q->nvd) return;
  uint64_t t0 = n->clock_ns ? n->clock_ns() : 0;
  VtxRun r = {n, g, pica_rast_ops()};
  uint32_t nv = 0, np, total = q->ntri;
  for (uint32_t d = 0; d < q->nvd; d++) { q->vd[d].cv = nv; nv += q->vd[d].nv; }
  if (!grow(&q->vcv, &q->cvcv, nv, sizeof *q->vcv) || !(np = vd_parts(q, false, VTX_PART_V))) goto done;
  vd_for(n, nv <= VTX_FEW, vd_shade, &r, np);
  if (!(np = vd_parts(q, true, VTX_PART_T))) goto done;
  uint32_t had = q->cvout;
  if (!grow(&q->vout, &q->cvout, np, sizeof *q->vout)) goto done;
  memset(q->vout + had, 0, (q->cvout - had) * sizeof *q->vout);
  vd_for(n, nv <= VTX_FEW, vd_assemble, &r, np);
  for (uint32_t i = 0; i < np; i++) { total += q->vout[i].n; q->area += q->vout[i].area; }
  TriCopy *c = malloc((np + q->nvd + 1) * sizeof *c);
  if (!c || !grow(&q->old, &q->cold, total, sizeof *q->old) || !grow(&q->rows, &q->crows, total, sizeof *q->rows)) { free(c); goto done; }
  uint32_t nc = 0, at = 0, to = 0;
  for (uint32_t i = 0, d = 0; d <= q->nvd; d++) { /* os que já estavam prontos (o modo imediato, o shader de geometria) entram no lugar deles */
    uint32_t upto = d < q->nvd ? q->vd[d].at : q->ntri;
    if (upto > at) { c[nc++] = (TriCopy){q->old + to, q->tri + at, q->rows + to, upto - at}; to += upto - at; at = upto; }
    for (; d < q->nvd && i < np && q->part[i].d == d; i++) if (q->vout[i].n) { c[nc++] = (TriCopy){q->old + to, q->vout[i].t, q->rows + to, q->vout[i].n}; to += q->vout[i].n; }
  }
  vd_for(n, total <= TRI_FEW, vd_copy, c, nc);
  free(c);
  Tri *t = q->tri; q->tri = q->old; q->old = t;
  uint32_t k = q->ctri; q->ctri = q->cold; q->cold = k;
  q->ntri = q->nrows = total;
done:
  q->nvd = q->nvidx = q->vtri = 0;
  sh_release();
  if (n->clock_ns) n->prof_pica_ns[1] += n->clock_ns() - t0;
}
static void vd_free(RQueue *q) {
  for (uint32_t i = 0; i < q->cvout; i++) free(q->vout[i].t);
  free(q->vout); free(q->vd); free(q->vidx); free(q->vcv); free(q->part); free(q->old); free(q->rows);
}

/* PN_DRAWDUMP=pasta e PN_DRAWFRAME=N (ou A-B): no quadro N (ou de A a B) grava o alvo de renderização (RGB, como está na memória, sem girar) depois de cada desenho, em pasta/dd_000.ppm, dd_001.ppm...
 * (para achar qual desenho deixa uma cena escura, apaga outra ou risca a imagem) */
static bool draw_dump_on(N3DS *n, const char **out) {
  static const char *dir;
  static long frame = -2, frame_hi;
  if (frame == -2) {
    dir = getenv("PN_DRAWDUMP"); frame = frame_hi = -1;
    if (getenv("PN_DRAWFRAME")) { long a = -1, b = -1; int k = sscanf(getenv("PN_DRAWFRAME"), "%ld-%ld", &a, &b); frame = a; frame_hi = k == 2 ? b : a; }
  }
  *out = dir;
  return dir && (long)n->frames >= frame && (long)n->frames <= frame_hi;
}
static void draw_dump(N3DS *n, const FB *fb, const char *dir) {
  static int idx;
  char path[512];
  snprintf(path, sizeof path, "%s/dd_%03d_q%ld.ppm", dir, idx++, (long)n->frames);
  FILE *f = fopen(path, "wb");
  if (!f) return;
  fprintf(f, "P6 %u %u 255", fb->w, fb->h);
  fputc(10, f);
  for (uint32_t y = 0; y < fb->h; y++) for (uint32_t x = 0; x < fb->w; x++) { uint32_t c = fb_read_color(fb, x, y); fputc(c & 255, f); fputc((c >> 8) & 255, f); fputc((c >> 16) & 255, f); }
  fclose(f);
}

static void draw(N3DS *n, Pica *g, bool indexed) {
  if (n->between) n->between();
  g->tot_draws++;
  if (n->trace_services) fprintf(stderr, "[gpu] desenho %s n=%u fbdim=%08X cor=%08X prof=%08X topo=%u entrada=%u\n", indexed ? "elements" : "arrays", g->regs[0x228], g->regs[0x11E], g->regs[0x11D], g->regs[0x11C], (g->regs[0x25E] >> 8) & 3, g->vs.entry);
  if (n->trace_gpu) fprintf(stderr, "[attr] loc=%08X fl=%08X fh=%08X b0=%08X,%08X,%08X nattr=%u perm=%08X,%08X vstart=%u", g->regs[0x200], g->regs[0x201], g->regs[0x202], g->regs[0x203], g->regs[0x204], g->regs[0x205], g->regs[0x242], g->regs[0x2BB], g->regs[0x2BC], g->regs[0x22A]), fputc(10, stderr);
  if (n->trace_gpu) { /* os programas dos shaders e os uniformes, para quem for decifrar um desenho */
    trace_unit(&g->vs, "sh", "shcode", "desc", "unif");
    if ((g->regs[0x229] & 3) == 2) trace_unit(&g->gs, "gsh", "gscode", "gdesc", "gunif");
  }
  uint32_t count = g->regs[0x228], first = g->regs[0x22A];
  if (!count) { FB f; fb_setup(n, g, &f); return; } /* nada a desenhar, mas o alvo fica registrado */
  if (count > 65536) return;
  const uint8_t *idx = NULL;
  bool idx16 = false;
  if (indexed) {
    uint32_t ic = g->regs[0x227];
    idx16 = (ic >> 31) & 1;
    idx = phys(n, attr_base(g) + (ic & 0x0FFFFFFF), count * (idx16 ? 2 : 1));
    if (!idx) return;
  }
  uint64_t pt0 = n->clock_ns ? n->clock_ns() : 0, r0 = n->prof_pica_ns[2];
  const RState *st = state_begin(n, g);
  if (!st) return;
  if (n->trace_gpu && st->light_on) { /* as luzes que o motor decodificou para este desenho */
    const LightS *ls = st->light;
    fprintf(stderr, "[luz] n=%d ambiente global=(%g %g %g)\n", ls->n, ls->ga[0], ls->ga[1], ls->ga[2]);
    for (int i = 0; i < ls->n; i++) {
      const LightC *l = &ls->c[i];
      fprintf(stderr, "[luz]   %d dir=%d dois-lados=%d pos/dir=(%g %g %g) dif=(%g %g %g) amb=(%g %g %g) esp0=(%g %g %g) esp1=(%g %g %g)\n", i, l->dir, l->two, l->lv[0], l->lv[1], l->lv[2], l->cd[0], l->cd[1], l->cd[2], l->ca[0], l->ca[1], l->ca[2], l->c0[0], l->c0[1], l->c0[2], l->c1[0], l->c1[1], l->c1[2]);
    }
  }
  FB fb = st->fb;
  Asm as;
  asm_begin(g, &as);
  uint64_t pt1 = n->clock_ns ? n->clock_ns() : 0;
  int topo = (int)((g->regs[0x25E] >> 8) & 3);
  /* nos desenhos com índices cada vértice aparece em vários triângulos: é processado uma vez só, e `slot` diz onde está o de cada índice */
  uint32_t *slot = NULL, *uniq = NULL, nv = count, vmin = first, vmax = first + count - 1;
  bool use_gs = (g->regs[0x229] & 3) == 2; /* GEOSTAGE_CONFIG: 2 liga o shader de geometria */
  const char *dir;
  bool dump = draw_dump_on(n, &dir);
  RQueue *q = g->q;
  /* os vértices esperam pelos dos outros desenhos (vtx_run); o quadro extra os quer já (mid_draw), e nos diagnósticos cada desenho vai até o fim na hora */
  bool later = n->parallel_for && n->nthreads > 1 && !use_gs && !g->extra && !dump && !n->trace_gpu && !n->trace_services;
  if (q->nvd && g->vs.dirty && sh_full()) vtx_run(n, g); /* sem lugar para mais um programa: os que esperam usam os deles antes */
  later = later && grow(&q->vd, &q->cvd, q->nvd + 1, sizeof *q->vd) && (!indexed || grow(&q->vidx, &q->cvidx, q->nvidx + 2 * count, sizeof *q->vidx));
  if (indexed) {
    if (!g->vmap && !(g->vmap = calloc(65536, sizeof *g->vmap))) return;
    slot = later ? q->vidx + q->nvidx : malloc(2 * sizeof *slot * count);
    if (!slot) return;
    uniq = slot + count;
    if (++g->vgen > 0xFFFF) { g->vgen = 1; memset(g->vmap, 0, 65536 * sizeof *g->vmap); }
    nv = 0; vmin = ~0u; vmax = 0;
    for (uint32_t i = 0; i < count; i++) {
      uint32_t vi = idx16 ? (uint32_t)(idx[2 * i] | (idx[2 * i + 1] << 8)) : idx[i], m = g->vmap[vi];
      if (m >> 16 != g->vgen) { m = g->vmap[vi] = (g->vgen << 16) | nv; uniq[nv++] = vi; if (vi < vmin) vmin = vi; if (vi > vmax) vmax = vi; }
      slot[i] = m & 0xFFFF;
    }
  }
  if (later) {
    VtxDraw *d = &q->vd[q->nvd++];
    uint8_t out[16];
    vplan_make(n, g, &d->vp, vmin, vmax);
    sh_prepare(&g->vs);
    d->prog = g->vs.prog; d->uni = g->vs.uni; d->as = as;
    out_regs(g->regs[0x2BD], out);
    cvmap_make(g, out, &d->map);
    d->first = first; d->nv = nv; d->count = count; d->topo = topo; d->idx = indexed; d->slot = q->nvidx; d->at = q->ntri;
    if (indexed) q->nvidx += 2 * count;
    q->vtri += tri_count(count, topo);
    if (n->clock_ns) { uint64_t pt2 = n->clock_ns(); n->prof_pica_ns[0] += pt1 - pt0 - (n->prof_pica_ns[2] - r0); n->prof_pica_ns[1] += pt2 - pt1; }
    return;
  }
  VPlan vp;
  vplan_make(n, g, &vp, vmin, vmax);
  sh_prepare(&g->vs);
  if (g->extra && !g->mid) g->mid = calloc(1, sizeof *g->mid);
  CV *keep = g->extra && g->mid && !use_gs ? mid_room(g->mid, nv) : NULL, *cv = keep ? keep : malloc(sizeof(CV) * nv);
  V4 (*vso)[16] = use_gs ? malloc(sizeof *vso * nv) : NULL;
  if (!cv || (use_gs && !vso)) { if (!keep) free(cv); free(vso); free(slot); return; }
  /* o shader de vértices de cada vértice é independente: com vértices bastantes para compensar acordar as threads, o laço roda em blocos no pool */
  CvMap map;
  VtxJob vj = {.n = n, .g = g, .vp = &vp, .as = &as, .prog = g->vs.prog, .uni = &g->vs.uni, .ops = pica_rast_ops(), .map = &map, .cv = cv, .vso = vso, .uniq = uniq, .count = nv, .first = first, .chunks = 1};
  out_regs(g->regs[0x2BD], vj.r);
  cvmap_make(g, vj.r, &map);
  int vch = n->parallel_for && n->nthreads > 1 && !n->trace_gpu ? (int)(nv / VTX_PER_CHUNK) : 1;
  if (vch > n->nthreads) vch = n->nthreads;
  if (vch > 1) { vj.chunks = vch; n->parallel_for(vtx_chunk, &vj, vch); } else vtx_chunk(&vj, 0);
  uint32_t t0 = g->q->ntri;
  if (use_gs) gs_stage(n, g, &as, vso, slot, uniq, count); else assemble(g, NULL, &as, cv, slot, count, topo);
  if (keep) mid_draw(g, &as, cv, nv, &slot, count, topo, t0);
  else if (g->extra > 1) mid_add(g, t0);
  free(vso);
  if (!keep) free(cv);
  free(slot);
  if (n->clock_ns) { uint64_t pt2 = n->clock_ns(); n->prof_pica_ns[0] += pt1 - pt0 - (n->prof_pica_ns[2] - r0); n->prof_pica_ns[1] += pt2 - pt1; }
  if (dump || n->trace_gpu || n->trace_services) { /* nos diagnósticos cada desenho é rasterizado na hora */
    uint32_t f0 = g->frags;
    queue_flush(n, g);
    if (dump) draw_dump(n, &fb, dir);
    if (n->trace_services) fprintf(stderr, "[gpu]   fragmentos=%u tex=%08X dim0=%08X fmt0=%08X addr0=%08X blend=%08X,%08X tev0=%08X,%08X,%08X,%08X cull=%08X depth=%08X alpha=%08X light=%08X fog=%08X l6=%08X gs=%08X,%08X,%08X topo=%u\n", g->frags - f0, g->regs[0x80], g->regs[0x82], g->regs[0x8E], g->regs[0x85], g->regs[0x100], g->regs[0x101], g->regs[0xC0], g->regs[0xC1], g->regs[0xC2], g->regs[0xC3], g->regs[0x40], g->regs[0x107], g->regs[0x104], g->regs[0x8F], g->regs[0xE0], g->regs[0x1C6], g->regs[0x289], g->regs[0x251], g->regs[0x229], topo);
  }
}

/* modo imediato: o jogo manda os atributos do vértice pelos registradores de atributo fixo (índice 15) em vez de ler um buffer; ao completar um vértice
 * ele passa pelo shader e entra na montagem de primitivas (lista, tira ou leque) como num desenho comum. Os vídeos e os fundos das telas de título usam isto. */
_Static_assert(sizeof(CV) <= sizeof(((Pica *)0)->imm_cv[0]), "imm_cv guarda um CV por vértice");
static void imm_vertex(N3DS *n, Pica *g) {
  ShState s;
  permute_inputs(g, (const V4 *)g->imm_attr, s.in);
  if (g->vs.dirty && sh_full()) vtx_run(n, g);
  sh_prepare(&g->vs);
  run_vertex_shader(g, &s);
  CV cv;
  uint8_t r[16];
  out_regs(g->regs[0x2BD], r);
  vtx_to_cv(g, r, s.out, &cv);
  int topo = (int)((g->regs[0x25E] >> 8) & 3);
  float (*q)[36] = g->imm_cv;
  if (topo == 2 && g->imm_nv >= 3) { memcpy(q[1], q[2], sizeof q[1]); g->imm_nv = 2; } /* leque: o primeiro vértice fica */
  else if (topo == 1 && g->imm_nv >= 3) { memcpy(q[0], q[1], sizeof q[0]); memcpy(q[1], q[2], sizeof q[1]); g->imm_nv = 2; } /* tira: desliza */
  else if ((topo == 0 || topo == 3) && g->imm_nv >= 3) g->imm_nv = 0;
  memcpy(q[g->imm_nv++], &cv, sizeof cv);
  if (g->imm_nv == 3) {
    if (state_begin(n, g)) {
      Asm as;
      asm_begin(g, &as);
      CV v[3];
      for (int k = 0; k < 3; k++) { memcpy(&v[k], q[k], sizeof v[k]); project(&as, &v[k]); }
      uint32_t t0 = g->q->ntri;
      if (topo == 1 && (g->imm_tri & 1)) draw_triangle(g, NULL, &as, &v[1], &v[0], &v[2]); else draw_triangle(g, NULL, &as, &v[0], &v[1], &v[2]);
      if (g->extra > 1) mid_add(g, t0);
    }
    g->imm_tri++;
  }
}

/* ------------------------------------------------------------------ registradores */
/* os registradores de uma unidade de shader: a de geometria começa em 0x280 e a de vértices em 0x2B0, com a mesma disposição (`r` é o deslocamento na unidade).
 * Sem shader de geometria a quarta unidade é mais uma de vértices, e o que se escreve nas de vértices vai também para ela (`m`; NULL quando 0x244 a separa ou 0x229 liga a geometria). */
static void unit_code(ShUnit *u, uint32_t i, uint32_t val) {
  if (i >= 4096 || (u->code[i] == val && i < u->code_top)) return; /* reenviar o mesmo programa não custa outra decodificação */
  u->code[i] = val; u->dirty = true;
  if (i >= u->code_top) u->code_top = i + 1;
}
static void unit_desc(ShUnit *u, uint32_t i, uint32_t val) {
  if (i < 128 && u->desc[i] != val) { u->desc[i] = val; u->dirty = true; }
}
static void unit_float(ShUnit *u, ShUnit *m) {
  if (u->fu_idx < 96 && m) memcpy(m->fconst[u->fu_idx], u->fconst[u->fu_idx], sizeof m->fconst[0]);
  u->fu_idx++;
}
static void unit_reg(ShUnit *u, ShUnit *m, uint32_t r, uint32_t val) {
  switch (r) {
  case 0x00: u->bools = val & 0xFFFF; if (m) m->bools = u->bools; break;
  case 0x01: case 0x02: case 0x03: case 0x04: u->ints[r - 1] = val; if (m) m->ints[r - 1] = val; break;
  case 0x0A: u->entry = val & 0xFFFF; break;
  case 0x10: u->fu_idx = val & 0x7F; u->fu_f32 = (val >> 31) & 1; u->fu_n = 0; break;
  case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17: case 0x18:
    u->fu_buf[u->fu_n++] = val;
    if (u->fu_f32 && u->fu_n == 4) {
      u->fu_n = 0;
      if (u->fu_idx < 96) for (int i = 0; i < 4; i++) { uint32_t b = u->fu_buf[3 - i]; memcpy(&u->fconst[u->fu_idx][i], &b, 4); }
      unit_float(u, m);
    } else if (!u->fu_f32 && u->fu_n == 3) {
      u->fu_n = 0;
      uint32_t w0 = u->fu_buf[0], w1 = u->fu_buf[1], w2 = u->fu_buf[2];
      if (u->fu_idx < 96) {
        u->fconst[u->fu_idx][3] = f24_to_f32((w0 >> 8) & 0xFFFFFF); u->fconst[u->fu_idx][2] = f24_to_f32(((w0 & 0xFF) << 16) | (w1 >> 16));
        u->fconst[u->fu_idx][1] = f24_to_f32(((w1 & 0xFFFF) << 8) | (w2 >> 24)); u->fconst[u->fu_idx][0] = f24_to_f32(w2 & 0xFFFFFF);
      }
      unit_float(u, m);
    }
    break;
  case 0x1B: u->code_idx = val & 0xFFF; break;
  case 0x1C: case 0x1D: case 0x1E: case 0x1F: case 0x20: case 0x21: case 0x22: case 0x23:
    unit_code(u, u->code_idx, val);
    if (m) unit_code(m, u->code_idx, val);
    u->code_idx++;
    break;
  case 0x25: u->desc_idx = val & 0xFFF; break;
  case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x2D:
    unit_desc(u, u->desc_idx, val);
    if (m) unit_desc(m, u->desc_idx, val);
    u->desc_idx++;
    break;
  default: break;
  }
}

static void reg_set(N3DS *n, Pica *g, uint32_t id, uint32_t val, uint32_t mask) {
  if (n->trace_gpu) fprintf(stderr, "[reg] %03X <- %08X (mascara %X)", id, val, mask), fputc(10, stderr);
  if (id >= 0x300) return;
  uint32_t m = 0;
  for (int i = 0; i < 4; i++) if ((mask >> i) & 1) m |= 0xFFu << (8 * i);
  g->regs[id] = (g->regs[id] & ~m) | (val & m);
  val = g->regs[id];
  if (id >= 0x280 && id < 0x2B0) unit_reg(&g->gs, NULL, id - 0x280, val);
  else if (id >= 0x2B0 && id < 0x2E0) {
    bool both = !(g->regs[0x244] & 1) && !(g->regs[0x229] & 3);
    unit_reg(&g->vs, both ? &g->gs : NULL, id - 0x2B0, val);
    if (both && id == 0x2BD) g->regs[0x28D] = val;
  }
  if (id >= 0x140 && id < 0x1E0) g->light_dirty = true;
  else if (id >= 0xA8 && id < 0xB8) g->proc_dirty = true;
  else if (id == 0x80) g->proc_dirty = true;
  switch (id) {
  case 0xE8: case 0xE9: case 0xEA: case 0xEB: case 0xEC: case 0xED: case 0xEE: case 0xEF: /* a tabela da névoa: cada escrita grava a próxima entrada */
    g->fog_raw[g->regs[0xE6] & 127] = val & 0xFFFFFF; g->regs[0xE6]++; g->fog_dirty = true; break;
  case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7: { /* as da textura procedural: 0xAF escolhe a tabela e a posição */
    uint32_t c = g->regs[0xAF], i = c & 255;
    switch ((c >> 8) & 15) {
    case 0: g->pt_noise[i & 127] = val; break; case 2: g->pt_cmap[i & 127] = val; break; case 3: g->pt_amap[i & 127] = val; break;
    case 4: g->pt_color[i] = val; break; case 5: g->pt_diff[i] = val; break; default: break;
    }
    g->regs[0xAF] = (c & ~255u) | ((i + 1) & 255);
    break;
  }
  case 0x010: /* FINALIZE: o P3D */ break;
  case 0x022E: draw(n, g, false); break;
  case 0x022F: draw(n, g, true); break;
  case 0x0232: g->fixed_idx = val & 15; g->fixed_n = 0; if (g->fixed_idx == 15) { g->imm_cnt = 0; } break;
  case 0x0233: case 0x0234: case 0x0235: {
    g->fixed_buf[g->fixed_n++] = val;
    if (g->fixed_n == 3) {
      g->fixed_n = 0;
      uint32_t w0 = g->fixed_buf[0], w1 = g->fixed_buf[1], w2 = g->fixed_buf[2];
      float *dst = g->fixed_idx < 12 ? g->fixed[g->fixed_idx] : g->imm;
      dst[3] = f24_to_f32((w0 >> 8) & 0xFFFFFF); dst[2] = f24_to_f32(((w0 & 0xFF) << 16) | (w1 >> 16)); dst[1] = f24_to_f32(((w1 & 0xFFFF) << 8) | (w2 >> 24)); dst[0] = f24_to_f32(w2 & 0xFFFFFF);
      if (g->fixed_idx < 15) g->fixed_idx++;
      else { /* índice 15: atributo do vértice imediato */
        if (g->imm_cnt < 16) memcpy(g->imm_attr[g->imm_cnt], g->imm, sizeof g->imm);
        if (++g->imm_cnt >= (int)(g->regs[0x242] & 15) + 1) { g->imm_cnt = 0; imm_vertex(n, g); }
      }
    }
    break;
  }
  case 0x023C: case 0x023D: { /* CMDBUF_JUMP0/1: a GPU passa a executar o buffer de comandos 0 ou 1 (tamanho em bytes/8 em 0x238/0x239, endereço físico/8 em 0x23A/0x23B) e abandona o resto da lista atual */
    uint32_t k = id - 0x023C;
    g->jump = true;
    g->jump_pa = (g->regs[0x23A + k] & 0x1FFFFFFFu) << 3;
    g->jump_size = (g->regs[0x238 + k] & 0x1FFFFFu) << 3;
    break;
  }
  case 0x025F: g->imm_nv = 0; g->imm_tri = 0; break; /* reinicia a primitiva (tira ou leque) */
  case 0x01C8: case 0x01C9: case 0x01CA: case 0x01CB: case 0x01CC: case 0x01CD: case 0x01CE: case 0x01CF: pica_light_lut_write(g, val); break;
  default: break;
  }
}

/* ------------------------------------------------------------------ lista de comandos */
void pica_process_list(N3DS *n, uint32_t va, uint32_t size) {
  if (!n->gpu) { n->gpu = calloc(1, sizeof(Pica)); if (!n->gpu) return; }
  Pica *g = n->gpu;
  if (size > (1u << 20) || (size & 7)) size &= ~7u;
  uint32_t *buf = malloc(size ? size : 4);
  if (!buf) return;
  if (!sys_read(n, va, buf, size)) { free(buf); return; }
  g->hires = n->hr != NULL;
  if (g->hires) n->hr->list_begin();
  g->extra = g->hires ? n->hr_extra : 0;
  if (!g->extra && g->mid) { mid_free(g->mid); g->mid = NULL; }
  if (g->q) g->q->extra = g->extra > 1;
  const uint32_t *cur = buf;
  uint32_t words = size / 4, i = 0;
  int jumps = 0;
  g->jump = false;
  g->epoch++; /* o jogo pode ter mudado as texturas desde a última lista */
  if (!g->epoch) g->epoch = 1;
  while (i + 1 < words) {
    uint32_t param = cur[i], hdr = cur[i + 1];
    i += 2;
    uint32_t id = hdr & 0xFFFF, mask = (hdr >> 16) & 15, extra = (hdr >> 20) & 0xFF, consec = hdr >> 31;
    reg_set(n, g, id, param, mask);
    for (uint32_t k = 0; k < extra && i < words && !g->jump; k++) {
      if (consec) id++;
      reg_set(n, g, id, cur[i++], mask);
    }
    if (extra & 1) i++; /* o comando (cabeçalho, o primeiro parâmetro e os extras) ocupa um número par de palavras */
    if (g->jump) { /* o buffer do salto substitui a lista: o resto dela se perde; uma cadeia de saltos sem fim para no limite */
      g->jump = false;
      const uint8_t *nb = jumps++ < 4096 && g->jump_size >= 8 ? phys(n, g->jump_pa, g->jump_size) : NULL;
      if (!nb) break;
      cur = (const uint32_t *)nb;
      words = g->jump_size / 4;
      i = 0;
    }
  }
  free(buf);
  queue_flush(n, g);
  if (g->hires) n->hr->list_end();
  if (n->trace_gpu && g->frags) { FB fb; if (fb_setup(n, g, &fb)) fprintf(stderr, "[lista] fim: px(100,200)=%08X frags=%u", fb_read_color(&fb, 100, 200), g->frags), fputc(10, stderr); }
}

void pica_stat_reset(N3DS *n) { if (n->gpu) n->gpu->tot_frags = n->gpu->tot_draws = 0; }
uint64_t pica_stat(const N3DS *n, int which) { return !n->gpu ? 0 : which ? n->gpu->tot_draws : n->gpu->tot_frags; }

void pica_free(N3DS *n) {
  Pica *g = n->gpu;
  if (!g) return;
  tex_cache_clear(g, true);
  free(g->tex);
  free(g->vmap);
  if (g->q) {
    RQueue *q = g->q;
    for (uint32_t i = 0; i < q->clight; i++) free(q->light[i]);
    for (uint32_t i = 0; i < q->clut; i++) free(q->lut[i]);
    for (uint32_t i = 0; i < q->cproc; i++) free(q->proc[i]);
    for (uint32_t i = 0; i < q->cfog; i++) free(q->fog[i]);
    free(q->light); free(q->lut); free(q->proc); free(q->fog); free(q->st); free(q->tri); mid_jobs_free(q); vd_free(q); free(q);
  }
  mid_free(g->mid);
  free(g);
  n->gpu = NULL;
}
