#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nds.h"

/* Motor 3D: comandos de geometria (executados na hora, sem modelar o tempo da FIFO) e rasterizador por software. */

enum { MAX_POLYS = 2048 };

typedef struct { float x, y, z, w, s, t, r, g, b; } RV;
typedef struct Poly {
  int nv;
  uint32_t attr, tex, pltt;
  RV v[10];
  float ymin;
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

void g3_init(NDS *n) {
  Gpu3D *g = &n->g3;
  memset(g, 0, sizeof *g);
  g->list[0] = calloc(MAX_POLYS, sizeof(Poly));
  g->list[1] = calloc(MAX_POLYS, sizeof(Poly));
  memcpy(g->proj, IDENT, 64); memcpy(g->pos, IDENT, 64); memcpy(g->vec, IDENT, 64); memcpy(g->tex, IDENT, 64);
  memcpy(g->clip, IDENT, 64);
  memcpy(g->proj_stack, IDENT, 64); memcpy(g->tex_stack, IDENT, 64);
  g->viewport[0] = 0; g->viewport[1] = 0; g->viewport[2] = 255; g->viewport[3] = 191;
  g->polyattr = g->polyattr_next = 0x001F0000;
  g->vr = g->vg = g->vb = 31;
}

void g3_free(NDS *n) {
  free(n->g3.list[0]);
  free(n->g3.list[1]);
  n->g3.list[0] = n->g3.list[1] = NULL;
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

/* ---------------- iluminação ---------------- */

static int c5of(uint32_t v, int sh) { return (v >> sh) & 31; }

static void do_normal(Gpu3D *g, uint32_t p) {
  int32_t nv[3] = {sx10(p) , sx10(p >> 10), sx10(p >> 20)};
  /* para o espaço da câmera pela matriz de vetores (1.0.9 x 20.12 >> 12) */
  int32_t nx = (int32_t)(((int64_t)nv[0] * g->vec[0] + (int64_t)nv[1] * g->vec[4] + (int64_t)nv[2] * g->vec[8]) >> 12);
  int32_t ny = (int32_t)(((int64_t)nv[0] * g->vec[1] + (int64_t)nv[1] * g->vec[5] + (int64_t)nv[2] * g->vec[9]) >> 12);
  int32_t nz = (int32_t)(((int64_t)nv[0] * g->vec[2] + (int64_t)nv[1] * g->vec[6] + (int64_t)nv[2] * g->vec[10]) >> 12);
  uint32_t attr = g->in_begin ? g->polyattr : g->polyattr_next;
  int r = c5of(g->spe_emi, 16), gg = c5of(g->spe_emi, 21), b = c5of(g->spe_emi, 26);
  for (int i = 0; i < 4; i++) {
    if (!(attr & (1u << i))) continue;
    int32_t *L = g->light_dir[i];
    int64_t dot = -((int64_t)L[0] * nx + (int64_t)L[1] * ny + (int64_t)L[2] * nz);
    int dl = dot > 0 ? (dot >> 10 > 255 ? 255 : (int)(dot >> 10)) : 0;
    /* brilho especular: vetor intermediário entre a luz e o olhar (0,0,-1) */
    int32_t hx = L[0] / 2, hy = L[1] / 2, hz = (L[2] - 0x200) / 2;
    int64_t hd = -((int64_t)hx * nx + (int64_t)hy * ny + (int64_t)hz * nz);
    int sl = 0;
    if (hd > 0) {
      double x = (double)(hd >> 10) / 255.0;
      if (x > 1) x = 1;
      double s = 2 * x * x - 1;
      sl = s > 0 ? (int)(s * 255) : 0;
    }
    if (g->spe_emi & 0x8000) sl = g->shine[sl >> 1];
    uint32_t lc = g->light_color[i];
    int lr = c5of(lc, 0), lg = c5of(lc, 5), lb = c5of(lc, 10);
    r += lr * c5of(g->dif_amb, 16) / 31 + (lr * c5of(g->dif_amb, 0) * dl) / (31 * 256) + (lr * c5of(g->spe_emi, 0) * sl) / (31 * 256);
    gg += lg * c5of(g->dif_amb, 21) / 31 + (lg * c5of(g->dif_amb, 5) * dl) / (31 * 256) + (lg * c5of(g->spe_emi, 5) * sl) / (31 * 256);
    b += lb * c5of(g->dif_amb, 26) / 31 + (lb * c5of(g->dif_amb, 10) * dl) / (31 * 256) + (lb * c5of(g->spe_emi, 10) * sl) / (31 * 256);
  }
  g->vr = r > 31 ? 31 : r; g->vg = gg > 31 ? 31 : gg; g->vb = b > 31 ? 31 : b;
}

/* ---------------- vértices e polígonos ---------------- */



static void emit_poly(NDS *n, CV *in, int cnt) {
  Gpu3D *g = &n->g3;
  if (g->npoly[0] >= MAX_POLYS || cnt < 3) return;
  uint32_t attr = g->polyattr;
  /* recorte contra os planos próximo e distante */
  CV buf[2][12];
  int cur = 0, nv = cnt;
  memcpy(buf[0], in, sizeof(CV) * cnt);
  for (int plane = 0; plane < 2; plane++) {
    CV *src = buf[cur], *dst = buf[cur ^ 1];
    int m = 0;
    for (int i = 0; i < nv; i++) {
      CV a = src[i], b = src[(i + 1) % nv];
      double da = plane == 0 ? a.z + a.w : a.w - a.z, db = plane == 0 ? b.z + b.w : b.w - b.z;
      bool ia = da >= 0, ib = db >= 0;
      if (ia && m < 11) dst[m++] = a;
      if (ia != ib && m < 11) {
        double t = da / (da - db);
        CV c;
        c.x = a.x + (b.x - a.x) * t; c.y = a.y + (b.y - a.y) * t; c.z = a.z + (b.z - a.z) * t; c.w = a.w + (b.w - a.w) * t;
        c.s = a.s + (b.s - a.s) * t; c.t = a.t + (b.t - a.t) * t;
        c.r = a.r + (b.r - a.r) * t; c.g = a.g + (b.g - a.g) * t; c.b = a.b + (b.b - a.b) * t;
        dst[m++] = c;
      }
    }
    cur ^= 1;
    nv = m;
    if (nv < 3) return;
  }
  /* polígonos que cruzam o plano distante são descartados, salvo se o atributo mandar desenhá-los */
  CV *v = buf[cur];
  /* ponto de vista -> tela */
  Poly *p = &g->list[0][g->npoly[0]];
  int vx1 = g->viewport[0], vy1 = g->viewport[1], vx2 = g->viewport[2], vy2 = g->viewport[3];
  double vw = vx2 - vx1 + 1, vh = vy2 - vy1 + 1;
  p->nv = nv > 10 ? 10 : nv;
  float ymin = 1e9f;
  for (int i = 0; i < p->nv; i++) {
    double w = v[i].w < 1e-6 ? 1e-6 : v[i].w;
    RV *o = &p->v[i];
    o->x = (float)(vx1 + (v[i].x / w + 1.0) * 0.5 * vw);
    o->y = (float)((191 - vy2) + (1.0 - v[i].y / w) * 0.5 * vh);
    o->z = (float)((v[i].z / w + 1.0) * 0.5);
    o->w = (float)w;
    o->s = (float)v[i].s; o->t = (float)v[i].t;
    o->r = (float)v[i].r; o->g = (float)v[i].g; o->b = (float)v[i].b;
    if (o->y < ymin) ymin = o->y;
  }
  /* orientação: horário na tela = frente */
  double area = 0;
  for (int i = 0; i < p->nv; i++) {
    RV *a = &p->v[i], *b = &p->v[(i + 1) % p->nv];
    area += (double)a->x * b->y - (double)b->x * a->y;
  }
  bool front = area < 0;
  bool draw_front = attr & 0x80, draw_back = attr & 0x40;
  if (area == 0) return;
  if (front ? !draw_front : !draw_back) return;
  p->attr = attr;
  p->tex = g->texparam;
  p->pltt = g->pltt_base;
  p->ymin = ymin;
  g->npoly[0]++;
}

static void add_vertex(NDS *n) {
  Gpu3D *g = &n->g3;
  if (g->clip_dirty) clip_update(g);
  const int32_t *m = g->clip;
  int64_t x = g->vx, y = g->vy, z = g->vz;
  CV v;
  v.x = (double)((x * m[0] + y * m[4] + z * m[8] + (int64_t)0x1000 * m[12]) >> 12) / 4096.0;
  v.y = (double)((x * m[1] + y * m[5] + z * m[9] + (int64_t)0x1000 * m[13]) >> 12) / 4096.0;
  v.z = (double)((x * m[2] + y * m[6] + z * m[10] + (int64_t)0x1000 * m[14]) >> 12) / 4096.0;
  v.w = (double)((x * m[3] + y * m[7] + z * m[11] + (int64_t)0x1000 * m[15]) >> 12) / 4096.0;
  /* coordenadas de textura (12.4) */
  int mode = (g->texparam >> 30) & 3;
  double s = g->tex_s_raw, t = g->tex_t_raw;
  if (mode == 1) {
    const int32_t *tm = g->tex;
    s = ((double)g->tex_s_raw * tm[0] + (double)g->tex_t_raw * tm[4] + 16.0 * tm[8] + 16.0 * tm[12]) / 4096.0;
    t = ((double)g->tex_s_raw * tm[1] + (double)g->tex_t_raw * tm[5] + 16.0 * tm[9] + 16.0 * tm[13]) / 4096.0;
  }
  v.s = s / 16.0; v.t = t / 16.0;
  v.r = g->vr ? g->vr * 2 + 1 : 0; v.g = g->vg ? g->vg * 2 + 1 : 0; v.b = g->vb ? g->vb * 2 + 1 : 0;
  int kind = g->vtx_kind;
  if (kind == 0) { /* triângulos */
    g->pvx[g->npv++] = v;
    if (g->npv == 3) { CV q[3] = {g->pvx[0], g->pvx[1], g->pvx[2]}; emit_poly(n, q, 3); g->npv = 0; }
  } else if (kind == 1) { /* quadriláteros */
    g->pvx[g->npv++] = v;
    if (g->npv == 4) { CV q[4] = {g->pvx[0], g->pvx[1], g->pvx[2], g->pvx[3]}; emit_poly(n, q, 4); g->npv = 0; }
  } else if (kind == 2) { /* tira de triângulos */
    g->pvx[g->npv++] = v;
    if (g->npv == 3) {
      CV q[3];
      if (g->strip_parity) { q[0] = g->pvx[1]; q[1] = g->pvx[0]; q[2] = g->pvx[2]; }
      else { q[0] = g->pvx[0]; q[1] = g->pvx[1]; q[2] = g->pvx[2]; }
      emit_poly(n, q, 3);
      g->pvx[0] = g->pvx[1];
      g->pvx[1] = g->pvx[2];
      g->npv = 2;
      g->strip_parity ^= 1;
    }
  } else { /* tira de quadriláteros */
    g->pvx[g->npv++] = v;
    if (g->npv == 4) {
      CV q[4] = {g->pvx[0], g->pvx[1], g->pvx[3], g->pvx[2]};
      emit_poly(n, q, 4);
      g->pvx[0] = g->pvx[2];
      g->pvx[1] = g->pvx[3];
      g->npv = 2;
    }
  }
}

/* ---------------- comandos ---------------- */

static void box_test(NDS *n, const uint32_t *p) {
  Gpu3D *g = &n->g3;
  if (g->clip_dirty) clip_update(g);
  int64_t x0 = sx16(p[0]), y0 = sx16(p[0] >> 16), z0 = sx16(p[1]);
  int64_t w = sx16(p[1] >> 16), h = sx16(p[2]), d = sx16(p[2] >> 16);
  double cx[8], cy[8], cz[8], cw[8];
  for (int i = 0; i < 8; i++) {
    int64_t x = x0 + ((i & 1) ? w : 0), y = y0 + ((i & 2) ? h : 0), z = z0 + ((i & 4) ? d : 0);
    const int32_t *m = g->clip;
    cx[i] = (double)(x * m[0] + y * m[4] + z * m[8] + (int64_t)0x1000 * m[12]);
    cy[i] = (double)(x * m[1] + y * m[5] + z * m[9] + (int64_t)0x1000 * m[13]);
    cz[i] = (double)(x * m[2] + y * m[6] + z * m[10] + (int64_t)0x1000 * m[14]);
    cw[i] = (double)(x * m[3] + y * m[7] + z * m[11] + (int64_t)0x1000 * m[15]);
  }
  bool vis = true;
  for (int pl = 0; pl < 6 && vis; pl++) {
    bool all_out = true;
    for (int i = 0; i < 8; i++) {
      double dd = pl == 0 ? cx[i] + cw[i] : pl == 1 ? cw[i] - cx[i] : pl == 2 ? cy[i] + cw[i] : pl == 3 ? cw[i] - cy[i] : pl == 4 ? cz[i] + cw[i] : cw[i] - cz[i];
      if (dd >= 0) { all_out = false; break; }
    }
    if (all_out) vis = false;
  }
  g->gxstat = (g->gxstat & ~2u) | (vis ? 2u : 0);
}

static void exec_cmd(NDS *n, int cmd, const uint32_t *p) {
  Gpu3D *g = &n->g3;
  switch (cmd) {
  case 0x10: g->mode = p[0] & 3; break;
  case 0x11: /* MTX_PUSH */
    if (g->mode == 0) { memcpy(g->proj_stack, g->proj, 64); }
    else if (g->mode == 3) { memcpy(g->tex_stack, g->tex, 64); }
    else {
      if (g->sp >= 31) g->gxstat |= 0x8000;
      else { memcpy(g->pos_stack[g->sp], g->pos, 64); memcpy(g->vec_stack[g->sp], g->vec, 64); g->sp++; }
    }
    break;
  case 0x12: { /* MTX_POP */
    int k = (int32_t)(p[0] << 26) >> 26; /* inteiro de 6 bits com sinal */
    if (g->mode == 0) { memcpy(g->proj, g->proj_stack, 64); g->clip_dirty = true; }
    else if (g->mode == 3) memcpy(g->tex, g->tex_stack, 64);
    else {
      int ns = g->sp - k;
      if (ns < 0 || ns > 30) g->gxstat |= 0x8000;
      else { g->sp = ns; memcpy(g->pos, g->pos_stack[ns], 64); memcpy(g->vec, g->vec_stack[ns], 64); g->clip_dirty = true; }
    }
    break;
  }
  case 0x13: { /* MTX_STORE */
    int idx = p[0] & 31;
    if (g->mode == 0) memcpy(g->proj_stack, g->proj, 64);
    else if (g->mode == 3) memcpy(g->tex_stack, g->tex, 64);
    else if (idx >= 31) g->gxstat |= 0x8000;
    else { memcpy(g->pos_stack[idx], g->pos, 64); memcpy(g->vec_stack[idx], g->vec, 64); }
    break;
  }
  case 0x14: { /* MTX_RESTORE */
    int idx = p[0] & 31;
    if (g->mode == 0) { memcpy(g->proj, g->proj_stack, 64); g->clip_dirty = true; }
    else if (g->mode == 3) memcpy(g->tex, g->tex_stack, 64);
    else if (idx >= 31) g->gxstat |= 0x8000;
    else { memcpy(g->pos, g->pos_stack[idx], 64); memcpy(g->vec, g->vec_stack[idx], 64); g->clip_dirty = true; }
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
  case 0x20: g->cur_c = p[0] & 0x7FFF; g->vr = p[0] & 31; g->vg = (p[0] >> 5) & 31; g->vb = (p[0] >> 10) & 31; break;
  case 0x21: do_normal(g, p[0]); break;
  case 0x22: g->tex_s_raw = sx16(p[0]); g->tex_t_raw = sx16(p[0] >> 16); break;
  case 0x23: g->vx = sx16(p[0]); g->vy = sx16(p[0] >> 16); g->vz = sx16(p[1]); add_vertex(n); break;
  case 0x24: g->vx = sx10(p[0]) * 64; g->vy = sx10(p[0] >> 10) * 64; g->vz = sx10(p[0] >> 20) * 64; add_vertex(n); break;
  case 0x25: g->vx = sx16(p[0]); g->vy = sx16(p[0] >> 16); add_vertex(n); break;
  case 0x26: g->vx = sx16(p[0]); g->vz = sx16(p[0] >> 16); add_vertex(n); break;
  case 0x27: g->vy = sx16(p[0]); g->vz = sx16(p[0] >> 16); add_vertex(n); break;
  case 0x28:
    g->vx += (int32_t)(sx10(p[0])) ;
    g->vy += (int32_t)(sx10(p[0] >> 10));
    g->vz += (int32_t)(sx10(p[0] >> 20));
    add_vertex(n);
    break;
  case 0x29: g->polyattr_next = p[0]; break;
  case 0x2A: g->texparam = p[0]; break;
  case 0x2B: g->pltt_base = p[0] & 0x1FFF; break;
  case 0x30:
    g->dif_amb = p[0];
    if (p[0] & 0x8000) { g->vr = p[0] & 31; g->vg = (p[0] >> 5) & 31; g->vb = (p[0] >> 10) & 31; }
    break;
  case 0x31: g->spe_emi = p[0]; break;
  case 0x32: {
    int idx = p[0] >> 30;
    int32_t v[3] = {sx10(p[0]), sx10(p[0] >> 10), sx10(p[0] >> 20)};
    for (int k = 0; k < 3; k++)
      g->light_dir[idx][k] = (int32_t)(((int64_t)v[0] * g->vec[k] + (int64_t)v[1] * g->vec[4 + k] + (int64_t)v[2] * g->vec[8 + k]) >> 12);
    break;
  }
  case 0x33: g->light_color[p[0] >> 30] = p[0] & 0x7FFF; break;
  case 0x34:
    for (int i = 0; i < 32; i++) for (int k = 0; k < 4; k++) g->shine[i * 4 + k] = (uint8_t)(p[i] >> (8 * k));
    break;
  case 0x40:
    g->vtx_kind = p[0] & 3;
    g->npv = 0;
    g->strip_parity = 0;
    g->polyattr = g->polyattr_next;
    g->in_begin = true;
    break;
  case 0x41:
    g->in_begin = false; break;
  case 0x50: /* SWAP_BUFFERS */
    {
      Poly *t = g->list[0]; g->list[0] = g->list[1]; g->list[1] = t;
      g->npoly[1] = g->npoly[0];
      g->npoly[0] = 0;
      g->swapflags[1] = p[0];
      g->swap_pending = true;
      g->npv = 0;
    }
    break;
  case 0x60:
    g->viewport[0] = p[0] & 0xFF; g->viewport[1] = (p[0] >> 8) & 0xFF; g->viewport[2] = (p[0] >> 16) & 0xFF; g->viewport[3] = p[0] >> 24;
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
      g->vec_result[k] = r;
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
    if (cmd == 0 || !valid_cmd(cmd)) continue;
    int np = NPARAMS[cmd];
    if (np == 0) { exec_cmd(n, cmd, g->cmd_param); continue; }
    g->cur_cmd = cmd;
    g->need = np;
    g->pn = 0;
    return;
  }
}

void g3_fifo_write(NDS *n, uint32_t v) {
  Gpu3D *g = &n->g3;
  g->fifo_activity = true;
  if (g->need > 0) {
    g->cmd_param[g->pn++] = v;
    if (--g->need == 0) { exec_cmd(n, g->cur_cmd, g->cmd_param); feed_advance(n); }
    return;
  }
  g->pack = v;
  g->pack_n = 4;
  feed_advance(n);
}

void g3_cmd_write(NDS *n, int cmd, uint32_t v) {
  Gpu3D *g = &n->g3;
  g->fifo_activity = true;
  if (cmd > 0x72 || !valid_cmd(cmd) || cmd == 0) return;
  int np = NPARAMS[cmd];
  if (np == 0) { exec_cmd(n, cmd, g->cmd_param); return; }
  if (g->dcmd != cmd) { g->dcmd = cmd; g->dpn = 0; }
  g->dparam[g->dpn++] = v;
  if (g->dpn == np) { g->dpn = 0; exec_cmd(n, cmd, g->dparam); }
}

/* ---------------- registradores ---------------- */

uint32_t g3_read(NDS *n, uint32_t a) {
  Gpu3D *g = &n->g3;
  uint32_t off = a & 0xFFFF;
  if (off == 0x320) return 0;
  if (off == 0x600) {
    uint32_t v = (g->gxstat & 0x8002) | (g->sp & 31) << 8 | 0x06000000 | (g->gxstat & 0xC0000000);
    return v;
  }
  if (off == 0x604) return (uint32_t)g->npoly[0] | (uint32_t)0 << 16;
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
  case 0x354: g->clear_depth = ((g->clear_depth & ~mask) | (v & mask)) & 0x7FFF; return;
  case 0x358: g->fog_color = (g->fog_color & ~mask) | (v & mask); return;
  case 0x35C: g->fog_offset = ((g->fog_offset & ~mask) | (v & mask)) & 0x7FFF; return;
  case 0x600:
    if (v & mask & 0x8000) g->gxstat &= ~0x8000u;
    g->gxstat = (g->gxstat & ~(mask & 0xC0000000u)) | (v & mask & 0xC0000000u);
    if (v & mask & 0xC0000000u) nds_raise_irq(n, 0, IRQ_GXFIFO);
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

typedef struct { float z; uint8_t r, g, b, a, id, flags; } Pix; /* flags: 1 = polígono opaco, 2 = fog */

static Pix pix[SCREEN_W * SCREEN_H];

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

/* devolve a cor 0..63 por canal e alfa 0..31 de um texel */
static void tex_sample(NDS *n, uint32_t tex, uint32_t pltt, float sf, float tf, int *r, int *g, int *b, int *a) {
  int fmt = (tex >> 26) & 7;
  int sw = 8 << ((tex >> 20) & 7), th = 8 << ((tex >> 23) & 7);
  if (!(sf > -1e6f && sf < 1e6f)) sf = 0; /* também cobre NaN */
  if (!(tf > -1e6f && tf < 1e6f)) tf = 0;
  int s = (int)floorf(sf), t = (int)floorf(tf);
  if (tex & 0x10000) { if (tex & 0x40000) { int blk = s / sw; s &= sw - 1; if ((s | 0) >= 0 && (blk & 1) && 1) s = sw - 1 - s; } else s &= sw - 1; }
  else s = s < 0 ? 0 : s >= sw ? sw - 1 : s;
  if (tex & 0x20000) { if (tex & 0x80000) { int blk = t / th; t &= th - 1; if ((blk & 1) && 1) t = th - 1 - t; } else t &= th - 1; }
  else t = t < 0 ? 0 : t >= th ? th - 1 : t;
  uint32_t base = (tex & 0xFFFF) * 8u;
  uint32_t pbase = fmt == 2 ? pltt * 8u : pltt * 16u;
  uint16_t c = 0;
  int al = 31;
  bool c0t = tex & 0x20000000;
  switch (fmt) {
  case 0: *r = *g = *b = 63; *a = 31; return;
  case 1: { uint8_t d = texp8(n, base + t * sw + s); c = palp(n, pbase + (d & 31) * 2); int a3 = d >> 5; al = (a3 << 2) + (a3 >> 1); break; }
  case 2: { uint8_t d = texp8(n, base + (t * sw + s) / 4); int idx = (d >> (2 * (s & 3))) & 3; if (idx == 0 && c0t) { *a = 0; *r = *g = *b = 0; return; } c = palp(n, pbase + idx * 2); break; }
  case 3: { uint8_t d = texp8(n, base + (t * sw + s) / 2); int idx = (s & 1) ? d >> 4 : d & 15; if (idx == 0 && c0t) { *a = 0; *r = *g = *b = 0; return; } c = palp(n, pbase + idx * 2); break; }
  case 4: { uint8_t d = texp8(n, base + t * sw + s); if (d == 0 && c0t) { *a = 0; *r = *g = *b = 0; return; } c = palp(n, pbase + d * 2); break; }
  case 5: {
    uint32_t blk = (uint32_t)(t >> 2) * (sw >> 2) + (s >> 2);
    uint32_t daddr = base + blk * 4 + (t & 3);
    uint8_t d = texp8(n, daddr);
    int idx = (d >> (2 * (s & 3))) & 3;
    uint32_t iaddr = 0x20000 + ((base & 0x1FFFF) >> 1) + blk * 2 + (base >= 0x40000 ? 0x20000 : 0);
    uint16_t info = texp16(n, iaddr);
    uint32_t po = pltt * 16u + (uint32_t)(info & 0x3FFF) * 4;
    int mode = info >> 14;
    uint16_t c0 = palp(n, po), c1 = palp(n, po + 2);
    if (idx == 0) c = c0;
    else if (idx == 1) c = c1;
    else if (mode == 0) { if (idx == 2) c = palp(n, po + 4); else { *a = 0; *r = *g = *b = 0; return; } }
    else if (mode == 1) {
      if (idx == 2) { int rr = ((c0 & 31) + (c1 & 31)) / 2, gg = (((c0 >> 5) & 31) + ((c1 >> 5) & 31)) / 2, bb = (((c0 >> 10) & 31) + ((c1 >> 10) & 31)) / 2; c = (uint16_t)(rr | gg << 5 | bb << 10); }
      else { *a = 0; *r = *g = *b = 0; return; }
    } else if (mode == 2) c = palp(n, po + idx * 2);
    else {
      int wa = idx == 2 ? 5 : 3, wb = 8 - wa;
      int rr = ((c0 & 31) * wa + (c1 & 31) * wb) / 8, gg = (((c0 >> 5) & 31) * wa + ((c1 >> 5) & 31) * wb) / 8, bb = (((c0 >> 10) & 31) * wa + ((c1 >> 10) & 31) * wb) / 8;
      c = (uint16_t)(rr | gg << 5 | bb << 10);
    }
    break;
  }
  case 6: { uint8_t d = texp8(n, base + t * sw + s); c = palp(n, pbase + (d & 7) * 2); al = d >> 3; break; }
  default: { uint16_t d = texp16(n, base + (t * sw + s) * 2); if (!(d & 0x8000)) { *a = 0; *r = *g = *b = 0; return; } c = d; break; }
  }
  int rr = c & 31, gg = (c >> 5) & 31, bb = (c >> 10) & 31;
  *r = rr ? rr * 2 + 1 : 0; *g = gg ? gg * 2 + 1 : 0; *b = bb ? bb * 2 + 1 : 0;
  *a = al;
}

static inline void toon_color(const Gpu3D *g, int r6, int *r, int *gg, int *b) {
  uint16_t t = g->toon[(r6 >> 1) & 31];
  int rr = t & 31, g5 = (t >> 5) & 31, bb = (t >> 10) & 31;
  *r = rr ? rr * 2 + 1 : 0; *gg = g5 ? g5 * 2 + 1 : 0; *b = bb ? bb * 2 + 1 : 0;
}

typedef struct { float x, z, w, invw, sw_, tw_, r, g, b; } Edge;

static void shade_pixel(NDS *n, const Poly *p, int x, int y, float z, float w, float s, float t, float r, float gc, float b, bool wbuf, bool translucent_pass) {
  Gpu3D *g = &n->g3;
  uint32_t dcnt = g->disp3dcnt;
  int alpha = (p->attr >> 16) & 31;
  int pr = (int)r, pg = (int)gc, pb = (int)b;
  pr = pr > 63 ? 63 : pr < 0 ? 0 : pr;
  pg = pg > 63 ? 63 : pg < 0 ? 0 : pg;
  pb = pb > 63 ? 63 : pb < 0 ? 0 : pb;
  int mode = (p->attr >> 4) & 3;
  int tr = 63, tg = 63, tb = 63, ta = 31;
  bool textured = ((p->tex >> 26) & 7) != 0 && (dcnt & 1);
  if (textured) tex_sample(n, p->tex, p->pltt, s, t, &tr, &tg, &tb, &ta);
  int fr, fg, fb, fa;
  if (mode == 2) { /* toon / highlight */
    int cr, cg, cb;
    toon_color(g, pr, &cr, &cg, &cb);
    if (dcnt & 2) { fr = (tr * pr) / 63 + cr; fg = (tg * pr) / 63 + cg; fb = (tb * pr) / 63 + cb; if (fr > 63) fr = 63; if (fg > 63) fg = 63; if (fb > 63) fb = 63; }
    else if (textured) { fr = tr * cr / 63; fg = tg * cg / 63; fb = tb * cb / 63; }
    else { fr = cr; fg = cg; fb = cb; }
    fa = textured ? (ta * alpha) / 31 : alpha;
  } else if (textured && mode == 1) { /* decal */
    fr = (tr * ta + pr * (31 - ta)) / 31; fg = (tg * ta + pg * (31 - ta)) / 31; fb = (tb * ta + pb * (31 - ta)) / 31;
    fa = alpha;
  } else if (textured) { /* modulação */
    fr = tr * pr / 63; fg = tg * pg / 63; fb = tb * pb / 63;
    fa = (ta * alpha) / 31;
  } else { fr = pr; fg = pg; fb = pb; fa = alpha; }
  if (fa == 0) return;
  if ((dcnt & 4) && fa <= g->alpha_ref) return;
  Pix *px = &pix[y * SCREEN_W + x];
  bool equal = p->attr & 0x4000;
  float pz = z;
  (void)w; (void)wbuf;
  if (equal) { if (fabsf(pz - px->z) > 0.004f) return; }
  else if (pz > px->z) return;
  bool blend = (dcnt & 8) && fa < 31;
  int id = (p->attr >> 24) & 63;
  if (blend && px->a > 0) {
    int a = fa + 1;
    px->r = (uint8_t)((fr * a + px->r * (32 - a)) >> 5);
    px->g = (uint8_t)((fg * a + px->g * (32 - a)) >> 5);
    px->b = (uint8_t)((fb * a + px->b * (32 - a)) >> 5);
    if (fa > px->a) px->a = (uint8_t)fa;
    if (p->attr & 0x800) { px->z = pz; }
  } else {
    px->r = (uint8_t)fr; px->g = (uint8_t)fg; px->b = (uint8_t)fb;
    px->a = (uint8_t)(blend ? fa : 31);
    if (!blend || (p->attr & 0x800)) px->z = pz;
    if (!blend) { px->id = (uint8_t)id; px->flags = (uint8_t)(1 | ((p->attr & 0x8000) ? 2 : 0)); }
  }
  (void)translucent_pass;
}

/* trecho da aresta a->b que cai dentro da tela, como parâmetros t0..t1 (Liang-Barsky); false se não cai nenhum. Vértices quase no plano da
 * câmera dão coordenadas enormes (ou NaN): convertê-las para inteiro seria indefinido, então só o trecho visível chega ao laço. */
static bool edge_on_screen(const RV *a, const RV *b, double *t0, double *t1) {
  if (!(fabsf(a->x) < 1e9f && fabsf(a->y) < 1e9f && fabsf(b->x) < 1e9f && fabsf(b->y) < 1e9f)) return false; /* também cobre NaN */
  /* em double: com coordenadas de milhões de pixels, a precisão de um float (2 a 4 pixels) deixaria buracos na linha */
  double dx = (double)b->x - a->x, dy = (double)b->y - a->y;
  double pp[4] = {-dx, dx, -dy, dy}, qq[4] = {a->x, SCREEN_W - 1 - (double)a->x, a->y, SCREEN_H - 1 - (double)a->y};
  *t0 = 0;
  *t1 = 1;
  for (int i = 0; i < 4; i++) {
    if (pp[i] == 0) { if (qq[i] < 0) return false; continue; }
    double r = qq[i] / pp[i];
    if (pp[i] < 0) { if (r > *t1) return false; if (r > *t0) *t0 = r; }
    else { if (r < *t0) return false; if (r < *t1) *t1 = r; }
  }
  return *t0 <= *t1;
}

static void raster_poly(NDS *n, const Poly *p, bool wbuf, bool trans) {
  int nv = p->nv;
  int alpha = (p->attr >> 16) & 31;
  float ymin = 1e9f, ymax = -1e9f;
  for (int i = 0; i < nv; i++) { if (p->v[i].y < ymin) ymin = p->v[i].y; if (p->v[i].y > ymax) ymax = p->v[i].y; }
  if (ymin < -65536.0f) ymin = -65536.0f;
  if (ymax > 65536.0f) ymax = 65536.0f;
  int y0 = (int)ceilf(ymin - 0.5f), y1 = (int)ceilf(ymax - 0.5f) - 1;
  if (y0 < 0) y0 = 0;
  if (y1 > SCREEN_H - 1) y1 = SCREEN_H - 1;
  if (alpha == 0) { /* só o contorno do polígono */
    for (int i = 0; i < nv; i++) {
      const RV *a = &p->v[i], *b = &p->v[(i + 1) % nv];
      double t0, t1;
      if (!edge_on_screen(a, b, &t0, &t1)) continue;
      double ex = (double)b->x - a->x, ey = (double)b->y - a->y;
      int steps = (int)((t1 - t0) * fmax(fabs(ex), fabs(ey))) + 1;
      for (int k = 0; k <= steps; k++) {
        double f = t0 + (t1 - t0) * k / steps;
        int x = (int)(a->x + ex * f), y = (int)(a->y + ey * f);
        if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) continue;
        float z = (float)(a->z + (b->z - a->z) * f);
        Pix *px = &pix[y * SCREEN_W + x];
        if (z > px->z) continue;
        px->r = (uint8_t)a->r; px->g = (uint8_t)a->g; px->b = (uint8_t)a->b; px->a = 31; px->z = z;
        px->id = (uint8_t)((p->attr >> 24) & 63); px->flags = 1;
      }
    }
    return;
  }
  for (int y = y0; y <= y1; y++) {
    float yc = y + 0.5f;
    float xl = 1e9f, xr = -1e9f;
    /* atributos nas duas pontas do trecho, em (1/w): [0]=1/w [1]=s/w [2]=t/w [3]=r [4]=g [5]=b [6]=z */
    float al[7] = {0}, ar[7] = {0};
    for (int i = 0; i < nv; i++) {
      const RV *a = &p->v[i], *b = &p->v[(i + 1) % nv];
      if ((a->y <= yc && b->y > yc) || (b->y <= yc && a->y > yc)) {
        float f = (yc - a->y) / (b->y - a->y);
        float x = a->x + (b->x - a->x) * f;
        float ia = 1.0f / a->w, ib = 1.0f / b->w;
        float v[7] = {ia + (ib - ia) * f, a->s * ia + (b->s * ib - a->s * ia) * f, a->t * ia + (b->t * ib - a->t * ia) * f,
                      a->r + (b->r - a->r) * f, a->g + (b->g - a->g) * f, a->b + (b->b - a->b) * f, a->z + (b->z - a->z) * f};
        if (x < xl) { xl = x; memcpy(al, v, sizeof v); }
        if (x > xr) { xr = x; memcpy(ar, v, sizeof v); }
      }
    }
    if (xl > xr) continue;
    if (xl < -65536.0f || xr > 65536.0f) { if (xl < -65536.0f) xl = -65536.0f; if (xr > 65536.0f) xr = 65536.0f; if (xl > xr) continue; }
    int xa = (int)ceilf(xl - 0.5f), xb = (int)ceilf(xr - 0.5f) - 1;
    if (xb < xa && xr - xl > 0.001f) continue;
    if (xb < xa) xb = xa; /* polígono muito fino: pelo menos um ponto */
    if (xa < 0) xa = 0;
    if (xb > SCREEN_W - 1) xb = SCREEN_W - 1;
    float span = xr - xl;
    for (int x = xa; x <= xb; x++) {
      if (x < 0 || x >= SCREEN_W) continue;
      float f = span > 1e-6f ? ((x + 0.5f) - xl) / span : 0;
      if (f < 0) f = 0;
      if (f > 1) f = 1;
      float v[7];
      for (int k = 0; k < 7; k++) v[k] = al[k] + (ar[k] - al[k]) * f;
      float w = 1.0f / (v[0] > 1e-9f ? v[0] : 1e-9f); /* o 1/w interpolado entre extremos muito diferentes pode zerar por cancelamento */
      shade_pixel(n, p, x, y, v[6], w, v[1] * w, v[2] * w, v[3], v[4], v[5], wbuf, trans);
    }
  }
}

void g3_render(NDS *n) {
  Gpu3D *g = &n->g3;
  uint32_t cc = g->clear_color;
  int cr = cc & 31, cg_ = (cc >> 5) & 31, cb = (cc >> 10) & 31, ca = (cc >> 16) & 31, cid = (cc >> 24) & 63;
  float cz = (g->clear_depth & 0x7FFF) / 32767.0f;
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    pix[i] = (Pix){cz, (uint8_t)(cr ? cr * 2 + 1 : 0), (uint8_t)(cg_ ? cg_ * 2 + 1 : 0), (uint8_t)(cb ? cb * 2 + 1 : 0), (uint8_t)ca, (uint8_t)cid, (uint8_t)((cc & 0x8000) ? 2 : 0)};
  }
  bool wbuf = g->swapflags[1] & 2;
  bool manual = g->swapflags[1] & 1;
  int np = g->npoly[1];
  Poly *list = g->list[1];
  /* opacos primeiro, na ordem de envio */
  for (int i = 0; i < np; i++) {
    int a = (list[i].attr >> 16) & 31;
    if (a == 31 || a == 0 || !(g->disp3dcnt & 8)) raster_poly(n, &list[i], wbuf, false);
  }
  /* translúcidos: por Y, a menos que a ordenação seja manual */
  const Poly *tl[MAX_POLYS];
  int nt = 0;
  for (int i = 0; i < np; i++) {
    int a = (list[i].attr >> 16) & 31;
    if (a != 31 && a != 0 && (g->disp3dcnt & 8)) tl[nt++] = &list[i];
  }
  if (!manual && nt > 1) {
    /* ordenação estável por Y mínimo */
    for (int i = 1; i < nt; i++) {
      const Poly *k = tl[i];
      int j = i - 1;
      while (j >= 0 && tl[j]->ymin > k->ymin) { tl[j + 1] = tl[j]; j--; }
      tl[j + 1] = k;
    }
  }
  for (int i = 0; i < nt; i++) raster_poly(n, tl[i], wbuf, true);
  /* neblina */
  if (g->disp3dcnt & 0x40) {
    int shift = (g->disp3dcnt >> 8) & 15;
    float step = (float)(0x80000 >> shift) / 16777215.0f;
    float off = (g->fog_offset * 0x200) / 16777215.0f;
    uint32_t fc = g->fog_color;
    int fr = (fc & 31) * 2, fgc = ((fc >> 5) & 31) * 2, fb = ((fc >> 10) & 31) * 2;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
      Pix *px = &pix[i];
      if (!(px->flags & 2)) continue;
      float d = (px->z - off) / step;
      int dens;
      if (d <= 0) dens = g->fog_table[0] & 127;
      else if (d >= 31) dens = g->fog_table[31] & 127;
      else { int k = (int)d; float f = d - k; dens = (int)((g->fog_table[k] & 127) * (1 - f) + (g->fog_table[k + 1] & 127) * f); }
      if (dens > 127) dens = 127;
      px->r = (uint8_t)((px->r * (128 - dens) + fr * dens) >> 7);
      px->g = (uint8_t)((px->g * (128 - dens) + fgc * dens) >> 7);
      px->b = (uint8_t)((px->b * (128 - dens) + fb * dens) >> 7);
    }
  }
  /* contorno dos objetos */
  if (g->disp3dcnt & 0x20) {
    static Pix tmp[SCREEN_W * SCREEN_H];
    memcpy(tmp, pix, sizeof pix);
    for (int y = 0; y < SCREEN_H; y++)
      for (int x = 0; x < SCREEN_W; x++) {
        const Pix *p0 = &tmp[y * SCREEN_W + x];
        if (!(p0->flags & 1)) continue;
        static const int dx[4] = {-1, 1, 0, 0}, dy[4] = {0, 0, -1, 1};
        for (int k = 0; k < 4; k++) {
          int xx = x + dx[k], yy = y + dy[k];
          if (xx < 0 || yy < 0 || xx >= SCREEN_W || yy >= SCREEN_H) continue;
          const Pix *p1 = &tmp[yy * SCREEN_W + xx];
          if (p1->id != p0->id && p0->z <= p1->z) {
            uint16_t ec = g->edge[p0->id >> 3];
            Pix *o = &pix[y * SCREEN_W + x];
            int r = ec & 31, gg = (ec >> 5) & 31, b = (ec >> 10) & 31;
            o->r = (uint8_t)(r ? r * 2 + 1 : 0); o->g = (uint8_t)(gg ? gg * 2 + 1 : 0); o->b = (uint8_t)(b ? b * 2 + 1 : 0);
            o->a = 31;
            break;
          }
        }
      }
  }
  /* saída: 6 bits por canal (R | G << 8 | B << 16) e o alfa de 5 bits no byte alto */
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    const Pix *px = &pix[i];
    n->fb3d[i] = (uint32_t)px->a << 24 | (uint32_t)(px->b & 63) << 16 | (uint32_t)(px->g & 63) << 8 | (px->r & 63);
  }
  n->fb3d_valid = true;
}

void g3_vblank(NDS *n) {
  Gpu3D *g = &n->g3;
  if (!g->swap_pending) return;
  g->swap_pending = false;
  if (n->powcnt1 & 0x0C) g3_render(n);
}
