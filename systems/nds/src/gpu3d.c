/* Motor 3D do Nintendo DS: geometria e rasterizador por software.
 *
 * Este arquivo foi escrito lendo o código do melonDS (GPU3D.cpp, GPU3D_Soft.h e GPU3D_Soft.cpp, commit 906e9eb) e contém trechos traduzidos dele de C++ para C e adaptados
 * a este motor, entre eles a configuração das arestas (slope_setup), o reaproveitamento de vértices das tiras de quadriláteros e partes da rasterização por linha.
 * É, portanto, uma obra derivada do melonDS (https://github.com/melonDS-emu/melonDS):
 *
 *   Copyright 2016-2026 melonDS team (o código original)
 *   Copyright (C) 2026 GianBala (a tradução e as adaptações para o ROM Capsule; arquivo modificado em 2026)
 *
 * This file is part of ROM Capsule. ROM Capsule is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published
 * by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License (the LICENSE file) for more details.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hires.h"
#include "hires_rast.h"
#include "nds.h"

/* Motor 3D: comandos de geometria (executados na hora, sem modelar o tempo da FIFO) e rasterizador por software. */

enum { MAX_POLYS = 2048, MAX_VERTS = 6144 };

/* Vértice e polígono como o aparelho os guarda: posição de recorte inteira, cor de 5 bits em 20.12 (para o recorte interpolar), coordenadas de
 * textura em 12.4, posição final de tela inteira e cor final de 9 bits. */
typedef struct Vtx {
  int32_t pos[4];
  int32_t col[3];
  int16_t tc[2];
  bool clipped;
  int16_t obj[3];                 /* a posição no modelo, antes das matrizes (quadro extra) */
  int32_t fx, fy;
  int32_t fcol[3];
  double hx, hy;                  /* a posição de tela sem arredondar, só para a alta resolução (hires.h) */
} Vtx;

typedef struct Poly {
  uint32_t attr, tex, pltt;
  int nv;
  Vtx *v[10];
  bool facing, translucent, shadow_mask, shadow, degenerate, wbuf;
  int vtop, vbot, ytop, ybot, xtop, xbot;
  uint32_t sortkey;
  int32_t fz[10], fw[10];
} Poly;

/* ---------------- matrizes (20.12) ---------------- */

static const int32_t IDENT[16] = {0x1000, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0, 0x1000};

static void mtx_mul(int32_t *d, const int32_t *s) { /* d = s x d */
  int32_t t[16];
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) {
      uint64_t a = 0; /* sem sinal: matrizes absurdas dão a volta em vez de estourar (comportamento indefinido) */
      for (int k = 0; k < 4; k++) a += (uint64_t)((int64_t)s[i * 4 + k] * d[k * 4 + j]);
      t[i * 4 + j] = (int32_t)((int64_t)a >> 12);
    }
  memcpy(d, t, sizeof t);
}

static void clip_update(Gpu3D *g) {
  memcpy(g->clip, g->proj, sizeof g->clip); /* vértice x posição x projeção */
  mtx_mul(g->clip, g->pos);
  g->clip_dirty = false;
  g->mtx_count++;
}

static void mtx_changed(Gpu3D *g) { if (g->mode != 3) g->clip_dirty = true; } /* a matriz de textura não entra na de recorte */

static void mtx_store_both(Gpu3D *g, const int32_t *m, bool is_load) {
  (void)is_load;
  if (g->mode == 0) memcpy(g->proj, m, 64);
  else if (g->mode == 3) memcpy(g->tex, m, 64);
  else { memcpy(g->pos, m, 64); if (g->mode == 2) memcpy(g->vec, m, 64); }
  mtx_changed(g);
}

static void mtx_mult(Gpu3D *g, const int32_t *s) {
  if (g->mode == 0) mtx_mul(g->proj, s);
  else if (g->mode == 3) mtx_mul(g->tex, s);
  else { mtx_mul(g->pos, s); if (g->mode == 2) mtx_mul(g->vec, s); }
  mtx_changed(g);
}

/* ---------------- estado ---------------- */

static inline int32_t sx10(uint32_t v) { return (int32_t)(v << 22) >> 22; }
static inline int32_t sx16(uint32_t v) { return (int16_t)v; }

/* os produtos do aparelho são de 32 bits e dão a volta */
static inline int32_t wrap(int64_t v) { return (int32_t)(uint32_t)(uint64_t)v; }

bool g3_init(NDS *n) {
  Gpu3D *g = &n->g3;
  memset(g, 0, sizeof *g);
  for (int b = 0; b < 2; b++) {
    g->vram[b] = calloc(MAX_VERTS, sizeof(Vtx));
    g->pram[b] = calloc(MAX_POLYS, sizeof(Poly));
  }
  g->rlist = calloc(MAX_POLYS, sizeof(Poly *));
  g->tvtx = calloc(4, sizeof(Vtx));
  if (!g->vram[0] || !g->vram[1] || !g->pram[0] || !g->pram[1] || !g->rlist || !g->tvtx) { g3_free(n); return false; }
  memcpy(g->proj, IDENT, 64); memcpy(g->pos, IDENT, 64); memcpy(g->vec, IDENT, 64); memcpy(g->tex, IDENT, 64);
  memcpy(g->clip, IDENT, 64);
  memcpy(g->proj_stack, IDENT, 64); memcpy(g->tex_stack, IDENT, 64);
  g->viewport[0] = 0; g->viewport[1] = 191; g->viewport[2] = 255; g->viewport[3] = 0; g->viewport[4] = 256; g->viewport[5] = 192;
  g->polyattr = g->polyattr_next = g->cur_polyattr = 0x001F0000;
  g->vcol[0] = g->vcol[1] = g->vcol[2] = 31;
  g->zero_dot_w = 0xFFFFFF;
  g->clear_color = 0x3F000000;
  g->clear_depth = 0x7FFF;
  return true;
}

void g3_free(NDS *n) {
  Gpu3D *g = &n->g3;
  for (int b = 0; b < 2; b++) { free(g->vram[b]); free(g->pram[b]); g->vram[b] = NULL; g->pram[b] = NULL; }
  g3_extra(n, false);
  free(g->rlist);
  free(g->tvtx);
  g->rlist = NULL;
  g->tvtx = NULL;
}

/* ---------------- iluminação ---------------- */

/* A conta do aparelho, bit a bit: o vetor normal passa pela matriz de vetores em 1.0.10, o produto escalar descarta 9 bits antes de somar, o
 * difuso é truncado em 20 bits antes de entrar na cor, o especular usa uma tabela de brilho (ou o quadrado do vetor intermediário) e o ambiente é
 * um deslocamento simples. */
static void calc_lighting(Gpu3D *g) {
  if ((g->texparam >> 30) == 2) {
    g->tc[0] = (int16_t)(g->raw_tc[0] + (((int64_t)g->normal[0] * g->tex[0] + (int64_t)g->normal[1] * g->tex[4] + (int64_t)g->normal[2] * g->tex[8]) >> 21));
    g->tc[1] = (int16_t)(g->raw_tc[1] + (((int64_t)g->normal[0] * g->tex[1] + (int64_t)g->normal[1] * g->tex[5] + (int64_t)g->normal[2] * g->tex[9]) >> 21));
  }
  int32_t nt[3];
  for (int k = 0; k < 3; k++) {
    int32_t sum = wrap((int64_t)g->normal[0] * g->vec[k] + (int64_t)g->normal[1] * g->vec[4 + k] + (int64_t)g->normal[2] * g->vec[8 + k]);
    nt[k] = (int32_t)((uint32_t)sum << 9) >> 21;
  }
  uint32_t buf[3] = {(uint32_t)g->mat_emi[0] << 14, (uint32_t)g->mat_emi[1] << 14, (uint32_t)g->mat_emi[2] << 14};
  for (int i = 0; i < 4; i++) {
    if (!(g->cur_polyattr & (1u << i))) continue;
    int32_t dot = ((g->light_dir[i][0] * nt[0]) >> 9) + ((g->light_dir[i][1] * nt[1]) >> 9) + ((g->light_dir[i][2] * nt[2]) >> 9);
    int32_t shine;
    if (dot > 0) {
      int32_t dd = (int32_t)((uint32_t)dot << 21) >> 21; /* difuso: 11 bits com sinal, produtos truncados a 20 bits antes de somar */
      for (int c = 0; c < 3; c++) buf[c] += (uint32_t)(g->mat_dif[c] * g->light_color[i][c] * dd) & 0xFFFFF;
      dot += nt[2]; /* especular: o vetor intermediário, ao quadrado em 10 bits */
      dot = (int32_t)((uint32_t)dot << 21) >> 21;
      dot = ((dot * dot) >> 10) & 0x3FF;
      shine = ((dot * g->spec_recip[i]) >> 8) - (1 << 9);
      if (shine < 0) shine = 0;
      else {
        shine = (int32_t)((uint32_t)shine << 18) >> 18;
        if (shine < 0) shine = 0;
        else if (shine > 0x1FF) shine = 0x1FF;
      }
    } else shine = 0;
    if (g->use_shine) shine = g->shine[shine >> 2] << 1;
    for (int c = 0; c < 3; c++) buf[c] += ((uint32_t)(g->mat_spe[c] * shine) + ((uint32_t)g->mat_amb[c] << 9)) * g->light_color[i][c];
  }
  for (int c = 0; c < 3; c++) g->vcol[c] = (buf[c] >> 14) > 31 ? 31 : (uint8_t)(buf[c] >> 14);
}

/* ---------------- recorte ---------------- */

/* Ponto onde o segmento vin->vout cruza o plano `comp` (|x| = w, do lado `plane`), com os atributos interpolados em inteiros. */
static void clip_seg(Vtx *out, const Vtx *vin, const Vtx *vout, int comp, int plane) {
  int32_t num32 = vin->pos[3] - plane * vin->pos[comp];
  int64_t num = num32;
  int32_t den = (int32_t)(num - ((int64_t)vout->pos[3] - plane * vout->pos[comp]));
#define LERP(dst, a, b) ((den) ? (dst)((a) + (((int64_t)((b) - (a)) * num) / den)) : (dst)(a))
  for (int k = 0; k < 4; k++)
    if (k != comp) out->pos[k] = (int32_t)LERP(int32_t, vin->pos[k], vout->pos[k]);
  out->pos[comp] = plane * out->pos[3];
  for (int k = 0; k < 3; k++) out->col[k] = (int32_t)LERP(int32_t, vin->col[k], vout->col[k]);
  for (int k = 0; k < 2; k++) out->tc[k] = (int16_t)LERP(int16_t, vin->tc[k], vout->tc[k]);
#undef LERP
  out->clipped = true;
}

/* Recorta contra um plano (primeiro o lado positivo, depois o negativo). Um polígono que cruza o plano distante some, a menos que o atributo
 * peça os que o cruzam. */
static int clip_plane(Vtx *v, int n, int comp, int start, uint32_t attr) {
  Vtx tmp[10];
  int c = start;
  if (start == 2) { tmp[0] = v[0]; tmp[1] = v[1]; }
  for (int i = start; i < n; i++) {
    int prev = i - 1, next = i + 1;
    if (prev < 0) prev = n - 1;
    if (next >= n) next = 0;
    Vtx vt = v[i];
    if (vt.pos[comp] > vt.pos[3]) {
      if (comp == 2 && !(attr & (1u << 12))) return 0;
      if (v[prev].pos[comp] <= v[prev].pos[3]) { clip_seg(&tmp[c], &vt, &v[prev], comp, 1); c++; }
      if (v[next].pos[comp] <= v[next].pos[3]) { clip_seg(&tmp[c], &vt, &v[next], comp, 1); c++; }
    } else tmp[c++] = vt;
  }
  n = c;
  c = start;
  for (int i = start; i < n; i++) {
    int prev = i - 1, next = i + 1;
    if (prev < 0) prev = n - 1;
    if (next >= n) next = 0;
    Vtx vt = tmp[i];
    if (vt.pos[comp] < -vt.pos[3]) {
      if (tmp[prev].pos[comp] >= -tmp[prev].pos[3]) { clip_seg(&v[c], &vt, &tmp[prev], comp, -1); c++; }
      if (tmp[next].pos[comp] >= -tmp[next].pos[3]) { clip_seg(&v[c], &vt, &tmp[next], comp, -1); c++; }
    } else v[c++] = vt;
  }
  for (int i = 0; i < c; i++)
    for (int k = 0; k < 3; k++) { v[i].col[k] &= ~0xFFF; v[i].col[k] += 0xFFF; }
  return c;
}

/* ---------------- quadro extra ----------------
 * Vários jogos desenham 30 cenas por segundo e repetem cada uma. Com o quadro extra ligado, a repetição dá lugar a uma cena no meio do caminho entre a anterior e a nova, só na imagem em alta
 * resolução da janela: o motor, a captura e o jogo não veem nada disto. Os polígonos são guardados antes do recorte, com a posição no modelo, que não muda de um quadro para o outro; os que usam a
 * mesma matriz formam um grupo, cada grupo é casado com o seu na cena anterior, e a posição de recorte de cada vértice anda em linha reta de uma à outra. A cena do meio passa pela montagem normal
 * (submit_polygon). O preço é mostrar a cena nova um quadro depois.
 * Um jogo que já desenha uma cena por quadro fica como está (mid_cadence). */
enum { MID_POLYS = 6000, MID_GROUPS = 2048, MID_GAPS = 5, MID_ONE = 1 << 16 };
typedef struct {
  int32_t pos[4][4], from[4][4], col[4][3];
  int16_t tc[4][2], obj[4][3];
  uint32_t attr, tex, pltt, vp[6], zdw, flush;
  int nv;
} MidPoly;
typedef struct { uint64_t key; uint32_t mtx; int first, count, pair; } MidGroup;
typedef struct { MidPoly *p; MidGroup *g; int n, ng; bool over; uint64_t sum; } MidBank;
struct Mid {
  MidBank bank[4];
  int cur, pend, a, b;            /* em montagem, à espera do VBlank, a cena anterior e a da vez (-1 = nenhuma) */
  int t, sched;                   /* a parte do caminho mostrada e a que caberia agora (MID_ONE = a cena da vez, a de verdade; mais que isso, adiante dela) */
  int gap[MID_GAPS], ngap, since; /* as últimas distâncias entre cenas, em VBlanks, e a que está correndo */
  double off[4];                  /* quanto o cenário andou da cena anterior para a da vez, no espaço de recorte */
  bool ahead;                     /* andou o mesmo tanto da outra vez: se a próxima cena atrasar, dá para seguir adiante */
  Gpu3D tmp;                      /* o motor de mentira que monta a cena do meio */
  Vtx tv[4], *vram;
  Poly *pram, **rlist;
};

static int mid_min(int a, int b) { return a < b ? a : b; }
static int mid_max(int a, int b) { return a > b ? a : b; }

static uint64_t mid_mix(uint64_t h, uint64_t v) { h = (h ^ v) * 0x9E3779B97F4A7C15u; return h ^ (h >> 29); }

static void mid_record(Gpu3D *g, int nv) {
  struct Mid *m = g->mid;
  MidBank *b = &m->bank[m->cur];
  if (b->over || b->n >= MID_POLYS) { b->over = true; return; }
  if (!b->ng || b->g[b->ng - 1].mtx != g->mtx_count) {
    if (b->ng >= MID_GROUPS) { b->over = true; return; }
    b->g[b->ng++] = (MidGroup){7, g->mtx_count, b->n, 0, -1};
  }
  MidGroup *q = &b->g[b->ng - 1];
  MidPoly *p = &b->p[b->n++];
  q->count++;
  p->nv = nv;
  p->attr = g->cur_polyattr; p->tex = g->texparam; p->pltt = g->pltt_base; p->zdw = g->zero_dot_w; p->flush = g->flush_attr;
  memcpy(p->vp, g->viewport, sizeof p->vp);
  q->key = mid_mix(q->key, (uint64_t)nv);
  for (int i = 0; i < nv; i++) {
    const Vtx *v = &g->tvtx[i];
    memcpy(p->pos[i], v->pos, sizeof p->pos[i]); memcpy(p->col[i], v->col, sizeof p->col[i]);
    memcpy(p->tc[i], v->tc, sizeof p->tc[i]); memcpy(p->obj[i], v->obj, sizeof p->obj[i]);
    q->key = mid_mix(q->key, (uint64_t)(uint16_t)v->obj[0] << 32 | (uint64_t)(uint16_t)v->obj[1] << 16 | (uint16_t)v->obj[2]);
    b->sum = mid_mix(mid_mix(b->sum, (uint64_t)(uint32_t)v->pos[0] << 32 | (uint32_t)v->pos[1]), (uint64_t)(uint32_t)v->pos[2] << 32 | (uint32_t)v->pos[3]);
  }
  b->sum = mid_mix(mid_mix(b->sum, (uint64_t)p->tex << 32 | p->pltt), p->attr);
}

static void mid_clear(MidBank *b) { b->n = b->ng = 0; b->over = false; b->sum = 3; }

static void mid_swap(struct Mid *m) { /* SWAP_BUFFERS */
  m->pend = m->cur;
  for (int i = 0; i < 4; i++) if (i != m->pend && i != m->a && i != m->b) { m->cur = i; break; }
  mid_clear(&m->bank[m->cur]);
}

static bool mid_screen(const MidPoly *p, int i, const double *off, double *x, double *y) { /* onde o vértice cai na tela, em pixels */
  double w = p->pos[i][3] - (off ? off[3] : 0);
  if (w < 16) return false;
  *x = (p->pos[i][0] - (off ? off[0] : 0)) * p->vp[4] / (2 * w);
  *y = (p->pos[i][1] - (off ? off[1] : 0)) * p->vp[5] / (2 * w);
  return true;
}

/* A maior distância na tela entre os cantos do primeiro polígono dos dois grupos, com o deslocamento da câmera descontado do novo */
static double mid_far(const MidPoly *a, const MidPoly *b, const double *off) {
  double d = 0;
  int seen = 0;
  for (int i = 0; i < b->nv; i++) {
    double xa, ya, xb, yb;
    if (!mid_screen(a, i, NULL, &xa, &ya) || !mid_screen(b, i, off, &xb, &yb)) continue;
    d = fmax(d, hypot(xa - xb, ya - yb));
    seen++;
  }
  return seen ? d : 1e9;
}

/* Casa os grupos da cena nova com os da anterior e anota de onde vem cada vértice; false = não dá para ligar uma à outra (a tela mudou de lugar) */
static bool mid_match(struct Mid *m) {
  enum { JUMP = 40 };             /* pixels: mais que isto entre duas cenas não é movimento */
  MidBank *A = &m->bank[m->a], *B = &m->bank[m->b];
  if (A->over || B->over || !A->n || !B->n) return false;
  static bool used[MID_GROUPS];
  memset(used, 0, sizeof used);
  double *off = m->off;
  int best = 0, moved = 0;
  memset(m->off, 0, sizeof m->off);
  for (int i = 0; i < B->ng; i++) { /* os que só têm um candidato; o maior deles, o chão, dá o deslocamento da câmera */
    MidGroup *q = &B->g[i];
    int c = -1, na = 0, nb = 0;
    q->pair = -1;
    for (int j = 0; j < A->ng; j++) if (A->g[j].key == q->key && A->g[j].count == q->count) { c = j; na++; }
    for (int j = 0; j < B->ng; j++) nb += B->g[j].key == q->key && B->g[j].count == q->count;
    if (na != 1 || nb != 1 || mid_far(&A->p[A->g[c].first], &B->p[q->first], NULL) > JUMP) continue;
    q->pair = c; used[c] = true; moved += q->count;
    if (q->count > best) {
      best = q->count;
      for (int k = 0; k < 4; k++) off[k] = (double)B->p[q->first].pos[0][k] - A->p[A->g[c].first].pos[0][k];
    }
  }
  for (int pass = 0; pass < 2; pass++) /* os repetidos (árvores, personagens): primeiro os parados no cenário, depois o mais perto */
    for (int i = 0; i < B->ng; i++) {
      MidGroup *q = &B->g[i];
      if (q->pair >= 0) continue;
      double lim = pass ? 24 : 0.75;
      int c = -1;
      for (int j = 0; j < A->ng; j++) {
        if (used[j] || A->g[j].key != q->key || A->g[j].count != q->count) continue;
        double d = mid_far(&A->p[A->g[j].first], &B->p[q->first], off);
        if (d < lim) { lim = d; c = j; }
      }
      if (c >= 0) { q->pair = c; used[c] = true; moved += q->count; }
    }
  for (int i = 0; i < B->ng; i++) {
    const MidGroup *q = &B->g[i];
    for (int j = 0; j < q->count; j++) {
      MidPoly *p = &B->p[q->first + j];
      if (q->pair >= 0) memcpy(p->from, A->p[A->g[q->pair].first + j].pos, sizeof p->from);
      else for (int v = 0; v < p->nv; v++) for (int k = 0; k < 4; k++) p->from[v][k] = (int32_t)(p->pos[v][k] - off[k]); /* acabou de aparecer: anda com a câmera */
    }
  }
  return moved * 2 >= mid_min(A->n, B->n); /* um pedaço novo do mapa pode ter mais polígonos que todo o resto */
}

/* A distância entre as cenas em VBlanks: a segunda menor das últimas. Uma que atrasou não muda a conta, e uma que veio cedo também não. */
static int mid_cadence(const struct Mid *m) {
  int lo = 9, next = 9;
  for (int i = 0; i < MID_GAPS; i++) {
    if (m->gap[i] < lo) { next = lo; lo = m->gap[i]; }
    else if (m->gap[i] < next) next = m->gap[i];
  }
  return next;
}

/* No VBlank, antes de montar a cena da alta resolução: que parte do caminho o próximo quadro mostra. true = ela mudou, e a cena tem de ser montada mesmo que o jogo não tenha mandado outra.
 * Em dia, t acompanha sched: com uma cena a cada dois quadros, metade do caminho e depois o fim. Quando a cena seguinte atrasa (o jogo carregando mais um pedaço do mapa), parar de repente no fim
 * do caminho é um tranco: se a câmera vinha em velocidade constante, a imagem segue adiante, mais devagar, e continua devagar até o jogo ficar de novo uma cena à frente. */
static bool mid_vblank(struct Mid *m, bool swapped) {
  int before = m->t, inc = MID_ONE / mid_cadence(m), slow = inc * 7 / 10;
  bool fresh = false;
  m->since++;
  if (swapped && m->pend >= 0) {
    int p = m->pend;
    const MidBank *P = &m->bank[p], *B = m->b >= 0 ? &m->bank[m->b] : NULL;
    m->pend = -1;
    if (m->since <= 4) { m->gap[m->ngap++ % MID_GAPS] = m->since; inc = MID_ONE / mid_cadence(m); slow = inc * 7 / 10; }
    m->since = 0;
    if (B && !P->over && !B->over && P->sum == B->sum && P->n == B->n) { m->ahead = false; memset(m->off, 0, sizeof m->off); } /* a mesma cena de novo: o jogo não atrasou, está parado */
    else {
      double old[4];
      memcpy(old, m->off, sizeof old);
      m->a = m->b; m->b = p;
      fresh = true;
      if (m->a < 0 || !mid_match(m)) { m->ahead = false; m->t = m->sched = MID_ONE; memset(m->off, 0, sizeof m->off); return true; }
      double size = 0, diff = 0;
      for (int k = 0; k < 4; k++) { size = fmax(size, fabs(m->off[k])); diff = fmax(diff, fabs(m->off[k] - old[k])); }
      m->ahead = size > 0 && diff <= size / 8;
      m->t -= MID_ONE; m->sched = 0;
    }
  }
  int limit = m->ahead ? 2 * MID_ONE : MID_ONE;
  if (m->sched < MID_ONE) {
    int x = m->t - m->sched;
    m->sched += inc;
    if (m->sched > MID_ONE - 8) m->sched = MID_ONE; /* um terço não é exato */
    m->t += x > 0 ? slow : inc * 13 / 10;
    if (x > 0 ? m->t < m->sched : m->t > m->sched) m->t = m->sched;
    if (m->t < 0) m->t = 0;
    if (m->t > limit) m->t = limit;
  } else if (m->t < limit) m->t = m->t < MID_ONE ? mid_min(m->t + inc, MID_ONE) : mid_min(m->t + slow, limit);
  else if (m->t > limit) m->t = mid_max(m->t - slow, limit);
  return fresh || m->t != before;
}

/* ---------------- vértices e polígonos ---------------- */

static void submit_polygon(Gpu3D *g) {
  Vtx cv[10];
  Vtx *reused[2] = {NULL, NULL};
  int clipstart = 0, lastpolyverts = 0;
  int nverts = (g->polymode & 1) ? 4 : 3;
  Vtx *t = g->tvtx;
  uint32_t attr = g->cur_polyattr;
  if (g->mid) mid_record(g, nverts);

  /* descarte pela face: o vetor normal da face no espaço de recorte, reduzido de 4 em 4 bits até caber em 32 bits */
  int64_t nx = ((int64_t)(t[0].pos[1] - t[1].pos[1]) * (t[2].pos[3] - t[1].pos[3])) - ((int64_t)(t[0].pos[3] - t[1].pos[3]) * (t[2].pos[1] - t[1].pos[1]));
  int64_t ny = ((int64_t)(t[0].pos[3] - t[1].pos[3]) * (t[2].pos[0] - t[1].pos[0])) - ((int64_t)(t[0].pos[0] - t[1].pos[0]) * (t[2].pos[3] - t[1].pos[3]));
  int64_t nz = ((int64_t)(t[0].pos[0] - t[1].pos[0]) * (t[2].pos[1] - t[1].pos[1])) - ((int64_t)(t[0].pos[1] - t[1].pos[1]) * (t[2].pos[0] - t[1].pos[0]));
  while ((((nx >> 31) ^ (nx >> 63)) != 0) || (((ny >> 31) ^ (ny >> 63)) != 0) || (((nz >> 31) ^ (nz >> 63)) != 0)) { nx >>= 4; ny >>= 4; nz >>= 4; }
  int64_t dot = (int64_t)t[1].pos[0] * nx + (int64_t)t[1].pos[1] * ny + (int64_t)t[1].pos[3] * nz;
  bool facing = dot <= 0;
  if (dot < 0 && !(attr & (1u << 7))) { g->last_strip = NULL; return; }
  if (dot > 0 && !(attr & (1u << 6))) { g->last_strip = NULL; return; }

  /* em tiras o polígono pode ficar com os dois últimos vértices (já recortados) do anterior, se forem do mesmo tipo e inteiros */
  Poly *ls = g->last_strip;
  if (g->polymode >= 2 && ls) {
    int id0, id1;
    if (g->polymode == 2) { id0 = (g->consecutive & 1) ? 2 : 0; id1 = (g->consecutive & 1) ? 1 : 2; lastpolyverts = 3; }
    else { id0 = 3; id1 = 2; lastpolyverts = 4; }
    if (ls->nv == lastpolyverts && !ls->v[id0]->clipped && !ls->v[id1]->clipped) {
      reused[0] = ls->v[id0];
      reused[1] = ls->v[id1];
      cv[0] = *reused[0];
      cv[1] = *reused[1];
      clipstart = 2;
    }
  }
  for (int i = clipstart; i < nverts; i++) cv[i] = t[i];

  /* recorta: Z, depois Y, depois X */
  nverts = clip_plane(cv, nverts, 2, clipstart, attr);
  if (nverts) nverts = clip_plane(cv, nverts, 1, clipstart, attr);
  if (nverts) nverts = clip_plane(cv, nverts, 0, clipstart, attr);
  if (nverts == 0) { g->last_strip = NULL; return; }

  /* a memória de polígonos e a de vértices têm limite: o excesso é descartado e liga o bit 13 do DISP3DCNT */
  if (g->npoly >= MAX_POLYS || g->nvert + nverts > MAX_VERTS) {
    g->last_strip = NULL;
    g->disp3dcnt |= 1u << 13;
    return;
  }

  /* posição de tela inteira: W de 24 bits, divisão de 32 bits (W > 0xFFFF perde 1 bit), resultado nos 9 e 8 bits baixos */
  for (int i = clipstart; i < nverts; i++) {
    Vtx *v = &cv[i];
    v->pos[3] &= 0x00FFFFFF;
    uint32_t px, py, w = (uint32_t)v->pos[3];
    if (w == 0) { px = 0; py = 0; }
    else {
      px = (uint32_t)v->pos[0] + w;
      py = (uint32_t)(-v->pos[1]) + w;
      uint32_t den = w;
      if (w > 0xFFFF) { px >>= 1; py >>= 1; den >>= 1; }
      den <<= 1;
      px = ((px * g->viewport[4]) / den) + g->viewport[0];
      py = ((py * g->viewport[5]) / den) + g->viewport[3];
    }
    v->fx = px & 0x1FF;
    v->fy = py & 0xFF;
    v->hx = v->fx;
    v->hy = v->fy;
    if (w) { /* a mesma conta sem arredondar; onde a do aparelho deu a volta (coordenada fora dos 9 e 8 bits), vale a dele */
      double hx = ((double)v->pos[0] + w) * g->viewport[4] / (2.0 * w) + g->viewport[0] + (double)v->fx - (double)px;
      double hy = ((double)w - v->pos[1]) * g->viewport[5] / (2.0 * w) + g->viewport[3] + (double)v->fy - (double)py;
      if (fabs(hx - v->fx) < 1.5 && fabs(hy - v->fy) < 1.5) { v->hx = hx; v->hy = hy; }
    }
  }

  /* ponto de profundidade zero: todos os vértices na mesma posição de tela e com W acima do limite do registrador 0x04000610 */
  if (!(attr & (1u << 13))) {
    bool zerodot = true, allbehind = true;
    for (int i = 0; i < nverts; i++) {
      if (cv[i].fx != cv[0].fx || cv[i].fy != cv[0].fy) { zerodot = false; break; }
      if ((uint32_t)cv[i].pos[3] <= g->zero_dot_w) { allbehind = false; break; }
    }
    if (zerodot && allbehind) { g->last_strip = NULL; return; }
  }

  /* o polígono de verdade */
  Poly *p = &g->pram[g->cur_bank][g->npoly++];
  memset(p, 0, sizeof *p);
  p->attr = attr;
  p->tex = g->texparam;
  p->pltt = g->pltt_base;
  p->facing = facing;
  uint32_t texfmt = (g->texparam >> 26) & 7, alpha = (attr >> 16) & 31;
  p->translucent = texfmt == 1 || texfmt == 6 || (alpha > 0 && alpha < 31);
  p->shadow_mask = (attr & 0x3F000030) == 0x30;
  p->shadow = (attr & 0x30) == 0x30 && !p->shadow_mask;
  if (!p->translucent) g->nopaque++;
  Vtx *vram = g->vram[g->cur_bank];
  if (g->last_strip && clipstart > 0) {
    if (nverts == lastpolyverts) { p->v[0] = reused[0]; p->v[1] = reused[1]; }
    else {
      vram[g->nvert] = *reused[0];
      p->v[0] = &vram[g->nvert];
      vram[g->nvert + 1] = *reused[1];
      p->v[1] = &vram[g->nvert + 1];
      g->nvert += 2;
    }
    p->nv += 2;
  }
  for (int i = clipstart; i < nverts; i++) {
    Vtx *v = &vram[g->nvert++];
    *v = cv[i];
    p->v[i] = v;
    p->nv++;
    for (int k = 0; k < 3; k++) {
      v->fcol[k] = v->col[k] >> 12;
      if (v->fcol[k]) v->fcol[k] = (v->fcol[k] << 4) + 0xF;
    }
  }

  /* limites do polígono, e o tamanho de W que normaliza W e Z */
  int vtop = 0, vbot = 0, ytop = 192, ybot = 0, xtop = 256, xbot = 0;
  uint32_t wsize = 0;
  for (int i = 0; i < nverts; i++) {
    Vtx *v = p->v[i];
    if (v->fy < ytop) { xtop = v->fx; ytop = v->fy; vtop = i; }
    if (v->fy > ybot || (v->fy == ybot && v->fx > xbot)) { xbot = v->fx; ybot = v->fy; vbot = i; }
    uint32_t w = (uint32_t)v->pos[3];
    if (w == 0) p->degenerate = true;
    while ((w >> wsize) && wsize < 32) wsize += 4;
  }
  p->vtop = vtop; p->vbot = vbot; p->ytop = ytop; p->ybot = ybot; p->xtop = xtop; p->xbot = xbot;
  if (ybot > 192) p->degenerate = true;
  p->sortkey = ((uint32_t)ybot << 8) | (uint32_t)ytop;
  if (p->translucent) p->sortkey |= 0x10000;
  p->wbuf = g->flush_attr & 2;
  for (int i = 0; i < nverts; i++) {
    Vtx *v = p->v[i];
    int32_t w, wshifted;
    if (wsize < 16) { w = v->pos[3] << (16 - wsize); wshifted = w >> (16 - wsize); }
    else { w = v->pos[3] >> (wsize - 16); wshifted = w << (wsize - 16); }
    int32_t z;
    if (g->flush_attr & 2) z = wshifted;
    else if (v->pos[3]) z = (int32_t)(((((int64_t)v->pos[2] * 0x4000) / v->pos[3]) + 0x3FFF) * 0x200);
    else z = 0x7FFE00;
    if (z < 0) z = 0;
    else if (z > 0xFFFFFF) z = 0xFFFFFF;
    p->fz[i] = z;
    p->fw[i] = w;
  }
  g->last_strip = g->polymode >= 2 ? p : NULL;
}

static void submit_vertex(Gpu3D *g) {
  if (g->clip_dirty) clip_update(g);
  const int32_t *m = g->clip;
  int64_t x = g->cur_vtx[0], y = g->cur_vtx[1], z = g->cur_vtx[2];
  Vtx *v = &g->tvtx[g->vnum_in_poly];
  v->pos[0] = (int32_t)((x * m[0] + y * m[4] + z * m[8] + (int64_t)0x1000 * m[12]) >> 12);
  v->pos[1] = (int32_t)((x * m[1] + y * m[5] + z * m[9] + (int64_t)0x1000 * m[13]) >> 12);
  v->pos[2] = (int32_t)((x * m[2] + y * m[6] + z * m[10] + (int64_t)0x1000 * m[14]) >> 12);
  v->pos[3] = (int32_t)((x * m[3] + y * m[7] + z * m[11] + (int64_t)0x1000 * m[15]) >> 12);
  for (int k = 0; k < 3; k++) v->col[k] = (int32_t)(((uint32_t)g->vcol[k] << 12) + 0xFFF);
  if ((g->texparam >> 30) == 3) { /* coordenadas de textura geradas pelo vértice */
    v->tc[0] = (int16_t)(((x * g->tex[0] + y * g->tex[4] + z * g->tex[8]) >> 24) + g->raw_tc[0]);
    v->tc[1] = (int16_t)(((x * g->tex[1] + y * g->tex[5] + z * g->tex[9]) >> 24) + g->raw_tc[1]);
  } else { v->tc[0] = g->tc[0]; v->tc[1] = g->tc[1]; }
  v->clipped = false;
  for (int k = 0; k < 3; k++) v->obj[k] = g->cur_vtx[k];
  g->vnum_in_poly++;
  Vtx *tv = g->tvtx;
  switch (g->polymode) {
  case 0:
    if (g->vnum_in_poly == 3) { g->vnum_in_poly = 0; submit_polygon(g); g->consecutive++; }
    break;
  case 1:
    if (g->vnum_in_poly == 4) { g->vnum_in_poly = 0; submit_polygon(g); g->consecutive++; }
    break;
  case 2: /* tira de triângulos: a ordem dos dois primeiros vértices alterna */
    if (g->consecutive & 1) {
      Vtx tmp = tv[1]; tv[1] = tv[0]; tv[0] = tmp;
      g->vnum_in_poly = 2;
      submit_polygon(g);
      g->consecutive++;
      tv[1] = tv[2];
    } else if (g->vnum_in_poly == 3) {
      g->vnum_in_poly = 2;
      submit_polygon(g);
      g->consecutive++;
      tv[0] = tv[1];
      tv[1] = tv[2];
    }
    break;
  default: /* tira de quadriláteros */
    if (g->vnum_in_poly == 4) {
      Vtx tmp = tv[3]; tv[3] = tv[2]; tv[2] = tmp;
      g->vnum_in_poly = 2;
      submit_polygon(g);
      g->consecutive++;
      tv[0] = tv[3];
      tv[1] = tv[2];
    }
    break;
  }
}

static const uint8_t NPARAMS[0x73] = {
    [0x10] = 1, [0x11] = 0, [0x12] = 1, [0x13] = 1, [0x14] = 1, [0x15] = 0, [0x16] = 16, [0x17] = 12, [0x18] = 16, [0x19] = 12, [0x1A] = 9, [0x1B] = 3, [0x1C] = 3,
    [0x20] = 1, [0x21] = 1, [0x22] = 1, [0x23] = 2, [0x24] = 1, [0x25] = 1, [0x26] = 1, [0x27] = 1, [0x28] = 1, [0x29] = 1, [0x2A] = 1, [0x2B] = 1,
    [0x30] = 1, [0x31] = 1, [0x32] = 1, [0x33] = 1, [0x34] = 32, [0x40] = 1, [0x41] = 0, [0x50] = 1, [0x60] = 1, [0x70] = 3, [0x71] = 2, [0x72] = 1};

static bool valid_cmd(int c) {
  static const uint8_t ok[] = {0x00, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26,
                               0x27, 0x28, 0x29, 0x2A, 0x2B, 0x30, 0x31, 0x32, 0x33, 0x34, 0x40, 0x41, 0x50, 0x60, 0x70, 0x71, 0x72};
  for (size_t i = 0; i < sizeof ok; i++) if (ok[i] == c) return true;
  return false;
}

/* ---------------- tempo da FIFO de comandos ---------------- */

/* Quanto o motor de geometria leva em cada comando, em ciclos do barramento (33,5 MHz), como na tabela de tempos do GBATEK; o que não está nela (NOP e códigos
 * inválidos) gasta só o ciclo de retirar a entrada da fila. A SWAP_BUFFERS leva 392 e depois o motor para até o VBlank. */
static uint16_t gx_cost(int cmd) {
  switch (cmd) {
  case 0x10: return 1;
  case 0x11: return 17;
  case 0x12: return 36;
  case 0x13: return 17;
  case 0x14: return 36;
  case 0x15: return 19;
  case 0x16: return 34;
  case 0x17: return 30;
  case 0x18: return 35;
  case 0x19: return 31;
  case 0x1A: return 28;
  case 0x1B: case 0x1C: return 22;
  case 0x21: return 9;
  case 0x23: return 9;
  case 0x24: case 0x25: case 0x26: case 0x27: case 0x28: return 8;
  case 0x30: case 0x31: return 4;
  case 0x32: return 6;
  case 0x34: return 32;
  case 0x50: return 392;
  case 0x70: return 103;
  case 0x71: return 9;
  case 0x72: return 5;
  default: return 1;
  }
}

enum { GX_PIPE = 4, GX_FIFO = 256, GX_HALF = 128 };

/* Tempo da FIFO (18/11/2026): código próprio, não traduzido do melonDS. As regras (FIFO de 256 entradas e PIPE de 4, DMA de modo 7 em rajadas de 112 palavras com a FIFO abaixo de metade, interrupção do GXFIFO
 * por nível, motor parado pelo SWAP_BUFFERS até o VBlank) estão no GBATEK; o momento em que o aparelho olha o nível (a retirada que deixa o PIPE com 2 ou menos) foi conferido medindo o melonDS como oráculo,
 * pela ordem dos comandos que um jogo real manda (docs/testes-e-verificacao.md, "O que o diferencial não via").
 *
 * A fila de tempo guarda o instante de saída de cada entrada; `gx_pipe` e `gx_fifo` dizem quantas estão no PIPE (até 4) e na FIFO (até 256). Uma entrada nova
 * entra no PIPE se a FIFO estiver vazia e o PIPE não estiver cheio; senão, na FIFO. Quando uma retirada deixa o PIPE com 2 ou menos, ele puxa até 2 da FIFO. */
static void gx_flag_done(Gpu3D *g, uint8_t f) {
  if (f & 1) g->gx_pushpop--;
  if (f & 2) g->gx_tests--;
}

/* Os bits 14 (pilha) e 0 (teste) do GXSTAT só caem quando o comando termina de rodar, não quando o motor retira a entrada: um BOX_TEST leva 103 ciclos depois da retirada. */
static void gx_pop_one(Gpu3D *g) {
  uint8_t f = g->gx_flag[g->gx_head];
  uint16_t tail = g->gx_tail[g->gx_head];
  if (f) {
    if (!tail) gx_flag_done(g, f);
    else {
      if (g->gx_npend == 16) { gx_flag_done(g, g->gx_pend_flag[0]); memmove(&g->gx_pend_end[0], &g->gx_pend_end[1], 15 * sizeof g->gx_pend_end[0]); memmove(&g->gx_pend_flag[0], &g->gx_pend_flag[1], 15); g->gx_npend--; }
      g->gx_pend_end[g->gx_npend] = g->gx_pop[g->gx_head] + tail;
      g->gx_pend_flag[g->gx_npend++] = f;
    }
  }
  g->gx_head = (g->gx_head + 1) & (GX_RING - 1);
  g->gx_cnt--;
  g->gx_pipe--;
  if (g->gx_pipe <= 2) {
    int m = g->gx_fifo < 2 ? g->gx_fifo : 2;
    g->gx_pipe += m;
    g->gx_fifo -= m;
  }
}

/* Tira da fila as entradas que o motor já retirou até o instante t. */
static void gx_sync(Gpu3D *g, int64_t t) {
  while (g->gx_cnt && g->gx_pop[g->gx_head] <= t) gx_pop_one(g);
  for (int i = 0; i < g->gx_npend;) {
    if (g->gx_pend_end[i] <= t) {
      gx_flag_done(g, g->gx_pend_flag[i]);
      g->gx_npend--;
      memmove(&g->gx_pend_end[i], &g->gx_pend_end[i + 1], (size_t)(g->gx_npend - i) * sizeof g->gx_pend_end[0]);
      memmove(&g->gx_pend_flag[i], &g->gx_pend_flag[i + 1], (size_t)(g->gx_npend - i));
    } else i++;
  }
}

/* O nível que o GXSTAT mostra é o da FIFO, sem o PIPE. */
static inline uint32_t gx_level(const Gpu3D *g) { return (uint32_t)g->gx_fifo; }

static inline int64_t gx_now(const NDS *n) { return n->g3.gx_clock_on ? n->g3.gx_clock : n->c9.time; }

/* O instante do próximo VBlank, para quem escreve com a FIFO cheia e o motor parado. */
static int64_t gx_next_vblank(const NDS *n) {
  int d = (SCREEN_H - n->line + LINES) % LINES;
  if (d == 0) d = LINES;
  return n->line_start + (int64_t)d * LINE_CYCLES;
}

/* A interrupção e o DMA de modo 7 olham a FIFO a cada retirada que deixa o PIPE com 2 ou menos (e na escrita do GXSTAT). Acha a primeira dessas retiradas, daqui
 * para a frente, em que o jogo é atendido: a FIFO vazia (modo 2 da interrupção) ou abaixo de metade (modo 1 e DMA). */
static void gx_schedule(NDS *n) {
  Gpu3D *g = &n->g3;
  gx_sync(g, gx_now(n));
  uint32_t mode = g->gxstat >> 30;
  bool dma = nds_dma7_active(n);
  bool irq = (mode == 1 || mode == 2) && !(n->iflag[0] & (1u << IRQ_GXFIFO)); /* com o pedido já pendente, outro não muda nada */
  int64_t best = INT64_MAX;
  if ((dma || irq) && g->gx_cnt) {
    int p = g->gx_pipe, f = g->gx_fifo;
    for (uint32_t k = 0; k < g->gx_cnt; k++) {
      int64_t t = g->gx_pop[(g->gx_head + k) & (GX_RING - 1)];
      if (t == INT64_MAX) break;
      p--;
      if (p > 2) continue;
      int m = f < 2 ? f : 2;
      p += m;
      f -= m;
      if ((dma && f < GX_HALF) || (irq && ((mode == 2 && f == 0) || (mode == 1 && f < GX_HALF)))) { best = t; break; }
    }
  }
  n->ev[EV_GX] = best;
}

/* Uma entrada (comando e parâmetro) entra na fila: `idx` é a posição do parâmetro (0 para os comandos sem parâmetro), `np` quantos o comando leva. */
static void gx_entry(NDS *n, int cmd, int np, int idx, uint32_t param) {
  Gpu3D *g = &n->g3;
  int need = np ? np : 1;
  int64_t arr = gx_now(n);
  gx_sync(g, arr);
  if (g->gx_fifo >= GX_FIFO && !g->in_dma) { /* FIFO cheia: o processador espera uma vaga (ou o VBlank, se o motor estiver parado) */
    int64_t t = g->gx_halted ? gx_next_vblank(n) : g->gx_pop[(g->gx_head + 1) & (GX_RING - 1)];
    if (t > arr && t != INT64_MAX) {
      Cpu *c = &n->c9;
      if (c->tmode && c->in_exec) c->dma_stall += t - arr; else c->time += t - arr; /* sem a temporização do barramento a duração da instrução não vem do dma_stall */
      arr = t;
      gx_sync(g, arr);
    }
  }
  if (g->gx_cnt >= GX_RING - 1) { /* a fila de tempo transbordou (o jogo escreveu muito com o motor parado): descarta a entrada mais antiga */
    gx_pop_one(g);
  }
  uint32_t slot = (g->gx_head + g->gx_cnt) & (GX_RING - 1);
  bool last = idx >= need - 1;
  uint16_t tail = 0;
  if (last) { int extra = 2 * ((int)gx_cost(cmd) - need); tail = (uint16_t)(extra > 0 ? extra : 0); }
  uint8_t flag = 0;
  if (cmd == 0x11 || cmd == 0x12) flag = 1;
  else if (cmd >= 0x70 && cmd <= 0x72) flag = 2;
  if (g->gx_halted) g->gx_pop[slot] = INT64_MAX;
  else {
    int64_t start = g->gx_free > arr ? g->gx_free : arr;
    int64_t pop = start + 2; /* retirar uma entrada leva um ciclo do barramento */
    g->gx_pop[slot] = pop;
    g->gx_free = pop + tail;
  }
  g->gx_tail[slot] = tail;
  g->gx_flag[slot] = flag;
  if (flag & 1) g->gx_pushpop++;
  if (flag & 2) g->gx_tests++;
  g->gx_cnt++;
  if (g->gx_fifo == 0 && g->gx_pipe < GX_PIPE) g->gx_pipe++; else g->gx_fifo++;
  if (cmd == 0x50 && last) g->gx_halted = true; /* depois do SWAP_BUFFERS o motor só anda no VBlank */
  if (n->ev[EV_GX] == INT64_MAX && ((g->gxstat >> 30) || nds_dma7_active(n))) gx_schedule(n);
}

/* No VBlank o motor parado pelo SWAP_BUFFERS volta a andar e retira o que esperava na fila. */
static void gx_release(NDS *n, int64_t t) {
  Gpu3D *g = &n->g3;
  if (!g->gx_halted) return;
  g->gx_halted = false;
  gx_sync(g, t);
  int64_t free = g->gx_free > t ? g->gx_free : t;
  for (uint32_t i = 0; i < g->gx_cnt; i++) {
    uint32_t s = (g->gx_head + i) & (GX_RING - 1);
    if (g->gx_pop[s] != INT64_MAX) continue;
    g->gx_pop[s] = free + 2;
    free = g->gx_pop[s] + g->gx_tail[s];
  }
  g->gx_free = free;
  gx_schedule(n);
}

/* A interrupção da FIFO: vazia (modo 2) ou abaixo de metade (modo 1). */
void g3_irq_check(NDS *n) {
  Gpu3D *g = &n->g3;
  gx_sync(g, gx_now(n));
  uint32_t mode = g->gxstat >> 30, lv = gx_level(g);
  if ((mode == 1 && lv < GX_HALF) || (mode == 2 && lv == 0)) nds_raise_irq(n, 0, IRQ_GXFIFO);
}

/* O DMA de modo 7 transfere até 112 palavras de uma vez, e só quando a FIFO está abaixo de metade. */
void g3_dma7_try(NDS *n) {
  Gpu3D *g = &n->g3;
  gx_sync(g, gx_now(n));
  if (nds_dma7_active(n) && gx_level(g) < GX_HALF) nds_dma7_burst(n); /* se ainda estiver abaixo de metade, o próximo pedido vem na próxima retirada que reabastece o PIPE (gx_schedule) */
  gx_schedule(n);
}

/* A interrupção da FIFO é de NÍVEL: ao limpar o pedido com a condição ainda verdadeira (FIFO abaixo de metade no modo 1, vazia no modo 2) ele volta na hora, sem esperar uma
 * retirada. Sem isso, um jogo cuja rotina de interrupção reconhece o pedido depois de a fila esvaziar (o que acontece com o tempo do barramento ligado, em que o processador é mais lento
 * que a FIFO) nunca mais recebe a interrupção e para esperando por ela (o White travava a partir do quadro 640 com POKE_DS_TIMING=1). O melonDS refaz essa checagem a cada escrita no IF. */
void g3_irq_acked(NDS *n) { g3_irq_check(n); gx_schedule(n); }

void g3_event(NDS *n, int64_t when) {
  Gpu3D *g = &n->g3;
  g->gx_clock = when;
  g->gx_clock_on = true;
  g3_irq_check(n);
  g3_dma7_try(n);
  g->gx_clock_on = false;
  gx_schedule(n);
}

/* ---------------- comandos ---------------- */

/* BOX_TEST: os oito cantos da caixa passam pela matriz de recorte e cada uma das seis faces é recortada pelo mesmo algoritmo do desenho (com o plano
 * distante decidido pelo atributo corrente); basta uma face deixar algum vértice dentro do volume. A caixa que envolve o volume inteiro, sem que
 * nenhuma face o toque, dá falso. Largura, altura e profundidade somam em 16 bits, como no aparelho. */
static void box_test(NDS *n, const uint32_t *p) {
  Gpu3D *g = &n->g3;
  if (g->clip_dirty) clip_update(g);
  int16_t x0 = (int16_t)p[0], y0 = (int16_t)(p[0] >> 16), z0 = (int16_t)p[1];
  int16_t x1 = (int16_t)(x0 + (int16_t)(p[1] >> 16)), y1 = (int16_t)(y0 + (int16_t)p[2]), z1 = (int16_t)(z0 + (int16_t)(p[2] >> 16));
  const int16_t cx[8] = {x0, x1, x1, x0, x0, x0, x1, x1}, cy[8] = {y0, y0, y1, y1, y1, y0, y0, y1}, cz[8] = {z0, z0, z0, z0, z1, z1, z1, z1};
  static const uint8_t FACE[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 3, 4, 5}, {1, 2, 7, 6}, {0, 1, 6, 5}, {2, 3, 4, 7}};
  Vtx cube[8];
  memset(cube, 0, sizeof cube);
  const int32_t *m = g->clip;
  for (int i = 0; i < 8; i++) {
    int64_t x = cx[i], y = cy[i], z = cz[i];
    for (int k = 0; k < 4; k++) cube[i].pos[k] = (int32_t)((x * m[k] + y * m[4 + k] + z * m[8 + k] + (int64_t)0x1000 * m[12 + k]) >> 12);
  }
  g->gxstat &= ~2u;
  for (int f = 0; f < 6; f++) {
    Vtx face[10];
    for (int k = 0; k < 4; k++) face[k] = cube[FACE[f][k]];
    int nv = clip_plane(face, 4, 2, 0, g->cur_polyattr);
    if (nv) nv = clip_plane(face, nv, 1, 0, g->cur_polyattr);
    if (nv) nv = clip_plane(face, nv, 0, 0, g->cur_polyattr);
    if (nv > 0) { g->gxstat |= 2u; return; }
  }
}

static void exec_cmd(NDS *n, int cmd, const uint32_t *p) {
  Gpu3D *g = &n->g3;
  switch (cmd) {
  case 0x10: g->mode = p[0] & 3; break;
  /* Pilhas como o aparelho: o ponteiro de posição/vetor tem 6 bits e o acesso usa os 5 de baixo, então empilhar, desempilhar, salvar e restaurar
   * além do limite ligam o erro (GXSTAT bit 15) mas ainda leem ou gravam a entrada, e o ponteiro dá a volta. As de projeção e textura têm um
   * nível só; salvar e restaurar nelas não usam o ponteiro. */
  case 0x11: /* MTX_PUSH */
    if (g->mode == 0) { if (g->proj_sp > 0) g->gxstat |= 0x8000; memcpy(g->proj_stack, g->proj, 64); g->proj_sp = (g->proj_sp + 1) & 1; }
    else if (g->mode == 3) { if (g->tex_sp > 0) g->gxstat |= 0x8000; memcpy(g->tex_stack, g->tex, 64); g->tex_sp = (g->tex_sp + 1) & 1; }
    else {
      if (g->sp > 30) g->gxstat |= 0x8000;
      memcpy(g->pos_stack[g->sp & 31], g->pos, 64); memcpy(g->vec_stack[g->sp & 31], g->vec, 64);
      g->sp = (g->sp + 1) & 63;
    }
    break;
  case 0x12: { /* MTX_POP */
    int k = (int32_t)(p[0] << 26) >> 26; /* inteiro de 6 bits com sinal */
    if (g->mode == 0) {
      if (g->proj_sp == 0) g->gxstat |= 0x8000;
      g->proj_sp = (g->proj_sp - 1) & 1;
      memcpy(g->proj, g->proj_stack, 64); g->clip_dirty = true;
    } else if (g->mode == 3) {
      if (g->tex_sp == 0) g->gxstat |= 0x8000;
      g->tex_sp = (g->tex_sp - 1) & 1;
      memcpy(g->tex, g->tex_stack, 64);
    } else {
      g->sp = (g->sp - k) & 63;
      if (g->sp > 30) g->gxstat |= 0x8000;
      memcpy(g->pos, g->pos_stack[g->sp & 31], 64); memcpy(g->vec, g->vec_stack[g->sp & 31], 64); g->clip_dirty = true;
    }
    break;
  }
  case 0x13: { /* MTX_STORE */
    int idx = p[0] & 31;
    if (g->mode == 0) memcpy(g->proj_stack, g->proj, 64);
    else if (g->mode == 3) memcpy(g->tex_stack, g->tex, 64);
    else { if (idx > 30) g->gxstat |= 0x8000; memcpy(g->pos_stack[idx], g->pos, 64); memcpy(g->vec_stack[idx], g->vec, 64); }
    break;
  }
  case 0x14: { /* MTX_RESTORE */
    int idx = p[0] & 31;
    if (g->mode == 0) { memcpy(g->proj, g->proj_stack, 64); g->clip_dirty = true; }
    else if (g->mode == 3) memcpy(g->tex, g->tex_stack, 64);
    else { if (idx > 30) g->gxstat |= 0x8000; memcpy(g->pos, g->pos_stack[idx], 64); memcpy(g->vec, g->vec_stack[idx], 64); g->clip_dirty = true; }
    break;
  }
  case 0x15: mtx_store_both(g, IDENT, true); break;
  case 0x16: { int32_t m[16]; for (int i = 0; i < 16; i++) m[i] = (int32_t)p[i]; mtx_store_both(g, m, true); break; }
  case 0x17: {
    int32_t m[16] = {(int32_t)p[0], (int32_t)p[1], (int32_t)p[2], 0, (int32_t)p[3], (int32_t)p[4], (int32_t)p[5], 0,
                     (int32_t)p[6], (int32_t)p[7], (int32_t)p[8], 0, (int32_t)p[9], (int32_t)p[10], (int32_t)p[11], 0x1000};
    mtx_store_both(g, m, true);
    break;
  }
  case 0x18: { int32_t m[16]; for (int i = 0; i < 16; i++) m[i] = (int32_t)p[i]; mtx_mult(g, m); break; }
  case 0x19: {
    int32_t m[16] = {(int32_t)p[0], (int32_t)p[1], (int32_t)p[2], 0, (int32_t)p[3], (int32_t)p[4], (int32_t)p[5], 0,
                     (int32_t)p[6], (int32_t)p[7], (int32_t)p[8], 0, (int32_t)p[9], (int32_t)p[10], (int32_t)p[11], 0x1000};
    mtx_mult(g, m);
    break;
  }
  case 0x1A: {
    int32_t m[16] = {(int32_t)p[0], (int32_t)p[1], (int32_t)p[2], 0, (int32_t)p[3], (int32_t)p[4], (int32_t)p[5], 0,
                     (int32_t)p[6], (int32_t)p[7], (int32_t)p[8], 0, 0, 0, 0, 0x1000};
    mtx_mult(g, m);
    break;
  }
  case 0x1B: { /* MTX_SCALE: não vale para a matriz de vetores */
    int32_t m[16];
    memcpy(m, IDENT, 64);
    m[0] = (int32_t)p[0]; m[5] = (int32_t)p[1]; m[10] = (int32_t)p[2];
    int mode = g->mode;
    if (mode == 2) g->mode = 1;
    mtx_mult(g, m);
    g->mode = mode;
    break;
  }
  case 0x1C: { /* MTX_TRANS */
    int32_t m[16];
    memcpy(m, IDENT, 64);
    m[12] = (int32_t)p[0]; m[13] = (int32_t)p[1]; m[14] = (int32_t)p[2];
    mtx_mult(g, m);
    break;
  }
  case 0x20: g->vcol[0] = p[0] & 31; g->vcol[1] = (p[0] >> 5) & 31; g->vcol[2] = (p[0] >> 10) & 31; break;
  case 0x21:
    g->normal[0] = (int16_t)(sx10(p[0])); g->normal[1] = (int16_t)(sx10(p[0] >> 10)); g->normal[2] = (int16_t)(sx10(p[0] >> 20));
    calc_lighting(g);
    break;
  case 0x22:
    g->raw_tc[0] = (int16_t)p[0]; g->raw_tc[1] = (int16_t)(p[0] >> 16);
    if ((g->texparam >> 30) == 1) {
      g->tc[0] = (int16_t)(wrap((int64_t)g->raw_tc[0] * g->tex[0] + (int64_t)g->raw_tc[1] * g->tex[4] + g->tex[8] + g->tex[12]) >> 12);
      g->tc[1] = (int16_t)(wrap((int64_t)g->raw_tc[0] * g->tex[1] + (int64_t)g->raw_tc[1] * g->tex[5] + g->tex[9] + g->tex[13]) >> 12);
    } else { g->tc[0] = g->raw_tc[0]; g->tc[1] = g->raw_tc[1]; }
    break;
  case 0x23: g->cur_vtx[0] = (int16_t)p[0]; g->cur_vtx[1] = (int16_t)(p[0] >> 16); g->cur_vtx[2] = (int16_t)p[1]; submit_vertex(g); break;
  case 0x24: g->cur_vtx[0] = (int16_t)((p[0] & 0x3FF) << 6); g->cur_vtx[1] = (int16_t)((p[0] & 0xFFC00) >> 4); g->cur_vtx[2] = (int16_t)((p[0] & 0x3FF00000) >> 14); submit_vertex(g); break;
  case 0x25: g->cur_vtx[0] = (int16_t)p[0]; g->cur_vtx[1] = (int16_t)(p[0] >> 16); submit_vertex(g); break;
  case 0x26: g->cur_vtx[0] = (int16_t)p[0]; g->cur_vtx[2] = (int16_t)(p[0] >> 16); submit_vertex(g); break;
  case 0x27: g->cur_vtx[1] = (int16_t)p[0]; g->cur_vtx[2] = (int16_t)(p[0] >> 16); submit_vertex(g); break;
  case 0x28:
    g->cur_vtx[0] = (int16_t)(g->cur_vtx[0] + sx10(p[0])); g->cur_vtx[1] = (int16_t)(g->cur_vtx[1] + sx10(p[0] >> 10)); g->cur_vtx[2] = (int16_t)(g->cur_vtx[2] + sx10(p[0] >> 20));
    submit_vertex(g);
    break;
  case 0x29: g->polyattr_next = p[0]; break;
  case 0x2A: g->texparam = p[0]; break;
  case 0x2B: g->pltt_base = p[0] & 0x1FFF; break;
  case 0x30:
    for (int k = 0; k < 3; k++) { g->mat_dif[k] = (p[0] >> (5 * k)) & 31; g->mat_amb[k] = (p[0] >> (16 + 5 * k)) & 31; }
    if (p[0] & 0x8000) for (int k = 0; k < 3; k++) g->vcol[k] = g->mat_dif[k];
    break;
  case 0x31:
    for (int k = 0; k < 3; k++) { g->mat_spe[k] = (p[0] >> (5 * k)) & 31; g->mat_emi[k] = (p[0] >> (16 + 5 * k)) & 31; }
    g->use_shine = p[0] & 0x8000;
    break;
  case 0x32: {
    int l = p[0] >> 30;
    int16_t d[3] = {(int16_t)sx10(p[0]), (int16_t)sx10(p[0] >> 10), (int16_t)sx10(p[0] >> 20)};
    for (int k = 0; k < 3; k++) {
      int32_t sum = wrap((int64_t)d[0] * g->vec[k] + (int64_t)d[1] * g->vec[4 + k] + (int64_t)d[2] * g->vec[8 + k]);
      g->light_dir[l][k] = (int16_t)((int32_t)((uint32_t)(-(sum >> 12)) << 21) >> 21); /* descarta 12 bits, nega, estende o sinal de 11 bits */
    }
    int32_t sum2 = wrap((int64_t)d[0] * g->vec[2] + (int64_t)d[1] * g->vec[6] + (int64_t)d[2] * g->vec[10]);
    int32_t den = -((int32_t)((uint32_t)sum2 << 9) >> 21) + (1 << 9);
    g->spec_recip[l] = den == 0 ? 0 : (1 << 18) / den;
    break;
  }
  case 0x33: { int l = p[0] >> 30; for (int k = 0; k < 3; k++) g->light_color[l][k] = (p[0] >> (5 * k)) & 31; break; }
  case 0x34:
    for (int i = 0; i < 32; i++) for (int k = 0; k < 4; k++) g->shine[i * 4 + k] = (uint8_t)(p[i] >> (8 * k));
    break;
  case 0x40:
    g->polymode = p[0] & 3;
    g->vnum_in_poly = 0;
    g->consecutive = 0;
    g->last_strip = NULL;
    g->cur_polyattr = g->polyattr_next;
    break;
  case 0x41: break;
  case 0x50: /* SWAP_BUFFERS: a lista montada vai para a renderização no próximo VBlank; o que vier depois já é do quadro seguinte (no aparelho esses comandos esperam na FIFO, com o motor parado até o VBlank) */
    g->flush_attr = p[0] & 3;
    g->swap_pending = true;
    g->sw_bank = g->cur_bank;
    g->sw_npoly = g->npoly;
    g->sw_nopaque = g->nopaque;
    if (g->mid) mid_swap(g->mid);
    g->cur_bank ^= 1; /* um SWAP_BUFFERS antes do VBlank que consumiu o anterior o substitui */
    g->nvert = 0;
    g->npoly = 0;
    g->nopaque = 0;
    g->last_strip = NULL;
    g->vnum_in_poly = 0;
    break;
  case 0x60: /* o eixo Y da viewport é invertido */
    g->viewport[0] = p[0] & 0xFF;
    g->viewport[1] = (191 - ((p[0] >> 8) & 0xFF)) & 0xFF;
    g->viewport[2] = (p[0] >> 16) & 0xFF;
    g->viewport[3] = (191 - (p[0] >> 24)) & 0xFF;
    g->viewport[4] = (g->viewport[2] - g->viewport[0] + 1) & 0x1FF;
    g->viewport[5] = (g->viewport[1] - g->viewport[3] + 1) & 0xFF;
    break;
  case 0x70: box_test(n, p); break;
  case 0x71: {
    if (g->clip_dirty) clip_update(g);
    int64_t x = sx16(p[0]), y = sx16(p[0] >> 16), z = sx16(p[1]);
    const int32_t *m = g->clip;
    g->pos_result[0] = (int32_t)((x * m[0] + y * m[4] + z * m[8] + (int64_t)0x1000 * m[12]) >> 12);
    g->pos_result[1] = (int32_t)((x * m[1] + y * m[5] + z * m[9] + (int64_t)0x1000 * m[13]) >> 12);
    g->pos_result[2] = (int32_t)((x * m[2] + y * m[6] + z * m[10] + (int64_t)0x1000 * m[14]) >> 12);
    g->pos_result[3] = (int32_t)((x * m[3] + y * m[7] + z * m[11] + (int64_t)0x1000 * m[15]) >> 12);
    break;
  }
  case 0x72: {
    int32_t v[3] = {sx10(p[0]), sx10(p[0] >> 10), sx10(p[0] >> 20)};
    for (int k = 0; k < 3; k++) {
      int32_t r = (int32_t)(((int64_t)v[0] * g->vec[k] + (int64_t)v[1] * g->vec[4 + k] + (int64_t)v[2] * g->vec[8 + k]) >> 9);
      g->vec_result[k] = (int16_t)(((uint32_t)r & 0x1000) ? ((uint32_t)r | 0xF000) : (uint32_t)r); /* bit 12 ligado: os de cima também (como a referência; fora de -1,0..1,0 o resultado é indefinido) */
    }
    break;
  }
  default: break;
  }
}

static void feed_advance(NDS *n) {
  Gpu3D *g = &n->g3;
  while (g->pack_n > 0) {
    int cmd = g->pack & 0xFF;
    g->pack >>= 8;
    g->pack_n--;
    if (cmd == 0) continue;
    if (!valid_cmd(cmd)) { gx_entry(n, cmd, 0, 0, 0); continue; } /* código inválido: a entrada sai da fila e não faz nada */
    int np = NPARAMS[cmd];
    if (np == 0) { gx_entry(n, cmd, 0, 0, 0); exec_cmd(n, cmd, g->cmd_param); continue; }
    g->cur_cmd = cmd;
    g->need = np;
    g->pn = 0;
    return;
  }
}

void g3_fifo_write(NDS *n, uint32_t v) {
  Gpu3D *g = &n->g3;
  if (g->need > 0) {
    gx_entry(n, g->cur_cmd, NPARAMS[g->cur_cmd], g->pn, v);
    g->cmd_param[g->pn++] = v;
    if (--g->need == 0) { exec_cmd(n, g->cur_cmd, g->cmd_param); feed_advance(n); }
    return;
  }
  g->pack = v;
  g->pack_n = 4;
  if (v == 0) gx_entry(n, 0, 0, 0, 0); /* uma palavra só de NOPs entra na fila como uma entrada */
  feed_advance(n);
}

void g3_cmd_write(NDS *n, int cmd, uint32_t v) {
  Gpu3D *g = &n->g3;
  if (cmd > 0x72 || !valid_cmd(cmd) || cmd == 0) { gx_entry(n, cmd, 0, 0, v); return; }
  int np = NPARAMS[cmd];
  if (np == 0) { gx_entry(n, cmd, 0, 0, v); exec_cmd(n, cmd, g->cmd_param); return; }
  if (g->dcmd != cmd) { g->dcmd = cmd; g->dpn = 0; }
  gx_entry(n, cmd, np, g->dpn, v);
  g->dparam[g->dpn++] = v;
  if (g->dpn == np) { g->dpn = 0; exec_cmd(n, cmd, g->dparam); }
}

/* ---------------- registradores ---------------- */

uint32_t g3_read(NDS *n, uint32_t a) {
  Gpu3D *g = &n->g3;
  uint32_t off = a & 0xFFFF;
  if (off == 0x320) return 46; /* RDLINES_COUNT: o valor de repouso da referência (o aparelho varia com a renderização) */
  if (off == 0x600) {
    gx_sync(g, gx_now(n));
    uint32_t lv = gx_level(g), v = (g->gxstat & 0x8002) | (g->sp & 31) << 8 | (g->proj_sp & 1) << 13 | (g->gx_pushpop > 0 ? 1u << 14 : 0) | (g->gx_tests > 0 ? 1u : 0) | (g->gxstat & 0xC0000000);
    v |= lv << 16 | (lv < GX_HALF ? 1u << 25 : 0) | (lv == 0 ? 1u << 26 : 0);
    if (g->gx_cnt || g->gx_halted || gx_now(n) < g->gx_free) v |= 1u << 27; /* motor ocupado: há entradas na fila, o último comando ainda roda ou ele espera o VBlank */
    return v;
  }
  if (off == 0x604) return (uint32_t)g->npoly | (uint32_t)g->nvert << 16; /* polígonos e vértices na lista em montagem */
  if (off >= 0x620 && off < 0x630) return (uint32_t)g->pos_result[(off - 0x620) >> 2];
  if (off >= 0x630 && off < 0x638) {
    int i = (off - 0x630) >> 1;
    return (uint16_t)g->vec_result[i] | (uint32_t)(uint16_t)g->vec_result[(i + 1) % 3] << 16;
  }
  if (off >= 0x640 && off < 0x680) {
    if (g->clip_dirty) clip_update(g);
    return (uint32_t)g->clip[(off - 0x640) >> 2];
  }
  if (off >= 0x680 && off < 0x6A4) {
    int i = (off - 0x680) >> 2; /* 3x3: linhas da matriz de vetores */
    return (uint32_t)g->vec[(i / 3) * 4 + i % 3];
  }
  if (off >= 0x330 && off < 0x340) return g->edge[(off - 0x330) >> 1] | (uint32_t)g->edge[((off - 0x330) >> 1) + 1] << 16;
  if (off >= 0x380 && off < 0x3C0) return g->toon[(off - 0x380) >> 1] | (uint32_t)g->toon[((off - 0x380) >> 1) + 1] << 16;
  return 0;
}

static uint16_t lane16(uint16_t old, uint32_t v, uint32_t m) { return (uint16_t)((old & ~m) | (v & m)); }

/* mask = bytes que o acesso escreveu (o registrador tem 32 bits, mas o jogo pode escrever 8 ou 16); a FIFO e as portas de comando
 * só aceitam palavras inteiras */
void g3_write(NDS *n, uint32_t a, uint32_t v, uint32_t mask) {
  Gpu3D *g = &n->g3;
  uint32_t off = a & 0xFFFF;
  if (off >= 0x400 && off < 0x5CC) {
    if (mask != 0xFFFFFFFFu) return;
    if (off < 0x440) g3_fifo_write(n, v);
    else g3_cmd_write(n, (int)((off - 0x400) >> 2), v);
    return;
  }
  switch (off) {
  case 0x340: g->alpha_ref = (uint8_t)(((g->alpha_ref & ~mask) | (v & mask)) & 31); return;
  case 0x350: g->clear_color = (g->clear_color & ~mask) | (v & mask); return;
  case 0x354:
    g->clear_depth = ((g->clear_depth & ~mask) | (v & mask)) & 0x7FFF;
    g->clear_off = ((g->clear_off & ~(mask >> 16)) | ((v >> 16) & (mask >> 16))) & 0xFFFF;
    return;
  case 0x610: g->zero_dot_w = (v & mask & 0x7FFF) * 0x200 + 0x1FF; return;
  case 0x358: g->fog_color = (g->fog_color & ~mask) | (v & mask); return;
  case 0x35C: g->fog_offset = ((g->fog_offset & ~mask) | (v & mask)) & 0x7FFF; return;
  case 0x600:
    if (v & mask & 0x8000) { g->gxstat &= ~0x8000u; g->proj_sp = g->tex_sp = 0; } /* reconhecer o erro também zera os ponteiros de projeção e textura */
    g->gxstat = (g->gxstat & ~(mask & 0xC0000000u)) | (v & mask & 0xC0000000u);
    g3_irq_check(n);
    gx_schedule(n);
    return;
  default: break;
  }
  if (off >= 0x330 && off < 0x340) { /* cor das bordas: 8 entradas de 16 bits */
    int i = (off - 0x330) >> 1;
    g->edge[i] = lane16(g->edge[i], v, mask & 0xFFFF);
    g->edge[i + 1] = lane16(g->edge[i + 1], v >> 16, mask >> 16);
  } else if (off >= 0x360 && off < 0x380) { /* tabela de neblina: 32 bytes */
    for (int i = 0; i < 4; i++)
      if (mask & (0xFFu << (8 * i))) g->fog_table[(off - 0x360) + i] = (uint8_t)(v >> (8 * i));
  } else if (off >= 0x380 && off < 0x3C0) { /* tabela do toon: 32 entradas de 16 bits */
    int i = (off - 0x380) >> 1;
    g->toon[i] = lane16(g->toon[i], v, mask & 0xFFFF);
    g->toon[i + 1] = lane16(g->toon[i + 1], v >> 16, mask >> 16);
  }
}

/* ---------------- rasterização ---------------- */

/* Três buffers de 258 x 194 (uma moldura de 1 ponto em volta serve à marcação de bordas e ao teste dos vizinhos), cada um com duas camadas: a de
 * cima e, sob ela, o que o anti-serrilhado e a translucidez precisam. Cor: R | G << 8 | B << 16 (6 bits) | alfa << 24; atributo: bits 0-3 aresta/
 * cobertura (bit 0 esquerda, 1 direita, 2 topo, 3 base), 8-12 cobertura, 15 névoa, 16-21 ID translúcido, 22 pixel translúcido, 24-29 ID opaco. */
enum { SW = 258, SH = 194, BUFSZ = SW * SH, FIRSTPX = SW + 1 };
#define COV_FLAG ((int32_t)0x80000000)
static uint32_t cbuf[BUFSZ * 2], zbuf[BUFSZ * 2], abuf[BUFSZ * 2];
/* O estêncil das sombras: uma linha par e uma ímpar. A primeira máscara depois de outro polígono apaga a linha dela; o que não se apaga fica para as linhas (e os quadros) seguintes. */
typedef struct { uint8_t line[2][256]; bool prev_mask; } Stencil;
static Stencil g_stencil;

/* ---- texturas ---- */

static inline uint8_t *texp(NDS *n, uint32_t off) {
  off &= 0x7FFFF;
  uint8_t *p = n->pg_tex[off >> 14];
  return p ? p + (off & 0x3FFF) : NULL;
}
static inline uint16_t texp16(NDS *n, uint32_t off) { uint8_t *p = texp(n, off); return p ? (uint16_t)(p[0] | p[1] << 8) : 0; }
static inline uint8_t texp8(NDS *n, uint32_t off) { uint8_t *p = texp(n, off); return p ? *p : 0; }
static inline uint16_t palp(NDS *n, uint32_t off) {
  off &= 0x17FFF;
  uint8_t *p = n->pg_texpal[off >> 14];
  return p ? (uint16_t)(p[off & 0x3FFF] | p[(off & 0x3FFF) + 1] << 8) : 0;
}

/* uma coordenada de textura (12.4) para o texel dela: presa à borda, repetida ou repetida em espelho */
static inline int tex_wrap(int c, int size, bool repeat, bool mirror) {
  c >>= 4;
  if (!repeat) return c < 0 ? 0 : c >= size ? size - 1 : c;
  return mirror && (c & size) ? (size - 1) - (c & (size - 1)) : c & (size - 1);
}
static inline int tex_s(uint32_t tp, int16_t s) { return tex_wrap(s, 8 << ((tp >> 20) & 7), tp & (1u << 16), tp & (1u << 18)); }
static inline int tex_t(uint32_t tp, int16_t t) { return tex_wrap(t, 8 << ((tp >> 23) & 7), tp & (1u << 17), tp & (1u << 19)); }

/* cor RGB555 e alfa de 5 bits de um texel; s e t em 12.4 */
static void tex_lookup(NDS *n, uint32_t tp, uint32_t pltt, int16_t s12, int16_t t12, uint16_t *color, uint8_t *alpha) {
  uint32_t addr = (tp & 0xFFFF) << 3;
  int32_t w = 8 << ((tp >> 20) & 7), s = tex_s(tp, s12), t = tex_t(tp, t12);
  uint8_t alpha0 = (tp & (1u << 29)) ? 0 : 31;
  switch ((tp >> 26) & 7) {
  case 1: { /* A3I5 */
    uint8_t px = texp8(n, addr + t * w + s);
    *color = palp(n, (pltt << 4) + ((px & 0x1F) << 1));
    *alpha = ((px >> 3) & 0x1C) + (px >> 6);
    break;
  }
  case 2: { /* 4 cores */
    uint8_t px = texp8(n, addr + ((t * w + s) >> 2));
    px = (px >> ((s & 3) << 1)) & 3;
    *color = palp(n, (pltt << 3) + (px << 1));
    *alpha = px == 0 ? alpha0 : 31;
    break;
  }
  case 3: { /* 16 cores */
    uint8_t px = texp8(n, addr + ((t * w + s) >> 1));
    px = (s & 1) ? px >> 4 : px & 15;
    *color = palp(n, (pltt << 4) + (px << 1));
    *alpha = px == 0 ? alpha0 : 31;
    break;
  }
  case 4: { /* 256 cores */
    uint8_t px = texp8(n, addr + t * w + s);
    *color = palp(n, (pltt << 4) + (px << 1));
    *alpha = px == 0 ? alpha0 : 31;
    break;
  }
  case 5: { /* comprimida: blocos de 4x4 com 2 bits por texel e a descrição do bloco no espaço 1 */
    addr += (uint32_t)((t & 0x3FC) * (w >> 2)) + (s & 0x3FC);
    addr += t & 3;
    addr &= 0x7FFFF;
    uint32_t slot1 = 0x20000 + ((addr & 0x1FFFC) >> 1);
    if (addr >= 0x40000) slot1 += 0x10000;
    uint8_t val = 0;
    if (!(addr >= 0x20000 && addr < 0x40000)) val = texp8(n, addr) >> (2 * (s & 3));
    uint16_t info = texp16(n, slot1);
    uint32_t po = (pltt << 4) + ((info & 0x3FFF) << 2);
    uint16_t c0 = palp(n, po), c1 = palp(n, po + 2);
    uint32_t r0 = c0 & 0x1F, g0 = c0 & 0x3E0, b0 = c0 & 0x7C00, r1 = c1 & 0x1F, g1 = c1 & 0x3E0, b1 = c1 & 0x7C00;
    switch (val & 3) {
    case 0: *color = c0; *alpha = 31; break;
    case 1: *color = c1; *alpha = 31; break;
    case 2:
      if ((info >> 14) == 1) *color = (uint16_t)(((r0 + r1) >> 1) | (((g0 + g1) >> 1) & 0x3E0) | (((b0 + b1) >> 1) & 0x7C00));
      else if ((info >> 14) == 3) *color = (uint16_t)(((r0 * 5 + r1 * 3) >> 3) | (((g0 * 5 + g1 * 3) >> 3) & 0x3E0) | (((b0 * 5 + b1 * 3) >> 3) & 0x7C00));
      else *color = palp(n, po + 4);
      *alpha = 31;
      break;
    default:
      if ((info >> 14) == 2) { *color = palp(n, po + 6); *alpha = 31; }
      else if ((info >> 14) == 3) { *color = (uint16_t)(((r0 * 3 + r1 * 5) >> 3) | (((g0 * 3 + g1 * 5) >> 3) & 0x3E0) | (((b0 * 3 + b1 * 5) >> 3) & 0x7C00)); *alpha = 31; }
      else { *color = 0; *alpha = 0; }
      break;
    }
    break;
  }
  case 6: { /* A5I3 */
    uint8_t px = texp8(n, addr + t * w + s);
    *color = palp(n, (pltt << 4) + ((px & 7) << 1));
    *alpha = px >> 3;
    break;
  }
  default: /* cor direta */
    *color = texp16(n, addr + ((t * w + s) << 1));
    *alpha = (*color & 0x8000) ? 31 : 0;
    break;
  }
}

/* ---- teste de profundidade ---- */

static bool depth_eq_z(int32_t dz, int32_t z) { return (uint32_t)(dz - z + 0x200) <= 0x400; }
static bool depth_eq_w(int32_t dz, int32_t z) { return (uint32_t)(dz - z + 0xFF) <= 0x1FE; }
static bool depth_lt(int32_t dz, int32_t z) { return z < dz; }
/* o de frente sobre um pixel opaco de costas passa também com profundidade igual */
static bool depth_lt_front(int32_t dz, int32_t z, uint32_t dattr) { return (dattr & 0x00400010) == 0x10 ? z <= dz : z < dz; }

/* ---- interpolação (X dentro do trecho e Y ao longo das arestas) ---- */

typedef struct {
  int32_t x0, x1, xdiff, x;
  int shift;
  bool linear, wbuffer;
  int32_t xrecip_z, w0n, w0d, w1d;
  uint32_t yfactor;
  int dir; /* 1: ao longo de uma aresta (Y); 0: dentro do trecho (X) */
} Interp;

static void interp_setup(Interp *I, int dir, int32_t x0, int32_t x1, int32_t w0, int32_t w1, bool wbuffer) {
  I->dir = dir;
  I->x0 = x0; I->x1 = x1; I->xdiff = x1 - x0; I->wbuffer = wbuffer;
  I->xrecip_z = I->xdiff != 0 ? (1 << 22) / I->xdiff : 0;
  uint32_t mask = dir ? 0x7E : 0x7F;
  I->linear = w0 == w1 && !(w0 & mask) && !(w1 & mask);
  if (dir) { I->w0n = w0 >> 1; I->w0d = (w0 + ((w0 & ~w1) & 1)) >> 1; I->w1d = w1 >> 1; I->shift = 9; }
  else { I->w0n = w0; I->w0d = w0; I->w1d = w1; I->shift = 8; }
  I->x = 0;
  I->yfactor = 0;
}

static void interp_setx(Interp *I, int32_t x) {
  x -= I->x0;
  I->x = x;
  if (I->xdiff != 0 && (!I->linear || I->wbuffer)) {
    uint32_t num = (uint32_t)(x * I->w0n) << I->shift;
    uint32_t den = (uint32_t)(x * I->w0d) + (uint32_t)((I->xdiff - x) * I->w1d);
    I->yfactor = den == 0 ? 0 : num / den;
  }
}

static int32_t interp_val(const Interp *I, int32_t y0, int32_t y1) {
  if (I->xdiff == 0 || y0 == y1) return y0;
  if (!I->linear) {
    if (y0 < y1) return y0 + (int32_t)(((uint32_t)(y1 - y0) * I->yfactor) >> I->shift);
    return y1 + (int32_t)(((uint32_t)(y0 - y1) * ((1u << I->shift) - I->yfactor)) >> I->shift);
  }
  if (y0 < y1) return y0 + (int32_t)((int64_t)(y1 - y0) * I->x / I->xdiff);
  return y1 + (int32_t)((int64_t)(y0 - y1) * (I->xdiff - I->x) / I->xdiff);
}

static int32_t interp_z(const Interp *I, int32_t z0, int32_t z1) {
  if (I->xdiff == 0 || z0 == z1) return z0;
  if (I->wbuffer) {
    if (z0 < z1) return z0 + (int32_t)(((int64_t)(z1 - z0) * I->yfactor) >> I->shift);
    return z1 + (int32_t)(((int64_t)(z0 - z1) * ((1u << I->shift) - I->yfactor)) >> I->shift);
  }
  int32_t base, disp, factor;
  if (z0 < z1) { base = z0; disp = z1 - z0; factor = I->x; }
  else { base = z1; disp = z0 - z1; factor = I->xdiff - I->x; }
  if (I->dir) {
    int sh = 0;
    while (disp > 0x3FF) { disp >>= 1; sh++; }
    return base + (int32_t)((((int64_t)disp * factor * I->xrecip_z) >> 22) << sh);
  }
  disp >>= 9;
  return base + (int32_t)(((int64_t)disp * factor * I->xrecip_z) >> 13);
}

/* ---- arestas ---- */

typedef struct {
  int side; /* 0 esquerda, 1 direita */
  int32_t increment;
  bool negative, xmajor;
  Interp interp;
  int32_t x0, xmin, xmax, xlen, ylen, dx, y, xcov_incr;
} Slope;

static int32_t slope_xval(const Slope *S) {
  int32_t r = S->negative ? S->x0 - (S->dx >> 18) : S->x0 + (S->dx >> 18);
  if (r < S->xmin) r = S->xmin;
  else if (r > S->xmax) r = S->xmax;
  return r;
}

static int32_t slope_dummy(Slope *S, int32_t x0, bool wbuffer) {
  S->dx = 0; S->x0 = x0; S->xmin = x0; S->xmax = x0; S->increment = 0; S->xmajor = false; S->negative = false; S->xcov_incr = 0;
  interp_setup(&S->interp, 1, 0, 0, 0, 0, wbuffer);
  interp_setx(&S->interp, 0);
  return x0;
}

static int32_t slope_setup(Slope *S, int32_t x0, int32_t x1, int32_t y0, int32_t y1, int32_t w0, int32_t w1, int32_t y, bool wbuffer) {
  S->x0 = x0;
  S->y = y;
  if (x1 > x0) { S->xmin = x0; S->xmax = x1 - 1; S->negative = false; }
  else if (x1 < x0) { S->xmin = x1; S->xmax = x0 - 1; S->negative = true; }
  else { S->xmin = x0; S->xmax = S->xmin; S->negative = false; }
  S->xlen = S->xmax + 1 - S->xmin;
  S->ylen = y1 - y0;
  if (S->ylen == 0) S->increment = 0;
  else if (S->ylen == S->xlen && S->xlen != 1) S->increment = 0x40000;
  else {
    int32_t yrecip = (1 << 18) / S->ylen;
    S->increment = (x1 - x0) * yrecip;
    if (S->increment < 0) S->increment = -S->increment;
  }
  S->xmajor = S->increment > 0x40000;
  if (S->side) {
    if (S->xmajor) S->dx = S->negative ? (0x20000 + 0x40000) : (S->increment - 0x20000);
    else if (S->increment != 0) S->dx = S->negative ? 0x40000 : 0;
    else S->dx = 0;
  } else {
    if (S->xmajor) S->dx = S->negative ? ((S->increment - 0x20000) + 0x40000) : 0x20000;
    else if (S->increment != 0) S->dx = S->negative ? 0x40000 : 0;
    else S->dx = 0;
  }
  S->dx += (y - y0) * S->increment;
  int32_t x = slope_xval(S);
  int off = (S->increment >= 0x40000) && (S->side ^ S->negative);
  interp_setup(&S->interp, 1, y0 - off, y1 - off, w0, w1, wbuffer);
  interp_setx(&S->interp, y);
  if (S->xmajor) S->xcov_incr = (S->ylen << 10) / S->xlen;
  return x;
}

static int32_t slope_step(Slope *S) {
  S->dx += S->increment;
  S->y++;
  int32_t x = slope_xval(S);
  interp_setx(&S->interp, S->y);
  return x;
}

/* comprimento (em pontos) e cobertura da aresta na linha atual; `swapped` quando esquerda e direita trocaram de lugar */
static void slope_edge(const Slope *S, bool swapped, int32_t *length, int32_t *coverage) {
  if (S->xmajor) {
    if (!swapped || S->side) {
      if (S->side ^ S->negative) *length = (S->dx >> 18) - ((S->dx - S->increment) >> 18);
      else *length = ((S->dx + S->increment) >> 18) - (S->dx >> 18);
    }
    int32_t startx = S->dx >> 18;
    if (S->negative) startx = S->xlen - startx;
    if (S->side) startx = startx - *length + 1;
    int32_t startcov = (((startx << 10) + 0x1FF) * S->ylen) / S->xlen;
    *coverage = (int32_t)((1u << 31) | ((uint32_t)(startcov & 0x3FF) << 12) | (S->xcov_incr & 0x3FF));
    if (swapped) *length = 1;
  } else {
    *length = 1;
    if (S->increment == 0) *coverage = swapped ? 0 : 31;
    else {
      int32_t cov = ((S->dx >> 9) + (S->increment >> 10)) >> 4;
      if ((cov >> 5) != (S->dx >> 18)) cov = 31;
      cov &= 0x1F;
      if (swapped) { if (S->side ^ S->negative) cov = 0x1F - cov; }
      else if (!(S->side ^ S->negative)) cov = 0x1F - cov;
      *coverage = cov;
    }
  }
}

typedef struct {
  Poly *poly;
  Slope l, r;
  int32_t xl, xr;
  uint32_t curvl, curvr, nextvl, nextvr;
  const uint32_t *px;             /* a textura já decodificada (hires_texture), ou NULL: cada ponto a lê da VRAM */
} RPoly;

static void setup_left(RPoly *rp, int32_t y) {
  Poly *p = rp->poly;
  while (y >= p->v[rp->nextvl]->fy && rp->curvl != (uint32_t)p->vbot) {
    rp->curvl = rp->nextvl;
    if (p->facing) { rp->nextvl = rp->curvl + 1; if (rp->nextvl >= (uint32_t)p->nv) rp->nextvl = 0; }
    else { rp->nextvl = rp->curvl - 1; if ((int32_t)rp->nextvl < 0) rp->nextvl = p->nv - 1; }
  }
  rp->xl = slope_setup(&rp->l, p->v[rp->curvl]->fx, p->v[rp->nextvl]->fx, p->v[rp->curvl]->fy, p->v[rp->nextvl]->fy, p->fw[rp->curvl], p->fw[rp->nextvl], y, p->wbuf);
}

static void setup_right(RPoly *rp, int32_t y) {
  Poly *p = rp->poly;
  while (y >= p->v[rp->nextvr]->fy && rp->curvr != (uint32_t)p->vbot) {
    rp->curvr = rp->nextvr;
    if (p->facing) { rp->nextvr = rp->curvr - 1; if ((int32_t)rp->nextvr < 0) rp->nextvr = p->nv - 1; }
    else { rp->nextvr = rp->curvr + 1; if (rp->nextvr >= (uint32_t)p->nv) rp->nextvr = 0; }
  }
  rp->xr = slope_setup(&rp->r, p->v[rp->curvr]->fx, p->v[rp->nextvr]->fx, p->v[rp->curvr]->fy, p->v[rp->nextvr]->fy, p->fw[rp->curvr], p->fw[rp->nextvr], y, p->wbuf);
}

static void setup_poly(RPoly *rp, Poly *p) {
  uint32_t nv = p->nv, vtop = p->vtop, vbot = p->vbot;
  rp->poly = p;
  rp->l.side = 0;
  rp->r.side = 1;
  rp->curvl = vtop;
  rp->curvr = vtop;
  if (p->facing) {
    rp->nextvl = rp->curvl + 1; if (rp->nextvl >= nv) rp->nextvl = 0;
    rp->nextvr = rp->curvr - 1; if ((int32_t)rp->nextvr < 0) rp->nextvr = nv - 1;
  } else {
    rp->nextvl = rp->curvl - 1; if ((int32_t)rp->nextvl < 0) rp->nextvl = nv - 1;
    rp->nextvr = rp->curvr + 1; if (rp->nextvr >= nv) rp->nextvr = 0;
  }
  if (p->ybot == p->ytop) { /* polígono de uma linha só: do ponto mais à esquerda ao mais à direita */
    vtop = 0; vbot = 0;
    uint32_t i = 1;
    if (p->v[i]->fx < p->v[vtop]->fx) vtop = i;
    if (p->v[i]->fx > p->v[vbot]->fx) vbot = i;
    i = nv - 1;
    if (p->v[i]->fx < p->v[vtop]->fx) vtop = i;
    if (p->v[i]->fx > p->v[vbot]->fx) vbot = i;
    rp->curvl = vtop; rp->nextvl = vtop;
    rp->curvr = vbot; rp->nextvr = vbot;
    rp->xl = slope_dummy(&rp->l, p->v[rp->curvl]->fx, p->wbuf);
    rp->xr = slope_dummy(&rp->r, p->v[rp->curvr]->fx, p->wbuf);
  } else {
    setup_left(rp, p->ytop);
    setup_right(rp, p->ytop);
  }
}

/* ---- pixel ---- */

static uint32_t alpha_blend(uint32_t dispcnt, uint32_t src, uint32_t dst, uint32_t alpha) {
  uint32_t dalpha = dst >> 24;
  if (dalpha == 0) return src;
  uint32_t sr = src & 63, sg = (src >> 8) & 63, sb = (src >> 16) & 63;
  if (dispcnt & 8) {
    uint32_t dr = dst & 63, dg = (dst >> 8) & 63, db = (dst >> 16) & 63;
    alpha++;
    sr = (sr * alpha + dr * (32 - alpha)) >> 5;
    sg = (sg * alpha + dg * (32 - alpha)) >> 5;
    sb = (sb * alpha + db * (32 - alpha)) >> 5;
    alpha--;
  }
  if (alpha > dalpha) dalpha = alpha;
  return sr | sg << 8 | sb << 16 | dalpha << 24;
}

static uint32_t render_pixel(NDS *n, const Poly *p, const uint32_t *px, uint8_t vr, uint8_t vg, uint8_t vb, int16_t s, int16_t t) {
  Gpu3D *g = &n->g3;
  uint32_t dc = g->rdisp;
  uint32_t blendmode = (p->attr >> 4) & 3, polyalpha = (p->attr >> 16) & 31;
  bool wire = polyalpha == 0;
  uint32_t r, gg, b, a;
  if (blendmode == 2) {
    if (dc & 2) { vg = vr; vb = vr; } /* highlight: todas as componentes do vértice viram o vermelho */
    else { /* toon: a cor do vértice é substituída pela da tabela */
      uint16_t tc = g->rtoon[vr >> 1];
      vr = (tc << 1) & 0x3E; if (vr) vr++;
      vg = (tc >> 4) & 0x3E; if (vg) vg++;
      vb = (tc >> 9) & 0x3E; if (vb) vb++;
    }
  }
  if ((dc & 1) && ((p->tex >> 26) & 7) != 0) {
    uint32_t tr, tg, tb, ta;
    if (px) {
      uint32_t c = px[(tex_t(p->tex, t) << (3 + ((p->tex >> 20) & 7))) + tex_s(p->tex, s)];
      tr = c & 63; tg = (c >> 8) & 63; tb = (c >> 16) & 63; ta = c >> 24;
    } else {
      uint16_t tcol; uint8_t al;
      tex_lookup(n, p->tex, p->pltt, s, t, &tcol, &al);
      tr = (tcol << 1) & 0x3E; tg = (tcol >> 4) & 0x3E; tb = (tcol >> 9) & 0x3E; ta = al;
      if (tr) tr++;
      if (tg) tg++;
      if (tb) tb++;
    }
    if (blendmode & 1) { /* decalque */
      if (ta == 0) { r = vr; gg = vg; b = vb; }
      else if (ta == 31) { r = tr; gg = tg; b = tb; }
      else { r = (tr * ta + vr * (31 - ta)) >> 5; gg = (tg * ta + vg * (31 - ta)) >> 5; b = (tb * ta + vb * (31 - ta)) >> 5; }
      a = polyalpha;
    } else { /* modulação */
      r = ((tr + 1) * (vr + 1u) - 1) >> 6;
      gg = ((tg + 1) * (vg + 1u) - 1) >> 6;
      b = ((tb + 1) * (vb + 1u) - 1) >> 6;
      a = ((ta + 1u) * (polyalpha + 1) - 1) >> 5;
    }
  } else { r = vr; gg = vg; b = vb; a = polyalpha; }
  if (blendmode == 2 && (dc & 2)) { /* highlight: soma a cor da tabela */
    uint16_t tc = g->rtoon[vr >> 1];
    uint32_t xr = (tc << 1) & 0x3E, xg = (tc >> 4) & 0x3E, xb = (tc >> 9) & 0x3E;
    if (xr) xr++;
    if (xg) xg++;
    if (xb) xb++;
    r += xr; gg += xg; b += xb;
    if (r > 63) r = 63;
    if (gg > 63) gg = 63;
    if (b > 63) b = 63;
  }
  if (wire) a = 31;
  return (r & 0xFF) | (gg & 0xFF) << 8 | (b & 0xFF) << 16 | a << 24;
}

static void plot_translucent(Gpu3D *g, uint32_t addr, uint32_t color, int64_t z, uint32_t polyattr, bool shadow) {
  uint32_t dattr = abuf[addr];
  uint32_t attr = (polyattr & 0xE0F0) | ((polyattr >> 8) & 0xFF0000) | (1u << 22) | (dattr & 0xFF001F0F);
  if (shadow) { /* sombras: os pixels opacos também entram na comparação de IDs */
    if (dattr & (1u << 22)) { if ((dattr & 0x007F0000) == (attr & 0x007F0000)) return; }
    else if ((dattr & 0x3F000000) == (polyattr & 0x3F000000)) return;
  } else if ((dattr & 0x007F0000) == (attr & 0x007F0000)) return; /* translúcidos do mesmo ID não se misturam */
  if (!(dattr & (1u << 15))) attr &= ~(1u << 15);
  color = alpha_blend(g->rdisp, color, cbuf[addr], color >> 24);
  if (z != -1) zbuf[addr] = (uint32_t)z;
  cbuf[addr] = color;
  abuf[addr] = attr;
}

typedef bool (*DepthFn)(int32_t dz, int32_t z, uint32_t dattr);
static bool df_eq_z(int32_t dz, int32_t z, uint32_t da) { (void)da; return depth_eq_z(dz, z); }
static bool df_eq_w(int32_t dz, int32_t z, uint32_t da) { (void)da; return depth_eq_w(dz, z); }
static bool df_lt(int32_t dz, int32_t z, uint32_t da) { (void)da; return depth_lt(dz, z); }
static bool df_lt_front(int32_t dz, int32_t z, uint32_t da) { return depth_lt_front(dz, z, da); }

/* Uma linha de um polígono: as três partes (aresta esquerda, miolo, aresta direita) e quais pontos das arestas entram. */
typedef struct {
  Gpu3D *g;
  NDS *n;
  Poly *poly;
  const uint32_t *px;
  const uint8_t *stencil;         /* a linha do estêncil, para as sombras */
  uint32_t polyattr;
  DepthFn depth;
  Interp ix;
  int32_t zl, zr;
  int32_t rl, gl, bl, rr, gr, br, sl, tl, sr, tr;
} Span;

/* um ponto do polígono (parte `part`: 0 esquerda, 1 miolo, 2 direita) */
static void plot_point(Span *sp, int32_t x, int32_t y, int edge, int part, int32_t edgecov, int32_t *xcov) {
  Gpu3D *g = sp->g;
  Poly *poly = sp->poly;
  uint32_t addr = FIRSTPX + y * SW + x;
  uint32_t dattr = abuf[addr];
  if (poly->shadow) {
    uint8_t st = sp->stencil[x];
    if (!st) return;
    if (!(st & 1)) addr += BUFSZ;
    if (!(st & 2)) dattr &= ~0xFu;
  }
  interp_setx(&sp->ix, x);
  int32_t z = interp_z(&sp->ix, sp->zl, sp->zr);
  if (!sp->depth((int32_t)zbuf[addr], z, dattr)) {
    if (!(dattr & 0xF) || addr >= BUFSZ) return;
    addr += BUFSZ;
    dattr = abuf[addr];
    if (!sp->depth((int32_t)zbuf[addr], z, dattr)) return;
  }
  uint32_t vr = interp_val(&sp->ix, sp->rl, sp->rr), vg = interp_val(&sp->ix, sp->gl, sp->gr), vb = interp_val(&sp->ix, sp->bl, sp->br);
  int16_t s = (int16_t)interp_val(&sp->ix, sp->sl, sp->sr), t = (int16_t)interp_val(&sp->ix, sp->tl, sp->tr);
  uint32_t color = render_pixel(sp->n, poly, sp->px, vr >> 3, vg >> 3, vb >> 3, s, t);
  uint32_t alpha = color >> 24;
  if (alpha <= g->ralpha_ref) return;
  if (alpha == 31) {
    uint32_t attr = sp->polyattr | edge;
    if (part == 1) {
      if ((g->rdisp & 16) && (attr & 0xF)) {
        attr |= 0x1Fu << 8; /* cobertura total, para não aparecerem linhas pretas */
        if (addr < BUFSZ) { cbuf[addr + BUFSZ] = cbuf[addr]; zbuf[addr + BUFSZ] = zbuf[addr]; abuf[addr + BUFSZ] = abuf[addr]; }
      }
    } else if (g->rdisp & 16) { /* anti-serrilhado: todas as arestas são desenhadas, com a cobertura calculada */
      int32_t cov = edgecov;
      if (cov & COV_FLAG) {
        if (part == 0) { cov = *xcov >> 5; if (cov > 31) cov = 31; }
        else { cov = 0x1F - (*xcov >> 5); if (cov < 0) cov = 0; }
        *xcov += edgecov & 0x3FF;
      }
      attr |= (uint32_t)cov << 8;
      if (addr < BUFSZ) { cbuf[addr + BUFSZ] = cbuf[addr]; zbuf[addr + BUFSZ] = zbuf[addr]; abuf[addr + BUFSZ] = abuf[addr]; }
    }
    zbuf[addr] = (uint32_t)z;
    cbuf[addr] = color;
    abuf[addr] = attr;
  } else {
    int64_t zz = z;
    if (!(poly->attr & (1u << 11))) zz = -1;
    plot_translucent(g, addr, color, zz, sp->polyattr, poly->shadow);
    if ((dattr & 0xF) && addr < BUFSZ) plot_translucent(g, addr + BUFSZ, color, zz, sp->polyattr, poly->shadow);
  }
}

/* parte comum da linha de um polígono (ou da máscara de sombra): posição das pontas, regras de preenchimento das arestas e atributos nas pontas */
typedef struct {
  int32_t xstart, xend, wl, wr, zl, zr;
  bool l_fill, r_fill;
  int32_t l_len, r_len, l_cov, r_cov;
  const Slope *ss, *se;
  const Vtx *vlcur, *vlnext, *vrcur, *vrnext;
  bool swapped;
} Ends;

static void line_ends(RPoly *rp, int32_t y, Ends *E, uint32_t dispcnt) {
  Poly *p = rp->poly;
  uint32_t polyalpha = (p->attr >> 16) & 31;
  bool wire = polyalpha == 0;
  if (p->ytop != p->ybot) {
    if (y >= p->v[rp->nextvl]->fy && rp->curvl != (uint32_t)p->vbot) setup_left(rp, y);
    if (y >= p->v[rp->nextvr]->fy && rp->curvr != (uint32_t)p->vbot) setup_right(rp, y);
  }
  E->xstart = rp->xl;
  E->xend = rp->xr;
  E->wl = interp_val(&rp->l.interp, p->fw[rp->curvl], p->fw[rp->nextvl]);
  E->wr = interp_val(&rp->r.interp, p->fw[rp->curvr], p->fw[rp->nextvr]);
  E->zl = interp_z(&rp->l.interp, p->fz[rp->curvl], p->fz[rp->nextvl]);
  E->zr = interp_z(&rp->r.interp, p->fz[rp->curvr], p->fz[rp->nextvr]);
  /* aresta direita vertical é empurrada 1 ponto para a esquerda */
  if (rp->r.increment == 0 && (rp->l.increment != 0 || E->xstart != E->xend) && E->xend != 0) E->xend--;
  bool always = (dispcnt & ((1 << 4) | (1 << 5))) || (polyalpha < 31 && (dispcnt & 8)) || wire;
  const Vtx *vlnext, *vrnext;
  if (E->xstart > E->xend) { /* esquerda e direita trocadas: desenha ao contrário */
    E->swapped = true;
    E->vlcur = p->v[rp->curvr]; E->vlnext = p->v[rp->nextvr]; E->vrcur = p->v[rp->curvl]; E->vrnext = p->v[rp->nextvl];
    E->ss = &rp->r; E->se = &rp->l;
    slope_edge(&rp->r, true, &E->l_len, &E->l_cov);
    slope_edge(&rp->l, true, &E->r_len, &E->r_cov);
    int32_t t = E->xstart; E->xstart = E->xend; E->xend = t;
    t = E->wl; E->wl = E->wr; E->wr = t;
    t = E->zl; E->zl = E->zr; E->zr = t;
    vlnext = E->vlnext; vrnext = E->vrnext;
    if (always) { E->l_fill = true; E->r_fill = true; }
    else {
      E->l_fill = (rp->r.negative || !rp->r.xmajor) || (y == p->ybot - 1 && rp->r.xmajor && vlnext->fx != vrnext->fx);
      E->r_fill = (!rp->l.negative && rp->l.xmajor) || (!(rp->l.negative && rp->l.xmajor) && rp->r.increment == 0) ||
                  (y == p->ybot - 1 && rp->l.xmajor && vlnext->fx != vrnext->fx);
    }
  } else {
    E->swapped = false;
    E->vlcur = p->v[rp->curvl]; E->vlnext = p->v[rp->nextvl]; E->vrcur = p->v[rp->curvr]; E->vrnext = p->v[rp->nextvr];
    E->ss = &rp->l; E->se = &rp->r;
    slope_edge(&rp->l, false, &E->l_len, &E->l_cov);
    slope_edge(&rp->r, false, &E->r_len, &E->r_cov);
    vlnext = E->vlnext; vrnext = E->vrnext;
    if (always) { E->l_fill = true; E->r_fill = true; }
    else {
      E->l_fill = ((rp->l.negative || !rp->l.xmajor) || (y == p->ybot - 1 && rp->l.xmajor && vlnext->fx != vrnext->fx)) ||
                  (rp->l.increment == rp->r.increment && E->xstart + E->l_len == E->xend + 1);
      E->r_fill = (!rp->r.negative && rp->r.xmajor) || rp->r.increment == 0 || (y == p->ybot - 1 && rp->r.xmajor && vlnext->fx != vrnext->fx);
    }
  }
}

static void render_poly_line(NDS *n, Stencil *st, RPoly *rp, int32_t y) {
  Gpu3D *g = &n->g3;
  Poly *poly = rp->poly;
  Span sp;
  sp.g = g; sp.n = n; sp.poly = poly; sp.px = rp->px; sp.stencil = st->line[y & 1];
  sp.polyattr = poly->attr & 0x3F008000;
  if (!poly->facing) sp.polyattr |= 1u << 4;
  uint32_t polyalpha = (poly->attr >> 16) & 31;
  bool wire = polyalpha == 0;
  if (poly->attr & (1u << 14)) sp.depth = poly->wbuf ? df_eq_w : df_eq_z;
  else sp.depth = poly->facing ? df_lt_front : df_lt;
  st->prev_mask = false;
  Ends E;
  line_ends(rp, y, &E, g->rdisp);
  const Interp *is = &E.ss->interp, *ie = &E.se->interp;
  sp.rl = interp_val(is, E.vlcur->fcol[0], E.vlnext->fcol[0]); sp.gl = interp_val(is, E.vlcur->fcol[1], E.vlnext->fcol[1]); sp.bl = interp_val(is, E.vlcur->fcol[2], E.vlnext->fcol[2]);
  sp.sl = interp_val(is, E.vlcur->tc[0], E.vlnext->tc[0]); sp.tl = interp_val(is, E.vlcur->tc[1], E.vlnext->tc[1]);
  sp.rr = interp_val(ie, E.vrcur->fcol[0], E.vrnext->fcol[0]); sp.gr = interp_val(ie, E.vrcur->fcol[1], E.vrnext->fcol[1]); sp.br = interp_val(ie, E.vrcur->fcol[2], E.vrnext->fcol[2]);
  sp.sr = interp_val(ie, E.vrcur->tc[0], E.vrnext->tc[0]); sp.tr = interp_val(ie, E.vrcur->tc[1], E.vrnext->tc[1]);
  sp.zl = E.zl; sp.zr = E.zr;
  int yedge = 0;
  if (y == poly->ytop) yedge = 4;
  else if (y == poly->ybot - 1) yedge = 8;
  int32_t x = E.xstart;
  interp_setup(&sp.ix, 0, E.xstart, E.xend + 1, E.wl, E.wr, poly->wbuf);
  if (x < 0) x = 0;
  int32_t xlimit, xcov = 0;
  /* parte 1: aresta esquerda */
  xlimit = E.xstart + E.l_len;
  if (xlimit > E.xend + 1) xlimit = E.xend + 1;
  if (xlimit > 256) xlimit = 256;
  if (E.l_cov & COV_FLAG) { xcov = (E.l_cov >> 12) & 0x3FF; if (xcov == 0x3FF) xcov = 0; }
  if (!E.l_fill) x = xlimit;
  else for (; x < xlimit; x++) plot_point(&sp, x, y, yedge | 1, 0, E.l_cov, &xcov);
  /* parte 2: miolo */
  xlimit = E.xend - E.r_len + 1;
  if (xlimit > E.xend + 1) xlimit = E.xend + 1;
  if (xlimit > 256) xlimit = 256;
  if (wire && !yedge) { if (xlimit > x) x = xlimit; }
  else for (; x < xlimit; x++) plot_point(&sp, x, y, yedge, 1, 0, &xcov);
  /* parte 3: aresta direita */
  xlimit = E.xend + 1;
  if (xlimit > 256) xlimit = 256;
  if (E.r_cov & COV_FLAG) { xcov = (E.r_cov >> 12) & 0x3FF; if (xcov == 0x3FF) xcov = 0; }
  if (E.r_fill) for (; x < xlimit; x++) plot_point(&sp, x, y, yedge | 2, 2, E.r_cov, &xcov);
  rp->xl = slope_step(&rp->l);
  rp->xr = slope_step(&rp->r);
}

/* Máscara de sombra: nada é desenhado; onde o teste de profundidade falha o estêncil é marcado (bit 0 pelo pixel de cima, bit 1 pelo de baixo). */
static void render_shadow_mask_line(NDS *n, Stencil *st, RPoly *rp, int32_t y) {
  Gpu3D *g = &n->g3;
  Poly *poly = rp->poly;
  uint32_t polyalpha = (poly->attr >> 16) & 31;
  bool wire = polyalpha == 0;
  DepthFn depth;
  if (poly->attr & (1u << 14)) depth = poly->wbuf ? df_eq_w : df_eq_z;
  else depth = poly->facing ? df_lt_front : df_lt;
  uint8_t *stencil = st->line[y & 1];
  if (!st->prev_mask) memset(stencil, 0, 256);
  st->prev_mask = true;
  Ends E;
  line_ends(rp, y, &E, g->rdisp);
  if (wire) polyalpha = 31;
  if (polyalpha <= g->ralpha_ref) return;
  int yedge = 0;
  if (y == poly->ytop) yedge = 4;
  else if (y == poly->ybot - 1) yedge = 8;
  int32_t x = E.xstart;
  Interp ix;
  interp_setup(&ix, 0, E.xstart, E.xend + 1, E.wl, E.wr, poly->wbuf);
  if (x < 0) x = 0;
  int32_t xlimit;
#define MARK(X) do { uint32_t addr = FIRSTPX + y * SW + (X); interp_setx(&ix, X); int32_t z = interp_z(&ix, E.zl, E.zr); uint32_t da = abuf[addr]; \
    if (!depth((int32_t)zbuf[addr], z, da)) stencil[X] = 1; \
    if (da & 0xF) { addr += BUFSZ; if (!depth((int32_t)zbuf[addr], z, abuf[addr])) stencil[X] |= 2; } } while (0)
  xlimit = E.xstart + E.l_len;
  if (xlimit > E.xend + 1) xlimit = E.xend + 1;
  if (xlimit > 256) xlimit = 256;
  if (!E.l_fill) x = xlimit;
  else for (; x < xlimit; x++) MARK(x);
  xlimit = E.xend - E.r_len + 1;
  if (xlimit > E.xend + 1) xlimit = E.xend + 1;
  if (xlimit > 256) xlimit = 256;
  if (wire && !yedge) { if (xlimit > x) x = xlimit; }
  else for (; x < xlimit; x++) MARK(x);
  xlimit = E.xend + 1;
  if (xlimit > 256) xlimit = 256;
  if (E.r_fill) for (; x < xlimit; x++) MARK(x);
#undef MARK
  rp->xl = slope_step(&rp->l);
  rp->xr = slope_step(&rp->r);
}

/* ---- passe final: borda, névoa, anti-serrilhado ---- */

static uint32_t fog_density(const Gpu3D *g, uint32_t addr) {
  uint32_t z = zbuf[addr], id, frac;
  if (z < g->rfog_offset) { id = 0; frac = 0; }
  else {
    z -= g->rfog_offset;
    z = (z >> 2) << ((g->rdisp >> 8) & 15);
    id = z >> 17;
    if (id >= 32) { id = 32; frac = 0; }
    else frac = z & 0x1FFFF;
  }
  uint8_t tab[34];
  tab[0] = g->rfog_table[0] & 0x7F;
  for (int i = 0; i < 32; i++) tab[i + 1] = g->rfog_table[i] & 0x7F;
  tab[33] = g->rfog_table[31] & 0x7F;
  uint32_t d = ((uint32_t)tab[id] * (0x20000 - frac) + (uint32_t)tab[id + 1] * frac) >> 17;
  if (d >= 127) d = 128;
  return d;
}

static void final_pass(Gpu3D *g, int y) {
  uint32_t dc = g->rdisp;
  if (dc & 32) { /* marcação de bordas: só nos pixels de cima, comparando o ID opaco e a profundidade com os quatro vizinhos */
    for (int x = 0; x < 256; x++) {
      uint32_t a = FIRSTPX + y * SW + x, attr = abuf[a];
      if (!(attr & 0xF)) continue;
      uint32_t id = attr >> 24, z = zbuf[a];
      if (((id != (abuf[a - 1] >> 24)) && z < zbuf[a - 1]) || ((id != (abuf[a + 1] >> 24)) && z < zbuf[a + 1]) ||
          ((id != (abuf[a - SW] >> 24)) && z < zbuf[a - SW]) || ((id != (abuf[a + SW] >> 24)) && z < zbuf[a + SW])) {
        uint16_t ec = g->redge[id >> 3];
        uint32_t er = (ec << 1) & 0x3E, eg = (ec >> 4) & 0x3E, eb = (ec >> 9) & 0x3E;
        if (er) er++;
        if (eg) eg++;
        if (eb) eb++;
        cbuf[a] = er | eg << 8 | eb << 16 | (cbuf[a] & 0xFF000000u);
        abuf[a] = (abuf[a] & 0xFFFFE0FF) | 0x1000; /* a cobertura do anti-serrilhado se perde */
      }
    }
  }
  if (dc & 128) { /* névoa nos dois pixels de cima (o anti-serrilhado precisa dos dois) */
    bool fogcolor = !(dc & 64);
    uint32_t fr = (g->rfog_color << 1) & 0x3E, fg = (g->rfog_color >> 4) & 0x3E, fb = (g->rfog_color >> 9) & 0x3E, fa = (g->rfog_color >> 16) & 31;
    if (fr) fr++;
    if (fg) fg++;
    if (fb) fb++;
    for (int x = 0; x < 256; x++) {
      uint32_t a = FIRSTPX + y * SW + x, attr = abuf[a];
      for (int layer = 0; layer < 2; layer++) {
        if (layer) { if (!(attr & 0xF)) break; a += BUFSZ; attr = abuf[a]; }
        if (!(attr & (1u << 15))) continue;
        uint32_t d = fog_density(g, a), c = cbuf[a];
        uint32_t sr = c & 63, sg = (c >> 8) & 63, sb = (c >> 16) & 63, sa = (c >> 24) & 31;
        if (fogcolor) { sr = (fr * d + sr * (128 - d)) >> 7; sg = (fg * d + sg * (128 - d)) >> 7; sb = (fb * d + sb * (128 - d)) >> 7; }
        sa = (fa * d + sa * (128 - d)) >> 7;
        cbuf[a] = sr | sg << 8 | sb << 16 | sa << 24;
        if (layer == 0) attr = abuf[a];
      }
    }
  }
  if (dc & 16) { /* anti-serrilhado: as arestas marcadas se misturam com o que está embaixo, pela cobertura */
    for (int x = 0; x < 256; x++) {
      uint32_t a = FIRSTPX + y * SW + x, attr = abuf[a];
      if (!(attr & 0xF)) continue;
      uint32_t cov = (attr >> 8) & 0x1F;
      if (cov == 0x1F) continue;
      if (cov == 0) { cbuf[a] = cbuf[a + BUFSZ]; continue; }
      uint32_t t = cbuf[a], b = cbuf[a + BUFSZ];
      uint32_t tr = t & 63, tg = (t >> 8) & 63, tb = (t >> 16) & 63, ta = (t >> 24) & 31;
      uint32_t br = b & 63, bg = (b >> 8) & 63, bb = (b >> 16) & 63, ba = (b >> 24) & 31;
      cov++;
      if (ba > 0) { tr = (tr * cov + br * (32 - cov)) >> 5; tg = (tg * cov + bg * (32 - cov)) >> 5; tb = (tb * cov + bb * (32 - cov)) >> 5; }
      ta = (ta * cov + ba * (32 - cov)) >> 5;
      cbuf[a] = tr | tg << 8 | tb << 16 | ta << 24;
    }
  }
}

static void clear_buffers(NDS *n) {
  Gpu3D *g = &n->g3;
  uint32_t clearz = ((g->rclear_depth & 0x7FFF) * 0x200) + 0x1FF;
  uint32_t polyid = g->rclear_color & 0x3F000000;
  /* a moldura da tela recebe o ID de limpeza, para a marcação de bordas */
  for (int x = 0; x < SW; x++) { cbuf[x] = 0; zbuf[x] = clearz; abuf[x] = polyid; }
  for (int x = SW; x < SW * 193; x += SW) {
    cbuf[x] = 0; zbuf[x] = clearz; abuf[x] = polyid;
    cbuf[x + 257] = 0; zbuf[x + 257] = clearz; abuf[x + 257] = polyid;
  }
  for (int x = SW * 193; x < SW * 194; x++) { cbuf[x] = 0; zbuf[x] = clearz; abuf[x] = polyid; }
  if (g->rdisp & (1u << 14)) { /* imagem de fundo: cor nos espaços de textura 2 e profundidade no 3, com deslocamento */
    uint8_t xoff = g->rclear_off & 0xFF, yoff = (g->rclear_off >> 8) & 0xFF;
    for (int y = 0; y < SW * 192; y += SW) {
      uint8_t xo = xoff;
      for (int x = 0; x < 256; x++) {
        uint16_t v2 = texp16(n, 0x40000 + (yoff << 9) + (xo << 1)), v3 = texp16(n, 0x60000 + (yoff << 9) + (xo << 1));
        uint32_t r = (v2 << 1) & 0x3E, gg = (v2 >> 4) & 0x3E, b = (v2 >> 9) & 0x3E;
        if (r) r++;
        if (gg) gg++;
        if (b) b++;
        uint32_t a = FIRSTPX + y + x;
        cbuf[a] = r | gg << 8 | b << 16 | ((v2 & 0x8000) ? 0x1F000000u : 0);
        zbuf[a] = ((v3 & 0x7FFF) * 0x200) + 0x1FF;
        abuf[a] = polyid | (v3 & 0x8000);
        xo++;
      }
      yoff++;
    }
  } else {
    uint32_t cc = g->rclear_color;
    uint32_t r = (cc << 1) & 0x3E, gg = (cc >> 4) & 0x3E, b = (cc >> 9) & 0x3E, al = (cc >> 16) & 31;
    if (r) r++;
    if (gg) gg++;
    if (b) b++;
    uint32_t color = r | gg << 8 | b << 16 | al << 24;
    polyid |= cc & 0x8000;
    for (int y = 0; y < SW * 192; y += SW)
      for (int x = 0; x < 256; x++) { uint32_t a = FIRSTPX + y + x; cbuf[a] = color; zbuf[a] = clearz; abuf[a] = polyid; }
  }
}

/* ---- a cena para a alta resolução (hires.h) ---- */

void g3_texel(NDS *n, uint32_t texparam, uint32_t pltt, int s, int t, uint16_t *color, uint8_t *alpha) {
  tex_lookup(n, texparam & ~0xF0000u, pltt, (int16_t)(s << 4), (int16_t)(t << 4), color, alpha);
}
uint16_t g3_palette(NDS *n, uint32_t off) { return palp(n, off); }

static uint32_t rgb6(uint32_t c) { /* de 5 para 6 bits por canal, como o aparelho faz no 3D */
  uint32_t r = (c << 1) & 0x3E, g = (c >> 4) & 0x3E, b = (c >> 9) & 0x3E;
  if (r) r++;
  if (g) g++;
  if (b) b++;
  return r | g << 8 | b << 16;
}

static void hires_vertex(HrVtx *o, const Poly *p, int i) {
  const Vtx *v = p->v[i];
  float iw = 1.0f / (float)(p->fw[i] ? p->fw[i] : 1);
  o->x = v->hx; o->y = v->hy;
  o->z = p->wbuf ? 1.0 / (p->fz[i] ? p->fz[i] : 1) : p->fz[i];
  o->iw = iw;
  for (int k = 0; k < 3; k++) o->a[k] = (float)v->fcol[k] * iw;
  o->a[3] = (float)v->tc[0] * iw; o->a[4] = (float)v->tc[1] * iw;
}

/* Um polígono sem área (uma linha, ou um ponto) aparece no aparelho com um pixel de espessura: vira um retângulo com essa espessura, entre os dois vértices mais afastados. */
static void hires_line_poly(HrPoly *o) {
  int a = 0, b = 0;
  double w = 0, h = 0;
  for (int i = 0; i < o->nv; i++) for (int j = 0; j < o->nv; j++) {
    double dx = o->v[j].x - o->v[i].x, dy = o->v[j].y - o->v[i].y;
    if (dx * dx + dy * dy > w * w + h * h) { a = i; b = j; w = dx; h = dy; }
  }
  HrVtx p = o->v[a], q = o->v[b], v[4];
  bool wide = fabs(w) >= fabs(h);
  if (wide ? w < 0 : h < 0) { HrVtx t = p; p = q; q = t; }
  if (wide) {
    if (floor(p.y) == floor(q.y)) p.y = q.y = floor(p.y) + 0.5; /* na mesma linha do aparelho: é essa linha, inteira */
    if (q.x - p.x < 1) { p.x = floor(p.x); q.x = p.x + 1; }
  } else {
    if (floor(p.x) == floor(q.x)) p.x = q.x = floor(p.x) + 0.5;
    if (q.y - p.y < 1) { p.y = floor(p.y); q.y = p.y + 1; }
  }
  v[0] = v[3] = p; v[1] = v[2] = q;
  if (wide) { v[0].y -= 0.5; v[1].y -= 0.5; v[2].y += 0.5; v[3].y += 0.5; }
  else { v[0].x -= 0.5; v[1].x -= 0.5; v[2].x += 0.5; v[3].x += 0.5; }
  memcpy(o->v, v, sizeof v);
  o->nv = 4;
  o->wire = false;
}

/* Copia a cena que acabou de ser desenhada; chamada logo depois de clear_buffers, com o fundo ainda sem nenhum polígono */
static void hires_build(NDS *n) {
  Gpu3D *g = &n->g3;
  HrScene *sc = hires_scene_begin(n);
  if (!sc) return;
  sc->disp = g->rdisp;
  sc->aref = g->ralpha_ref;
  sc->border_z = zbuf[0]; sc->border_a = abuf[0];
  sc->clear_c = cbuf[FIRSTPX]; sc->clear_z = zbuf[FIRSTPX]; sc->clear_a = abuf[FIRSTPX];
  sc->clear_img = g->rdisp & (1u << 14);
  if (sc->clear_img) for (int y = 0; y < 192; y++) {
    memcpy(sc->img_c + y * 256, &cbuf[FIRSTPX + y * SW], 1024);
    memcpy(sc->img_z + y * 256, &zbuf[FIRSTPX + y * SW], 1024);
    memcpy(sc->img_a + y * 256, &abuf[FIRSTPX + y * SW], 1024);
  }
  for (int i = 0; i < 32; i++) sc->toon[i] = rgb6(g->rtoon[i]);
  for (int i = 0; i < 8; i++) sc->edge[i] = rgb6(g->redge[i]);
  sc->fog_c = rgb6(g->rfog_color & 0x7FFF); sc->fog_a = (g->rfog_color >> 16) & 31; sc->fog_off = g->rfog_offset;
  for (int i = 0; i < 34; i++) sc->fog_tab[i] = g->rfog_table[i < 1 ? 0 : i > 32 ? 31 : i - 1] & 0x7F;
  sc->npoly = 0;
  for (int i = 0; i < g->nrender; i++) {
    const Poly *p = g->rlist[i];
    if (p->degenerate) continue;
    HrPoly *o = &sc->poly[sc->npoly++];
    o->nv = p->nv;
    for (int k = 0; k < p->nv; k++) hires_vertex(&o->v[k], p, k);
    o->attr = (p->attr & 0x3F008000) | (p->facing ? 0 : 1u << 4);
    o->alpha = (p->attr >> 16) & 31;
    o->mode = (p->attr >> 4) & 3;
    o->mask = p->shadow_mask; o->shadow = p->shadow; o->wbuf = p->wbuf;
    o->zwrite = p->attr & (1u << 11);
    o->wire = o->alpha == 0;
    o->depth = (p->attr & (1u << 14)) ? (p->wbuf ? 3 : 2) : p->facing;
    o->tex = NULL;
    if ((g->rdisp & 1) && ((p->tex >> 26) & 7) != 0 && !p->shadow_mask) {
      o->tex = hires_texture(n, p->tex, p->pltt);
      o->tw = 3 + (int)((p->tex >> 20) & 7); o->th = 3 + (int)((p->tex >> 23) & 7);
      o->ws = !(p->tex & (1u << 16)) ? 0 : (p->tex & (1u << 18)) ? 2 : 1;
      o->wt = !(p->tex & (1u << 17)) ? 0 : (p->tex & (1u << 19)) ? 2 : 1;
    }
    double area = 0, x0 = o->v[0].x, x1 = x0, y0 = o->v[0].y, y1 = y0;
    for (int k = 0, j = o->nv - 1; k < o->nv; j = k++) {
      const HrVtx *a = &o->v[j], *b = &o->v[k];
      area += (a->x - o->v[0].x) * (b->y - o->v[0].y) - (b->x - o->v[0].x) * (a->y - o->v[0].y);
      x0 = fmin(x0, b->x); x1 = fmax(x1, b->x); y0 = fmin(y0, b->y); y1 = fmax(y1, b->y);
    }
    if (fabs(area) < 0.03 * fmax(fmax(x1 - x0, y1 - y0), 1)) hires_line_poly(o); /* menos de 1/64 de pixel de espessura */
    o->ymin = o->ymax = o->v[0].y;
    for (int k = 1; k < o->nv; k++) { o->ymin = fmin(o->ymin, o->v[k].y); o->ymax = fmax(o->ymax, o->v[k].y); }
  }
  hires_scene_end(n);
}

static void sort_list(Poly *list, int np, int nopaque, bool manual, Poly **out) {
  int io = 0, it = nopaque;
  for (int i = 0; i < np; i++) {
    if (list[i].translucent) out[it++] = &list[i];
    else out[io++] = &list[i];
  }
  int nsort = manual ? nopaque : np;
  /* ordenação estável: os opacos (que vêm antes) e depois os translúcidos pela chave */
  for (int i = 1; i < nsort; i++) {
    Poly *k = out[i];
    int j = i - 1;
    while (j >= 0 && out[j]->sortkey > k->sortkey) { out[j + 1] = out[j]; j--; }
    out[j + 1] = k;
  }
}

/* Liga ou desliga o quadro extra; sem memória ele fica desligado */
void g3_extra(NDS *n, bool on) {
  Gpu3D *g = &n->g3;
  if (on == (g->mid != NULL)) return;
  struct Mid *m = g->mid;
  if (on) {
    m = calloc(1, sizeof *m);
    if (!m) return;
    bool ok = (m->vram = calloc(MAX_VERTS, sizeof(Vtx))) && (m->pram = calloc(MAX_POLYS, sizeof(Poly))) && (m->rlist = calloc(MAX_POLYS, sizeof(Poly *)));
    for (int i = 0; i < 4; i++) {
      MidBank *b = &m->bank[i];
      b->p = malloc(MID_POLYS * sizeof *b->p); b->g = malloc(MID_GROUPS * sizeof *b->g);
      ok = ok && b->p && b->g;
      mid_clear(b);
    }
    m->pend = m->a = m->b = -1;
    m->t = m->sched = MID_ONE;
    for (int i = 0; i < MID_GAPS; i++) m->gap[i] = 2;
    m->bank[0].over = true; /* a cena que já está sendo montada chegaria pela metade */
    g->mid = m;
    if (ok) return;
  }
  for (int i = 0; i < 4; i++) { free(m->bank[i].p); free(m->bank[i].g); }
  free(m->vram); free(m->pram); free(m->rlist);
  free(m);
  g->mid = NULL;
}

/* A cena do quadro seguinte: a de verdade ou uma do caminho até ela */
static void hires_pick(NDS *n) {
  Gpu3D *g = &n->g3;
  struct Mid *m = g->mid;
  if (!m || m->t == MID_ONE) { hires_build(n); return; }
  const MidBank *b = &m->bank[m->b];
  Gpu3D *t = &m->tmp;
  memset(t, 0, sizeof *t);
  t->tvtx = m->tv; t->vram[0] = m->vram; t->pram[0] = m->pram;
  for (int i = 0; i < b->n; i++) {
    const MidPoly *p = &b->p[i];
    t->cur_polyattr = p->attr; t->texparam = p->tex; t->pltt_base = p->pltt; t->zero_dot_w = p->zdw; t->flush_attr = p->flush;
    memcpy(t->viewport, p->vp, sizeof p->vp);
    t->polymode = p->nv == 4;
    for (int v = 0; v < p->nv; v++) {
      Vtx *o = &m->tv[v];
      for (int k = 0; k < 4; k++) o->pos[k] = (int32_t)(p->from[v][k] + ((int64_t)p->pos[v][k] - p->from[v][k]) * m->t / MID_ONE);
      memcpy(o->col, p->col[v], sizeof o->col); memcpy(o->tc, p->tc[v], sizeof o->tc);
      o->clipped = false;
    }
    submit_polygon(t);
  }
  sort_list(m->pram, t->npoly, t->nopaque, g->flush_attr & 1, m->rlist);
  Poly **rl = g->rlist;
  int nr = g->nrender;
  g->rlist = m->rlist; g->nrender = t->npoly;
  hires_build(n);
  g->rlist = rl; g->nrender = nr;
}

/* A mesma cena continua (nada mudou desde o VBlank anterior), mas a alta resolução acabou de ser ligada e ainda não a tem */
static void hires_scene(NDS *n) { clear_buffers(n); hires_pick(n); }

/* ---- o desenho ----
 * Cada linha depende só dela mesma: os pontos, o estêncil da paridade dela (apagado na primeira máscara) e, na passada final, dos vizinhos de cima e de baixo já desenhados. Por isso a tela pode ser
 * feita em faixas de linhas, cada uma numa thread, com o resultado idêntico ao da ordem do aparelho. Se uma sombra usa o que o estêncil guardou de outra linha, a cena é feita em ordem. */
enum { BAND_H = 16, BANDS = 192 / BAND_H, BAND_FEW = 6000 }; /* BAND_FEW: até tantos pontos, acordar as threads custa mais que desenhar */
static void (*g_parallel)(void (*fn)(void *, int), void *ctx, int count);
void g3_set_parallel(void (*run)(void (*fn)(void *, int), void *ctx, int count)) { g_parallel = run; }

typedef struct { NDS *n; const RPoly *rp; int count; RPoly (*own)[MAX_POLYS]; Stencil *st; } Bands;

static bool on_line(const Poly *p, int y) { return y >= p->ytop && (y < p->ybot || (y == p->ytop && p->ybot == p->ytop)); }

static void draw_line(NDS *n, Stencil *st, RPoly *rp, int count, int y) {
  for (int i = 0; i < count; i++) {
    const Poly *p = rp[i].poly;
    if (!on_line(p, y)) continue;
    if (p->shadow_mask) render_shadow_mask_line(n, st, &rp[i], y);
    else render_poly_line(n, st, &rp[i], y);
  }
}

static void band_job(void *ctx, int b) {
  const Bands *c = ctx;
  RPoly *own = c->own[b];
  int y0 = b * BAND_H, y1 = y0 + BAND_H, k = 0;
  for (int i = 0; i < c->count; i++) {
    const Poly *p = c->rp[i].poly;
    if (p->ytop >= y1 || (p->ybot <= y0 && !on_line(p, y0))) continue;
    RPoly *r = &own[k++];
    *r = c->rp[i];
    if (p->ytop < y0) { setup_left(r, y0); setup_right(r, y0); } /* começou em outra faixa: as arestas vão direto para a primeira linha desta */
  }
  c->st[b].prev_mask = false;
  for (int y = y0; y < y1; y++) {
    draw_line(c->n, &c->st[b], own, k, y);
    if (y > y0 + 1) final_pass(&c->n->g3, y - 1); /* a primeira e a última linha da faixa dependem das vizinhas: ficam para o fim */
  }
}

/* As faixas dão o mesmo que a ordem do aparelho? Percorre as linhas como o desenho faria e procura uma máscara ou uma sombra que use o estêncil sem que ele tenha sido apagado na própria linha.
 * `last` recebe a última linha de cada paridade em que ele foi apagado (-1: nenhuma), e `prev` como a marca fica no fim. */
static bool bands_free(const RPoly *rp, int count, int last[2], bool *prev) {
  bool any = false;
  last[0] = last[1] = -1;
  for (int i = 0; i < count && !any; i++) any = rp[i].poly->shadow_mask || rp[i].poly->shadow;
  if (!any) { if (count) *prev = false; return true; }
  for (int y = 0; y < 192; y++) {
    bool clean = false;
    for (int i = 0; i < count; i++) {
      const Poly *p = rp[i].poly;
      if (!on_line(p, y)) continue;
      if (p->shadow_mask) {
        if (!*prev) { clean = true; last[y & 1] = y; }
        *prev = true;
      } else *prev = false;
      if ((p->shadow_mask || p->shadow) && !clean) return false;
    }
  }
  return true;
}

static int poly_area(const Poly *p) { /* por alto: a metade da caixa */
  int x0 = p->v[0]->fx, x1 = x0;
  for (int i = 1; i < p->nv; i++) { if (p->v[i]->fx < x0) x0 = p->v[i]->fx; if (p->v[i]->fx > x1) x1 = p->v[i]->fx; }
  return (x1 - x0 + 1) * (p->ybot - p->ytop + 1) / 2;
}

static bool render_bands(NDS *n, const RPoly *rp, int count) {
  static RPoly own[BANDS][MAX_POLYS];
  static Stencil st[BANDS];
  int area = 0, last[2];
  bool prev = g_stencil.prev_mask;
  if (!g_parallel) return false;
  for (int i = 0; i < count; i++) area += poly_area(rp[i].poly);
  if (area <= BAND_FEW || !bands_free(rp, count, last, &prev)) return false;
  Bands c = {n, rp, count, own, st};
  g_parallel(band_job, &c, BANDS);
  for (int b = 0; b < BANDS; b++) { final_pass(&n->g3, b * BAND_H); final_pass(&n->g3, b * BAND_H + BAND_H - 1); }
  for (int k = 0; k < 2; k++) if (last[k] >= 0) memcpy(g_stencil.line[k], st[last[k] / BAND_H].line[k], 256); /* o que o quadro seguinte pode encontrar */
  g_stencil.prev_mask = prev;
  return true;
}

void g3_render(NDS *n) {
  Gpu3D *g = &n->g3;
  clear_buffers(n);
  if (n->hr) hires_pick(n);
  static RPoly rps[MAX_POLYS];
  int j = 0;
  for (int i = 0; i < g->nrender; i++) {
    Poly *p = g->rlist[i];
    if (p->degenerate) continue;
    RPoly *r = &rps[j++];
    setup_poly(r, p);
    r->px = n->hr && (g->rdisp & 1) && ((p->tex >> 26) & 7) != 0 && !p->shadow_mask ? hires_texture(n, p->tex, p->pltt) : NULL; /* a alta resolução já a decodificou para esta cena */
  }
  if (!render_bands(n, rps, j)) {
    for (int y = 0; y < 192; y++) {
      draw_line(n, &g_stencil, rps, j, y);
      if (y > 0) final_pass(g, y - 1);
    }
    final_pass(g, 191);
  }
  for (int y = 0; y < 192; y++) memcpy(&n->fb3d[y * 256], &cbuf[FIRSTPX + y * SW], 256 * sizeof(uint32_t));
  n->fb3d_valid = true;
  n->fb3d_stale = false;
}

/* Na linha G3_START, 22 depois do começo do VBlank: o 3D começa a desenhar o quadro seguinte com o que houver na VRAM nessa hora. É no VBlank que os jogos
 * trocam as texturas: desenhando já na linha 192, a troca aparecia um quadro atrasada em relação à cena (os Pokémon piscavam fora de hora nos golpes). */
void g3_start(NDS *n) {
  int due = n->fb3d_due;
  n->fb3d_due = 0;
  if (due == G3_DUE_ALL) g3_render(n);
  else if (due && n->hr) hires_scene(n);
  if (!n->skip_draw) hires_kick(n);
}

/* No VBlank: se houve SWAP_BUFFERS a lista montada passa a ser a renderizada (opacos primeiro, depois os translúcidos; cada grupo em ordem
 * estável pela chave Y, a não ser que o troca-buffers peça a ordem manual dos translúcidos); os registradores são copiados na hora. */
void g3_vblank(NDS *n) {
  Gpu3D *g = &n->g3;
  if (n->cap_recent) n->cap_recent--;
  gx_release(n, n->line_start); /* o motor parado pelo SWAP_BUFFERS volta a andar */
  if (!(n->powcnt1 & 0x0C)) { g->swap_pending = false; return; }
  uint32_t dcnt = g->disp3dcnt & 0x4FFF;
  bool regs_same = g->rdisp == dcnt && g->ralpha_ref == (uint32_t)((dcnt & 4) ? g->alpha_ref : 0) && g->rclear_color == g->clear_color &&
                   ((g->rclear_depth ^ g->clear_depth) & 0x7FFF) == 0 && g->rclear_off == g->clear_off && g->rfog_color == g->fog_color &&
                   g->rfog_offset == (g->fog_offset & 0x7FFF) * 0x200 && !memcmp(g->rfog_table, g->fog_table, 32) && !memcmp(g->rtoon, g->toon, 64) &&
                   !memcmp(g->redge, g->edge, 16);
  bool step = g->mid && mid_vblank(g->mid, g->swap_pending);
  if (g->swap_pending) {
    Poly *list = g->pram[g->sw_bank];
    sort_list(list, g->sw_npoly, g->sw_nopaque, g->flush_attr & 1, g->rlist);
    g->nrender = g->sw_npoly;
    regs_same = false;
  }
  g->swap_pending = false;
  if (regs_same && n->fb3d_valid) { if (n->hr && (step || !hires_has_scene(n->hr))) n->fb3d_due = G3_DUE_HIRES; return; }
  g->rdisp = dcnt;
  g->ralpha_ref = (dcnt & 4) ? g->alpha_ref : 0;
  g->rclear_color = g->clear_color;
  g->rclear_depth = g->clear_depth;
  g->rclear_off = g->clear_off;
  g->rfog_color = g->fog_color;
  g->rfog_offset = (g->fog_offset & 0x7FFF) * 0x200;
  memcpy(g->rfog_table, g->fog_table, 32);
  memcpy(g->rtoon, g->toon, 64);
  memcpy(g->redge, g->edge, 16);
  if (!n->defer_3d || n->next_draw || n->cap_recent) n->fb3d_due = G3_DUE_ALL;
  else { n->fb3d_valid = false; n->fb3d_stale = true; } /* ninguém verá o quadro seguinte: não renderiza, e o próximo VBlank não pode achar que a imagem de antes serve */
}
