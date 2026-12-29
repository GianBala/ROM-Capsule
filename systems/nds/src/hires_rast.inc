/* O desenho em alta resolução, compilado uma vez por conjunto de instruções (hires_rast.c e hires_rast_avx2.c incluem este arquivo com OPS definido). Trabalha em grupos de VL pontos vizinhos com
 * os vetores do GCC (8 com AVX2, 4 sem: vetores maiores que os do processador o GCC desmonta), e as duas versões fazem as mesmas contas em cada ponto (sem FMA): a imagem não depende do processador. As regras de cada ponto (profundidade, IDs, sombras, toon, névoa, contorno) são as de
 * gpu3d.c, e as da mistura com o 2D, as de ppu.c; o que muda é a posição, que aqui não é arredondada, e a conta em ponto flutuante. */
#pragma GCC diagnostic ignored "-Wpsabi"

#if defined(__AVX2__)
#define VL 8
#define SPLAT(v) {(v), (v), (v), (v), (v), (v), (v), (v)}
#define RAMP {0, 1, 2, 3, 4, 5, 6, 7}
#define EVEN {0, 2, 4, 6, 8, 10, 12, 14}
#define ODD {1, 3, 5, 7, 9, 11, 13, 15}
#else
#define VL 4
#define SPLAT(v) {(v), (v), (v), (v)}
#define RAMP {0, 1, 2, 3}
#define EVEN {0, 2, 4, 6}
#define ODD {1, 3, 5, 7}
#endif
typedef float F __attribute__((vector_size(4 * VL)));
typedef int32_t I __attribute__((vector_size(4 * VL)));
typedef uint32_t U __attribute__((vector_size(4 * VL)));
typedef uint16_t H16 __attribute__((vector_size(4 * VL)));

#define AI static inline __attribute__((always_inline))
#define FI(v) ((F)SPLAT(v))
#define II(v) ((I)SPLAT(v))
#define UI(v) ((U)SPLAT(v))

AI U sel(I m, U a, U b) { return ((U)m & a) | (~(U)m & b); }
AI I seli(I m, I a, I b) { return (m & a) | (~m & b); }
AI I imin8(I a, I b) { return seli(a < b, a, b); }
AI I imax8(I a, I b) { return seli(a > b, a, b); }
AI I toi(F a) { return __builtin_convertvector(a, I); }
AI F tof(I a) { return __builtin_convertvector(a, F); }
AI I floori(F a) { I t = toi(a); return t + (I)(tof(t) > a); }
AI F splatf(float v) { return FI(v); }
AI I splati(int32_t v) { return II(v); }
AI U splatu(uint32_t v) { return UI(v); }
AI U ldu(const uint32_t *p) { U v; memcpy(&v, p, sizeof v); return v; }
AI void stu(uint32_t *p, U v) { memcpy(p, &v, sizeof v); }

#if defined(__AVX2__)
AI bool any(I m) { return !_mm256_testz_si256((__m256i)m, (__m256i)m); }
AI U gather(const uint32_t *p, I i) { return (U)_mm256_i32gather_epi32((const int *)p, (__m256i)i, 4); }
#else
AI bool any(I m) { typedef union { I i; uint64_t q[2]; } X; X x = {m}; return (x.q[0] | x.q[1]) != 0; }
AI U gather(const uint32_t *p, I i) { return (U){p[i[0]], p[i[1]], p[i[2]], p[i[3]]}; }
#endif

/* ------------------------------------------------------------------ polígonos */
typedef struct { double ya, yb, xa, dx; const HrVtx *a, *b; } Edge; /* de cima para baixo: a aresta de dois polígonos vizinhos dá a mesma conta nos dois */
typedef struct { double x, z; float q[6]; } End;                 /* q: 1/w, cor, textura */

/* a faixa coberta na altura yc: false = nenhuma */
AI bool span_at(const Edge *e, int ne, double yc, int *l, int *r, double *xl, double *xr) {
  int li = -1, ri = -1;
  double lx = 0, rx = 0;
  for (int i = 0; i < ne; i++) {
    if (!(e[i].ya <= yc && yc < e[i].yb)) continue;
    double x = e[i].xa + (yc - e[i].ya) * e[i].dx;
    if (li < 0) { li = ri = i; lx = rx = x; }
    else { if (x < lx) { lx = x; li = i; } if (x > rx) { rx = x; ri = i; } }
  }
  if (li < 0 || rx <= lx) return false;
  *l = li; *r = ri; *xl = lx; *xr = rx;
  return true;
}

AI End end_at(const Edge *e, double yc, double x) {
  const HrVtx *a = e->a, *b = e->b;
  double t = (yc - e->ya) / (e->yb - e->ya);
  const float ft = (float)t;
  End r = {x, a->z + (b->z - a->z) * t, {a->iw + (b->iw - a->iw) * ft}};
  for (int i = 0; i < 5; i++) r.q[1 + i] = a->a[i] + (b->a[i] - a->a[i]) * ft;
  return r;
}

AI I wrap8(I c, int lg, int mode) {
  int n = 1 << lg;
  if (mode == 0) return imin8(imax8(c, II(0)), splati(n - 1));
  if (mode == 1) return c & (n - 1);
  I in = c & (n - 1);
  return seli((c & n) != 0, (n - 1) - in, in);
}

/* canais de 6 bits em pares, 16 bits cada: (a + 1) * (b + 1) - 1 >> 6 */
AI U modulate(U t, U v) {
  H16 trb = (H16)((t & 0x003F003Fu) + 0x00010001u), tga = (H16)(((t >> 8) & 0x001F003Fu) + 0x00010001u);
  H16 vrb = (H16)(v & 0x00FF00FFu), vga = (H16)((v >> 8) & 0x00FF00FFu);
  H16 rb = (H16)((trb * vrb - 1) >> 6), ga = tga * vga;
  ga = (H16)((ga - (H16)splatu(0x00020001u)) >> 6); /* o alfa tem 5 bits: o fator dele vem dobrado, e o que se desconta também */
  return (U)rb | (U)ga << 8;
}

AI U blend_pair(U a, U b, U ea, U eb, uint32_t round, int sh, uint32_t mask) { return ((a * ea + b * eb + round) >> sh) & mask; }

static void rast_rows(const HrScene *sc, const HrPlanes *pl, const HrPoly *p, int row0, int row1, int base, uint8_t *stencil) {
  const int R = pl->R, W = pl->W;
  Edge e[10];
  int ne = 0;
  for (int i = 0; i < p->nv; i++) {
    const HrVtx *a = &p->v[i], *b = &p->v[i + 1 == p->nv ? 0 : i + 1];
    if (a->y == b->y) continue;
    if (a->y > b->y) { const HrVtx *t = a; a = b; b = t; }
    Edge n = {a->y * R, b->y * R, a->x * R, (b->x - a->x) / (b->y - a->y), a, b};
    e[ne++] = n;
  }
  const bool texd = p->tex != NULL, hl = p->mode == 2 && (sc->disp & 2), toon = p->mode == 2 && !hl;
  const U aref = splatu(sc->aref), pattr = splatu(p->attr), fulla = splatu((uint32_t)p->alpha << 24);
  const U ta = splatu((p->attr & 0xE0F0u) | ((p->attr >> 8) & 0xFF0000u) | (1u << 22));
  const F ramp = RAMP;
  const I lane = RAMP;
  for (int y = row0; y < row1; y++) {
    double yc = y + 0.5, xl, xr;
    int l, r;
    uint32_t *rc = pl->c + (size_t)y * (size_t)W, *rz = pl->z + (size_t)y * (size_t)W, *ra = pl->a + (size_t)y * (size_t)W;
    if (!span_at(e, ne, yc, &l, &r, &xl, &xr)) continue;
    if (p->mask) { /* a primeira máscara depois de outro polígono apaga o estêncil da linha */
      if (!stencil[y - base]) for (int x = 0; x < W; x += VL) stu(ra + x, ldu(ra + x) & 0x7FFFFFFFu);
      stencil[y - base] = 1;
      if ((p->wire ? 31u : p->alpha) <= sc->aref) continue;
    } else stencil[y - base] = 0;
    double cxa = ceil(xl - 0.5), cxb = ceil(xr - 0.5);
    int xa = cxa < 0 ? 0 : cxa > W ? W : (int)cxa, xb = cxb > W ? W : cxb < 0 ? 0 : (int)cxb;
    if (xa >= xb) continue;
    int ha = W, hb = W; /* o miolo: os pontos a mais de um pixel do aparelho de qualquer borda. O arame não o desenha, e o contorno só vale fora dele */
    if (p->wire || (sc->disp & 32)) {
      int l2, r2;
      double ul, ur, dl, dr;
      if (span_at(e, ne, yc - R, &l2, &r2, &ul, &ur) && span_at(e, ne, yc + R, &l2, &r2, &dl, &dr)) {
        double a = fmax(xl + R, fmax(ul, dl)), b = fmin(xr - R, fmin(ur, dr));
        if (a < b) { ha = (int)ceil(fmax(a - 0.5, 0)); hb = (int)ceil(fmin(b - 0.5, W)); }
      }
    }
    End L = end_at(&e[l], yc, xl), E = end_at(&e[r], yc, xr);
    const int x0 = xa & ~7; /* o mesmo ponto de partida nas duas versões */
    double inv = 1.0 / (xr - xl), off = x0 + 0.5 - xl, dz = (E.z - L.z) * inv, z0 = L.z + dz * off;
    float dq[6], q0[6];
    for (int i = 0; i < 6; i++) { dq[i] = (E.q[i] - L.q[i]) * (float)inv; q0[i] = L.q[i] + dq[i] * (float)off; }
    double zi = p->wbuf ? 0 : floor(z0);
    const float zf = (float)(z0 - zi), zd = (float)dz;
    const I zbase = splati(zi < -1e9 ? -1000000000 : zi > 1e9 ? 1000000000 : (int32_t)zi);
    for (int x = x0; x < xb; x += VL) {
      I px = lane + x, m = (px >= xa) & (px < xb);
      const I inner = (px >= ha) & (px < hb);
      if (p->wire) m &= ~inner;
      F k = ramp + (float)(x - x0);
      F zz = splatf(zf) + k * zd;
      I z = p->wbuf ? toi(FI(1.0f) / zz) : zbase + floori(zz);
      z = imin8(imax8(z, II(0)), II(0xFFFFFF));
      const I dzv = (I)ldu(rz + x);
      const U da = ldu(ra + x);
      I pass;
      switch (p->depth) {
      case 0: pass = z < dzv; break;
      case 1: pass = (z < dzv) | ((z == dzv) & (I)((da & 0x00400010u) == 0x10u)); break;
      case 2: pass = (I)((U)(dzv - z + 0x200) <= 0x400u); break;
      default: pass = (I)((U)(dzv - z + 0xFF) <= 0x1FEu); break;
      }
      if (p->mask) { stu(ra + x, da | ((U)(m & ~pass) & 0x80000000u)); continue; }
      m &= pass;
      if (p->shadow) m &= (I)da < 0;
      if (!any(m)) continue;
      /* a cor do vértice, as coordenadas da textura e o texel */
      F w = FI(1.0f) / (splatf(q0[0]) + k * dq[0]);
#define ATTR(i, eps) ((splatf(q0[i]) + k * dq[i]) * w + (eps))
#define COL6(i) ((U)imin8(imax8(toi(ATTR(i, 0.03125f)) >> 3, II(0)), II(63)))
      U vr = COL6(1), vg, vb, v;
      if (hl) v = vr | vr << 8 | vr << 16;
      else if (toon) v = gather(sc->toon, (I)(vr >> 1));
      else { vg = COL6(2); vb = COL6(3); v = vr | vg << 8 | vb << 16; }
      U c;
      if (texd) {
        I s = wrap8(floori(ATTR(4, 0.015625f)) >> 4, p->tw, p->ws), t = wrap8(floori(ATTR(5, 0.015625f)) >> 4, p->th, p->wt);
        U tx = gather(p->tex, (t << p->tw) + s);
        if (p->mode & 1) { /* decalque */
          U a = tx >> 24, na = 31u - a, rb = blend_pair(tx & 0x3F003Fu, v & 0x3F003Fu, a, na, 0, 5, 0x3F003F), g = blend_pair((tx >> 8) & 0x3Fu, (v >> 8) & 0x3Fu, a, na, 0, 5, 0x3F);
          c = sel((I)(a == 0), v, sel((I)(a == 31), tx & 0x3F3F3Fu, rb | g << 8)) | fulla;
        } else c = modulate(tx, v + 0x010101u + splatu((uint32_t)(p->alpha + 1) << 25));
      } else c = v | fulla;
      if (hl) { /* realce: soma a cor da tabela */
        U s = c + (gather(sc->toon, (I)(vr >> 1)) & 0x3F3F3Fu), over = (s >> 6) & 0x010101u;
        c = ((s | (over * 63u)) & 0x3F3F3Fu) | (c & 0xFF000000u);
      }
      if (p->wire) c = (c & 0xFFFFFFu) | 0x1F000000u;
      U al = c >> 24;
      m &= (I)(al > aref);
      I op = m & (I)(al == 31), tr = m & ~op;
      if (!any(m)) continue;
      U oc = ldu(rc + x), nc = sel(op, c, oc), nz = sel(op, (U)z, (U)dzv), na = sel(op, pattr | (da & 0x80000000u) | (~(U)inner & 1u), da);
      if (any(tr)) {
        U at = ta | (da & 0xBF001F0Fu); /* translúcidos do mesmo ID não se misturam; as sombras comparam também com o ID dos opacos */
        I same = (I)((da & 0x007F0000u) == (at & 0x007F0000u));
        if (p->shadow) same = seli((I)((da & (1u << 22)) != 0), same, (I)((da & 0x3F000000u) == (splatu(p->attr) & 0x3F000000u)));
        tr &= ~same;
        at &= da | ~0x8000u; /* a névoa só fica onde já estava */
        U oa = oc >> 24, bc = c;
        if (sc->disp & 8) {
          U ea = al + 1, eb = 31u - al;
          bc = blend_pair(c & 0x3F003Fu, oc & 0x3F003Fu, ea, eb, 0, 5, 0x3F003F) | blend_pair((c >> 8) & 0x3Fu, (oc >> 8) & 0x3Fu, ea, eb, 0, 5, 0x3F) << 8;
        }
        bc = (bc & 0xFFFFFFu) | (U)imax8((I)al, (I)oa) << 24;
        bc = sel((I)(oa == 0), c, bc);
        nc = sel(tr, bc, nc);
        na = sel(tr, at, na);
        if (p->zwrite) nz = sel(tr, (U)z, nz);
      }
      stu(rc + x, nc); stu(rz + x, nz); stu(ra + x, na);
    }
  }
}

static void raster(const HrScene *sc, const HrPlanes *pl, int row0, int row1) {
  const int R = pl->R, W = pl->W;
  uint8_t stencil[HR_MAX_R * 8];
  for (int y0 = row0; y0 < row1; y0 += (int)sizeof stencil) {
    int y1 = y0 + (int)sizeof stencil < row1 ? y0 + (int)sizeof stencil : row1;
    for (int y = y0; y < y1; y++) {
      uint32_t *c = pl->c + (size_t)y * (size_t)W, *z = pl->z + (size_t)y * (size_t)W, *a = pl->a + (size_t)y * (size_t)W;
      if (sc->clear_img) {
        const int i = y / R * 256;
        for (int x = 0; x < 256; x++) for (int k = 0; k < R; k++, c++, z++, a++) { *c = sc->img_c[i + x]; *z = sc->img_z[i + x]; *a = sc->img_a[i + x]; }
      } else {
        const U cc = splatu(sc->clear_c), cz = splatu(sc->clear_z), ca = splatu(sc->clear_a);
        for (int x = 0; x < W; x += VL) { stu(c + x, cc); stu(z + x, cz); stu(a + x, ca); }
      }
    }
    memset(stencil, 0, sizeof stencil);
    for (int i = 0; i < sc->npoly; i++) {
      const HrPoly *p = &sc->poly[i];
      double t = ceil(p->ymin * R - 0.5), b = ceil(p->ymax * R - 0.5);
      if (t >= y1 || b <= y0) continue;
      rast_rows(sc, pl, p, t > y0 ? (int)t : y0, b < y1 ? (int)b : y1, y0, stencil);
    }
  }
}

/* ------------------------------------------------------------------ passe final */
/* Uma linha de pontos com o contorno e a névoa. O contorno tem a largura de um pixel do aparelho: o ponto da borda de um polígono (bit 0 dos atributos) é do contorno quando, a essa distância, há outro ID mais longe. Com o anti-serrilhado do jogo ligado o
 * aparelho mistura o contorno (17/32) com o que está atrás dele. */
static void shade_row(const HrFinal *f, int y, uint32_t *out) {
  const HrScene *sc = f->sc;
  const HrPlanes *pl = f->pl;
  const int R = pl->R, W = pl->W, H = pl->H;
  const uint32_t *c = pl->c + (size_t)y * (size_t)W, *z = pl->z + (size_t)y * (size_t)W, *a = pl->a + (size_t)y * (size_t)W;
  const bool edge = sc->disp & 32, fog = sc->disp & 128;
  if (!edge && !fog) { memcpy(out, c, (size_t)W * 4); return; }
  if (edge) {
    uint32_t pz[256 * HR_MAX_R + 2 * HR_MAX_R], pa[256 * HR_MAX_R + 2 * HR_MAX_R], pc[256 * HR_MAX_R + 2 * HR_MAX_R];
    for (int i = 0; i < R; i++) { pz[i] = pz[W + R + i] = sc->border_z; pa[i] = pa[W + R + i] = sc->border_a; pc[i] = c[i]; pc[W + R + i] = c[W - R + i]; } /* fora da tela não há vizinho: a cor do próprio ponto, que é também a que costuma estar embaixo dele */
    memcpy(pz + R, z, (size_t)W * 4); memcpy(pa + R, a, (size_t)W * 4); memcpy(pc + R, c, (size_t)W * 4);
    const ptrdiff_t up = (ptrdiff_t)R * W;
    const bool hu = y >= R, hd = y + R < H, soft = sc->disp & 16;
    for (int x = 0; x < W; x += VL) {
      U v = ldu(c + x), at = ldu(a + x), id = (at >> 24) & 0x3Fu, vz = ldu(z + x), nb = UI(0);
      I drawn = (I)((at & 1u) != 0), e = II(0);
      if (any(drawn)) {
#define LOOK(A, Z, C) do { I hit = (I)(((A) >> 24 & 0x3Fu) != id) & ((I)vz < (I)(Z)) & ~e; nb = sel(hit, (C), nb); e |= hit; } while (0)
        LOOK(ldu(pa + x), ldu(pz + x), ldu(pc + x));
        LOOK(ldu(pa + x + 2 * R), ldu(pz + x + 2 * R), ldu(pc + x + 2 * R));
        if (hu) LOOK(ldu(a + x - up), ldu(z + x - up), ldu(c + x - up)); else LOOK(splatu(sc->border_a), splatu(sc->border_z), v);
        if (hd) LOOK(ldu(a + x + up), ldu(z + x + up), ldu(c + x + up)); else LOOK(splatu(sc->border_a), splatu(sc->border_z), v);
        e &= drawn;
        if (any(e)) {
          U ec = gather(sc->edge, (I)(id >> 3));
          if (soft) {
            U mix = blend_pair(ec & 0x3F003Fu, nb & 0x3F003Fu, UI(17), UI(15), 0, 5, 0x3F003F) | blend_pair((ec >> 8) & 0x3Fu, (nb >> 8) & 0x3Fu, UI(17), UI(15), 0, 5, 0x3F) << 8;
            ec = sel((I)((nb >> 24) != 0), mix, ec);
          }
          v = sel(e, ec | (v & 0xFF000000u), v);
        }
      }
      stu(out + x, v);
    }
  } else memcpy(out, c, (size_t)W * 4);
  if (fog) {
    const int sh = (int)(sc->disp >> 8) & 15;
    const U fc = splatu(sc->fog_c), fa = splatu(sc->fog_a), foff = splatu(sc->fog_off);
    for (int x = 0; x < W; x += VL) {
      I on = (I)((ldu(a + x) & 0x8000u) != 0);
      if (!any(on)) continue;
      U vz = ldu(z + x), v = ldu(out + x), r = ((vz - foff) >> 2) << sh, id = r >> 17, fr = r & 0x1FFFFu;
      I beyond = (I)(id >= 32), before = (I)vz < (I)foff;
      id = sel(beyond, UI(32), id); fr = sel(beyond | before, UI(0), fr); id = sel(before, UI(0), id);
      U d = (gather((const uint32_t *)sc->fog_tab, (I)id) * (0x20000u - fr) + gather((const uint32_t *)sc->fog_tab, (I)(id + 1)) * fr) >> 17;
      d = sel((I)(d >= 127), UI(128), d);
      U nd = 128u - d, oa = (fa * d + ((v >> 24) & 31u) * nd) >> 7, o = v & 0xFFFFFFu;
      if (!(sc->disp & 64)) o = blend_pair(fc & 0x3F003Fu, v & 0x3F003Fu, d, nd, 0, 7, 0x3F003F) | blend_pair((fc >> 8) & 0x3Fu, (v >> 8) & 0x3Fu, d, nd, 0, 7, 0x3F) << 8;
      stu(out + x, sel(on, o | oa << 24, v));
    }
  }
}

AI U bright(U c, bool up, uint32_t f, uint32_t bias) {
  U rb = c & 0x3F003Fu, g = (c >> 8) & 0x3Fu;
  if (up) return (rb + ((((0x3F003Fu - rb) * f + (bias | bias << 16)) >> 4) & 0x3F003Fu)) | (g + (((63u - g) * f + bias) >> 4)) << 8;
  return (rb - (((rb * f + (bias | bias << 16)) >> 4) & 0x3F003Fu)) | (g - ((g * f + bias) >> 4)) << 8;
}

AI U sat6(U v) { U over = (v >> 6) & 0x00010001u; return (v | over * 63u) & 0x3F003Fu; } /* pares até 126 */

typedef struct { uint32_t under[256 * HR_MAX_R], x[256 * HR_MAX_R], op[256 * HR_MAX_R], ea[256 * HR_MAX_R], eb[256 * HR_MAX_R]; } Wide; /* a linha do 2D com cada pixel repetido para os seus pontos */

static void widen(const HrLine *l, int R, Wide *w) {
  const bool mix = l->ops & ~(1u << HL_COPY);
  for (int x = 0, i = 0; x < 256; x++)
    for (int k = 0; k < R; k++, i++) {
      w->under[i] = l->under[x];
      if (mix) { w->x[i] = l->x[x]; w->op[i] = l->op[x]; w->ea[i] = l->ea[x]; w->eb[i] = l->eb[x]; }
    }
}

/* os pontos do 3D já com o contorno e a névoa (em `row`) entram na linha do 2D; sai a cor de cada ponto, 8 bits por canal */
static void compose_row(const HrLine *l, const Wide *w, const uint32_t *row, int W, uint32_t *out) {
  const unsigned ops = l->ops;
  for (int x = 0; x < W; x += VL) {
    U p = ldu(row + x), al = (p >> 24) & 31u, c = p & 0x3F3F3Fu, v = c;
    if (ops & ~(1u << HL_COPY)) {
      U op = ldu(w->op + x), X = ldu(w->x + x);
      v = sel((I)(op == HL_CONST), X, v);
      if (ops & (1u << HL_ALPHA)) {
        U ea = al + 1, eb = 31u - al;
        U b = blend_pair(c & 0x3F003Fu, X & 0x3F003Fu, ea, eb, 0x100010, 5, 0x7F007F) | blend_pair((c >> 8) & 0x3Fu, (X >> 8) & 0x3Fu, ea, eb, 16, 5, 0x7F) << 8;
        v = sel((I)(op == HL_ALPHA), b, v);
      }
      if (ops & (1u << HL_UP)) v = sel((I)(op == HL_UP), bright(c, true, l->evy, 8), v);
      if (ops & (1u << HL_DOWN)) v = sel((I)(op == HL_DOWN), bright(c, false, l->evy, 7), v);
      if (ops & (1u << HL_BLEND)) {
        U ea = ldu(w->ea + x), eb = ldu(w->eb + x);
        U b = sat6(blend_pair(X & 0x3F003Fu, c & 0x3F003Fu, ea, eb, 0x80008, 4, 0x7F007F)) | sat6(blend_pair((X >> 8) & 0x3Fu, (c >> 8) & 0x3Fu, ea, eb, 8, 4, 0x7F)) << 8;
        v = sel((I)(op == HL_BLEND), b, v);
      }
    }
    v = sel((I)(al != 0), v, ldu(w->under + x));
    if (l->mbright == 1) v = bright(v, true, l->mfactor, 0);
    else if (l->mbright == 2) v = bright(v, false, l->mfactor, 15);
    stu(out + x, (v << 2 & 0xFCFCFCu) | (v >> 4 & 0x030303u));
  }
}

static void final_lines(const HrFinal *f, int y0, int y1) {
  const int R = f->pl->R, W = f->pl->W, O = f->O, K = R / O, OW = 256 * O;
  uint32_t shaded[256 * HR_MAX_R + 8], moved[256 * HR_MAX_R + 8], pts[256 * HR_MAX_R + 8], srb[256 * HR_MAX_R + 8], sg[256 * HR_MAX_R + 8];
  Wide wide;
  for (int y = y0; y < y1; y++) {
    const HrLine *l = &f->line[y];
    uint32_t *out = f->out + (size_t)y * (size_t)O * (size_t)OW;
    if (!l->used) { /* sem 3D na linha: cada pixel do aparelho repetido */
      for (int x = 0; x < OW; x++) out[x] = f->fb[y * 256 + x / O];
      for (int j = 1; j < O; j++) memcpy(out + (size_t)j * (size_t)OW, out, (size_t)OW * 4);
      continue;
    }
    widen(l, R, &wide);
    for (int j = 0; j < O; j++, out += OW) {
      for (int k = 0; k < K; k++) {
        const uint32_t *row = shaded;
        shade_row(f, (y * O + j) * K + k, shaded);
        if (l->hofs) { /* o BG0 deslocado: a coluna x mostra a x + hofs, em 512 colunas das quais só as 256 primeiras existem */
          for (int x = 0; x < 256; x++) {
            int sx = (x + l->hofs) & 511;
            if (sx < 256) memcpy(moved + x * R, shaded + sx * R, (size_t)R * 4); else memset(moved + x * R, 0, (size_t)R * 4);
          }
          row = moved;
        }
        compose_row(l, &wide, row, W, pts);
        if (K == 1) break;
        for (int x = 0; x < W; x += VL) {
          U p = ldu(pts + x), rb = p & 0xFF00FFu, g = (p >> 8) & 0xFFu;
          if (k) { rb += ldu(srb + x); g += ldu(sg + x); }
          stu(srb + x, rb); stu(sg + x, g);
        }
      }
      if (K == 1) {
        for (int x = 0; x < OW; x += VL) { U p = ldu(pts + x); stu(out + x, 0xFF000000u | (p & 0xFFu) << 16 | (p & 0xFF00u) | p >> 16); }
      } else if (K == 2) {
        const I even = EVEN, odd = ODD;
        for (int x = 0; x < OW; x += VL) {
          U a = ldu(srb + 2 * x), b = ldu(srb + 2 * x + VL), g = ldu(sg + 2 * x), h = ldu(sg + 2 * x + VL);
          U rb = (__builtin_shuffle(a, b, even) + __builtin_shuffle(a, b, odd) + 0x20002u) >> 2 & 0xFF00FFu, gg = (__builtin_shuffle(g, h, even) + __builtin_shuffle(g, h, odd) + 2u) >> 2;
          stu(out + x, 0xFF000000u | (rb & 0xFFu) << 16 | gg << 8 | rb >> 16);
        }
      } else {
        const uint32_t n = (uint32_t)(K * K), h = n / 2;
        for (int x = 0, i = 0; x < OW; x++) {
          uint32_t r = h, g = h, b = h;
          for (int k = 0; k < K; k++, i++) { r += srb[i] & 0xFFFF; b += srb[i] >> 16; g += sg[i]; }
          out[x] = 0xFF000000u | (r / n) << 16 | (g / n) << 8 | b / n;
        }
      }
    }
  }
}

OPS_LINK const HrOps OPS = {raster, final_lines, OPS_NAME};
#undef ATTR
#undef COL6
#undef LOOK
#undef FI
#undef II
#undef UI
#undef AI
#undef VL
#undef SPLAT
#undef RAMP
#undef EVEN
#undef ODD
