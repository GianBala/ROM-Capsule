/* O rasterizador, compilado uma vez por conjunto de instruções (pica_rast.c e pica_rast_avx2.c incluem este arquivo com SUF e OPS definidos). Trabalha em grupos de 8 pixels vizinhos
 * na linha, alinhados aos blocos 8x8 da memória de vídeo, com os vetores do GCC: as duas versões fazem exatamente as mesmas contas (sem FMA), então a imagem não depende do processador.
 * As cores andam em dois vetores de 16 bits por canal: `rb` (R na metade baixa de cada pixel, B na alta) e `ga` (G e A). */
#pragma GCC diagnostic ignored "-Wpsabi"

typedef float F __attribute__((vector_size(32)));
typedef int32_t I __attribute__((vector_size(32)));
typedef uint32_t U __attribute__((vector_size(32)));
typedef uint16_t H __attribute__((vector_size(32)));
typedef int16_t S16 __attribute__((vector_size(32)));
typedef struct { H rb, ga; } C;

#define AI static inline __attribute__((always_inline))
#define FI(v) ((F){(v), (v), (v), (v), (v), (v), (v), (v)})
#define II(v) ((I){(v), (v), (v), (v), (v), (v), (v), (v)})
#define UI(v) ((U){(v), (v), (v), (v), (v), (v), (v), (v)})
#define HI(v) ((H)UI((uint32_t)(v) * 0x10001u))
#define LO ((H)UI(0xFFFFu))

AI F sel(I m, F a, F b) { return (F)((m & (I)a) | (~m & (I)b)); }
AI I seli(I m, I a, I b) { return (m & a) | (~m & b); }
AI H selh(I m, H a, H b) { return (H)((m & (I)a) | (~m & (I)b)); }
AI F fmin8(F a, F b) { return sel(a < b, a, b); }
AI F fmax8(F a, F b) { return sel(a > b, a, b); }
AI F clamp8(F v, float lo, float hi) { return fmin8(fmax8(v, FI(lo)), FI(hi)); } /* NaN vira o limite de baixo */
AI F abs8(F a) { return (F)((I)a & 0x7FFFFFFF); }
AI I toi(F a) { return __builtin_convertvector(a, I); }
AI F tof(I a) { return __builtin_convertvector(a, F); }
AI I floori(F a) { I t = toi(a); return t + (I)(tof(t) > a); }
AI I imin8(I a, I b) { return seli(a < b, a, b); }
AI I imax8(I a, I b) { return seli(a > b, a, b); }
AI H hmin(H a, H b) { S16 m = (S16)a < (S16)b; return (H)(((S16)a & m) | ((S16)b & ~m)); } /* valores até 32767 */
AI H hsub0(H a, H b) { S16 d = (S16)a - (S16)b; return (H)(d & ~(d >> 15)); }           /* a - b, no mínimo 0 */
AI H div255(H x) { x += 128; return (x + (x >> 8)) >> 8; }                               /* x / 255 arredondado, exato até 65025 */
AI F splatf(float v) { return FI(v); }

#if defined(__AVX2__)
AI int mm(I m) { return _mm256_movemask_ps((__m256)m); }
AI F sqrt8(F a) { return (F)_mm256_sqrt_ps((__m256)a); }
#elif defined(__SSE2__)
AI int mm(I m) { typedef union { I i; __m128 h[2]; } X; X x = {m}; return _mm_movemask_ps(x.h[0]) | (_mm_movemask_ps(x.h[1]) << 4); }
AI F sqrt8(F a) { typedef union { F f; __m128 h[2]; } X; X x = {a}; x.h[0] = _mm_sqrt_ps(x.h[0]); x.h[1] = _mm_sqrt_ps(x.h[1]); return x.f; }
#else
AI int mm(I m) { int r = 0; for (int i = 0; i < 8; i++) r |= (int)((uint32_t)m[i] >> 31) << i; return r; }
AI F sqrt8(F a) { for (int i = 0; i < 8; i++) a[i] = sqrtf(a[i]); return a; }
#endif

AI C c_of(U v) { C c = {(H)(v & 0x00FF00FFu), (H)((v >> 8) & 0x00FF00FFu)}; return c; }
AI C c_splat(uint32_t v) { return c_of(UI(v)); }
AI U c_pack(C c) { return (U)c.rb | ((U)c.ga << 8); }
AI C c_sel(I m, C a, C b) { C c = {selh(m, a.rb, b.rb), selh(m, a.ga, b.ga)}; return c; }

#if defined(__AVX2__)
AI U gather(const uint32_t *p, I i) { return (U)_mm256_i32gather_epi32((const int *)p, (__m256i)i, 4); }
#else
AI U gather(const uint32_t *p, I i) { return (U){p[i[0]], p[i[1]], p[i[2]], p[i[3]], p[i[4]], p[i[5]], p[i[6]], p[i[7]]}; }
#endif

/* ------------------------------------------------------------------ texturas */
/* a coordenada inteira dentro da imagem, e em *b as posições que caem na borda. Modos: 0 prende, 1 borda, 2 repete, 3 espelha; 4 a 7 são as variantes, que repetem no lado negativo */
AI I wrap8(I c, int size, int mode, I *b) {
  I lim = II(size - 1), zero = II(0);
  bool p2 = (size & (size - 1)) == 0;
  switch (mode) {
  case 0: return imax8(imin8(c, lim), zero);
  case 1: *b |= (c < 0) | (c > lim); return imax8(imin8(c, lim), zero);
  case 3:
    if (p2) c &= 2 * size - 1; else for (int i = 0; i < 8; i++) { int m = c[i] % (2 * size); c[i] = m < 0 ? m + 2 * size : m; }
    return seli(c > lim, 2 * size - 1 - c, c);
  case 5: *b |= c > lim; break;
  case 4: c = imin8(c, lim); break;
  default: break;
  }
  if (p2) return c & (size - 1);
  for (int i = 0; i < 8; i++) { int m = c[i] % size; c[i] = m < 0 ? m + size : m; }
  return c;
}

AI U texel8(const uint32_t *p, int w, I x, I y, I b, uint32_t border, bool chk) {
  U v = gather(p, y * w + x);
  return chk ? (U)seli(b, (I)UI(border), (I)v) : v;
}

/* uma amostra no nível `lv` de uma face; u e v em 0..1 */
AI C tex_level(const RTex *t, const uint32_t *pix, F u, F v, int lv, bool linear) {
  int w = t->w >> lv, h = t->h >> lv;
  if (w < 1) w = 1;
  if (h < 1) h = 1;
  const uint32_t *p = pix + t->off[lv];
  bool chk = t->ws == 1 || t->wt == 1 || t->ws == 5 || t->wt == 5;
  I bx = II(0), by = II(0);
  if (!linear) {
    I x = wrap8(floori(clamp8(u * (float)w, -4194304.0f, 4194304.0f)), w, t->ws, &bx), y = wrap8(floori(clamp8(v * (float)h, -4194304.0f, 4194304.0f)), h, t->wt, &by);
    return c_of(texel8(p, w, x, y, bx | by, t->border, chk));
  }
  /* bilinear: a posição em 1/256 de texel, arredondada, para que uma imagem em escala 1 saia exata */
  I xf = floori(clamp8(u * ((float)w * 256.0f) - 127.5f, -1073741824.0f, 1073741824.0f)), yf = floori(clamp8(v * ((float)h * 256.0f) - 127.5f, -1073741824.0f, 1073741824.0f));
  I x0 = xf >> 8, y0 = yf >> 8;
  H fx = (H)((xf & 255) * 0x10001), fy = (H)((yf & 255) * 0x10001), gx = 256 - fx, gy = 256 - fy;
  I bx1 = II(0), by1 = II(0), x1 = wrap8(x0 + 1, w, t->ws, &bx1), y1 = wrap8(y0 + 1, h, t->wt, &by1);
  x0 = wrap8(x0, w, t->ws, &bx); y0 = wrap8(y0, h, t->wt, &by);
  C a = c_of(texel8(p, w, x0, y0, bx | by, t->border, chk)), b = c_of(texel8(p, w, x1, y0, bx1 | by, t->border, chk));
  C c = c_of(texel8(p, w, x0, y1, bx | by1, t->border, chk)), d = c_of(texel8(p, w, x1, y1, bx1 | by1, t->border, chk));
#define LERP2(n) ((((a.n * gx + b.n * fx + 128) >> 8) * gy + ((c.n * gx + d.n * fx + 128) >> 8) * fy + 128) >> 8)
  C o = {LERP2(rb), LERP2(ga)};
#undef LERP2
  return o;
}

AI F log2_8(F x) { /* aproximação com erro abaixo de 0,01: serve para escolher o nível da textura */
  I b = (I)x;
  F e = tof(((b >> 23) & 255) - 128), m = (F)((b & 0x7FFFFF) | 0x3F800000);
  return e + (FI(2.0f) - m * 0.33582878f) * m - 0.65871022f;
}

/* `r2`: o quadrado do número de texels por pixel, no nível 0 */
static __attribute__((noinline)) C tex_lod(const RTex *t, const uint32_t *pix, F u, F v, F r2) {
  F lod = clamp8(log2_8(r2) * 0.5f + t->bias, -16.0f, 16.0f);
  I mag = lod <= 0.0f;
  int mk = mm(mag);
  C o = {HI(0), HI(0)};
  if (mk) o = tex_level(t, pix, u, v, t->lmin, t->mag);
  if (mk == 255) return o;
  F lc = clamp8(lod, (float)t->lmin, (float)t->lmax);
  I lv = t->mip ? toi(lc) : toi(lc + 0.5f), fr = t->mip ? toi((lc - tof(lv)) * 256.0f) : II(0);
  H f = (H)(fr * 0x10001), g = 256 - f;
  for (int l = t->lmin; l <= t->lmax; l++) {
    I m = (lv == l) & ~mag;
    if (!mm(m)) continue;
    C a = tex_level(t, pix, u, v, l, t->min);
    if (t->mip && l < t->lmax && mm(m & (fr > 0))) {
      C b = tex_level(t, pix, u, v, l + 1, t->min);
      a.rb = (a.rb * g + b.rb * f + 128) >> 8; a.ga = (a.ga * g + b.ga * f + 128) >> 8;
    }
    o = c_sel(m, a, o);
  }
  return o;
}

/* A leitura de um mapa de sombras: o texel guarda a intensidade no byte de R e a profundidade nos outros três, e quem está mais perto que ela recebe a intensidade; os outros recebem 0. Os quatro
 * texels em volta são comparados e os resultados é que se misturam (o filtro nas profundidades não faria sentido). Fora da imagem não há sombra; nas faces do cubo a borda se repete. */
static __attribute__((noinline)) C shadow_tex(const RState *s, const RTex *t, const uint32_t *pix, F u, F v, F z) {
  const int w = t->w, h = t->h;
  I ref = imax8(toi(clamp8(z, 0.0f, 1.0f) * 16777215.0f) - s->sh_bias, II(0));
  I xf = floori(clamp8(u * ((float)w * 256.0f) - 127.5f, -1073741824.0f, 1073741824.0f)), yf = floori(clamp8(v * ((float)h * 256.0f) - 127.5f, -1073741824.0f, 1073741824.0f));
  I fx = xf & 255, fy = yf & 255, r[4];
  for (int k = 0; k < 4; k++) {
    I x = (xf >> 8) + (k & 1), y = (yf >> 8) + (k >> 1), cx = imax8(imin8(x, II(w - 1)), II(0)), cy = imax8(imin8(y, II(h - 1)), II(0));
    U p = gather(pix + t->off[0], cy * w + cx);
    I d = (I)(((p >> 24) << 16) | (((p >> 16) & 255) << 8) | ((p >> 8) & 255));
    r[k] = (I)(p & 255) & (d > ref);
    if (t->type == 2) r[k] = seli((x != cx) | (y != cy), II(255), r[k]);
  }
  U o = (U)(((r[0] * (256 - fx) + r[1] * fx) * (256 - fy) + (r[2] * (256 - fx) + r[3] * fx) * fy + 32768) >> 16);
  C c = {(H)(o * 0x10001u), (H)(o * 0x10001u)};
  return c;
}

static __attribute__((noinline)) C tex_cube(const RState *s, const RTex *t, F u, F v, F w) {
  F au = abs8(u), av = abs8(v), aw = abs8(w);
  I mx = (au > av) & (au > aw), my = ~mx & (av > aw), mz = ~mx & ~my;
  I neg = seli(mx, u <= 0.0f, seli(my, v <= 0.0f, w <= 0.0f));
  F z = sel(mx, u, sel(my, v, w)), x = sel(mx, -w, sel(my, sel(neg, -u, u), u)), y = sel(my, w, sel(neg, v, -v));
  F iz = 0.5f / sel(z == 0.0f, FI(1.0f), z), tu = x * iz + 0.5f, tv = y * iz + 0.5f;
  I face = seli(mz, II(4), seli(my, II(2), II(0))) - neg;
  C o = {HI(0), HI(0)};
  for (int f = 0; f < 6; f++) {
    I m = face == f;
    if (!mm(m) || !t->pix[f]) continue;
    o = c_sel(m, t->type == 4 ? shadow_tex(s, t, t->pix[f], tu, tv, abs8(z)) : tex_level(t, t->pix[f], tu, tv, 0, t->mag), o);
  }
  return o;
}

/* ------------------------------------------------------------------ textura procedural (rara: um pixel de cada vez) */
static float pt_lut(const float (*t)[2], float c) {
  c *= 128.0f;
  int i = c > 0 ? (int)fminf(c, 127.0f) : 0;
  return t[i][0] + (c - (float)i) * t[i][1];
}
static int pt_rand1(uint32_t v) { static const uint8_t T[16] = {0, 4, 10, 8, 4, 9, 7, 12, 5, 15, 13, 14, 11, 15, 2, 11}; return (int)((((v % 9 + 2) * 3) & 15) ^ T[(v / 9) & 15]); }
static float pt_rand2(uint32_t x, uint32_t y) {
  static const uint8_t T[16] = {10, 2, 15, 8, 0, 7, 4, 5, 5, 13, 2, 6, 13, 9, 3, 14};
  int a = pt_rand1(x), b = pt_rand1(y);
  if ((a & 3) == 1) b += 4;
  if (a & 1) b ^= 6;
  b = ((b + 10 + a) & 15) ^ T[a];
  return (float)b * 2.0f / 15.0f - 1.0f;
}
static float pt_shift(float v, int mode, int clamp) {
  float o = clamp == 3 ? 1.0f : 0.5f;
  int i = (int)fminf(v, 1e6f);
  return mode == 1 ? o * (float)((i / 2) & 1) : mode == 2 ? o * (float)(((i + 1) / 2) & 1) : 0.0f;
}
static float pt_clamp(float c, int mode) {
  c = fminf(c, 1e6f);
  switch (mode) {
  case 0: return c > 1.0f ? 0.0f : c;
  case 2: return c - floorf(c);
  case 3: { int i = (int)c; float f = c - (float)i; return (i & 1) ? 1.0f - f : f; }
  case 4: return c <= 0.5f ? 0.0f : 1.0f;
  default: return fminf(c, 1.0f);
  }
}
static float pt_comb(float u, float v, int op) {
  switch (op) {
  case 0: return u; case 1: return u * u; case 2: return v; case 3: return v * v; case 4: return (u + v) * 0.5f; case 5: return (u * u + v * v) * 0.5f;
  case 6: return fminf(sqrtf(u * u + v * v), 1.0f); case 7: return fminf(u, v); case 8: return fmaxf(u, v);
  case 9: return fminf(((u + v) * 0.5f + sqrtf(u * u + v * v)) * 0.5f, 1.0f);
  default: return 0;
  }
}
static uint32_t proctex1(const ProcS *p, float u, float v) {
  if (u != u) u = 0;
  if (v != v) v = 0;
  u = fminf(fabsf(u), 1e6f); v = fminf(fabsf(v), 1e6f);
  uint32_t r = p->cfg;
  int cu = r & 7, cv = (r >> 3) & 7;
  float su = pt_shift(v, (r >> 16) & 3, cu), sv = pt_shift(u, (r >> 18) & 3, cv);
  if ((r >> 15) & 1) {
    float x = fminf(9.0f * p->freq[0] * fabsf(u + p->phase[0]), 1e8f), y = fminf(9.0f * p->freq[1] * fabsf(v + p->phase[1]), 1e8f);
    x = x > 0 ? x : 0; y = y > 0 ? y : 0;
    uint32_t xi = (uint32_t)x, yi = (uint32_t)y;
    float fx = x - (float)xi, fy = y - (float)yi, nx = pt_lut(p->noise, fx), ny = pt_lut(p->noise, fy);
    float g0 = pt_rand2(xi, yi) * (fx + fy), g1 = pt_rand2(xi + 1, yi) * (fx + fy - 1), g2 = pt_rand2(xi, yi + 1) * (fx + fy - 1), g3 = pt_rand2(xi + 1, yi + 1) * (fx + fy - 2);
    float a = g0 + (g1 - g0) * nx, b = g2 + (g3 - g2) * nx, nz = a + (b - a) * ny;
    u = fabsf(u + nz * p->amp[0]); v = fabsf(v + nz * p->amp[1]);
  }
  u = pt_clamp(u + su, cu); v = pt_clamp(v + sv, cv);
  float pos = (float)p->offset + pt_lut(p->cmap, pt_comb(u, v, (r >> 6) & 15)) * (float)(p->width - 1);
  pos = pos > 0 ? fminf(pos, 255.0f) : 0;
  int i = (p->filter & 1) || p->filter == 5 ? (int)pos : (int)(pos + 0.5f);
  uint32_t c = p->color[i], o = 0;
  if ((p->filter & 1) || p->filter == 5) {
    float f = pos - (float)i;
    for (int k = 0; k < 4; k++) { float q = (float)((c >> (8 * k)) & 255) + f * 2.0f * (float)(int8_t)(p->diff[i] >> (8 * k)); o |= (uint32_t)(q > 0 ? fminf(q, 255.0f) : 0) << (8 * k); }
  } else o = c;
  if ((r >> 14) & 1) { float a = pt_lut(p->amap, pt_comb(u, v, (r >> 10) & 15)) * 255.0f; o = (o & 0xFFFFFFu) | ((uint32_t)(a > 0 ? fminf(a, 255.0f) : 0) << 24); }
  return o;
}

/* ------------------------------------------------------------------ iluminação por fragmento */
/* As contas vêm da documentação pública dos registradores (3dbrew) e do comportamento medido no Azahar; o código é próprio. */
typedef struct { F v[3]; } V3;
AI F dot8(const V3 *a, const V3 *b) { return a->v[0] * b->v[0] + a->v[1] * b->v[1] + a->v[2] * b->v[2]; }
AI V3 norm8(V3 a) { F l = sqrt8(dot8(&a, &a)), k = 1.0f / sel(l > 0.0f, l, FI(1.0f)); V3 o = {{a.v[0] * k, a.v[1] * k, a.v[2] * k}}; return o; }

/* gira (x, y, z) pelo quatérnion: v + 2 q x (q x v + w v) */
AI V3 rot8(const F *q, V3 v) {
  F a = q[1] * v.v[2] - q[2] * v.v[1] + q[3] * v.v[0], b = q[2] * v.v[0] - q[0] * v.v[2] + q[3] * v.v[1], c = q[0] * v.v[1] - q[1] * v.v[0] + q[3] * v.v[2];
  V3 o = {{v.v[0] + 2.0f * (q[1] * c - q[2] * b), v.v[1] + 2.0f * (q[2] * a - q[0] * c), v.v[2] + 2.0f * (q[0] * b - q[1] * a)}};
  return o;
}

AI F lut8(const float (*t)[2], I i, F d) {
  F v, k;
  for (int j = 0; j < 8; j++) { v[j] = t[i[j]][0]; k[j] = t[i[j]][1]; }
  return v + k * d;
}

/* Entrada da tabela: o produto escalar escolhido vira o índice. abs: só a parte positiva (ou o módulo, nas luzes de dois lados) em 256 passos; sem abs: de -1 a 1 em passos de 1/128, com as
 * entradas negativas nas posições 128 a 255 da tabela. */
AI F lut_in(const LutUse *l, const float (*t)[2], F r, bool two) {
  if (l->abs) {
    r = (two ? abs8(r) : fmax8(r, FI(0))) * 256.0f;
    I i = toi(clamp8(r, 0, 255.0f));
    return lut8(t, i, clamp8(r - tof(i), -1.0f, 1.0f)) * l->scale;
  }
  r = clamp8(r * 128.0f, -128.0f, 128.0f);
  I i = imin8(floori(r), II(127));
  return lut8(t, i & 255, r - tof(i)) * l->scale;
}

typedef struct { V3 N, T, V, L, H; F nv, ln; } LVec;

AI F light_in(const LightS *l, const LightC *c, const LVec *x, int s) {
  switch (s) {
  case 0: return dot8(&x->N, &x->H);
  case 1: return dot8(&x->V, &x->H);
  case 2: return x->nv;
  case 3: return x->ln;
  case 4: return x->L.v[0] * c->spot[0] + x->L.v[1] * c->spot[1] + x->L.v[2] * c->spot[2];
  case 5: { /* só na configuração 7: a metade do vetor projetada no plano da superfície, contra a tangente */
    if (l->config != 8) return FI(0);
    F d = dot8(&x->N, &x->H);
    V3 p = {{x->H.v[0] - x->N.v[0] * d, x->H.v[1] - x->N.v[1] * d, x->H.v[2] - x->N.v[2] * d}};
    return dot8(&p, &x->T);
  }
  default: return FI(0);
  }
}

static __attribute__((noinline)) void light8(const LightS *l, F *q, V3 view, const C *bump, const C *shad, U *diff, U *spec) {
  F ql = sqrt8(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]), qk = 1.0f / sel(ql > 0.0f, ql, FI(1.0f));
  I q0 = ~(ql > 0.0f);
  for (int i = 0; i < 4; i++) q[i] *= qk;
  q[3] = sel(q0, FI(1.0f), q[3]);
  LVec x;
  V3 nn = {{FI(0), FI(0), FI(1.0f)}}, tt = {{FI(1.0f), FI(0), FI(0)}};
  if (l->bump) { /* mapa de normais (1) ou de tangentes (2) */
    V3 p;
    p.v[0] = tof((I)bump->rb & 0xFFFF) / 127.5f - 1.0f; p.v[1] = tof((I)bump->ga & 0xFFFF) / 127.5f - 1.0f; p.v[2] = tof((I)((U)bump->rb >> 16)) / 127.5f - 1.0f;
    if (l->bump == 1) {
      if (l->renorm) p.v[2] = sqrt8(fmax8(1.0f - p.v[0] * p.v[0] - p.v[1] * p.v[1], FI(0)));
      nn = p;
    } else tt = p;
  }
  x.N = rot8(q, nn);
  if (l->config == 8) x.T = rot8(q, tt); else x.T = tt;
  x.V = norm8(view);
  x.nv = dot8(&x.N, &x.V);
  F sh[4] = {FI(1.0f), FI(1.0f), FI(1.0f), FI(1.0f)};
  if (l->shadow) {
    sh[0] = tof((I)shad->rb & 0xFFFF); sh[1] = tof((I)shad->ga & 0xFFFF); sh[2] = tof((I)((U)shad->rb >> 16)); sh[3] = tof((I)((U)shad->ga >> 16));
    for (int k = 0; k < 4; k++) { sh[k] *= 1.0f / 255.0f; if (l->sh_inv) sh[k] = 1.0f - sh[k]; }
  }
  F ds[4], ss[4];
  for (int k = 0; k < 3; k++) { ds[k] = splatf(l->ga[k]); ss[k] = FI(0); }
  ds[3] = ss[3] = FI(1.0f);
  for (int i = 0; i < l->n; i++) {
    const LightC *c = &l->c[i];
    V3 L;
    for (int k = 0; k < 3; k++) L.v[k] = c->dir ? splatf(c->lv[k]) : view.v[k] + c->lv[k];
    F len = sqrt8(dot8(&L, &L)), lk = 1.0f / sel(len > 0.0f, len, FI(1.0f));
    V3 h;
    for (int k = 0; k < 3; k++) { x.L.v[k] = L.v[k] * lk; h.v[k] = x.V.v[k] + x.L.v[k]; }
    x.H = norm8(h);
    x.ln = dot8(&x.L, &x.N);
    F att = FI(1.0f);
    if (!c->dist_off) {
      F s = clamp8(len * c->da[1] + c->da[0], 0, 1.0f) * 256.0f;
      I ix = imin8(toi(s), II(255));
      att = lut8(l->lut[16 + c->num], ix, s - tof(ix));
    }
#define SMP(u, tb) lut_in(&l->u, l->lut[tb], light_in(l, c, &x, l->u.in), c->two)
    if (c->spot_on) att *= SMP(sp, 8 + c->num);
    F d0 = l->d0.on ? SMP(d0, 0) : FI(1.0f), d1 = l->d1.on ? SMP(d1, 1) : FI(1.0f);
    F rr = l->rr.on ? SMP(rr, 6) : FI(1.0f), rg = l->rg.on ? SMP(rg, 5) : rr, rb = l->rb.on ? SMP(rb, 4) : rr;
    if (i == l->n - 1 && l->fr.on && (l->fr_d || l->fr_s)) { /* o Fresnel vai para o alfa, só com a última luz */
      F fr = SMP(fr, 3);
      if (l->fr_d) ds[3] = fr;
      if (l->fr_s) ss[3] = fr;
    }
#undef SMP
    F nl = c->two ? abs8(x.ln) : fmax8(x.ln, FI(0)), g0 = d0, g1 = d1;
    if (c->geo0 || c->geo1) {
      F g2 = dot8(&h, &h), gf = sel(g2 == 0.0f, FI(0), fmin8(nl / sel(g2 == 0.0f, FI(1.0f), g2), FI(1.0f)));
      if (c->geo0) g0 *= gf;
      if (c->geo1) g1 *= gf;
    }
    F sa = l->hi_clamp ? sel(nl == 0.0f, FI(0), att) : att;
    const F refl[3] = {rr, rg, rb};
    for (int k = 0; k < 3; k++) {
      F dk = nl * c->cd[k], sk = (g0 * c->c0[k] + g1 * refl[k] * c->c1[k]) * sa;
      if (c->shadow && l->sh_pri) dk *= sh[k];
      if (c->shadow && l->sh_sec) sk *= sh[k];
      ds[k] += (dk + c->ca[k]) * att;
      ss[k] += sk;
    }
  }
  if (l->shadow && l->sh_alpha) { if (l->fr_d) ds[3] *= sh[3]; if (l->fr_s) ss[3] *= sh[3]; }
  U o[2] = {UI(0), UI(0)};
  for (int k = 0; k < 4; k++) {
    o[0] |= (U)toi(clamp8(ds[k], 0, 1.0f) * 255.0f + 0.5f) << (8 * k);
    o[1] |= (U)toi(clamp8(ss[k], 0, 1.0f) * 255.0f + 0.5f) << (8 * k);
  }
  *diff = o[0]; *spec = o[1];
}

static void light1(const LightS *l, const float *q, const float *v, uint8_t *out) {
  F qq[4] = {splatf(q[0]), splatf(q[1]), splatf(q[2]), splatf(q[3])};
  V3 vv = {{splatf(v[0]), splatf(v[1]), splatf(v[2])}};
  C z = c_splat(0xFFFFFFFFu);
  U d, s;
  light8(l, qq, vv, &z, &z, &d, &s);
  for (int k = 0; k < 4; k++) { out[k] = (uint8_t)(d[0] >> (8 * k)); out[4 + k] = (uint8_t)(s[0] >> (8 * k)); }
}

/* ------------------------------------------------------------------ combinadores */
AI H both_lo(H a) { U v = (U)a & 0xFFFFu; return (H)(v | (v << 16)); }
AI H both_hi(H a) { U v = (U)a >> 16; return (H)(v | (v << 16)); }

AI C op_col(const C *c, int op) { /* operando de cor: r, g e b (o alfa do resultado não serve) */
  C o;
  switch (op & 14) {
  case 0: o = *c; break;
  case 2: o.rb = o.ga = both_hi(c->ga); break;
  case 4: o.rb = o.ga = both_lo(c->rb); break;
  case 8: o.rb = o.ga = both_lo(c->ga); break;
  case 12: o.rb = o.ga = both_hi(c->rb); break;
  default: o = *c; break;
  }
  if (op & 1) { o.rb = 255 - o.rb; o.ga = 255 - o.ga; }
  return o;
}
AI H op_alp(const C *c, int op) { /* operando de alfa: o valor na metade alta */
  H v;
  switch (op & 6) { case 0: v = c->ga; break; case 2: v = (H)((U)c->rb << 16); break; case 4: v = (H)((U)c->ga << 16); break; default: v = c->rb; break; }
  return (op & 1) ? 255 - v : v;
}

AI H comb(int op, H a, H b, H c) {
  switch (op) {
  case 1: return div255(a * b);
  case 2: return hmin(a + b, HI(255));
  case 3: return hmin(hsub0(a + b, HI(128)), HI(255));
  case 4: return div255(a * c + b * (255 - c));
  case 5: return hsub0(a, b);
  case 8: return hmin(div255(a * b) + c, HI(255));
  case 9: return div255(hmin(a + b, HI(255)) * c);
  default: return a;
  }
}

/* sv: 0 cor do vértice, 1 difusa, 2 especular, 3 a 5 as texturas, 6 a procedural */
AI C tev8(const RState *s, const C *sv) {
  C prev = {HI(0), HI(0)}, buf = prev, next = c_splat(s->tev_buf), kc;
  for (int st = 0; st < 6; st++) {
    const TevCfg *t = &s->tev[st];
    if (s->tev_skip[st]) { buf = next; continue; }
    kc = c_splat((uint32_t)t->cst[0] | ((uint32_t)t->cst[1] << 8) | ((uint32_t)t->cst[2] << 16) | ((uint32_t)t->cst[3] << 24));
    C in[3];
    H al[3];
#define SRC(k) ((k) <= 6 ? &sv[k] : (k) == 13 ? &buf : (k) == 14 ? &kc : &prev)
    for (int i = 0; i < t->nin; i++) {
      in[i] = op_col(SRC(t->rs[i]), t->ro[i]);
      al[i] = op_alp(SRC(t->as[i]), t->ao[i]);
    }
#undef SRC
    for (int i = t->nin; i < 3; i++) { in[i] = in[0]; al[i] = al[0]; }
    C o;
    if (t->rop == 6 || t->rop == 7) { /* produto escalar das três cores, cada uma em -255..255 */
      I d = II(0);
      for (int k = 0; k < 3; k++) {
        I a = k == 0 ? (I)in[0].rb & 0xFFFF : k == 1 ? (I)in[0].ga & 0xFFFF : (I)((U)in[0].rb >> 16), b = k == 0 ? (I)in[1].rb & 0xFFFF : k == 1 ? (I)in[1].ga & 0xFFFF : (I)((U)in[1].rb >> 16);
        I p = (a * 2 - 255) * (b * 2 - 255) + 128;
        d += (p + ((p >> 31) & 255)) >> 8;
      }
      d = imax8(imin8(d, II(255)), II(0));
      o.rb = o.ga = (H)(d * 0x10001);
      if (t->rop == 6) o.ga = selh((I)LO, o.ga, comb(t->aop, al[0], al[1], al[2]));
    } else {
      o.rb = comb(t->rop, in[0].rb, in[1].rb, in[2].rb);
      if (t->rop == t->aop) o.ga = comb(t->rop, selh((I)LO, in[0].ga, al[0]), selh((I)LO, in[1].ga, al[1]), selh((I)LO, in[2].ga, al[2]));
      else o.ga = selh((I)LO, comb(t->rop, in[0].ga, in[1].ga, in[2].ga), comb(t->aop, al[0], al[1], al[2]));
    }
    if (t->rscale | t->ascale) {
      o.rb = hmin(o.rb << t->rscale, HI(255));
      o.ga = hmin(selh((I)LO, o.ga << t->rscale, o.ga << t->ascale), HI(255));
    }
    prev = o;
    buf = next; /* o que um estágio grava no buffer só aparece dois estágios depois */
    if (t->updc) { next.rb = o.rb; next.ga = selh((I)LO, o.ga, next.ga); }
    if (t->upda) next.ga = selh((I)LO, next.ga, o.ga);
  }
  return prev;
}

/* ------------------------------------------------------------------ alvo */
static const uint8_t MX[8] = {0, 1, 4, 5, 16, 17, 20, 21}; /* a posição de cada coluna num bloco 8x8 (ordem de Morton); a da linha é o dobro */

AI I cmp8(int f, I a, I b) {
  switch (f) { case 0: return II(0); case 1: return II(-1); case 2: return a == b; case 3: return a != b; case 4: return a < b; case 5: return a <= b; case 6: return a > b; default: return a >= b; }
}

AI U load32(const uint8_t *p) { /* 8 palavras de uma linha do bloco; os pixels de cada par são vizinhos na memória */
  U v;
  memcpy((char *)&v, p, 8); memcpy((char *)&v + 8, p + 16, 8); memcpy((char *)&v + 16, p + 64, 8); memcpy((char *)&v + 24, p + 80, 8);
  return v;
}
AI void store32(uint8_t *p, U v, int m) {
  if (m == 255) { memcpy(p, (char *)&v, 8); memcpy(p + 16, (char *)&v + 8, 8); memcpy(p + 64, (char *)&v + 16, 8); memcpy(p + 80, (char *)&v + 24, 8); return; }
  uint32_t t[8];
  memcpy(t, &v, 32);
  for (; m; m &= m - 1) { int i = __builtin_ctz((unsigned)m); memcpy(p + MX[i] * 4, &t[i], 4); }
}
AI U swap32(U v) { return (v << 24) | ((v & 0xFF00u) << 8) | ((v >> 8) & 0xFF00u) | (v >> 24); }

static __attribute__((noinline)) U read_other(const uint8_t *p, int cfmt) { /* os formatos de cor que não são de 32 bits */
  U v;
  if (cfmt == 1) { for (int i = 0; i < 8; i++) { const uint8_t *q = p + MX[i] * 3; v[i] = q[2] | (q[1] << 8) | (q[0] << 16) | 0xFF000000u; } return v; }
  for (int i = 0; i < 8; i++) { const uint8_t *q = p + MX[i] * 2; v[i] = q[0] | ((uint32_t)q[1] << 8); }
  U r, g, b, a = UI(255);
  if (cfmt == 2) { r = (v >> 11) & 31; g = (v >> 6) & 31; b = (v >> 1) & 31; a = (v & 1) * 255; r = r << 3 | r >> 2; g = g << 3 | g >> 2; b = b << 3 | b >> 2; }
  else if (cfmt == 3) { r = (v >> 11) & 31; g = (v >> 5) & 63; b = v & 31; r = r << 3 | r >> 2; g = g << 2 | g >> 4; b = b << 3 | b >> 2; }
  else { r = ((v >> 12) & 15) * 17; g = ((v >> 8) & 15) * 17; b = ((v >> 4) & 15) * 17; a = (v & 15) * 17; }
  return r | (g << 8) | (b << 16) | (a << 24);
}
static __attribute__((noinline)) void write_other(uint8_t *p, int cfmt, U c, int m) {
  U r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255, a = c >> 24, v;
  if (cfmt == 1) { for (; m; m &= m - 1) { int i = __builtin_ctz((unsigned)m); uint8_t *q = p + MX[i] * 3; q[2] = (uint8_t)r[i]; q[1] = (uint8_t)g[i]; q[0] = (uint8_t)b[i]; } return; }
  if (cfmt == 2) v = ((r >> 3) << 11) | ((g >> 3) << 6) | ((b >> 3) << 1) | (a >> 7);
  else if (cfmt == 3) v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
  else v = ((r >> 4) << 12) | ((g >> 4) << 8) | ((b >> 4) << 4) | (a >> 4);
  for (; m; m &= m - 1) { int i = __builtin_ctz((unsigned)m); uint8_t *q = p + MX[i] * 2; q[0] = (uint8_t)v[i]; q[1] = (uint8_t)(v[i] >> 8); }
}

AI C bfactor(int f, const C *s, const C *d, const C *k) {
  C o;
  switch (f) {
  case 0: o.rb = o.ga = HI(0); return o;
  case 2: case 3: o = *s; break;
  case 4: case 5: o = *d; break;
  case 6: case 7: o.rb = o.ga = both_hi(s->ga); break;
  case 8: case 9: o.rb = o.ga = both_hi(d->ga); break;
  case 10: case 11: o = *k; break;
  case 12: case 13: o.rb = o.ga = both_hi(k->ga); break;
  case 14: o.rb = o.ga = hmin(both_hi(s->ga), 255 - both_hi(d->ga)); o.ga = selh((I)LO, o.ga, HI(255)); return o; /* no alfa vale 1 */
  default: o.rb = o.ga = HI(255); return o;
  }
  if (f & 1) { o.rb = 255 - o.rb; o.ga = 255 - o.ga; }
  return o;
}

AI U blend_half(int eq, U s, U sf, U d, U df) { /* um canal por pixel, em 32 bits: a soma dos dois produtos antes da divisão */
  U a = (U)((H)s * (H)sf), b = (U)((H)d * (H)df);
  I r;
  switch (eq) {
  case 1: r = (I)a - (I)b; break;
  case 2: r = (I)b - (I)a; break;
  case 3: return (U)imin8((I)s, (I)d);
  case 4: return (U)imax8((I)s, (I)d);
  default: r = (I)(a + b); break;
  }
  r = imax8(r, II(0)) + 127;
  r = (r + 1 + ((r + (r >> 8)) >> 8)) >> 8; /* r / 255 arredondado, exato até 130050 */
  return (U)imin8(r, II(255));
}
AI H blend2(int eq_lo, int eq_hi, H s, H sf, H d, H df) {
  return (H)(blend_half(eq_lo, (U)s & 0xFFFFu, (U)sf & 0xFFFFu, (U)d & 0xFFFFu, (U)df & 0xFFFFu) | (blend_half(eq_hi, (U)s >> 16, (U)sf >> 16, (U)d >> 16, (U)df >> 16) << 16));
}

AI U logic8(int op, U s, U d) {
  switch (op) {
  case 0: return UI(0); case 1: return s & d; case 2: return s & ~d; case 3: return s; case 4: return UI(0xFFFFFFFFu); case 5: return ~s; case 6: return d; case 7: return ~d;
  case 8: return ~(s & d); case 9: return s | d; case 10: return ~(s | d); case 11: return s ^ d; case 12: return ~(s ^ d); case 13: return ~s & d; case 14: return s | ~d; default: return ~s | d;
  }
}

AI I sten_op(int op, I v, int ref) {
  switch (op) { case 0: return v; case 1: return II(0); case 2: return II(ref); case 3: return imin8(v + 1, II(255)); case 4: return imax8(v - 1, II(0)); case 5: return ~v & 255; case 6: return (v + 1) & 255; default: return (v - 1) & 255; }
}

/* escreve num mapa de sombras: o fragmento mais perto grava a profundidade; o que tem intensidade (verde) grava a penumbra, atenuada pela distância */
static __attribute__((noinline)) void shadow_out(const RState *s, uint8_t *p, C c, F z, int m) {
  U g = (U)c.ga & 0xFFFFu;
  for (; m; m &= m - 1) {
    int i = __builtin_ctz((unsigned)m);
    uint8_t *q = p + MX[i] * 4;
    uint32_t ref = ((uint32_t)q[0] << 16) | ((uint32_t)q[1] << 8) | q[2], d = (uint32_t)(z[i] * 16777215.0f);
    if (d >= ref) continue;
    if (!g[i]) { q[0] = (uint8_t)(d >> 16); q[1] = (uint8_t)(d >> 8); q[2] = (uint8_t)d; continue; }
    float v = (float)g[i] / (s->sh_const + s->sh_lin * ((float)d / (float)ref));
    uint8_t n = !(v > 0) ? 0 : v >= 255.0f ? 255 : (uint8_t)v;
    if (n < q[3]) q[3] = n;
  }
}

/* ------------------------------------------------------------------ triângulos */
typedef struct { F p1, p2, iw; float gx[3], gy[3]; } Grad; /* pesos dos vértices 1 e 2 já com a perspectiva, 1 / (1/w) e, para o nível da textura, as derivadas dos pesos em x e y */

AI F attr(const Tri *t, const F *p1, const F *p2, int i) { return t->a0[i] + *p1 * t->d1[i] + *p2 * t->d2[i]; }

/* o quadrado do número de texels por pixel, o maior entre as direções x e y */
AI F tex_rho2(const Tri *t, const Grad *g, int a, F u, F v, int w, int h) {
  F r[2];
  for (int k = 0; k < 2; k++) {
    const float *d = k ? g->gy : g->gx;
    float nu = d[1] * t->d1[a] + d[2] * t->d2[a], nv = d[1] * t->d1[a + 1] + d[2] * t->d2[a + 1];
    F du = (nu - (u - t->a0[a]) * d[0]) * g->iw * (float)w, dv = (nv - (v - t->a0[a + 1]) * d[0]) * g->iw * (float)h;
    r[k] = du * du + dv * dv;
  }
  return fmax8(r[0], r[1]);
}

AI C tex_unit(const RState *s, const Tri *t, const Grad *g, int un) {
  const RTex *x = &s->tex[un];
  int a = un == 0 ? A_T0 : un == 1 || s->coord2 == 1 ? A_T1 : A_T2;
  F u = attr(t, &g->p1, &g->p2, a), v = attr(t, &g->p1, &g->p2, a + 1), w = FI(0);
  if (x->type) {
    if (x->type == 5) return c_splat(0);
    w = attr(t, &g->p1, &g->p2, A_TW);
    if (x->type == 1 || x->type == 4) return tex_cube(s, x, u, v, w);
    if (!x->pix[0]) return c_splat(x->border);
    if (x->type == 3 || !s->sh_ortho) { F k = 1.0f / sel(w == 0.0f, FI(1.0f), w); u *= k; v *= k; }
    return x->type == 2 ? shadow_tex(s, x, x->pix[0], u, v, abs8(w)) : tex_level(x, x->pix[0], u, v, 0, x->mag);
  }
  if (!x->pix[0]) return c_splat(x->border);
  if (x->lmax == x->lmin && x->mag == x->min) return tex_level(x, x->pix[0], u, v, x->lmin, x->mag);
  return tex_lod(x, x->pix[0], u, v, tex_rho2(t, g, a, u, v, x->w, x->h));
}

/* oito pixels da linha: `cp` e `dp` apontam para o bloco na cor e na profundidade, já na linha certa. l0 a l2 são os pesos lineares na tela. Devolve quantos pixels foram escritos */
AI int shade8(const RState *s, const Tri *t, Grad *g, F l0, F l1, F l2, I m, uint8_t *cp, uint8_t *dp) {
  F z = FI(0), iw = FI(1.0f);
  g->p1 = l1; g->p2 = l2;
  if (t->persp) {
    F a = l1 * t->w[1], b = l2 * t->w[2];
    iw = 1.0f / (l0 * t->w[0] + a + b);
    g->p1 = a * iw; g->p2 = b * iw;
  }
  g->iw = iw;
  U dold = UI(0);
  I di = II(0);
  int mk;
  if (s->zfloat) {
    z = t->z[0] + l1 * (t->z[1] - t->z[0]) + l2 * (t->z[2] - t->z[0]);
    if (s->wbuf) z *= t->persp ? iw : splatf(1.0f / t->w[0]);
    z = clamp8(z, 0, 1.0f);
    if (dp) {
      di = s->fb.dfmt == 0 ? toi(z * 65535.0f + 0.5f) : imin8(toi(z * 16777215.0f + 0.5f), II(0xFFFFFF)); /* em 1,0 a soma arredonda para 0x1000000, que gravado em 24 bits seria 0: o fundo viraria o mais perto */
      if (s->dt_on || s->st_on) {
        if (s->fb.dfmt == 3) dold = load32(dp);
        else if (s->fb.dfmt == 0) for (int i = 0; i < 8; i++) { const uint8_t *q = dp + MX[i] * 2; dold[i] = q[0] | ((uint32_t)q[1] << 8); }
        else for (int i = 0; i < 8; i++) { const uint8_t *q = dp + MX[i] * 3; dold[i] = q[0] | ((uint32_t)q[1] << 8) | ((uint32_t)q[2] << 16); }
      }
    }
    if (s->dt_on && !s->st_on) { /* sem estêncil, quem falha na profundidade não deixa rastro: nem precisa de cor */
      m &= cmp8(s->dt_f, di, (I)(dold & 0xFFFFFFu));
      if (!mm(m)) return 0;
    }
  }
  C sv[7];
  if (s->need_col) {
    if (t->flat) sv[0] = c_splat((uint32_t)(t->a0[0] * 255.0f + 0.5f) | ((uint32_t)(t->a0[1] * 255.0f + 0.5f) << 8) | ((uint32_t)(t->a0[2] * 255.0f + 0.5f) << 16) | ((uint32_t)(t->a0[3] * 255.0f + 0.5f) << 24));
    else {
      I c[4];
      for (int k = 0; k < 4; k++) c[k] = toi(clamp8(attr(t, &g->p1, &g->p2, A_COL + k), 0, 1.0f) * 255.0f + 0.5f);
      sv[0].rb = (H)(c[0] | (c[2] << 16)); sv[0].ga = (H)(c[1] | (c[3] << 16));
    }
  } else sv[0].rb = sv[0].ga = HI(0);
  for (int k = 1; k < 7; k++) sv[k].rb = sv[k].ga = HI(0);
  for (int k = 0; k < 3; k++) if ((s->tex_used >> k) & 1) sv[3 + k] = tex_unit(s, t, g, k);
  if (s->tex_used & 8) {
    int a = s->proc->coord == 1 ? A_T1 : s->proc->coord == 2 ? A_T2 : A_T0;
    F u = attr(t, &g->p1, &g->p2, a), v = attr(t, &g->p1, &g->p2, a + 1);
    U c = UI(0);
    for (int b = mm(m); b; b &= b - 1) { int i = __builtin_ctz((unsigned)b); c[i] = proctex1(s->proc, u[i], v[i]); }
    sv[6] = c_of(c);
  }
  if (s->light_on) {
    F q[4];
    V3 v;
    for (int k = 0; k < 4; k++) q[k] = attr(t, &g->p1, &g->p2, A_Q + k);
    for (int k = 0; k < 3; k++) v.v[k] = attr(t, &g->p1, &g->p2, A_V + k);
    U d, e;
    light8(s->light, q, v, &sv[3 + s->light->bump_tex], &sv[3 + s->light->sh_tex], &d, &e);
    sv[1] = c_of(d); sv[2] = c_of(e);
  }
  C c = tev8(s, sv);
  if (s->shadow_out) { mk = mm(m); shadow_out(s, cp, c, z, mk); return __builtin_popcount((unsigned)mk); }
  if (s->at_on) m &= cmp8(s->at_f, (I)((U)c.ga >> 16), II(s->at_ref));
  if (s->fog) {
    F fi = (s->fog_flip ? 1.0f - z : z) * 128.0f;
    I ix = imin8(toi(fi), II(127));
    F f = clamp8(lut8(s->fog, ix, fi - tof(ix)), 0, 1.0f);
    U o = (U)c.ga >> 16 << 24;
    for (int k = 0; k < 3; k++) {
      F v = tof(k == 0 ? (I)c.rb & 0xFFFF : k == 1 ? (I)c.ga & 0xFFFF : (I)((U)c.rb >> 16));
      o |= (U)toi(f * v + (1.0f - f) * (float)((s->fog_col >> (8 * k)) & 255) + 0.5f) << (8 * k);
    }
    c = c_of(o);
  }
  if (s->st_on) {
    I so = (I)(dold >> 24), sp = m & cmp8(s->st_f, II(s->st_ref & s->st_rm), so & s->st_rm), zp = sp;
    if (s->dt_on) zp &= cmp8(s->dt_f, di, (I)(dold & 0xFFFFFFu));
    I sn = seli(zp, sten_op(s->st_op[2], so, s->st_ref), seli(sp, sten_op(s->st_op[1], so, s->st_ref), sten_op(s->st_op[0], so, s->st_ref)));
    if (s->wsten) so = (sn & s->st_wm) | (so & ~(int)s->st_wm);
    I dn = s->wdepth ? seli(zp, di, (I)(dold & 0xFFFFFFu)) : (I)(dold & 0xFFFFFFu);
    mk = mm(m);
    if ((s->wsten || s->wdepth) && mk) store32(dp, (U)dn | ((U)so << 24), mk);
    m = zp;
    mk = mm(m);
  } else {
    mk = mm(m);
    if (mk && s->wdepth) {
      if (s->fb.dfmt == 3) {
        if (!s->dt_on) dold = load32(dp);
        store32(dp, (U)di | (dold & 0xFF000000u), mk);
      } else if (s->fb.dfmt == 0) for (int b = mk; b; b &= b - 1) { int i = __builtin_ctz((unsigned)b); uint8_t *q = dp + MX[i] * 2; q[0] = (uint8_t)di[i]; q[1] = (uint8_t)(di[i] >> 8); }
      else for (int b = mk; b; b &= b - 1) { int i = __builtin_ctz((unsigned)b); uint8_t *q = dp + MX[i] * 3; q[0] = (uint8_t)di[i]; q[1] = (uint8_t)(di[i] >> 8); q[2] = (uint8_t)(di[i] >> 16); }
    }
  }
  int done = __builtin_popcount((unsigned)mk);
  if (!mk || !s->cmask) return done;
  U out;
  bool rd = s->blend || s->cmask != 0xFFFFFFFFu || s->logic != 3;
  if (s->blend_std) { /* mistura padrão: transparente não muda nada e opaco dispensa a leitura */
    I a = (I)((U)c.ga >> 16);
    mk &= ~mm(a == 0);
    if (!mk) return done;
    if ((mm(a == 255) & mk) == mk && s->cmask == 0xFFFFFFFFu) rd = false;
  }
  out = c_pack(c);
  if (rd) {
    U dv = s->fb.cfmt == 0 ? swap32(load32(cp)) : read_other(cp, s->fb.cfmt);
    if (s->blend_std) {
      C d = c_of(dv);
      H a = both_hi(c.ga), b = 255 - a;
      C o = {div255(c.rb * a + d.rb * b), div255(c.ga * a + d.ga * b)};
      out = c_pack(o);
    } else if (s->blend) {
      C d = c_of(dv), k = c_splat(s->bconst), sf = bfactor(s->bf[0], &c, &d, &k), df = bfactor(s->bf[1], &c, &d, &k);
      if (s->bf[2] != s->bf[0]) sf.ga = selh((I)LO, sf.ga, bfactor(s->bf[2], &c, &d, &k).ga);
      if (s->bf[3] != s->bf[1]) df.ga = selh((I)LO, df.ga, bfactor(s->bf[3], &c, &d, &k).ga);
      C o = {blend2(s->beq[0], s->beq[0], c.rb, sf.rb, d.rb, df.rb), blend2(s->beq[0], s->beq[1], c.ga, sf.ga, d.ga, df.ga)};
      out = c_pack(o);
    } else out = logic8(s->logic, out, dv);
    out = (out & s->cmask) | (dv & ~s->cmask);
  }
  if (s->fb.cfmt == 0) store32(cp, swap32(out), mk); else write_other(cp, s->fb.cfmt, out, mk);
  return done;
}

static uint32_t tri_strip(const RState *s, const Tri *t, int sy0, int sy1) {
  int y0 = t->y0 > sy0 ? t->y0 : sy0, y1 = t->y1 < sy1 - 1 ? t->y1 : sy1 - 1, x0 = t->x0, x1 = t->x1, xb = x0 & ~7;
  /* as funções de aresta são inteiras e exatas: lineares em (x, y), um passo por coluna e um por linha. A do vértice i é a da aresta oposta a ele. */
  int32_t ex[3], ey[3], e0[3];
  float fr[3];
  for (int i = 0; i < 3; i++) {
    int a = (i + 1) % 3, b = (i + 2) % 3;
    int32_t dx = t->x[b] - t->x[a], dy = t->y[b] - t->y[a];
    int64_t e = (int64_t)(xb * SUBPX + SUBPX / 2 - t->x[a]) * dy - (int64_t)(y0 * SUBPX + SUBPX / 2 - t->y[a]) * dx;
    /* regra de cobertura: o centro que cai exatamente sobre uma aresta fica com um só dos dois triângulos que a compartilham: o que a tem à esquerda, ou embaixo se ela é horizontal */
    int bias = dy > 0 || (dy == 0 && dx < 0) ? 0 : -1;
    /* de um pixel a outro a função anda um múltiplo de SUBPX: o que sobra da divisão por SUBPX é o mesmo em todos eles, e só conta nos pesos (`fr`). O sinal da parte inteira diz a cobertura exata, e ela
     * cabe em 32 bits nos pixels da caixa; longe do triângulo não cabe, mas a soma em módulo 2^32 chega certa até eles */
    ex[i] = dy; ey[i] = -dx;
    e0[i] = (int32_t)(uint32_t)((e + bias) >> SUBPX_BITS);
    fr[i] = (float)(((e + bias) & (SUBPX - 1)) - bias) / SUBPX;
  }
  static const I LANE = {0, 1, 2, 3, 4, 5, 6, 7};
  I s0 = LANE * ex[0], s1 = LANE * ex[1], s2 = LANE * ex[2];
  I first = LANE >= (x0 - xb), lastx = II(x1);
  Grad g;
  memset(&g, 0, sizeof g);
  bool lod = false;
  for (int k = 0; k < 3; k++) if (((s->tex_used >> k) & 1) && !s->tex[k].type && (s->tex[k].lmax != s->tex[k].lmin || s->tex[k].mag != s->tex[k].min)) lod = true;
  if (lod) for (int k = 0; k < 2; k++) {
    float *d = k ? g.gy : g.gx;
    const int32_t *e = k ? ey : ex;
    if (t->persp) { d[1] = (float)e[1] * t->inv * t->w[1]; d[2] = (float)e[2] * t->inv * t->w[2]; d[0] = (float)e[0] * t->inv * t->w[0] + d[1] + d[2]; }
    else { d[1] = (float)e[1] * t->inv; d[2] = (float)e[2] * t->inv; }
  }
  const FB *fb = &s->fb;
  int dbytes = fb->dfmt == 0 ? 2 : fb->dfmt == 2 ? 3 : 4;
  uint32_t n = 0;
  for (int y = y0; y <= y1; y++) {
    uint32_t r0 = (uint32_t)e0[0] + (uint32_t)(y - y0) * (uint32_t)ey[0], r1 = (uint32_t)e0[1] + (uint32_t)(y - y0) * (uint32_t)ey[1], r2 = (uint32_t)e0[2] + (uint32_t)(y - y0) * (uint32_t)ey[2];
    uint32_t fy = fb->flip ? fb->h - 1 - (uint32_t)y : (uint32_t)y, row = (fy >> 3) * (fb->w >> 3), my = MX[fy & 7] * 2u;
    bool seen = false, exrow = s->scis_out && y >= s->ey0 && y <= s->ey1;
    for (int x = xb; x <= x1; x += 8, r0 += (uint32_t)ex[0] * 8, r1 += (uint32_t)ex[1] * 8, r2 += (uint32_t)ex[2] * 8) {
      I a = (I)((U)s0 + r0), b = (I)((U)s1 + r1), c = (I)((U)s2 + r2), out = a | b | c;
      I m = out >= 0;
      if (x == xb) m &= first;
      if (x + 7 > x1) m &= LANE + x <= lastx;
      if (!mm(m)) { if (seen) break; continue; } /* o triângulo é convexo: saiu, a linha acabou */
      seen = true;
      if (exrow) { I px = LANE + x; m &= ~((px >= s->ex0) & (px <= s->ex1)); if (!mm(m)) continue; }
      size_t off = (size_t)(row + ((uint32_t)x >> 3)) * 64 + my;
      n += (uint32_t)shade8(s, t, &g, (tof(a) + fr[0]) * t->inv, (tof(b) + fr[1]) * t->inv, (tof(c) + fr[2]) * t->inv, m, fb->color + off * (size_t)fb->cbytes, fb->depth ? fb->depth + off * (size_t)dbytes : NULL);
    }
  }
  return n;
}

static void strip(const RQueue *q, int y0, int y1, Worker *w) {
  uint32_t n = 0;
  for (uint32_t i = 0; i < q->ntri; i++) {
    if (q->rows[i][1] < y0 || q->rows[i][0] >= y1) continue;
    const Tri *t = &q->tri[i];
    n += tri_strip(&q->st[t->st], t, y0, y1);
  }
  w->frags += n;
}

#include "pica_sh8.inc"

OPS_LINK const RastOps OPS = {strip, light1, sh8, cv8, OPS_NAME};
