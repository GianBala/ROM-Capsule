#include "pkmmodel.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265f
#define YAW 0.363f      /* a ficha do jogo mostra o modelo virado 20,8 graus */
#define YAW7 -0.384f    /* nos desenhos da geração 7, uns 22 graus para o outro lado (medido pela silhueta de 16 deles) */
#define SS 3            /* amostras por ponto em cada direção: é o que suaviza as bordas */
#define MORE 1.25f      /* quanto a mais outro quadro tem de mostrar para valer a troca */
#define THIN 0.2f       /* abaixo disto (parte do quadro ocupada) o Pokémon é visto de cima */
enum { POSES = 6, MAXB = 256, MAXM = 64, MAXT = 64, MAXMESH = 64, MAXSIDE = 512, PAL = 31 };
static const float LUZ[3] = {0, 0.765988f, 0.64274f}; /* a única luz da ficha, vista da câmera */

void pkn_img_free(PknImg *g) { free(g->px); g->px = NULL; g->w = g->h = 0; }

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* ---- os arquivos: o pacote de partes e o BCH, cujos endereços a tabela de realocação corrige. Fora dos limites tudo vale 0 */
typedef struct { uint8_t *d; uint32_t n, main, str, cmd, raw; int more; } Bch;

static uint32_t u32(const Bch *b, uint32_t o) { return b->n >= 4 && o <= b->n - 4 ? r32(b->d + o) : 0; }
static uint32_t u16(const Bch *b, uint32_t o) { return b->n >= 2 && o <= b->n - 2 ? r16(b->d + o) : 0; }
static float bits(uint32_t v) { float f; memcpy(&f, &v, 4); return isfinite(f) && fabsf(f) < 1e6f ? f : 0; }
static float clamp01(float v) { return v > 0 ? v < 1 ? v : 1 : 0; }
static float f32(const Bch *b, uint32_t o) { return bits(u32(b, o)); }
static const char *str(const Bch *b, uint32_t o) { return o && o < b->n && memchr(b->d + o, 0, b->n - o) ? (const char *)b->d + o : ""; }

static int part(const PknBuf *p, int i, const uint8_t **d, uint32_t *n) {
  if (p->n < 8 || i >= r16(p->d + 2) || 4 + 4 * ((size_t)i + 2) > p->n) return -1;
  uint32_t a = r32(p->d + 4 + 4 * i), e = r32(p->d + 8 + 4 * i);
  if (a > e || e > p->n) return -1;
  *d = p->d + a; *n = e - a;
  return 0;
}
/* os arquivos da geração 7 começam cada parte com um número próprio */
enum { MOD7 = 0x15122117, SET7 = 0x15041213, MOT7 = 0x00060000 };
static int is7(const PknBuf *p, uint32_t magic) { const uint8_t *d; uint32_t n; return !part(p, 0, &d, &n) && n > 16 && r32(d) == magic; }
static int bch_open(const PknBuf *p, int i, Bch *b) {
  const uint8_t *d; uint32_t n;
  memset(b, 0, sizeof *b);
  if (part(p, i, &d, &n) || n < 0x44 || memcmp(d, "BCH", 4) || (d[4] > 0x20 && d[4] != 0x21) || !(b->d = malloc(n))) return -1;
  memcpy(b->d, d, n);
  b->n = n; b->main = r32(d + 8); b->str = r32(d + 12); b->cmd = r32(d + 16); b->raw = r32(d + 20);
  int more = b->more = d[4] > 0x20; /* a versão do Omega Ruby e do Alpha Sapphire: mais uma área de dados, com parte das texturas (as chamas), e o registro do material menor */
  uint32_t rel = r32(d + (more ? 28 : 24)), rn = r32(d + (more ? 52 : 44)) / 4;
  if (rel > n || rn > (n - rel) / 4) return -1;
  for (uint32_t k = 0; k < rn; k++) { /* 25 bits de posição e 7 dizendo onde o endereço está e a partir de onde ele conta */
    uint32_t v = r32(d + rel + 4 * k), a = v & 0x1FFFFFF, f = v >> 25;
    uint64_t q = f == 1 ? (uint64_t)b->main + a : (uint64_t)(f > 3 ? b->cmd : b->main) + 4ull * a;
    if (q + 4 > n) return -1;
    if (f == 46) continue; /* a base dos vértices, que aqui é sempre a mesma */
    uint32_t x = r32(b->d + q) + (f == 0 ? b->main : f == 1 ? b->str : f == 2 ? b->cmd : more && f == 42 ? r32(d + 24) : b->raw);
    if (f == 39) x |= 0x80000000u; /* índices de 16 bits */
    b->d[q] = (uint8_t)x; b->d[q + 1] = (uint8_t)(x >> 8); b->d[q + 2] = (uint8_t)(x >> 16); b->d[q + 3] = (uint8_t)(x >> 24);
  }
  return 0;
}

/* uma lista de comandos da GPU: chama `f` para cada registrador escrito */
static void commands(const Bch *b, uint32_t p, uint32_t n, void (*f)(void *, uint32_t, uint32_t), void *u) {
  if (n > 4096 || p > b->n || 4ull * n > b->n - p) return;
  for (uint32_t o = p, e = p + 4 * n; o + 8 <= e;) {
    uint32_t v = r32(b->d + o), h = r32(b->d + o + 4), reg = h & 0xFFFF, k = h >> 20 & 0x7FF;
    o += 8;
    f(u, reg, v);
    for (uint32_t j = 1; j <= k && o + 4 <= e; j++, o += 4) f(u, reg + (h >> 31 ? j : 0), r32(b->d + o));
    if ((o - p) & 4) o += 4;
  }
}

/* ---- matrizes 3 x 4 */
typedef struct { float m[3][4]; } M34;
static M34 mul(const M34 *a, const M34 *b) {
  M34 r;
  for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) r.m[i][j] = a->m[i][0] * b->m[0][j] + a->m[i][1] * b->m[1][j] + a->m[i][2] * b->m[2][j] + (j == 3 ? a->m[i][3] : 0);
  return r;
}
static void apply(const M34 *a, const float *v, float w, float *o) { for (int i = 0; i < 3; i++) o[i] = a->m[i][0] * v[0] + a->m[i][1] * v[1] + a->m[i][2] * v[2] + a->m[i][3] * w; }
static void norm3(float *v) { float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (l > 1e-9f) { v[0] /= l; v[1] /= l; v[2] /= l; } }

/* ---- o esqueleto e a pose */
typedef struct { const char *name; int parent, comp, axis; float s[3], r[3], t[3]; M34 inv, world, turn; } Bone; /* turn = o mundo sem a escala do próprio osso; axis = r é um eixo com a metade do ângulo */

static M34 local_of(const Bone *b) { /* escala, rotação em X, Y e Z (nesta ordem) e posição */
  float sx = sinf(b->r[0]), cx = cosf(b->r[0]), sy = sinf(b->r[1]), cy = cosf(b->r[1]), sz = sinf(b->r[2]), cz = cosf(b->r[2]);
  M34 m = {{{cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx, b->t[0]}, {sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx, b->t[1]}, {-sy, cy * sx, cy * cx, b->t[2]}}};
  float a = sqrtf(b->r[0] * b->r[0] + b->r[1] * b->r[1] + b->r[2] * b->r[2]);
  if (b->axis) {
    float x = a > 1e-9f ? b->r[0] / a : 0, y = a > 1e-9f ? b->r[1] / a : 0, z = a > 1e-9f ? b->r[2] / a : 0, s = sinf(2 * a), c = cosf(2 * a), d = 1 - c;
    float q[3][3] = {{c + x * x * d, x * y * d - z * s, x * z * d + y * s}, {x * y * d + z * s, c + y * y * d, y * z * d - x * s}, {x * z * d - y * s, y * z * d + x * s, c + z * z * d}};
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m.m[i][j] = q[i][j];
  }
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m.m[i][j] *= b->s[j];
  return m;
}
static int skeleton(const Bch *b, uint32_t model, Bone *o) {
  uint32_t p = u32(b, model + 0x70), n = u32(b, model + 0x74);
  if (!n || n > MAXB) return 0;
  for (uint32_t i = 0; i < n; i++, p += 0x64) {
    Bone *k = &o[i];
    k->comp = u32(b, p) >> 22 & 1; k->parent = (int16_t)u16(b, p + 4); k->name = str(b, u32(b, p + 0x5C));
    if (k->parent >= (int)i) return 0; /* o pai vem sempre antes */
    for (int c = 0; c < 3; c++) { k->s[c] = f32(b, p + 8 + 4 * c); k->r[c] = f32(b, p + 0x14 + 4 * c); k->t[c] = f32(b, p + 0x20 + 4 * c); }
    for (int c = 0; c < 12; c++) k->inv.m[c / 4][c % 4] = f32(b, p + 0x2C + 4 * c);
  }
  return (int)n;
}
static void pose_world(Bone *o, int n) {
  for (int i = 0; i < n; i++) {
    M34 m = local_of(&o[i]), w = m; const Bone *p = o[i].parent >= 0 ? &o[o[i].parent] : NULL;
    if (p) {
      m = mul(&p->world, &w);
      if (o[i].comp) { M34 u = mul(&p->turn, &w); for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) m.m[r][c] = u.m[r][c]; } /* a escala do pai não passa para o filho, nem quando é 0 */
    }
    /* sem a escala do próprio osso: a mesma conta com escala 1 */
    Bone one = o[i]; one.s[0] = one.s[1] = one.s[2] = 1;
    M34 v = local_of(&one); o[i].turn = !p ? v : mul(o[i].comp ? &p->turn : &p->world, &v);
    o[i].world = m;
  }
}

static float track(const uint8_t *keys, int nk, const uint8_t *v, int slopes, int frames, float f) { /* o valor no quadro `f`: entre os quadros-chave dados há sempre o primeiro e o último */
  int k = 0; uint32_t z = slopes ? 8 : 4;
  while (k < nk && f >= (float)keys[k]) k++;
  float a = k ? (float)keys[k - 1] : 0, b = k < nk ? (float)keys[k] : (float)frames, h = b - a, u = h > 0 ? (f - a) / h : 0, p = bits(r32(v + z * (uint32_t)k)), q = bits(r32(v + z * ((uint32_t)k + 1)));
  if (!slopes) return p + (q - p) * u;
  float m = bits(r32(v + z * (uint32_t)k + 4)) * h / 30, n = bits(r32(v + z * ((uint32_t)k + 1) + 4)) * h / 30, u2 = u * u, u3 = u2 * u; /* a inclinação é por segundo, a 30 quadros */
  return (2 * u3 - 3 * u2 + 1) * p + (u3 - 2 * u2 + u) * m + (3 * u2 - 2 * u3) * q + (u3 - u2) * n;
}

static int motion(const PknBuf *anim, const uint8_t **d, uint32_t *n, uint32_t *sk, uint32_t *mo) { /* onde estão os nomes dos ossos e a animação 1; 0 se não há */
  if (part(anim, 0, d, n) || *n < 16) return 0;
  uint32_t cnt = r32(*d);
  if (cnt < 2 || cnt > 256 || 8 + 4ull * cnt > *n) return 0;
  *sk = r32(*d + 4); *mo = r32(*d + 8);
  return *mo && *sk < *n && *mo <= *n - 4;
}
int pkn_model_moves(const PknBuf *anim) { if (is7(anim, MOT7)) return 1; const uint8_t *d; uint32_t n, sk, mo; return motion(anim, &d, &n, &sk, &mo); }

/* A animação 1 do pacote (a de espera, a que a ficha mostra), na fração `at` dela. Por osso vêm a posição, a rotação e a escala, nesta ordem; de cada uma, um código de 3 bits: 1 = a de repouso, ou então
 * um código por eixo: 0 = zero, 2 = 90 graus, 3 = 180 graus, 5 = um valor só, 6 = valor por quadro-chave, 7 = valor e inclinação. As listas dos quadros-chave vêm depois dos códigos, que
 * estão em grupos completos de 8, e os valores no fim. */
static void pose_anim7(const PknBuf *anim, Bone *bone, int nb, float at);
static void pose_anim(const PknBuf *anim, Bone *bone, int nb, float at) {
  if (is7(anim, MOT7)) { pose_anim7(anim, bone, nb, at); return; }
  const uint8_t *d; uint32_t n, sk, mo;
  if (!motion(anim, &d, &n, &sk, &mo)) return;
  int nj = d[sk], codes = r16(d + mo), frames = r16(d + mo + 2);
  uint64_t names = (uint64_t)sk + 3u * (unsigned)nj - 1, keys = (uint64_t)mo + 4 + ((unsigned)codes + 7) / 8 * 3;
  if (nj < 2 || keys >= n) return;
#define CODE(i) ((unsigned)(d[mo + 4 + 3 * (i) / 8] | d[mo + 5 + 3 * (i) / 8] << 8) >> (3 * (i) % 8) & 7) /* o byte a mais existe: `keys` está dentro do arquivo */
  uint64_t v = keys, k = keys;
  for (int i = 0; i < codes; i++) if (CODE(i) >= 6) { if (v >= n) return; v += 1u + d[v]; }
  v = (v + 3) & ~3ull;
  int i = 5; /* os cinco primeiros são do osso de origem, que não se mexe */
  for (int j = 1; j < nj; j++) {
    if (names >= n) return;
    const char *nm = (const char *)d + names; const uint8_t *e = memchr(d + names, 0, (size_t)(n - names));
    if (!e) return;
    names = (uint64_t)(e - d) + 1;
    Bone *b = NULL;
    for (int q = 0; q < nb && !b; q++) if (!strcmp(bone[q].name, nm)) b = &bone[q];
    for (int g = 0; g < 3; g++) { /* posição, rotação, escala: é o que faz os códigos acabarem junto com os ossos e os dois lados do corpo saírem iguais */
      if (i >= codes) return;
      if (CODE(i) == 1) { i++; continue; }
      if (i + 3 > codes) return;
      for (int a = 0; a < 3; a++, i++) {
        unsigned c = CODE(i); float x = c == 2 ? PI / 2 : c == 3 ? PI : 0;
        if (c >= 5) {
          uint32_t w = 4; const uint8_t *key = d + k;
          if (c >= 6) { if (k >= n || k + 1 + d[k] > n) return; w = 4u * (d[k] + 2u) * (c == 7 ? 2 : 1); k += 1u + d[k]; }
          if (v + w > n) return;
          x = c == 5 ? bits(r32(d + v)) : track(key + 1, *key, d + v, c == 7, frames, at * (float)frames); v += w;
        }
        if (b) (g == 0 ? b->t : g == 1 ? b->r : b->s)[a] = x;
      }
    }
  }
#undef CODE
}

/* ---- texturas e materiais */
typedef struct { const char *name; const uint8_t *d; int w, h, fmt; } Tex;
typedef struct { uint32_t addr, dim, fmt; } TexReg;
static void tex_reg(void *u, uint32_t r, uint32_t v) { TexReg *t = u; if (r == 0x82) t->dim = v; else if (r == 0x85) t->addr = v; else if (r == 0x8E) t->fmt = v & 15; }

static int textures(const Bch *b, Tex *o) {
  static const uint8_t BPP[14] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
  uint32_t p = u32(b, b->main + 36), c = u32(b, b->main + 40), t = u32(b, b->main + 44); int n = 0;
  for (uint32_t i = 0; i < c && i < 256 && n < MAXT; i++) {
    uint32_t a = u32(b, p + 4 * i); TexReg r = {0};
    commands(b, u32(b, a), u32(b, a + 4), tex_reg, &r);
    int h = r.dim & 0x7FF, w = r.dim >> 16 & 0x7FF; /* na ordem do registrador: altura embaixo, largura em cima */
    if (w < 8 || h < 8 || w > 1024 || h > 1024 || (w & (w - 1)) || (h & (h - 1)) || r.fmt > 13 || (uint64_t)r.addr + (uint64_t)w * h * BPP[r.fmt] / 8 > b->n) continue;
    o[n++] = (Tex){str(b, u32(b, t + 12 + 12 * i + 8)), b->d + r.addr, w, h, (int)r.fmt};
  }
  return n;
}
static int etc_px(const uint8_t *q, int x, int y, uint8_t *o) { /* um bloco 4 x 4 de ETC1 (64 bits, na ordem do 3DS) */
  static const int16_t MOD[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
  uint32_t lo = r32(q), hi = r32(q + 4); int flip = hi & 1, sub = flip ? y >> 1 : x >> 1, k = 4 * x + y, c[3];
  for (int i = 0; i < 3; i++) {
    int s = 24 - 8 * i, a;
    if (hi & 2) { a = (int)(hi >> (s + 3)) & 31; if (sub) { int e = (int)(hi >> s) & 7; a += e > 3 ? e - 8 : e; a &= 31; } c[i] = a << 3 | a >> 2; }
    else { a = (int)(hi >> (sub ? s : s + 4)) & 15; c[i] = a * 17; }
  }
  int m = MOD[hi >> (sub ? 2 : 5) & 7][lo >> k & 1];
  if (lo >> (k + 16) & 1) m = -m;
  for (int i = 0; i < 3; i++) o[i] = (uint8_t)(c[i] + m < 0 ? 0 : c[i] + m > 255 ? 255 : c[i] + m);
  return 0;
}
static void texel(const Tex *t, int x, int y, uint8_t *o) { /* azulejos de 8 x 8 em ordem de Morton, de baixo para cima */
  y = t->h - 1 - y;
  int cx = x & 7, cy = y & 7, m = (cx & 1) | (cy & 1) << 1 | (cx & 2) << 1 | (cy & 2) << 2 | (cx & 4) << 2 | (cy & 4) << 3;
  uint32_t i = (uint32_t)((y >> 3) * (t->w >> 3) + (x >> 3)) * 64 + (uint32_t)m; const uint8_t *d = t->d; unsigned v;
#define E5(q) (uint8_t)((q) << 3 | (q) >> 2)
  switch (t->fmt) {
    case 0: d += 4 * i; o[0] = d[3]; o[1] = d[2]; o[2] = d[1]; o[3] = d[0]; return;
    case 1: d += 3 * i; o[0] = d[2]; o[1] = d[1]; o[2] = d[0]; o[3] = 255; return;
    case 2: v = r16(d + 2 * i); o[0] = E5(v >> 11); o[1] = E5(v >> 6 & 31); o[2] = E5(v >> 1 & 31); o[3] = v & 1 ? 255 : 0; return;
    case 3: v = r16(d + 2 * i); o[0] = E5(v >> 11); o[1] = (uint8_t)((v >> 5 & 63) << 2 | (v >> 9 & 3)); o[2] = E5(v & 31); o[3] = 255; return;
    case 4: v = r16(d + 2 * i); o[0] = (uint8_t)((v >> 12) * 17); o[1] = (uint8_t)((v >> 8 & 15) * 17); o[2] = (uint8_t)((v >> 4 & 15) * 17); o[3] = (uint8_t)((v & 15) * 17); return;
    case 5: d += 2 * i; o[0] = o[1] = o[2] = d[1]; o[3] = d[0]; return;
    case 6: d += 2 * i; o[0] = d[1]; o[1] = d[0]; o[2] = 0; o[3] = 255; return;
    case 7: o[0] = o[1] = o[2] = d[i]; o[3] = 255; return;
    case 8: o[0] = o[1] = o[2] = 0; o[3] = d[i]; return;
    case 9: o[0] = o[1] = o[2] = (uint8_t)((d[i] >> 4) * 17); o[3] = (uint8_t)((d[i] & 15) * 17); return;
    case 10: v = d[i / 2] >> 4 * (i & 1) & 15; o[0] = o[1] = o[2] = (uint8_t)(v * 17); o[3] = 255; return;
    case 11: v = d[i / 2] >> 4 * (i & 1) & 15; o[0] = o[1] = o[2] = 0; o[3] = (uint8_t)(v * 17); return;
    default: { /* ETC1 e ETC1 com a opacidade antes de cada bloco */
      int a = t->fmt == 13; uint32_t bk = (uint32_t)((y >> 3) * (t->w >> 3) + (x >> 3)) * 4 + (uint32_t)((cy >> 2) * 2 + (cx >> 2)); const uint8_t *q = d + bk * (a ? 16u : 8u);
      int px = cx & 3, py = cy & 3, k = 4 * px + py;
      o[3] = a ? (uint8_t)((q[k / 2] >> 4 * (k & 1) & 15) * 17) : 255;
      etc_px(q + (a ? 8 : 0), px, py, o);
    }
  }
#undef E5
}
static int wrap(int x, int n, int mode) { /* 0 e 1 = para na borda, 2 = repete, 3 = espelha */
  if (mode < 2) return x < 0 ? 0 : x >= n ? n - 1 : x;
  int m = mode == 2 ? n : 2 * n;
  x %= m; if (x < 0) x += m;
  return x < n ? x : 2 * n - 1 - x;
}
/* bilinear. Com `cut` (material recortado pela transparência) a mistura não passa para a repetição vizinha da textura: sem isso a borda do polígono das chamas do Moltres vira uma linha */
static void sample(const Tex *t, float u, float v, int ws, int wt, int cut, float *o) {
  float x = fmodf(u, 64) * (float)t->w - 0.5f, y = fmodf(v, 64) * (float)t->h - 0.5f; int x0 = (int)floorf(x), y0 = (int)floorf(y); float fx = x - (float)x0, fy = y - (float)y0;
  int xs[2] = {wrap(x0, t->w, ws), wrap(x0 + 1, t->w, ws)}, ys[2] = {wrap(y0, t->h, wt), wrap(y0 + 1, t->h, wt)};
  if (cut) { int a = (int)floorf(x + 0.5f), b = (int)floorf(y + 0.5f); if (ws == 2 && wrap(x0 + 1, t->w, 2) == 0) xs[a > x0 ? 0 : 1] = xs[a > x0 ? 1 : 0]; if (wt == 2 && wrap(y0 + 1, t->h, 2) == 0) ys[b > y0 ? 0 : 1] = ys[b > y0 ? 1 : 0]; }
  o[0] = o[1] = o[2] = o[3] = 0;
  for (int k = 0; k < 4; k++) {
    float f = (k & 1 ? fx : 1 - fx) * (k & 2 ? fy : 1 - fy) / 255.0f; uint8_t c[4];
    texel(t, xs[k & 1], ys[k >> 1], c);
    for (int i = 0; i < 4; i++) o[i] += f * (float)c[i];
  }
}

typedef struct { uint32_t src, opr, cmb, k, scale; } Tev;
typedef struct {
  uint32_t reg[0x120]; /* os registradores da GPU que o material escreve */
  const Tex *tex[3]; int ws[3], wt[3], map[3]; float c[3][6];
  Tev tev[6]; float lut[3][256], rim[2], phong[2], high; int fire, g7, flat; /* flat = a luz vem dos vértices, sem a textura 2 */ uint32_t pick[6]; /* geração 7: que cor do material cada etapa usa */ const char *name;
} Mat;
static void mat_reg(void *u, uint32_t r, uint32_t v) { Mat *m = u; if (r < 0x120) m->reg[r] = v; }
typedef struct { float *t; int n; } LutReg;
static void lut_reg(void *u, uint32_t r, uint32_t v) { LutReg *l = u; if (r >= 0x1C8 && r < 0x1D0 && l->n < 256) l->t[l->n++] = (float)(v & 0xFFF) / 4095.0f; }

static int materials(const Bch *b, uint32_t model, const Tex *tx, int nt, Mat *o) {
  static const uint16_t STAGE[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
  uint32_t p = u32(b, model + 0x34), n = u32(b, model + 0x38);
  if (!n || n > MAXM) return 0;
  for (uint32_t i = 0; i < n; i++, p += b->more ? 0x2C : 0x58) {
    Mat *m = &o[i]; m->name = str(b, u32(b, p + (b->more ? 0x28 : 0x54))); uint32_t q = u32(b, p), wrap = b->more ? u32(b, p + 0x18) : p + 0x18, names = p + (b->more ? 0x1C : 0x48);
    m->flat = u32(b, q + 0xA4) >> 16 != 0x0201; /* a luz usa a direção guardada na textura 2 */
    commands(b, u32(b, q + 0xC8), u32(b, q + 0xCC), mat_reg, m);
    for (int k = 0; k < 6; k++) m->tev[k] = (Tev){m->reg[STAGE[k]], m->reg[STAGE[k] + 1], m->reg[STAGE[k] + 2], m->reg[STAGE[k] + 3], m->reg[STAGE[k] + 4]};
    for (int k = 0; k < 3; k++) {
      uint32_t w = u32(b, wrap + 16 * (uint32_t)k), e = q + 12 + 24 * (uint32_t)k; const char *nm = str(b, u32(b, names + 4 * (uint32_t)k));
      m->ws[k] = w >> 8 & 3; m->wt[k] = w >> 16 & 3; m->map[k] = (int)(u32(b, e) >> 16 & 255);
      for (int c = 0; c < 5; c++) m->c[k][c] = f32(b, e + 4 + 4 * (uint32_t)c);
      for (int c = 0; c < nt; c++) if (*nm && !strcmp(tx[c].name, nm)) m->tex[k] = &tx[c];
    }
    /* os parâmetros do programa de vértices: o brilho da borda, o do reflexo e, no Mega Gengar, até que altura vai a cor de baixo */
    uint32_t pr = u32(b, q + 0x10C), pl = u32(b, pr), pn = u32(b, pr + 4);
    for (uint32_t x = 0; x < pn && x < 64; x++, pl += 12) {
      static const char *const N[5] = {"$RimPow", "$RimScale", "$PhongPow", "$PhongScale", "$ShaderParam3"}; float *to[5] = {&m->rim[0], &m->rim[1], &m->phong[0], &m->phong[1], &m->high};
      for (int k = 0; k < 5; k++) if ((u32(b, pl + 4) & 0xFFFF) == 1 && !strcmp(str(b, u32(b, pl)), N[k])) *to[k] = f32(b, u32(b, pl + 8));
    }
    m->fire = strstr(str(b, u32(b, q + 0x104)), "PokeFire") != NULL;
    /* as três tabelas de luz (vermelho, verde e azul) estão no próprio modelo, com o nome do material */
    const char *set[3] = {str(b, u32(b, q + 0xE0)), str(b, u32(b, q + 0xE4)), str(b, u32(b, q + 0xE8))}, *nm[3] = {str(b, u32(b, q + 0xF8)), str(b, u32(b, q + 0xFC)), str(b, u32(b, q + 0x100))};
    uint32_t lp = u32(b, b->main + 48), lc = u32(b, b->main + 52), lt = u32(b, b->main + 56);
    for (int k = 0; k < 3; k++) {
      for (int x = 0; x < 256; x++) m->lut[k][x] = 1;
      for (uint32_t s = 0; s < lc && s < 64; s++) {
        uint32_t a = u32(b, lp + 4 * s), t = u32(b, a), c = u32(b, a + 4);
        if (strcmp(str(b, u32(b, lt + 12 + 12 * s + 8)), set[k])) continue;
        for (uint32_t x = 0; x < c && x < 32; x++, t += 16) {
          LutReg l = {m->lut[k], 0};
          if (!strcmp(str(b, u32(b, t + 12)), nm[k])) commands(b, u32(b, t + 4), u32(b, t + 8), lut_reg, &l);
        }
      }
    }
  }
  return (int)n;
}

/* ---- a malha */
typedef struct { float p[3], n[3], ax[3][3], uv[2][2], col[4], glow[4]; float x, y, iz; } Vtx; /* p, n e ax (os eixos do modelo em repouso) vistos da câmera; glow = os brilhos que o programa de vértices calcula; x, y e 1/z na tela */
typedef struct { uint32_t fl, fh, off, c0, c1, perm[2]; int fi, fn; uint32_t fw[3]; float fix[12][4]; int ui, un; float uni[96][4]; } VtxReg;
static float f24(uint32_t v) { int e = (int)(v >> 16 & 127); float r = e || (v & 0xFFFF) ? ldexpf(1.0f + (float)(v & 0xFFFF) / 65536.0f, e - 63) : 0; return v >> 23 & 1 ? -r : r; }
static void vtx_reg(void *u, uint32_t r, uint32_t v) {
  VtxReg *g = u;
  switch (r) {
    case 0x201: g->fl = v; break; case 0x202: g->fh = v; break; case 0x203: g->off = v; break; case 0x204: g->c0 = v; break; case 0x205: g->c1 = v; break;
    case 0x2BB: g->perm[0] = v; break; case 0x2BC: g->perm[1] = v; break;
    case 0x232: g->fi = v & 15; g->fn = 0; break;
    case 0x233: case 0x234: case 0x235:
      if (g->fn < 3) g->fw[g->fn++] = v;
      if (g->fn == 3 && g->fi < 12) { /* quatro números de 24 bits, do último para o primeiro */
        float *f = g->fix[g->fi]; uint32_t a = g->fw[0], b = g->fw[1], c = g->fw[2];
        f[0] = f24(c & 0xFFFFFF); f[1] = f24((b & 0xFFFF) << 8 | c >> 24); f[2] = f24((a & 0xFF) << 16 | b >> 16); f[3] = f24(a >> 8);
      }
      break;
    case 0x2C0: g->ui = v & 127; g->un = 0; break;
    default:
      if (r >= 0x2C1 && r <= 0x2C8 && g->ui < 96) { g->uni[g->ui][3 - g->un] = bits(v); if (++g->un == 4) { g->un = 0; g->ui++; } }
  }
}
typedef struct { float pos[3], nor[3], col[4], uv[2][2]; int bone[4]; float w[4]; } Raw;

static int fetch(const Bch *b, const VtxReg *g, uint32_t i, Raw *o) { /* um vértice do arquivo */
  static const uint8_t SZ[4] = {1, 1, 2, 4};
  uint32_t stride = g->c1 >> 16 & 255, n = g->c1 >> 28, at = 0; uint64_t base = (uint64_t)g->off + (uint64_t)i * stride;
  float in[16][4]; int has[16] = {0};
  for (int k = 0; k < 12; k++) if (g->fh >> (16 + k) & 1) { int r = g->perm[k / 8] >> 4 * (k % 8) & 15; memcpy(in[r], g->fix[k], sizeof in[r]); has[r] = 1; if (r == 8) in[r][3] = 0; } /* o quarto número de um valor fixo é só enchimento: não é um peso */
  if (n > 12) return -1;
  for (uint32_t k = 0; k < n; k++) {
    unsigned a = (k < 8 ? g->c0 >> 4 * k : g->c1 >> 4 * (k - 8)) & 15;
    if (a >= 12) { at = ((at + 3) & ~3u) + 4 * (a - 11); continue; }
    unsigned f = (a < 8 ? g->fl >> 4 * a : g->fh >> 4 * (a - 8)) & 15, ty = f & 3, ct = (f >> 2) + 1; int r = g->perm[a / 8] >> 4 * (a % 8) & 15;
    at = (at + SZ[ty] - 1u) & ~(SZ[ty] - 1u);
    if (base + at + ct * SZ[ty] > b->n) return -1;
    const uint8_t *q = b->d + base + at;
    in[r][0] = in[r][1] = in[r][2] = 0; in[r][3] = r != 8; has[r] = 1;
    for (unsigned c = 0; c < ct; c++, q += SZ[ty]) in[r][c] = ty == 0 ? (float)(int8_t)*q : ty == 1 ? (float)*q : ty == 2 ? (float)(int16_t)r16(q) : bits(r32(q));
    at += ct * SZ[ty];
  }
  if (!has[0]) return -1;
  const float *s7 = g->uni[7], *s8 = g->uni[8]; /* as escalas: posição, normal, tangente e cor; as duas UV e o peso */
  memset(o, 0, sizeof *o);
  for (int c = 0; c < 3; c++) { o->pos[c] = in[0][c] * s7[0] + g->uni[6][c]; if (has[1]) o->nor[c] = in[1][c]; }
  for (int c = 0; c < 4; c++) o->col[c] = has[3] && s7[3] != 0 ? in[3][c] * s7[3] : 1;
  for (int c = 0; c < 2; c++) { if (has[4]) o->uv[0][c] = in[4][c] * s8[0]; if (has[5]) o->uv[1][c] = in[5][c] * s8[1]; }
  for (int c = 0; c < 4; c++) { o->bone[c] = has[7] && in[7][c] >= 0 && in[7][c] < PAL ? (int)in[7][c] : 0; o->w[c] = has[8] ? in[8][c] * s8[3] : c == 0; }
  return 0;
}

typedef struct { const Mat *mat; Raw *raw; Vtx *v; int nv; uint16_t *idx, bone[PAL]; int ni, layer, seq, off; const char *name; } Mesh;
typedef struct { uint32_t addr, count; } IdxReg;
static void idx_reg(void *u, uint32_t r, uint32_t v) { IdxReg *i = u; if (r == 0x227) i->addr = v; else if (r == 0x228) i->count = v; }

static void mesh_free(Mesh *m) { free(m->raw); free(m->v); free(m->idx); memset(m, 0, sizeof *m); }
static int mesh_read(const Bch *b, const VtxReg *g, IdxReg ir, Mesh *o) {
  uint32_t a = ir.addr & 0x7FFFFFFF, wide = ir.addr >> 31; int hi = 0;
  if (ir.count < 3 || ir.count > 60000 || (uint64_t)a + ((uint64_t)ir.count << wide) > b->n) return -1;
  if (!(o->idx = malloc(ir.count * sizeof *o->idx))) return -1;
  o->ni = (int)(ir.count / 3 * 3);
  for (int i = 0; i < o->ni; i++) { o->idx[i] = wide ? r16(b->d + a + 2 * i) : b->d[a + (uint32_t)i]; if (o->idx[i] > hi) hi = o->idx[i]; }
  o->nv = hi + 1;
  if (!(o->raw = calloc((size_t)o->nv, sizeof *o->raw)) || !(o->v = calloc((size_t)o->nv, sizeof *o->v))) return -1;
  for (int i = 0; i < o->nv; i++) {
    if (fetch(b, g, (uint32_t)i, &o->raw[i])) return -1;
    memcpy(o->v[i].col, o->raw[i].col, sizeof o->v[i].col); memcpy(o->v[i].uv, o->raw[i].uv, sizeof o->v[i].uv);
  }
  return 0;
}
static int mesh_sub(const Bch *b, const VtxReg *g, uint32_t so, int nb, Mesh *o) {
  IdxReg ir = {0};
  commands(b, u32(b, so + 44), u32(b, so + 48), idx_reg, &ir);
  for (int k = 0; k < 20; k++) { uint32_t i = u16(b, so + 4 + 2 * (uint32_t)k); o->bone[k] = (uint16_t)(i < (uint32_t)nb ? i : 0); }
  return mesh_read(b, g, ir, o);
}
static void mesh_pose(Mesh *o, const Bone *bone, const M34 *view, int only_pos) { /* cada vértice segue até quatro ossos */
  M34 pal[PAL]; float t[3];
  for (int k = 0; k < PAL; k++) { const Bone *q = &bone[o->bone[k]]; pal[k] = mul(&q->world, &q->inv); pal[k] = mul(view, &pal[k]); }
  for (int i = 0; i < o->nv; i++) {
    const Raw *r = &o->raw[i]; Vtx *v = &o->v[i];
    memset(v->p, 0, sizeof v->p); memset(v->n, 0, sizeof v->n); memset(v->ax, 0, sizeof v->ax);
    for (int k = 0; k < 4; k++) {
      if (r->w[k] == 0) continue;
      const M34 *m = &pal[r->bone[k]];
      apply(m, r->pos, 1, t); for (int c = 0; c < 3; c++) v->p[c] += r->w[k] * t[c];
      if (only_pos) continue;
      apply(m, r->nor, 0, t); for (int c = 0; c < 3; c++) v->n[c] += r->w[k] * t[c];
      if (!o->mat->flat) for (int e = 0; e < 3; e++) for (int c = 0; c < 3; c++) v->ax[e][c] += r->w[k] * m->m[c][e];
    }
    if (only_pos) continue;
    norm3(v->n);
    /* como no programa de vértices do jogo (a câmera olha na direção de -Z): a luz que volta de baixo, o reflexo e o brilho da borda */
    float nl = v->n[0] * LUZ[0] + v->n[1] * LUZ[1] + v->n[2] * LUZ[2], hh = (nl + v->n[2]) / sqrtf(2 + 2 * LUZ[2]); const Mat *m = o->mat;
    v->glow[0] = m->high > 0 ? clamp01(v->p[1] / m->high) : 0; v->glow[1] = clamp01(-nl) * 0.5f;
    v->glow[2] = clamp01(m->phong[1] * powf(clamp01(hh), m->phong[0])); v->glow[3] = clamp01(m->rim[1] * powf(1 - clamp01(v->n[2]), m->rim[0]));
  }
}
static float filled(const Mesh *me, int nm) { /* quanto do quadro o modelo ocupa de frente: a soma dos triângulos sobre o quadrado que o contém */
  float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}, s = 0;
  for (int i = 0; i < nm; i++) for (int j = 0; j < me[i].ni; j += 3) {
    const float *a = me[i].v[me[i].idx[j]].p, *b = me[i].v[me[i].idx[j + 1]].p, *c = me[i].v[me[i].idx[j + 2]].p, ar = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
    if (ar > 0) s += ar;
    for (int k = 0; k < 2; k++) { lo[k] = fminf(lo[k], fminf(a[k], fminf(b[k], c[k]))); hi[k] = fmaxf(hi[k], fmaxf(a[k], fmaxf(b[k], c[k]))); }
  }
  float d = fmaxf(hi[0] - lo[0], hi[1] - lo[1]);
  return d > 0 ? s / (d * d) : 0;
}
/* O modelo traz todas as peças ligadas, e é a animação que esconde as que só servem para um golpe: o escudo do Chesnaught, a varinha da Delphox, o olho fechado do Froakie. No pacote, as partes 2 em diante dizem o
 * que aparece em cada animação e as 20 em diante, que pedaço da textura se usa (a boca e os olhos); a primeira de cada é a da espera. Os nomes ligam uma coisa à outra: a lista inclui peças das outras formas */
static uint32_t list6(const PknBuf *anim, int k, uint32_t kind, Bch *b, uint32_t *n) { /* os elementos da única animação dessa parte */
  if (bch_open(anim, k, b)) return 0;
  uint32_t a = u32(b, u32(b, b->main + 12 * kind)); *n = u32(b, a + 16);
  return u32(b, b->main + 12 * kind + 4) && *n <= 1024 ? u32(b, a + 12) : 0;
}
static void shown6(const PknBuf *anim, const Bch *b, uint32_t model, uint8_t *on) { /* on[nó]: primeiro o que o modelo diz, depois o que a animação muda */
  uint32_t nn = u32(b, model + 0x80), vis = u32(b, model + 0x7C), names = u32(b, model + 0x8C), n = 0; Bch v;
  for (uint32_t i = 0; i < 256; i++) on[i] = vis + i / 8 >= b->n || (b->d[vis + i / 8] >> i % 8 & 1);
  uint32_t l = list6(anim, 2, 10, &v, &n);
  for (uint32_t i = 0; l && i < n; i++) {
    uint32_t e = u32(&v, l + 4 * i), at = u32(&v, e + 20); const char *nm = str(&v, u32(&v, e));
    if (*nm && at < v.n) for (uint32_t k = 0; k < nn && k < 256; k++) if (!strcmp(nm, str(b, u32(b, names + 12 + 12 * k + 8)))) on[k] = v.d[at] & 1;
  }
  free(v.d);
}
static void looks6(const PknBuf *anim, Mat *mat, int nk) {
  Bch v; uint32_t n = 0, l = list6(anim, 20, 9, &v, &n);
  for (uint32_t i = 0; l && i < n; i++) {
    uint32_t e = u32(&v, l + 4 * i), type = u32(&v, e + 4) & 255, fl = u32(&v, e + 8); const char *nm = str(&v, u32(&v, e));
    if (!*nm || (type != 0x15 && type != 0x18 && type != 0x1B)) continue; /* a posição da textura 0, 1 ou 2 */
    for (int k = 0; k < nk; k++) if (!strcmp(mat[k].name, nm)) for (uint32_t c = 0; c < 2; c++) if (fl >> c & 1) mat[k].c[(type - 0x15) / 3][3 + c] = f32(&v, e + 12 + 4 * c); /* o bit diz que o valor não muda; os que mudam (o brilho do olhar) ficam como no modelo */
  }
  free(v.d);
}
static int meshes(const Bch *b, uint32_t model, const Mat *mat, int nm, int nb, const uint8_t *on, Mesh *o) {
  uint32_t p = u32(b, model + 0x40), n = u32(b, model + 0x44); int k = 0;
  if (n > 256) return 0;
  for (uint32_t i = 0; i < n; i++, p += 0x38) {
    uint32_t w0 = u32(b, p), w1 = u32(b, p + 4), node = w1 & 0xFFFF, sub = u32(b, p + 16), ns = u32(b, p + 20);
    if ((int)(w0 & 0xFFFF) >= nm || (node < 256 && !on[node])) continue;
    VtxReg g = {0};
    commands(b, u32(b, p + 8), u32(b, p + 12), vtx_reg, &g);
    for (uint32_t s = 0; s < ns && s < 256 && k < MAXMESH; s++) {
      o[k].mat = &mat[w0 & 0xFFFF]; o[k].layer = (int)(w1 >> 24);
      if (mesh_sub(b, &g, sub + 0x34 * s, nb, &o[k])) mesh_free(&o[k]); else k++;
    }
  }
  return k;
}

/* ---- geração 7 (Sun, Moon, Ultra Sun e Ultra Moon). O mesmo desenho, com os mesmos programas e parâmetros, noutro arquivo: os nomes estão em claro e as listas de comandos da GPU são iguais.
 * O pacote do modelo tem o modelo na parte 0 e, na parte 2, os programas com as seis etapas de cor */
typedef struct { Bch b; uint32_t p, left, o, n; char kind[9]; } Sec;
static uint32_t u8(const Bch *b, uint32_t o) { return o < b->n ? b->d[o] : 0; }
static int open7(const uint8_t *d, uint32_t n, uint32_t magic, Sec *s) {
  memset(s, 0, sizeof *s);
  if (n < 32 || r32(d) != magic || !(s->b.d = malloc(n))) return -1;
  memcpy(s->b.d, d, n); s->b.n = n; s->p = 16; s->left = r32(d + 4);
  return 0;
}
static int next7(Sec *s) { /* a próxima seção: o nome em 8 letras, o tamanho e os dados a partir de `o` */
  uint32_t n = u32(&s->b, s->p + 8);
  if (!s->left || (uint64_t)s->p + 16 + n > s->b.n) return 0;
  memcpy(s->kind, s->b.d + s->p, 8); s->o = s->p + 16; s->n = n; s->p = s->o + n; s->left--;
  return 1;
}
static const char *name7(Bch *b, uint32_t *o) { /* o tamanho e as letras: anda um para trás, e sobra lugar para o zero do fim */
  uint32_t n = u8(b, *o), at = *o;
  if ((uint64_t)at + 1 + n > b->n) { *o = b->n; return ""; }
  memmove(b->d + at, b->d + at + 1, n); b->d[at + n] = 0; *o = at + 1 + n;
  return (const char *)b->d + at;
}
static int textures7(const PknBuf *p, uint8_t **own, Tex *o) { /* uma textura por parte */
  static const int8_t F[0x2C] = {[2] = 4, [3] = 2, [4] = 1, [0x16] = 5, [0x17] = 3, [0x23] = 6, [0x24] = 7, [0x25] = 8, [0x26] = 9, [0x27] = 10, [0x28] = 11, [0x29] = 12, [0x2A] = 13, [0x2B] = 14}; /* o número da GPU, mais 1 */
  static const uint8_t BPP[14] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
  int n = 0; const uint8_t *d; uint32_t z;
  if (!(*own = malloc(p->n ? p->n : 1))) return 0;
  memcpy(*own, p->d, p->n);
  for (int i = 0; i < MAXT && !part(p, i, &d, &z); i++) {
    if (z < 128 || r32(d) != SET7) continue;
    int w = r16(d + 0x68), h = r16(d + 0x6A), f = r16(d + 0x6C) < 0x2C ? F[r16(d + 0x6C)] - 1 : -1;
    if (f < 0 || w < 8 || h < 8 || w > 1024 || h > 1024 || (w & (w - 1)) || (h & (h - 1)) || 128 + (uint64_t)w * h * BPP[f] / 8 > z || !memchr(d + 0x28, 0, 64)) continue;
    const uint8_t *q = *own + (d - p->d);
    o[n++] = (Tex){(const char *)q + 0x28, q + 128, w, h, f};
  }
  return n;
}
static uint32_t tables7(const Bch *b, uint32_t o) { for (int i = 0; i < 4; i++) { uint32_t n = u32(b, o); if (n > 4096) return b->n; o += 4 + 68 * n; } return o; } /* os nomes de programas, texturas, materiais e malhas */
static int inverse(const M34 *a, M34 *o) {
  const float (*m)[4] = a->m; float c[3][3];
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { int p = (j + 1) % 3, q = (j + 2) % 3, r = (i + 1) % 3, s = (i + 2) % 3; c[i][j] = m[p][r] * m[q][s] - m[p][s] * m[q][r]; }
  float det = m[0][0] * c[0][0] + m[0][1] * c[1][0] + m[0][2] * c[2][0];
  if (!(fabsf(det) > 1e-12f)) return -1;
  for (int i = 0; i < 3; i++) { o->m[i][3] = 0; for (int j = 0; j < 3; j++) { o->m[i][j] = c[i][j] / det; o->m[i][3] -= o->m[i][j] * m[j][3]; } }
  return 0;
}
static int skeleton7(Bch *b, uint32_t *at, Bone *o) { /* o osso traz a posição de repouso em relação ao pai, que vem pelo nome; a inversa se calcula */
  uint32_t p = *at + 128, n = u32(b, *at + 128);
  if (!n || n > MAXB) return 0;
  p += 16;
  for (uint32_t i = 0; i < n; i++) {
    Bone *k = &o[i]; k->name = name7(b, &p); k->parent = -1; const char *up = name7(b, &p);
    for (uint32_t j = 0; j < i && *up; j++) if (!strcmp(o[j].name, up)) { k->parent = (int)j; break; }
    k->comp = u8(b, p++) & 1;
    for (int c = 0; c < 3; c++) { k->s[c] = f32(b, p + 4 * c); k->r[c] = f32(b, p + 12 + 4 * c); k->t[c] = f32(b, p + 24 + 4 * c); }
    p += 36;
  }
  pose_world(o, (int)n);
  for (uint32_t i = 0; i < n; i++) if (inverse(&o[i].world, &o[i].inv)) return 0;
  *at = p;
  return (int)n;
}
static void stages7(const PknBuf *model, uint32_t hash, Mat *m) { /* as etapas de cor: na parte 2, o programa de cor com o mesmo número */
  static const uint16_t STAGE[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
  const uint8_t *d, *q; uint32_t n, z;
  for (int k = 0; k < 6; k++) m->tev[k] = (Tev){0x0FFF0FFF, 0, 0, 0, 0}; /* a etapa que ninguém escreve só passa a cor adiante */
  m->reg[0xE0] = 0;
  if (part(model, 2, &d, &n)) return;
  PknBuf ps = {(uint8_t *)d, n};
  for (int i = 0; i < 64 && !part(&ps, i, &q, &z); i++) {
    if (z < 0xD0 || r32(q) != SET7 || r32(q + 0x60) != hash || r32(q + 0x74) != 1) continue;
    Bch b = {(uint8_t *)q, z, 0, 0, 0, 0, 0};
    for (int k = 0; k < 6; k++) m->reg[STAGE[k]] = 0x0FFF0FFF;
    commands(&b, 0xC0, r32(q + 0x70) / 4, mat_reg, m);
    for (int k = 0; k < 6; k++) m->tev[k] = (Tev){m->reg[STAGE[k]], m->reg[STAGE[k] + 1], m->reg[STAGE[k] + 2], m->reg[STAGE[k] + 3], m->reg[STAGE[k] + 4]};
    return;
  }
}
static int material7(const PknBuf *model, Sec *s, uint32_t luts, uint32_t nl, uint32_t ln, const Tex *tx, int nt, Mat *m, int *layer) {
  Bch *b = &s->b; uint32_t o = s->o, hash[4], lut[3];
  for (int i = 0; i < 4; i++) { hash[i] = u32(b, o); o += 4; const char *q = name7(b, &o); if (!i) m->name = q; if (i == 2) m->fire = !strcmp(q, "PokeFire"); }
  for (int i = 0; i < 3; i++) lut[i] = u32(b, o + 4 * (uint32_t)i);
  o += 16;
  stages7(model, hash[3], m);
  m->g7 = 1; m->flat = u8(b, o) != 2;
  for (uint32_t i = 0; i < 6; i++) { uint32_t c = u8(b, o + 1 + i); if (c < 6) m->tev[i].k = u32(b, o + 8 + 4 * c); m->pick[i] = c; } /* cada etapa usa uma das seis cores do material */
  o += 32;
  m->rim[0] = f32(b, o + 40); m->rim[1] = f32(b, o + 44); m->phong[0] = f32(b, o + 48); m->phong[1] = f32(b, o + 52); m->high = f32(b, o + 116);
  uint32_t n = u32(b, o + 120); o += 124;
  if (n > 3) return -1;
  for (uint32_t i = 0; i < n; i++) {
    o += 4; const char *q = name7(b, &o); uint32_t k = u8(b, o), map = u8(b, o + 1); o += 2;
    if (k > 2) return -1;
    m->map[k] = (int)map;
    for (int c = 0; c < 5; c++) m->c[k][c] = f32(b, o + 4 * (uint32_t)c);
    m->ws[k] = u32(b, o + 20) & 3; m->wt[k] = u32(b, o + 24) & 3; o += 40;
    for (int c = 0; c < nt; c++) if (!strcmp(tx[c].name, q)) m->tex[k] = &tx[c];
  }
  o = s->o + ((o - s->o + 15) & ~15u);
  *layer = (int)(u32(b, o + 12) & 255);
  commands(b, o + 32, u32(b, o) / 4, mat_reg, m);
  for (int k = 0; k < 3; k++) {
    for (int x = 0; x < 256; x++) m->lut[k][x] = 1;
    for (uint32_t i = 0, p = luts; i < nl; i++, p += 16 + ln) if (lut[k] && u32(b, p) == lut[k]) { LutReg l = {m->lut[k], 0}; commands(b, p + 16, ln / 4, lut_reg, &l); break; }
  }
  return 0;
}
static int model7(const PknBuf *model, const PknBuf *tex, Bch *hold, uint8_t **own, Bone *bone, int *nb, Tex *tx, Mat *mat, int *mats, Mesh *me) { /* devolve quantas malhas há; `hold` guarda os dados a que os nomes apontam */
  const uint8_t *d; uint32_t n, luts = 0, nl = 0, ln = 0; Sec s; int nt, nk = 0, k = 0, layer[MAXM];
  if (part(model, 0, &d, &n) || open7(d, n, MOD7, &s)) return 0;
  hold->d = s.b.d; hold->n = s.b.n;
  if (!(nt = textures7(tex, own, tx))) return 0;
  while (next7(&s)) {
    Bch *b = &s.b; uint32_t o = s.o;
    if (!strcmp(s.kind, "gfmodel")) {
      o = tables7(b, o);
      if (o >= b->n || !(*nb = skeleton7(b, &o, bone))) return 0;
      o = (o + 15) & ~15u; nl = u32(b, o); ln = u32(b, o + 4); luts = o + 16;
      if (nl > 64 || ln > 8192) nl = 0;
    } else if (!strcmp(s.kind, "material")) {
      if (nk == MAXM || material7(model, &s, luts, nl, ln, tx, nt, &mat[nk], &layer[nk])) return 0;
      *mats = ++nk;
    } else if (!strcmp(s.kind, "mesh")) {
      uint32_t ns = u32(b, o + 0x68), q = o + 0x80, cm[3][2];
      if (!*nb || ns > MAXMESH) return 0;
      uint32_t lists = q;
      for (uint32_t i = 0; i < 3 * ns; i++) { uint32_t l = u32(b, q); if (l > b->n || q > b->n) return 0; q += 16 + l; }
      uint32_t head = q; /* depois dos cabeçalhos vêm, de cada pedaço, os vértices e os índices */
      for (uint32_t i = 0; i < ns; i++) { uint32_t l = u32(b, q + 4); if (l > 256) return 0; q += 8 + l + 32 + 16; }
      for (uint32_t i = 0; i < ns && k < MAXMESH; i++) {
        for (int c = 0; c < 3; c++) { cm[c][1] = u32(b, lists) / 4; cm[c][0] = lists + 16; lists += 16 + 4 * cm[c][1]; }
        uint32_t l = u32(b, head + 4), h = head + 8 + l, vl = u32(b, h + 40), il = u32(b, h + 44); VtxReg g = {0}; IdxReg ir = {0}; Mesh *x = &me[k]; x->name = memchr(b->d + o + 4, 0, 64) ? (const char *)b->d + o + 4 : "";
        uint32_t head0 = head; head = h + 48; /* o nome do material vem com o tamanho e pode não ter o zero do fim */
        if (vl > b->n || il > b->n || q > b->n || head > b->n) return 0;
        commands(b, cm[0][0], cm[0][1], vtx_reg, &g);
        commands(b, cm[2][0], cm[2][1], idx_reg, &ir);
        g.off = q; ir.addr = (ir.addr & 0x80000000u) | (q + vl); q += vl + il;
        for (int c = 0; c < 4; c++) { g.uni[7][c] = 1; g.uni[8][c] = 1; g.uni[6][c] = 0; }
        g.uni[7][3] = g.uni[8][3] = 1.0f / 255;
        for (uint32_t c = 0; c < PAL; c++) { uint32_t w = c < u8(b, h) ? u8(b, h + 1 + c) : 0; x->bone[c] = (uint16_t)(w < (uint32_t)*nb ? w : 0); }
        for (int c = 0; c < nk && !x->mat; c++) if (strlen(mat[c].name) <= l && !strncmp(mat[c].name, (const char *)b->d + head0 + 8, l)) { x->mat = &mat[c]; x->layer = layer[c]; }
        if (!x->mat || mesh_read(b, &g, ir, x)) mesh_free(x); else k++;
      }
    }
  }
  return k;
}
/* A animação. Cada número que muda tem um código de 3 bits: 0 = o de repouso, 1 = zero, 2 = um, 3 = um valor só, 4 = valor e inclinação em 16 bits por quadro-chave, 5 = os mesmos em ponto flutuante */
typedef struct { Bch b; uint32_t frames; float f; } Mot;
static int value7(const Mot *m, uint32_t c, uint32_t *at, uint32_t end, float *o) { /* 1 = há valor, 0 = fica o de repouso, -1 = dados ruins */
  const Bch *b = &m->b; uint32_t q = *at;
  if (c < 3) { if (c) *o = (float)(c - 1); return c != 0; }
  if (c == 3) { *o = f32(b, q); *at = q + 4; return 1; }
  uint32_t nk = u32(b, q), z = m->frames > 255 ? 2 : 1, ks = q + 4, k = 0;
  if (!nk || nk > 4096 || c > 5) return -1;
  uint32_t v = (ks + nk * z + 3) & ~3u; *at = v + (c == 5 ? 8 * nk : 16 + 4 * nk);
  if (*at > end) return -1;
#define KEY(i) (float)(z == 2 ? u16(b, ks + 2 * (i)) : u8(b, ks + (i)))
  while (k + 1 < nk && m->f >= KEY(k + 1)) k++;
  uint32_t k2 = k + 1 < nk ? k + 1 : k; float a[2], s[2], t0 = KEY(k), h = KEY(k2) - t0, u = h > 0 ? clamp01((m->f - t0) / h) : 0, u2 = u * u, u3 = u2 * u;
#undef KEY
  for (int i = 0; i < 2; i++) {
    uint32_t r = i ? k2 : k;
    if (c == 5) { a[i] = f32(b, v + 8 * r); s[i] = f32(b, v + 8 * r + 4); }
    else { a[i] = (float)u16(b, v + 16 + 4 * r) / 65535 * f32(b, v) + f32(b, v + 4); s[i] = (float)u16(b, v + 18 + 4 * r) / 65535 * f32(b, v + 8) + f32(b, v + 12); }
  }
  *o = (2 * u3 - 3 * u2 + 1) * a[0] + (u3 - 2 * u2 + u) * s[0] * h + (3 * u2 - 2 * u3) * a[1] + (u3 - u2) * s[1] * h; /* a inclinação é por quadro */
  return 1;
}
static uint32_t motion7(const PknBuf *anim, uint32_t kind, float at, Mot *m) { /* a seção pedida: 1 = ossos, 3 = lugar das texturas, 5 = cores, 6 = o que aparece */
  const uint8_t *d; uint32_t n, r = 0;
  memset(m, 0, sizeof *m);
  if (part(anim, 0, &d, &n) || n < 16 || r32(d) != MOT7) return 0;
  m->b.d = (uint8_t *)d; m->b.n = n; /* só para ler */
  uint32_t ns = u32(&m->b, 4);
  for (uint32_t i = 0; i < ns && i < 16; i++) { uint32_t k = u32(&m->b, 8 + 12 * i), o = u32(&m->b, 16 + 12 * i); if (k == 0) m->frames = u32(&m->b, o); if (k == kind) r = o; }
  m->f = at * (float)m->frames;
  return m->frames && m->frames <= 65535 && r < n ? r : 0;
}
static int same7(const Bch *b, uint32_t o, const char *s) { uint32_t l = u8(b, o); return (uint64_t)o + 1 + l <= b->n && strlen(s) == l && !memcmp(b->d + o + 1, s, l); }
static void pose_anim7(const PknBuf *anim, Bone *bone, int nb, float at) { /* por osso: escala, rotação e posição. A rotação é um eixo com a metade do ângulo, a não ser que o bit 31 diga que são três ângulos */
  Mot m; uint32_t sk = motion7(anim, 1, at, &m), n = m.b.n, nj = u32(&m.b, sk), nl = u32(&m.b, sk + 4), nm = sk + 8, p = nm + nl;
  if (!sk || nj > 1024 || nl > n) return;
  for (uint32_t j = 0; j < nj; j++) {
    uint32_t fl = u32(&m.b, p), len = u32(&m.b, p + 4), q = p + 8, end = q + len; Bone *w = NULL;
    if (len > n || q > n || end > n || nm >= n) return;
    for (int i = 0; i < nb && !w; i++) if (same7(&m.b, nm, bone[i].name)) w = &bone[i];
    nm += 1 + u8(&m.b, nm); p = end;
    if (w && (fl >> 9 & 0x1FF)) w->axis = !(fl >> 31);
    for (int e = 0; e < 9; e++) {
      float x; int r = value7(&m, fl >> 3 * e & 7, &q, end, &x);
      if (r < 0) return;
      if (r && w) (e < 3 ? w->s : e < 6 ? w->r : w->t)[e % 3] = x;
    }
  }
}
static void looks7(const PknBuf *anim, Mat *mat, int nk, Mesh *me, int nm, float at) { /* a expressão: que pedaço da textura dos olhos aparece, as cores e as malhas escondidas (a língua comprida do Gengar) */
  for (uint32_t kind = 3; kind <= 5; kind += 2) {
    Mot m; uint32_t o = motion7(anim, kind, at, &m), n = m.b.n, c = u32(&m.b, o), cnt = o + 8, nm7 = cnt + 4 * c, p = nm7 + u32(&m.b, o + 4);
    if (!o || c > 256) continue;
    for (uint32_t i = 0; i < c; i++) {
      Mat *w = NULL; uint32_t k = u32(&m.b, cnt + 4 * i);
      if (nm7 >= n || k > 16) break;
      for (int j = 0; j < nk && !w; j++) if (same7(&m.b, nm7, mat[j].name)) w = &mat[j];
      nm7 += 1 + u8(&m.b, nm7);
      for (; k; k--) {
        uint32_t unit = u32(&m.b, p), fl = u32(&m.b, p + 4), len = u32(&m.b, p + 8), q = p + 12, end = q + len; float x[5]; int has = 0, ok = 1;
        if (len > n || q > n || end > n) return;
        for (int e = 0; e < (kind == 3 ? 5 : 4) && ok; e++) { int r = value7(&m, fl >> 3 * e & 7, &q, end, &x[e]); if (r < 0) ok = 0; has |= (r > 0) << e; }
        p = end;
        if (!w || !ok) continue;
        if (kind == 3) { for (int e = 0; e < 5 && unit < 3; e++) if (has >> e & 1) w->c[unit][e] = x[e]; } /* escala, rotação e posição, como no material */
        else for (int s = 0; s < 6; s++) if (w->pick[s] == unit) for (int e = 0; e < 4; e++) if (has >> e & 1) w->tev[s].k = (w->tev[s].k & ~(255u << 8 * e)) | (uint32_t)(clamp01(x[e]) * 255 + 0.5f) << 8 * e;
      }
    }
  }
  Mot m; uint32_t o = motion7(anim, 6, at, &m), c = u32(&m.b, o), nm7 = o + 8, bits7 = nm7 + u32(&m.b, o + 4), row = m.frames / 8 + 1, f = (uint32_t)m.f;
  if (!o || c > 256) return;
  for (uint32_t i = 0; i < c && nm7 < m.b.n; i++, bits7 += row) { /* um bit por quadro, com o último */
    for (int j = 0; j < nm; j++) if (same7(&m.b, nm7, me[j].name)) me[j].off = !(u8(&m.b, bits7 + f / 8) >> f % 8 & 1);
    nm7 += 1 + u8(&m.b, nm7);
  }
}

/* ---- o desenho */
typedef struct { int w, h; float line, *z, *c, *nm; uint8_t *st; } Tela; /* c = cor já multiplicada pela opacidade; nm = para onde a superfície olha e a força do traço */

static float comb_src(unsigned s, unsigned op, int c, const float src[16][4], int alpha) {
  const float *v = src[s & 15]; float r;
  if (alpha) { static const uint8_t CH[4] = {3, 0, 1, 2}; r = v[CH[op >> 1 & 3]]; }
  else switch (op >> 1) { case 0: r = v[c]; break; case 1: r = v[3]; break; case 2: r = v[0]; break; case 4: r = v[1]; break; case 6: r = v[2]; break; default: r = v[c]; }
  return op & 1 ? 1 - r : r;
}
static float comb(unsigned f, float a, float b, float c) {
  switch (f) { case 0: return a; case 1: return a * b; case 2: return a + b; case 3: return a + b - 0.5f; case 4: return a * c + b * (1 - c); case 5: return a - b; case 8: return a * b + c; case 9: return (a + b > 1 ? 1 : a + b) * c; default: return a; }
}
static void rgba8(uint32_t v, float *o) { for (int i = 0; i < 4; i++) o[i] = (float)(v >> 8 * i & 255) / 255.0f; }
static int passes(unsigned f, float a, float b) { switch (f & 7) { case 0: return 0; case 1: return 1; case 2: return a == b; case 3: return a != b; case 4: return a < b; case 5: return a <= b; case 6: return a > b; default: return a >= b; } }

static void shade(const Mat *m, const Vtx *v, float *out) { /* as seis etapas de cor do material, com a luz da ficha */
  float src[16][4] = {{0}}, n[3] = {v->n[0], v->n[1], v->n[2]}, buf[4], nbuf[4];
  norm3(n);
  for (int k = 0; k < 3; k++) {
    float s, t; const float *c = m->c[k];
    if (m->map[k] == 2) { s = n[0] * 0.5f + 0.5f; t = n[1] * 0.5f + 0.5f; } else { s = v->uv[0][0]; t = v->uv[0][1]; } /* 2 = reflexo de uma esfera */
    float cr = cosf(c[2]), sr = sinf(c[2]), ts = c[0] * (cr * s - sr * t) - c[0] * c[3], tt = c[1] * (sr * s + cr * t) - c[1] * c[4];
    if (m->tex[k]) sample(m->tex[k], ts, tt, m->ws[k], m->wt[k], m->reg[0x104] & 1, src[3 + k]); else for (int i = 0; i < 4; i++) src[3 + k][i] = 1;
  }
  /* A textura 2 não é um relevo: ela guarda para onde a superfície olha no modelo em repouso, já alisado, com metade do comprimento (medido nos vértices de todos os modelos do X). Vale assim, sem
   * normalizar: é o que mais se aproxima dos desenhos prontos do Omega Ruby e do Ultra Moon */
  if (!m->flat && m->tex[2] && m->tex[2]->fmt <= 1) for (int c = 0; c < 3; c++) { n[c] = 0; for (int e = 0; e < 3; e++) n[c] += (src[5][e] * 2 - 1) * v->ax[e][c]; }
  float nl = n[0] * LUZ[0] + n[1] * LUZ[1] + n[2] * LUZ[2]; int li = (int)floorf(clamp01(nl) * 127);
  if (m->g7) { /* as três tabelas vão de -1 a 1, e a metade negativa vem depois da positiva. O material pede o ângulo com a câmera, mas os desenhos do jogo são iluminados de cima: vale o ângulo com a luz */
    int e = (int)floorf(nl * 128);
    for (int i = 0; i < 3; i++) src[2][i] = m->lut[i][(e > 127 ? 127 : e < -128 ? -128 : e) & 255];
    src[2][3] = src[1][3] = 1; for (int i = 0; i < 3; i++) src[1][i] = clamp01(nl);
    memcpy(src[0], v->glow, sizeof src[0]);
  } else for (int i = 0; i < 4; i++) { src[0][i] = v->glow[i]; src[1][i] = i == 3 ? 1 : clamp01(nl); src[2][i] = i == 3 ? 1 : nl > 0 ? m->lut[i][li] : 0; }
  rgba8(m->reg[0xFD], buf); memcpy(nbuf, buf, sizeof buf);
  for (int s = 0; s < 6; s++) {
    const Tev *t = &m->tev[s]; float r[4], a[3][3], x[3];
    rgba8(t->k, src[14]); memcpy(src[13], buf, sizeof buf);
    for (int k = 0; k < 3; k++) { for (int c = 0; c < 3; c++) a[k][c] = comb_src(t->src >> 4 * k, t->opr >> 4 * k & 15, c, src, 0); x[k] = comb_src(t->src >> (16 + 4 * k), t->opr >> (12 + 4 * k) & 7, 3, src, 1); }
    unsigned f = t->cmb & 15, fa = t->cmb >> 16 & 15;
    if (f == 6 || f == 7) r[0] = r[1] = r[2] = 4 * ((a[0][0] - 0.5f) * (a[1][0] - 0.5f) + (a[0][1] - 0.5f) * (a[1][1] - 0.5f) + (a[0][2] - 0.5f) * (a[1][2] - 0.5f));
    else for (int c = 0; c < 3; c++) r[c] = comb(f, a[0][c], a[1][c], a[2][c]);
    r[3] = f == 7 ? r[0] : comb(fa, x[0], x[1], x[2]);
    float sc = (float)(1 << (t->scale & 3)), sa = (float)(1 << (t->scale >> 16 & 3));
    memcpy(buf, nbuf, sizeof buf);
    for (int c = 0; c < 4; c++) { src[15][c] = clamp01(r[c] * (c < 3 ? sc : sa)); }
    if (s < 4) { if (m->reg[0xE0] >> (8 + s) & 1) memcpy(nbuf, src[15], 3 * sizeof(float)); if (m->reg[0xE0] >> (12 + s) & 1) nbuf[3] = src[15][3]; }
  }
  memcpy(out, src[15], 4 * sizeof *out);
}

static void triangle(Tela *t, const Mat *m, const Vtx *a, const Vtx *b, const Vtx *c) {
  float area = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y); unsigned cull = m->reg[0x40] & 3;
  if (area == 0 || !isfinite(area) || (cull == 1 && area < 0) || (cull == 2 && area > 0)) return; /* aqui o Y cresce para baixo */
  float x0 = fminf(a->x, fminf(b->x, c->x)), x1 = fmaxf(a->x, fmaxf(b->x, c->x)), y0 = fminf(a->y, fminf(b->y, c->y)), y1 = fmaxf(a->y, fmaxf(b->y, c->y));
  int ix = x0 > 0 ? (int)x0 : 0, jx = x1 < (float)t->w - 1 ? (int)x1 + 1 : t->w - 1, iy = y0 > 0 ? (int)y0 : 0, jy = y1 < (float)t->h - 1 ? (int)y1 + 1 : t->h - 1;
  uint32_t at = m->reg[0x104], st = m->reg[0x105], so = m->reg[0x106], dc = m->reg[0x107], bl = m->reg[0x101]; int blend = (bl >> 16) != 0x0101;
  for (int y = iy; y <= jy; y++) for (int x = ix; x <= jx; x++) {
    float px = (float)x + 0.5f, py = (float)y + 0.5f;
    float wa = ((b->x - px) * (c->y - py) - (c->x - px) * (b->y - py)) / area, wb = ((c->x - px) * (a->y - py) - (a->x - px) * (c->y - py)) / area, wc = 1 - wa - wb;
    if (wa < 0 || wb < 0 || wc < 0) continue;
    int i = y * t->w + x; float iz = wa * a->iz + wb * b->iz + wc * c->iz;
    if ((dc & 1) && iz < t->z[i] * 0.99999f) continue; /* o mais perto ganha; empate passa, como no jogo */
    if ((st & 1) && !passes(st >> 4, (float)(st >> 16 & st >> 24 & 255), (float)(t->st[i] & st >> 24 & 255))) continue;
    Vtx v; float o[4], ka = wa * a->iz / iz, kb = wb * b->iz / iz, kc = wc * c->iz / iz;
#define MIX(f) v.f = ka * a->f + kb * b->f + kc * c->f
    for (int k = 0; k < 3; k++) { MIX(n[k]); if (!m->flat) for (int e = 0; e < 3; e++) MIX(ax[e][k]); }
    MIX(uv[0][0]); MIX(uv[0][1]); MIX(uv[1][0]); MIX(uv[1][1]);
    for (int k = 0; k < 4; k++) { MIX(col[k]); MIX(glow[k]); }
#undef MIX
    shade(m, &v, o);
    if ((at & 1) && !passes(at >> 4, floorf(o[3] * 255 + 0.5f), (float)(at >> 8 & 255))) continue;
    if ((st & 1) && (so >> 8 & 7) == 2) t->st[i] = (uint8_t)((t->st[i] & ~(st >> 8 & 255)) | ((st >> 16) & (st >> 8) & 255));
    float *q = &t->c[4 * i];
    if ((bl >> 16 & 255) == 0x10) { if (dc >> 12 & 1) t->z[i] = iz; continue; } /* não muda a cor, só esconde o que vier atrás (o chão do Mega Gengar) */
    if (!blend) { for (int k = 0; k < 3; k++) q[k] = o[k]; q[3] = 1; }
    else if ((bl >> 16 & 255) == 0x04) for (int k = 0; k < 3; k++) q[k] *= o[k]; /* multiplica o que está atrás */
    else if ((bl >> 20 & 15) == 1) { float g = fmaxf(o[0], fmaxf(o[1], o[2])) * o[3]; for (int k = 0; k < 3; k++) q[k] = clamp01(q[k] + o[k] * o[3]); q[3] = clamp01(fmaxf(q[3], g)); } /* luz somada */
    else for (int k = 0; k < 4; k++) q[k] = (k < 3 ? o[k] : 1) * o[3] + q[k] * (1 - o[3]);
    if (dc >> 12 & 1) {
      t->z[i] = iz; norm3(v.n); q = &t->nm[4 * i];
      if (m->fire) { q[0] = q[1] = 0; q[2] = 1; q[3] = 1; } else { q[0] = v.n[0]; q[1] = v.n[1]; q[2] = v.n[2]; q[3] = v.col[3]; }
    }
  }
}

/* O contorno do jogo: escurece para 40% onde a direção da superfície ou a força do traço (a opacidade dos vértices) muda de um ponto para o vizinho */
static float edge(const Tela *t, int x, int y) {
  int d = (int)(t->line * 0.5f + 0.5f), p = 1; float dot[2], a = 1;
  if (d < 1) d = 1;
  for (int k = 0; k < 2; k++) {
    int dx = k ? 0 : d, dy = k ? d : 0; float q[2][4] = {{0}}; int s = 1;
    for (int e = 0; e < 2; e++, s = -1) { int xx = x + s * dx, yy = y + s * dy; if (xx >= 0 && yy >= 0 && xx < t->w && yy < t->h) memcpy(q[e], &t->nm[4 * (yy * t->w + xx)], sizeof q[e]); }
    dot[k] = q[0][0] * q[1][0] + q[0][1] * q[1][1] + q[0][2] * q[1][2]; a *= 1 - fabsf(q[0][3] - q[1][3]);
    if (q[0][3] == 0 && q[1][3] == 0 && q[0][2] == 0 && q[1][2] == 0) dot[k] = 1; else p = 0;
  }
  if (p) return 1;
  float c = clamp01(clamp01(dot[0]) * clamp01(dot[1]) + 0.1f);
  c *= c; c *= c;
  return clamp01(c * clamp01((a - 0.6f) * 4) + 0.4f);
}

static int cmp_layer(const void *a, const void *b) { const Mesh *x = a, *y = b; return x->layer != y->layer ? x->layer - y->layer : x->seq - y->seq; } /* na mesma camada vale a ordem do modelo: o rosto do Spiritomb vem depois da névoa, e as pupilas do Venomoth, dos olhos */

int pkn_model_draw(const PknBuf *model, const PknBuf *tex, const PknBuf *anim, int size, PknImg *out) {
  Bch b = {0}, bt = {0}; Tela t = {0}; int ret = -1, nm = 0, nb = 0, mats = 0; uint8_t *own = NULL;
  Bone *bone = calloc(MAXB, sizeof *bone), *rest = NULL; Tex *tx = calloc(MAXT, sizeof *tx); Mat *mat = calloc(MAXM, sizeof *mat); Mesh *me = calloc(MAXMESH, sizeof *me);
  memset(out, 0, sizeof *out);
  if (!bone || !tx || !mat || !me || size < 16 || size > MAXSIDE) goto fim;
  if (is7(model, MOD7)) nm = model7(model, tex, &b, &own, bone, &nb, tx, mat, &mats, me);
  else {
    if (bch_open(model, 0, &b) || bch_open(tex, 0, &bt)) goto fim;
    uint32_t mo = u32(&b, u32(&b, b.main)); int nt = textures(&bt, tx), nk = materials(&b, mo, tx, nt, mat);
    nb = skeleton(&b, mo, bone);
    uint8_t on[256];
    shown6(anim, &b, mo, on); looks6(anim, mat, nk);
    if (nb && nt && nk) nm = meshes(&b, mo, mat, nk, nb, on, me);
  }
  if (!nb || !nm) goto fim;
  float yaw = mats ? YAW7 : YAW; M34 view = {{{cosf(yaw), 0, sinf(yaw), 0}, {0, 1, 0, 0}, {-sinf(yaw), 0, cosf(yaw), 0}}};
  /* O começo da animação serve para quase todos. Quando outro quadro mostra bem mais do Pokémon (as asas abertas em vez de recolhidas), vale ele; e quem é fino visto de frente
   * (um voador de asas esticadas, o Stunfisk) é visto um pouco de cima. */
  if (!(rest = malloc((size_t)nb * sizeof *rest))) goto fim;
  memcpy(rest, bone, (size_t)nb * sizeof *rest);
  if (mats) { /* o que a animação esconde no começo não entra */
    looks7(anim, mat, mats, me, nm, 0);
    int k = 0;
    for (int i = 0; i < nm; i++) { if (me[i].off) mesh_free(&me[i]); else { if (k != i) { me[k] = me[i]; memset(&me[i], 0, sizeof me[i]); } k++; } }
    if (!(nm = k)) goto fim;
  }
  float best = 0, when = 0, tilt = 0;
  for (int i = 0; i <= POSES + 2; i++) {
    float at = i < POSES ? (float)i / POSES : when, up = i < POSES ? 0 : i < POSES + 2 ? 0.35f * (float)(i - POSES + 1) : tilt;
    if (i >= POSES && i < POSES + 2 && best > (tilt > 0 ? 9 : THIN)) continue;
    memcpy(bone, rest, (size_t)nb * sizeof *rest);
    pose_anim(anim, bone, nb, at);
    pose_world(bone, nb);
    M34 look = {{{1, 0, 0, 0}, {0, cosf(up), -sinf(up), 0}, {0, sinf(up), cosf(up), 0}}};
    look = mul(&look, &view);
    for (int k = 0; k < nm; k++) mesh_pose(&me[k], bone, &look, i < POSES + 2);
    float a = i < POSES + 2 ? filled(me, nm) : 0;
    if (!i || a > best * MORE) { if (i < POSES + 2) best = a; if (i < POSES) when = at; else if (i < POSES + 2) tilt = up; }
  }
  /* a câmera olha para o meio do modelo, de uma distância proporcional ao tamanho dele; o enquadramento sai dos vértices já projetados, então nada fica de fora */
  float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
  for (int i = 0; i < nm; i++) for (int k = 0; k < me[i].ni; k++) for (int c = 0; c < 3; c++) { float p = me[i].v[me[i].idx[k]].p[c]; if (p < lo[c]) lo[c] = p; if (p > hi[c]) hi[c] = p; }
  if (!nm || !(hi[1] > lo[1]) || hi[0] - lo[0] > 1e5f || hi[1] - lo[1] > 1e5f || hi[2] - lo[2] > 1e5f) goto fim;
  float big = fmaxf(hi[0] - lo[0], hi[1] - lo[1]), dist = hi[2] + 3.2f * fmaxf(big, (hi[2] - lo[2]) * 0.5f), cx = (lo[0] + hi[0]) / 2, cy = (lo[1] + hi[1]) / 2, x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
  for (int i = 0; i < nm; i++) {
    for (int k = 0; k < me[i].nv; k++) { Vtx *v = &me[i].v[k]; v->iz = 1 / fmaxf(dist - v->p[2], big * 0.01f); v->x = (v->p[0] - cx) * v->iz; v->y = -(v->p[1] - cy) * v->iz; }
    for (int k = 0; k < me[i].ni; k++) { const Vtx *v = &me[i].v[me[i].idx[k]]; x0 = fminf(x0, v->x); x1 = fmaxf(x1, v->x); y0 = fminf(y0, v->y); y1 = fmaxf(y1, v->y); }
  }
  float mg = 2 + (float)size / 100; int w = 0, h = 0;
  for (int i = 0; i < nm; i++) me[i].seq = i;
  qsort(me, (size_t)nm, sizeof *me, cmp_layer);
  for (int turn = 0; turn < 2; turn++) {
    float k = ((float)size - 2 * mg) * SS / fmaxf(x1 - x0, y1 - y0);
    w = (int)ceilf((x1 - x0) * k / SS + 2 * mg); h = (int)ceilf((y1 - y0) * k / SS + 2 * mg);
    if (w < 1 || h < 1 || w > size + 2 || h > size + 2) goto fim;
    t.w = w * SS; t.h = h * SS; t.line = (float)size * SS / 100; /* na ficha o traço tem 1 ponto num desenho de uns 100 */
    size_t n = (size_t)t.w * (size_t)t.h;
    if (!(t.z = calloc(n, sizeof *t.z)) || !(t.c = calloc(4 * n, sizeof *t.c)) || !(t.nm = calloc(4 * n, sizeof *t.nm)) || !(t.st = calloc(n, 1))) goto fim;
    for (int i = 0; i < nm; i++) for (int j = 0; j < me[i].nv; j++) { Vtx *v = &me[i].v[j]; v->x = (v->x - x0) * k + mg * SS; v->y = (v->y - y0) * k + mg * SS; }
    for (int i = 0; i < nm; i++) for (int j = 0; j < me[i].ni; j += 3) triangle(&t, me[i].mat, &me[i].v[me[i].idx[j]], &me[i].v[me[i].idx[j + 1]], &me[i].v[me[i].idx[j + 2]]);
    /* pedaços invisíveis (a fumaça que ainda não saiu do Koffing, o chão do Mega Gengar) contam nos vértices: se o que se vê ocupa bem menos, enquadra de novo só isso */
    int a0 = t.w, a1 = -1, b0 = t.h, b1 = -1;
    for (int y = 0; y < t.h; y++) for (int x = 0; x < t.w; x++) if (t.c[4 * (y * t.w + x) + 3] > 0.02f) { if (x < a0) a0 = x; if (x > a1) a1 = x; if (y < b0) b0 = y; if (y > b1) b1 = y; }
    if (a1 < 0) goto fim;
    x0 = (float)a0; x1 = (float)a1 + 1; y0 = (float)b0; y1 = (float)b1 + 1;
    if (turn || fmaxf(x1 - x0, y1 - y0) > 0.95f * ((float)size - 2 * mg) * SS) break;
    x0 -= 1; y0 -= 1; x1 += 1; y1 += 1;
    free(t.z); free(t.c); free(t.nm); free(t.st); memset(&t, 0, sizeof t);
  }
  if (!(out->px = malloc((size_t)w * (size_t)h * 4))) goto fim;
  out->w = w; out->h = h;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    float s[4] = {0}; uint8_t *o = out->px + 4 * (y * w + x);
    for (int j = 0; j < SS * SS; j++) {
      int xx = x * SS + j % SS, yy = y * SS + j / SS; const float *c = &t.c[4 * (yy * t.w + xx)]; float e = edge(&t, xx, yy);
      for (int q = 0; q < 3; q++) s[q] += c[q] * e; /* multiplicar também o fundo é o mesmo que pôr preto por cima dele */
      s[3] += 1 - (1 - c[3]) * e;
    }
    for (int q = 0; q < 3; q++) o[q] = (uint8_t)(s[3] > 0 ? clamp01(s[q] / s[3]) * 255 + 0.5f : 0);
    o[3] = (uint8_t)(clamp01(s[3] / (SS * SS)) * 255 + 0.5f);
  }
  ret = 0;
fim:
  for (int i = 0; i < nm; i++) mesh_free(&me[i]);
  free(t.z); free(t.c); free(t.nm); free(t.st); free(b.d); free(bt.d); free(own); free(bone); free(rest); free(tx); free(mat); free(me);
  if (ret) pkn_img_free(out);
  return ret;
}
