/* PICA200 em software: lista de comandos, registradores, carregador de atributos, interpretador de shader de vértices, montagem de primitivas com
 * recorte, rasterização com interpolação perspectiva, texturas (todos os formatos, ETC1 incluso), os 6 combinadores de textura, teste de alfa, de
 * estêncil e de profundidade, mistura e operações lógicas. A iluminação por fragmento e a névoa ficam em pica_light.c.
 * Mapa de registradores, formatos e instruções da documentação pública (3dbrew: GPU/Internal Registers, GPU/Shader Instruction Set); a ordem dos
 * componentes nas escritas de uniformes e a convenção de profundidade (z de recorte entre -w e 0) foram conferidas contra o que os jogos enviam. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pica.h"


/* ------------------------------------------------------------------ ponto flutuante de 24 e 31 bits */
/* float para int sem o comportamento indefinido de C (NaN, infinito e valores enormes): satura em +-2^24, muito além de qualquer alvo (até 4095); NaN vira 0 */
static inline int f2i(float v) { return v != v ? 0 : v < -16777216.0f ? -16777216 : v > 16777216.0f ? 16777216 : (int)v; }
/* float (já somado de 0,5 para arredondar) para um canal de 8 bits, sem o comportamento indefinido de NaN e de valores fora da faixa */
static inline uint8_t f2u8(float v) { return !(v > 0) ? 0 : v >= 255.0f ? 255 : (uint8_t)v; }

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
/* Endereços dos registradores da GPU. Os framebuffers são físicos (VRAM em 0x18000000). Os dados (vértices, índices, texturas) chegam como o SDK dos
 * jogos os calcula: o endereço virtual da memória linear (0x14000000-0x1BFFFFFF) sem conversão; ele coincide numericamente com o começo da VRAM,
 * então só vale como linear se a página virtual existe (o endereço físico correspondente é o virtual + 0x0C000000). */
static uint8_t *phys_raw(N3DS *n, uint32_t pa, uint32_t len) {
  if (pa >= 0x18000000u && (uint64_t)pa + len <= 0x18000000u + VRAM_SIZE) return n->vram + (pa - 0x18000000u);
  if (pa >= 0x20000000u && (uint64_t)pa - 0x20000000u + len <= FCRAM_SIZE) return n->fcram + (pa - 0x20000000u);
  return NULL;
}
static uint8_t *phys(N3DS *n, uint32_t a, uint32_t len) { /* dados */
  /* Os registradores da GPU guardam endereços físicos, mas o Sun e o Moon os escrevem como endereço virtual linear (o heap linear deles passa de 0x18000000 porque a região do aplicativo
   * é maior que 64 MiB). Um endereço dentro da VRAM física (0x18000000, 6 MiB) é VRAM, mesmo que exista uma página virtual de mesmo número, quando cai FORA do heap linear do aplicativo
   * (VA_LINEAR mais o tamanho da região): no X, com 64 MiB, a textura do cômodo está em 0x181BF880 e, lida como virtual, vinha de uma região zerada do FCRAM (o cômodo saía ~100 vezes mais escuro). */
  if (a >= 0x18000000u && a < 0x18000000u + VRAM_SIZE) {
    /* o Sun e o Moon usam como textura o alvo de renderização da conversa (0x18100000 e 0x18300000, em VRAM) e o heap linear deles também cobre esse número: um endereço dentro de um
     * alvo que a GPU já usou é VRAM */
    bool alvo = false;
    if (n->gpu) for (int i = 0; i < n->gpu->rt_n; i++) if (a >= n->gpu->rt_lo[i] && a < n->gpu->rt_hi[i]) alvo = true;
    if (alvo || a - VA_LINEAR >= n->app_region_size) { uint8_t *p = phys_raw(n, a, len); if (p) return p; }
  }
  if (n->trace_gpu && a >= 0x18000000u && a < 0x18000000u + VRAM_SIZE && mem_is_mapped(n, a)) { fprintf(stderr, "[amb] a=%08X len=%u (VRAM física ou virtual linear mapeado)", a, len); fputc(10, stderr); }
  if (a >= 0x14000000u && a < 0x1C000000u && mem_is_mapped(n, a)) return phys_raw(n, a + 0x0C000000u, len);
  return phys_raw(n, a, len);
}

/* ------------------------------------------------------------------ texturas */
static uint32_t morton8(uint32_t x, uint32_t y) { return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3); }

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

/* lê o texel (x, y) já com a linha invertida aplicada: y = 0 é a linha de baixo da imagem armazenada */
static uint32_t tex_fetch(TexU *tu, uint32_t x, uint32_t y) {
  const uint8_t *base = tu->base;
  int fmt = tu->fmt;
  uint32_t w = (uint32_t)tu->w;
  uint32_t tile = (y >> 3) * (w >> 3) + (x >> 3), pi = morton8(x, y);
  switch (fmt) {
  case 0: { const uint8_t *p = base + (tile * 64 + pi) * 4; return p[3] | (p[2] << 8) | (p[1] << 16) | ((uint32_t)p[0] << 24); }
  case 1: { const uint8_t *p = base + (tile * 64 + pi) * 3; return p[2] | (p[1] << 8) | (p[0] << 16) | 0xFF000000u; }
  case 2: case 3: case 4: case 5: case 6: {
    const uint8_t *p = base + (tile * 64 + pi) * 2; uint32_t v = p[0] | (p[1] << 8), r, g, b, a = 255;
    if (fmt == 2) { r = (v >> 11) & 31; g = (v >> 6) & 31; b = (v >> 1) & 31; a = (v & 1) ? 255 : 0; r = (r << 3) | (r >> 2); g = (g << 3) | (g >> 2); b = (b << 3) | (b >> 2); }
    else if (fmt == 3) { r = (v >> 11) & 31; g = (v >> 5) & 63; b = v & 31; r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2); }
    else if (fmt == 4) { r = ((v >> 12) & 15) * 17; g = ((v >> 8) & 15) * 17; b = ((v >> 4) & 15) * 17; a = (v & 15) * 17; }
    else if (fmt == 5) { r = g = b = p[1]; a = p[0]; }
    else { r = p[1]; g = p[0]; b = 0; } /* HILO8 */
    return r | (g << 8) | (b << 16) | (a << 24);
  }
  case 7: { uint32_t i = base[tile * 64 + pi]; return i | (i << 8) | (i << 16) | 0xFF000000u; }
  case 8: { uint32_t a = base[tile * 64 + pi]; return a << 24; }
  case 9: { uint32_t v = base[tile * 64 + pi], i = (v >> 4) * 17, a = (v & 15) * 17; return i | (i << 8) | (i << 16) | (a << 24); }
  case 0xA: { uint32_t v = base[(tile * 64 + pi) >> 1], i = ((pi & 1) ? v >> 4 : v & 15) * 17; return i | (i << 8) | (i << 16) | 0xFF000000u; }
  case 0xB: { uint32_t v = base[(tile * 64 + pi) >> 1], a = ((pi & 1) ? v >> 4 : v & 15) * 17; return a << 24; }
  case 0xC: case 0xD: {
    /* cada bloco 8x8 tem 4 blocos 4x4 em ordem de Morton (2x2) */
    uint32_t bs = fmt == 0xC ? 8 : 16, bi = ((y >> 2) & 1) * 2 + ((x >> 2) & 1);
    const uint8_t *blk = base + (tile * 4 + bi) * bs;
    uint32_t key = tile * 4 + bi + 1;
    if (tu->ekey != key) { etc1_block(blk + (fmt == 0xD ? 8 : 0), tu->ecol); tu->ekey = key; }
    uint32_t px = x & 3, py = y & 3, col = tu->ecol[px * 4 + py];
    if (fmt == 0xD) { uint32_t ai = px * 4 + py, a4 = (blk[ai >> 1] >> ((ai & 1) * 4)) & 15; col = (col & 0xFFFFFF) | ((a4 * 17) << 24); }
    return col;
  }
  default: return 0xFFFF00FFu;
  }
}

/* ------------------------------------------------------------------ shader */
static float sh_ex2(float x) { return exp2f(x); }

typedef struct { float v[4]; } V4;

static float swz(const V4 *s, int sel, int comp) { return s->v[(sel >> (6 - 2 * comp)) & 3]; }

enum { SH_DONE = 0, SH_END = 1, SH_BREAK = 2 };
/* instruções que uma execução do shader pode gastar (somando laços, ifs e chamadas aninhados): um programa corrompido não trava o emulador. Os shaders dos jogos gastam centenas por vértice. */
enum { SH_MAX_STEPS = 100000, SH_MAX_DEPTH = 32 }; /* a profundidade conta CALL, IF e LOOP aninhados (os do hardware são poucos); sem limite, um IF com destino para trás recursa até estourar a pilha */

struct GsEmit;
typedef struct {
  Pica *g;
  const ShUnit *u;               /* a unidade que roda: o programa, os descritores e os uniformes dela */
  V4 in[16], out[16], tmp[16];
  int a0[2], al;
  bool cx, cy;
  uint32_t steps;                 /* instruções já executadas nesta execução (limite SH_MAX_STEPS) */
  struct GsEmit *em;              /* só no shader de geometria: para onde vão os vértices do EMIT */
} ShState;

static void gs_emit(ShState *s);
static void gs_set_emit(ShState *s, uint32_t ins);

static V4 fetch_src(ShState *s, int reg, int idxmode, int sel, int neg) {
  V4 r;
  if (reg < 0x10) r = s->in[reg];
  else if (reg < 0x20) r = s->tmp[reg - 0x10];
  else {
    int off = idxmode == 1 ? s->a0[0] : idxmode == 2 ? s->a0[1] : idxmode == 3 ? s->al : 0;
    int ci = reg - 0x20;
    if (off < -128 || off > 127) off = 0;
    ci = (ci + off) & 0x7F;
    if (ci > 95) { r.v[0] = r.v[1] = r.v[2] = r.v[3] = 1.0f; } else r = *(const V4 *)s->u->fconst[ci];
  }
  V4 o;
  for (int i = 0; i < 4; i++) { o.v[i] = swz(&r, sel, i); if (neg) o.v[i] = -o.v[i]; }
  return o;
}

static bool cond_eval(ShState *s, uint32_t ins) {
  int op = (ins >> 22) & 3, refy = (ins >> 24) & 1, refx = (ins >> 25) & 1;
  bool x = s->cx == (bool)refx, y = s->cy == (bool)refy;
  return op == 0 ? (x || y) : op == 1 ? (x && y) : op == 2 ? x : y;
}

static bool cmp_op(int op, float a, float b) {
  switch (op) { case 0: return a == b; case 1: return a != b; case 2: return a < b; case 3: return a <= b; case 4: return a > b; case 5: return a >= b; default: return true; }
}

static int sh_run(ShState *s, uint32_t pc, uint32_t end, int depth) {
  if (depth > SH_MAX_DEPTH) return SH_END;
  const ShUnit *u = s->u;
  while (pc < end && pc < 4096) {
    if (++s->steps > SH_MAX_STEPS) return SH_END;
    uint32_t ins = u->code[pc];
    uint32_t opc = ins >> 26;
    if (opc >= 0x38 || (opc >= 0x30 && opc < 0x38)) { /* MAD / MADI */
      bool inv = opc < 0x38;
      uint32_t d = u->desc[ins & 0x1F], dst = (ins >> 24) & 0x1F, i1 = (ins >> 17) & 0x1F, idx = (ins >> 22) & 3, i2, i3;
      if (inv) { i2 = (ins >> 12) & 0x1F; i3 = (ins >> 5) & 0x7F; } else { i2 = (ins >> 10) & 0x7F; i3 = (ins >> 5) & 0x1F; }
      V4 a = fetch_src(s, i1, 0, (d >> 5) & 0xFF, (d >> 4) & 1);
      V4 b = fetch_src(s, i2, inv ? 0 : idx, (d >> 14) & 0xFF, (d >> 13) & 1);
      V4 c = fetch_src(s, i3, inv ? idx : 0, (d >> 23) & 0xFF, (d >> 22) & 1);
      V4 *o = dst < 0x10 ? &s->out[dst] : &s->tmp[dst - 0x10];
      for (int k = 0; k < 4; k++) if ((d >> (3 - k)) & 1) o->v[k] = a.v[k] * b.v[k] + c.v[k];
      pc++; continue;
    }
    switch (opc) {
    case 0x00: case 0x01: case 0x02: case 0x03: case 0x04: case 0x05: case 0x06: case 0x07: case 0x08: case 0x09: case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F:
    case 0x12: case 0x13: case 0x18: case 0x19: case 0x1A: case 0x1B: {
      bool inv = opc >= 0x18;
      uint32_t d = u->desc[ins & 0x7F], dst = (ins >> 21) & 0x1F, idx = (ins >> 19) & 3, i1, i2;
      if (inv) { i2 = (ins >> 7) & 0x7F; i1 = (ins >> 14) & 0x1F; } else { i2 = (ins >> 7) & 0x1F; i1 = (ins >> 12) & 0x7F; }
      uint32_t base = inv ? opc - 0x18 + 0x03 : opc; /* DPHI = DPH, DSTI = DST, SGEI = SGE, SLTI = SLT */
      if (inv) base = opc == 0x18 ? 3 : opc == 0x19 ? 4 : opc == 0x1A ? 9 : 10;
      V4 a = fetch_src(s, i1, inv ? 0 : idx, (d >> 5) & 0xFF, (d >> 4) & 1);
      V4 b = fetch_src(s, i2, inv ? idx : 0, (d >> 14) & 0xFF, (d >> 13) & 1);
      V4 r = {{0, 0, 0, 0}};
      switch (base) {
      case 0x00: for (int k = 0; k < 4; k++) r.v[k] = a.v[k] + b.v[k]; break;
      case 0x01: { float t = a.v[0] * b.v[0] + a.v[1] * b.v[1] + a.v[2] * b.v[2]; r.v[0] = r.v[1] = r.v[2] = r.v[3] = t; break; }
      case 0x02: { float t = a.v[0] * b.v[0] + a.v[1] * b.v[1] + a.v[2] * b.v[2] + a.v[3] * b.v[3]; r.v[0] = r.v[1] = r.v[2] = r.v[3] = t; break; }
      case 0x03: { float t = a.v[0] * b.v[0] + a.v[1] * b.v[1] + a.v[2] * b.v[2] + b.v[3]; r.v[0] = r.v[1] = r.v[2] = r.v[3] = t; break; }
      case 0x04: r.v[0] = 1; r.v[1] = a.v[1] * b.v[1]; r.v[2] = a.v[2]; r.v[3] = b.v[3]; break;
      case 0x05: { float t = sh_ex2(a.v[0]); r.v[0] = r.v[1] = r.v[2] = r.v[3] = t; break; }
      case 0x06: { float t = log2f(a.v[0]); r.v[0] = r.v[1] = r.v[2] = r.v[3] = t; break; }
      case 0x07: { /* LITP */
        float x = a.v[0] < 0 ? 0 : a.v[0], yv = a.v[1] < -127.9961f ? -127.9961f : a.v[1] > 127.9961f ? 127.9961f : a.v[1];
        s->cx = a.v[0] >= 0; s->cy = a.v[3] >= 0;
        r.v[0] = 1; r.v[1] = x; r.v[2] = (a.v[3] > 0 || a.v[3] < 0) ? powf(x > 0 ? x : 0, yv) : 0; r.v[3] = 1; (void)yv; break;
      }
      case 0x08: for (int k = 0; k < 4; k++) r.v[k] = (a.v[k] == 0 || b.v[k] == 0) ? 0 : a.v[k] * b.v[k]; break;
      case 0x09: for (int k = 0; k < 4; k++) r.v[k] = a.v[k] >= b.v[k] ? 1.0f : 0.0f; break;
      case 0x0A: for (int k = 0; k < 4; k++) r.v[k] = a.v[k] < b.v[k] ? 1.0f : 0.0f; break;
      case 0x0B: for (int k = 0; k < 4; k++) r.v[k] = floorf(a.v[k]); break;
      case 0x0C: for (int k = 0; k < 4; k++) r.v[k] = a.v[k] > b.v[k] ? a.v[k] : b.v[k]; break;
      case 0x0D: for (int k = 0; k < 4; k++) r.v[k] = a.v[k] < b.v[k] ? a.v[k] : b.v[k]; break;
      case 0x0E: { float t = a.v[0] == 0 ? INFINITY : 1.0f / a.v[0]; r.v[0] = r.v[1] = r.v[2] = r.v[3] = t; break; }
      case 0x0F: { float t = a.v[0] == 0 ? INFINITY : 1.0f / sqrtf(a.v[0]); r.v[0] = r.v[1] = r.v[2] = r.v[3] = t; break; }
      case 0x12: { /* MOVA */
        if ((d >> 3) & 1) s->a0[0] = (int)a.v[0];
        if ((d >> 2) & 1) s->a0[1] = (int)a.v[1];
        pc++; continue;
      }
      case 0x13: r = a; break;
      default: break;
      }
      V4 *o = dst < 0x10 ? &s->out[dst] : &s->tmp[dst - 0x10];
      for (int k = 0; k < 4; k++) if ((d >> (3 - k)) & 1) o->v[k] = r.v[k];
      pc++; continue;
    }
    case 0x20: return SH_BREAK;
    case 0x21: pc++; continue;
    case 0x22: return SH_END;
    case 0x23: if (cond_eval(s, ins)) return SH_BREAK; pc++; continue;
    case 0x24: case 0x25: case 0x26: {
      uint32_t dst = (ins >> 10) & 0xFFF, num = ins & 0xFF;
      bool go = opc == 0x24 || (opc == 0x25 ? cond_eval(s, ins) : (u->bools >> ((ins >> 22) & 15)) & 1);
      if (go && depth < 8) { int r = sh_run(s, dst, dst + num, depth + 1); if (r == SH_END) return SH_END; }
      pc++; continue;
    }
    case 0x27: case 0x28: {
      uint32_t dst = (ins >> 10) & 0xFFF, num = ins & 0xFF;
      bool go = opc == 0x27 ? (u->bools >> ((ins >> 22) & 15)) & 1 : cond_eval(s, ins);
      int r;
      if (go) r = sh_run(s, pc + 1, dst, depth + 1); else r = sh_run(s, dst, dst + num, depth + 1);
      if (r == SH_END) return SH_END;
      if (r == SH_BREAK) return SH_BREAK;
      pc = dst + num; continue;
    }
    case 0x29: { /* LOOP */
      uint32_t dst = (ins >> 10) & 0xFFF;
      uint32_t iv = u->ints[(ins >> 22) & 3];
      int count = (int)(iv & 0xFF), init = (int)((iv >> 8) & 0xFF), step = (int)((iv >> 16) & 0xFF);
      s->al = init;
      for (int i = 0; i <= count; i++) {
        int r = sh_run(s, pc + 1, dst + 1, depth + 1);
        if (r == SH_END) return SH_END;
        if (r == SH_BREAK) break;
        s->al += step;
      }
      pc = dst + 1; continue;
    }
    case 0x2C: if (cond_eval(s, ins)) { pc = (ins >> 10) & 0xFFF; continue; } pc++; continue;
    case 0x2D: {
      bool b = (u->bools >> ((ins >> 22) & 15)) & 1;
      if (ins & 1) b = !b; /* o bit 0 de NUM inverte o teste */
      if (b) { pc = (ins >> 10) & 0xFFF; continue; }
      pc++; continue;
    }
    case 0x2E: case 0x2F: { /* CMP */
      uint32_t d = u->desc[ins & 0x7F], i2 = (ins >> 7) & 0x1F, i1 = (ins >> 12) & 0x7F, idx = (ins >> 19) & 3;
      int cy = (ins >> 21) & 7, cx = (ins >> 24) & 7;
      V4 a = fetch_src(s, i1, idx, (d >> 5) & 0xFF, (d >> 4) & 1), b = fetch_src(s, i2, 0, (d >> 14) & 0xFF, (d >> 13) & 1);
      s->cx = cmp_op(cx, a.v[0], b.v[0]); s->cy = cmp_op(cy, a.v[1], b.v[1]);
      pc++; continue;
    }
    case 0x2A: gs_emit(s); pc++; continue;                         /* EMIT: entrega as saídas atuais ao estágio de montagem da geometria */
    case 0x2B: if (s->em) gs_set_emit(s, ins); pc++; continue;      /* SETEMIT: o vértice de destino, se fecha a primitiva e se inverte o sentido */
    default: pc++; continue; /* opcodes desconhecidos */
    }
  }
  return SH_DONE;
}

/* executa o shader de vértices para um vértice; `attr` = atributos já permutados nos registradores de entrada v0..v15 */
static void run_vertex_shader(Pica *g, const V4 *in, V4 *out) {
  ShState s;
  memset(&s, 0, sizeof s);
  s.g = g;
  s.u = &g->vs;
  memcpy(s.in, in, sizeof s.in);
  sh_run(&s, g->vs.entry, 4096, 0);
  memcpy(out, s.out, sizeof s.out);
}

void pica_run_vs(Pica *g, const float in[16][4], float out[16][4]) {
  V4 i[16], o[16];
  memcpy(i, in, sizeof i);
  run_vertex_shader(g, i, o);
  memcpy(out, o, sizeof o);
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

static bool load_vertex(N3DS *n, Pica *g, uint32_t index, V4 *in) {
  uint32_t base = attr_base(g);
  uint32_t low = g->regs[0x201], high = g->regs[0x202];
  int total = (int)(high >> 28) + 1;
  uint32_t fixed_mask = (high >> 16) & 0xFFF;
  V4 attr[16];
  for (int i = 0; i < 16; i++) { attr[i].v[0] = attr[i].v[1] = attr[i].v[2] = 0; attr[i].v[3] = 1; }
  for (int i = 0; i < 12; i++) if ((fixed_mask >> i) & 1) attr[i] = *(V4 *)g->fixed[i];
  for (int b = 0; b < 12; b++) {
    uint32_t off = g->regs[0x203 + 3 * b], c1 = g->regs[0x204 + 3 * b], c2 = g->regs[0x205 + 3 * b];
    int count = (int)(c2 >> 28), stride = (int)((c2 >> 16) & 0xFF);
    if (!count) continue;
    const uint8_t *vp = phys(n, base + (off & 0x0FFFFFFF) + stride * index, stride ? stride : 1);
    if (!vp) return false;
    int pos = 0;
    for (int k = 0; k < count && k < 12; k++) {
      uint32_t sel = k < 8 ? (c1 >> (4 * k)) & 15 : (c2 >> (4 * (k - 8))) & 15;
      if (sel >= 12) { pos += 4 * (int)(sel - 11); continue; }
      uint32_t fmt = sel < 8 ? (low >> (4 * sel)) & 15 : (high >> (4 * (sel - 8))) & 15;
      int type = (int)(fmt & 3), comps = (int)((fmt >> 2) & 3) + 1, tsz = type == 3 ? 4 : type == 2 ? 2 : 1;
      for (int c = 0; c < comps; c++) attr[sel].v[c] = read_attr_comp(vp + pos + c * tsz, type);
      pos += comps * tsz;
    }
  }
  (void)total;
  permute_inputs(g, attr, in);
  return true;
}

/* ------------------------------------------------------------------ montagem e rasterização */
typedef struct { float pos[4]; float a[16][4]; } Vtx; /* posição de recorte e as saídas do shader (a[i] = registrador de saída i) */

typedef struct {
  float x, y, z, w;       /* tela; w guarda 1/w de recorte */
  float col[4], tc[3][2], tcw, quat[4], view[3];
} SV;

typedef struct { float p[4]; float a[0x20]; } CV; /* vértice em coordenadas de recorte com os atributos linearizados em a[] (semântica) */

static void cv_lerp(const CV *a, const CV *b, float t, CV *o) {
  for (int i = 0; i < 4; i++) o->p[i] = a->p[i] + (b->p[i] - a->p[i]) * t;
  for (int i = 0; i < 0x20; i++) o->a[i] = a->a[i] + (b->a[i] - a->a[i]) * t;
}

static void vtx_to_cv(Pica *g, const Vtx *v, CV *o) {
  memset(o, 0, sizeof *o);
  int total = (int)(g->regs[0x04F] & 7);
  o->p[3] = 1;
  for (int i = 0; i < total && i < 7; i++) {
    uint32_t m = g->regs[0x050 + i];
    for (int c = 0; c < 4; c++) { uint32_t sem = (m >> (8 * c)) & 0x1F; if (sem < 0x1F) o->a[sem] = v->a[i][c]; }
  }
  o->p[0] = o->a[0]; o->p[1] = o->a[1]; o->p[2] = o->a[2]; o->p[3] = o->a[3];
}

static void cv_to_sv(Pica *g, const CV *c, SV *s) {
  float iw = c->p[3] != 0 ? 1.0f / c->p[3] : 0;
  float hw = f24_to_f32(g->regs[0x041]), hh = f24_to_f32(g->regs[0x043]);
  int vx = (int)((g->regs[0x068] & 0x3FF) << 22) >> 22, vy = (int)(((g->regs[0x068] >> 16) & 0x3FF) << 22) >> 22;
  s->x = (c->p[0] * iw + 1.0f) * hw + (float)vx;
  s->y = (c->p[1] * iw + 1.0f) * hh + (float)vy;
  float scale = f24_to_f32(g->regs[0x04D]), offs = f24_to_f32(g->regs[0x04E]);
  float zz = (g->regs[0x06D] & 1) ? c->p[2] * iw : c->p[3]; /* modo Z-buffer: z/w; modo W-buffer: w */
  s->z = zz * scale + offs;
  s->w = iw;
  s->col[0] = c->a[8]; s->col[1] = c->a[9]; s->col[2] = c->a[10]; s->col[3] = c->a[11];
  s->tc[0][0] = c->a[12]; s->tc[0][1] = c->a[13]; s->tc[1][0] = c->a[14]; s->tc[1][1] = c->a[15]; s->tcw = c->a[16];
  s->tc[2][0] = c->a[22]; s->tc[2][1] = c->a[23];
  s->quat[0] = c->a[4]; s->quat[1] = c->a[5]; s->quat[2] = c->a[6]; s->quat[3] = c->a[7];
  s->view[0] = c->a[18]; s->view[1] = c->a[19]; s->view[2] = c->a[20];
}

/* ---- fragmento */
/* ------------------------------------------------------------------ shader de geometria */
/* O shader de geometria recebe as saídas do shader de vértices e monta as primitivas com SETEMIT/EMIT: o EMIT guarda as saídas atuais numa das três posições de vértice
 * (a do último SETEMIT) e, se o SETEMIT pediu primitiva, entrega o triângulo das três posições; o bit de inversão troca as duas primeiras (o sentido da face). */
typedef struct GsEmit {
  V4 buf[3][16];
  int vid;
  bool prim, inv;
  CV (*tri)[3];
  uint32_t nt, cap;
} GsEmit;

static void gs_set_emit(ShState *s, uint32_t ins) {
  GsEmit *e = s->em;
  e->inv = (ins >> 22) & 1;
  e->prim = (ins >> 23) & 1;
  e->vid = (int)((ins >> 24) & 3);
  if (e->vid > 2) e->vid = 2;
}

static void gs_emit(ShState *s) {
  GsEmit *e = s->em;
  if (!e) return;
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
  for (int k = 0; k < 3; k++) {
    const V4 *o = e->buf[ORD[e->inv][k]];
    Vtx vt;
    for (int i = 0; i < 16; i++) memcpy(vt.a[i], o[i].v, 16);
    vtx_to_cv(s->g, &vt, &e->tri[e->nt][k]);
  }
  e->nt++;
}

/* uma execução do shader de geometria; `attr` são os `na` atributos de entrada em ordem, que a permutação (0x28B/0x28C) distribui pelos registradores de entrada */
static void gs_run(Pica *g, GsEmit *e, const V4 *attr, int na) {
  ShState s;
  memset(&s, 0, sizeof s);
  s.g = g; s.u = &g->gs; s.em = e;
  for (int i = 0; i < 16; i++) s.in[i].v[3] = 1;
  uint32_t pl = g->regs[0x28B], ph = g->regs[0x28C];
  for (int j = 0; j < na && j < 16; j++) s.in[j < 8 ? (pl >> (4 * j)) & 15 : (ph >> (4 * (j - 8))) & 15] = attr[j];
  sh_run(&s, g->gs.entry, 4096, 0);
}

typedef struct { uint8_t r, g, b, a; } C8;

static const int TEV_BASE_REGS[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
#define TEV_BASE TEV_BASE_REGS

static C8 c8_from(uint32_t c) { C8 o = {(uint8_t)c, (uint8_t)(c >> 8), (uint8_t)(c >> 16), (uint8_t)(c >> 24)}; return o; }

static int wrap_coord(int c, int size, int mode, bool *border) {
  *border = false;
  switch (mode) {
  case 0: return c < 0 ? 0 : c >= size ? size - 1 : c;
  case 1: if (c < 0 || c >= size) { *border = true; return 0; } return c;
  case 2: { int m = c % size; return m < 0 ? m + size : m; }
  case 3: { int p = 2 * size, m = c % p; if (m < 0) m += p; return m >= size ? p - 1 - m : m; }
  default: { int m = c % size; return m < 0 ? m + size : m; }
  }
}

/* resolve as três unidades de textura para o desenho: dimensões, endereço no host e modos; o que não existe fica sem base */
static void tex_setup(N3DS *n, Pica *g) {
  static const int R[3] = {0x82, 0x92, 0x9A};
  for (int u = 0; u < 3; u++) {
    TexU *t = &g->tu[u];
    memset(t, 0, sizeof *t);
    uint32_t dim = g->regs[R[u]], param = g->regs[R[u] + 1];
    t->w = (int)((dim >> 16) & 0x7FF); t->h = (int)(dim & 0x7FF);
    t->fmt = (int)(g->regs[u == 0 ? 0x8E : u == 1 ? 0x96 : 0x9E] & 15);
    t->ws = (int)((param >> 12) & 7); t->wt = (int)((param >> 8) & 7);
    t->linear = (param >> 1) & 1;
    t->border = g->regs[R[u] - 1];
    if (!t->w || !t->h) continue;
    uint32_t addr = (g->regs[u == 0 ? 0x85 : u == 1 ? 0x95 : 0x9D] & 0x0FFFFFFF) << 3;
    uint32_t bytes = (uint32_t)(((size_t)t->w * t->h * (size_t)tex_bpp_x2(t->fmt)) >> 1);
    t->base = phys(n, addr, bytes ? bytes : 1);
    if ((uint32_t)t->w * (uint32_t)t->h > (1u << 20)) t->base = NULL; /* maiores que 1024x1024 não existem no hardware */
  }
  { uint32_t bf = g->regs[0x101]; g->blend_std = (g->regs[0x100] & 0x100) && (bf & 0xFFFF0707) == 0x76760000u; }
  /* decodifica os estágios do combinador uma vez por desenho; os que só repassam o anterior (e não atualizam o buffer) são pulados */
  g->tex_used = 0;
  for (int st = 0; st < 6; st++) {
    uint32_t b = TEV_BASE_REGS[st], src = g->regs[b], opr = g->regs[b + 1], cmb = g->regs[b + 2], scl = g->regs[b + 4], upd = g->regs[0xE0];
    TevCfg *t = &g->tev[st];
    for (int i = 0; i < 3; i++) {
      t->rs[i] = (uint8_t)((src >> (4 * i)) & 15); t->as[i] = (uint8_t)((src >> (16 + 4 * i)) & 15);
      t->ro[i] = (uint8_t)((opr >> (4 * i)) & 15); t->ao[i] = (uint8_t)((opr >> (i == 0 ? 12 : i == 1 ? 16 : 20)) & 7);
    }
    t->rop = (uint8_t)(cmb & 15); t->aop = (uint8_t)((cmb >> 16) & 15); t->rscale = (uint8_t)(scl & 3); t->ascale = (uint8_t)((scl >> 16) & 3);
    uint32_t c = g->regs[b + 3];
    t->cst[0] = (uint8_t)c; t->cst[1] = (uint8_t)(c >> 8); t->cst[2] = (uint8_t)(c >> 16); t->cst[3] = (uint8_t)(c >> 24);
    t->updc = st < 4 && ((upd >> (8 + st)) & 1); t->upda = st < 4 && ((upd >> (12 + st)) & 1);
    g->tev_skip[st] = src == 0x000F000F && (opr & 0x7777777) == 0 && cmb == 0 && scl == 0 && !t->updc && !t->upda;
    if (g->tev_skip[st]) continue;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) {
      int sel = k == 0 ? t->rs[i] : t->as[i];
      if (sel == 3 || sel == 6) g->tex_used |= 1; else if (sel == 4) g->tex_used |= 2; else if (sel == 5) g->tex_used |= 4;
    }
  }
  g->tex_used &= (uint8_t)g->regs[0x80];
  /* caminhos rápidos para os combinadores mais comuns: um único estágio ativo (o 0), sem escala nem atualização do buffer */
  g->tev_fast = 0;
  bool only0 = true;
  for (int st = 1; st < 6; st++) if (!g->tev_skip[st]) only0 = false;
  const TevCfg *t0 = &g->tev[0];
  if (only0 && !g->tev_skip[0] && !t0->updc && !t0->upda && t0->rscale == 0 && t0->ascale == 0 && t0->ro[0] == 0 && t0->ao[0] == 0 && t0->ro[1] == 0 && t0->ao[1] == 0) {
    bool tex0_on = g->regs[0x80] & 1;
    if (t0->rop == 0 && t0->aop == 0 && t0->rs[0] == 3 && t0->as[0] == 3 && tex0_on) g->tev_fast = 1;
    else if (t0->rop == 1 && t0->aop == 1 && t0->rs[0] == 3 && t0->as[0] == 3 && t0->rs[1] <= 1 && t0->as[1] <= 1 && tex0_on) g->tev_fast = 2;
    else if (t0->rop == 0 && t0->aop == 0 && t0->rs[0] <= 1 && t0->as[0] <= 1) g->tev_fast = 3;
  }
}

/* a thread de rasterização começa o desenho com o cache de blocos de textura vazio */
static void worker_prepare(Worker *w, const Pica *g) {
  w->frags = 0;
  for (int u = 0; u < 3; u++) {
    TexU *d = &w->tu[u];
    uint32_t *pix = d->pix; uint8_t *tv = d->tvalid; uint32_t pc = d->pix_cap, tc = d->tv_cap;
    *d = g->tu[u];
    d->pix = pix; d->tvalid = tv; d->pix_cap = pc; d->tv_cap = tc; d->ekey = 0;
    if (!d->base) continue;
    uint32_t tiles = (((uint32_t)d->w + 7) >> 3) * (((uint32_t)d->h + 7) >> 3);
    uint32_t px = tiles * 64; /* cada bloco 8x8 guarda 64 texels, mesmo que a imagem não preencha o bloco (2x2, 4x4, 16x4...): com largura * altura o cache ficava menor que os blocos e a decodificação escrevia fora dele */
    if (px > d->pix_cap) { free(d->pix); d->pix = malloc((size_t)px * 4); d->pix_cap = d->pix ? px : 0; }
    if (tiles > d->tv_cap) { free(d->tvalid); d->tvalid = malloc(tiles); d->tv_cap = d->tvalid ? tiles : 0; }
    if (!d->pix || !d->tvalid) { d->base = NULL; continue; }
    memset(d->tvalid, 0, tiles);
  }
}

/* o texel (x, y), já dentro da imagem: o bloco 8x8 que o contém é decodificado de uma vez e guardado */
static uint32_t tex_texel_in(TexU *t, int x, int y) {
  if (!t->base) return 0;
  uint32_t ry = (uint32_t)(t->h - 1 - y), ux = (uint32_t)x; /* a imagem está guardada de cabeça para baixo */
  uint32_t tw = ((uint32_t)t->w + 7) >> 3, tile = (ry >> 3) * tw + (ux >> 3);
  if (!t->tvalid[tile]) { /* decodifica o bloco inteiro de uma vez: os fragmentos vizinhos caem nele */
    uint32_t bx0 = (ux >> 3) << 3, by0 = (ry >> 3) << 3;
    for (uint32_t ly = 0; ly < 8; ly++) for (uint32_t lx = 0; lx < 8; lx++) {
      uint32_t px = bx0 + lx, py = by0 + ly;
      t->pix[tile * 64 + morton8(lx, ly)] = (px < (uint32_t)t->w && py < (uint32_t)t->h) ? tex_fetch(t, px, py) : 0;
    }
    t->tvalid[tile] = 1;
  }
  return t->pix[tile * 64 + morton8(ux, ry)];
}

static uint32_t tex_texel(Worker *g, int unit, int xi, int yi) {
  TexU *t = &g->tu[unit];
  bool bx, by;
  int x = wrap_coord(xi, t->w, t->ws, &bx), y = wrap_coord(yi, t->h, t->wt, &by);
  if (bx || by) return t->border;
  return tex_texel_in(t, x, y);
}

static C8 tex_sample(Worker *g, int unit, float u, float v) {
  TexU *t = &g->tu[unit];
  if (!t->w || !t->h) { C8 z = {0, 0, 0, 255}; return z; }
  float fu = u * (float)t->w, fv = v * (float)t->h;
  if (!t->linear) return c8_from(tex_texel(g, unit, f2i(floorf(fu)), f2i(floorf(fv))));
  fu -= 0.5f; fv -= 0.5f;
  int x0 = f2i(floorf(fu)), y0 = f2i(floorf(fv));
  float tx = fu - (float)x0, ty = fv - (float)y0;
  C8 c[4];
  if (x0 >= 0 && y0 >= 0 && x0 + 1 < t->w && y0 + 1 < t->h) { /* os quatro vizinhos estão dentro da imagem: o modo de repetição não muda nada */
    c[0] = c8_from(tex_texel_in(t, x0, y0)); c[1] = c8_from(tex_texel_in(t, x0 + 1, y0)); c[2] = c8_from(tex_texel_in(t, x0, y0 + 1)); c[3] = c8_from(tex_texel_in(t, x0 + 1, y0 + 1));
  } else {
    c[0] = c8_from(tex_texel(g, unit, x0, y0)); c[1] = c8_from(tex_texel(g, unit, x0 + 1, y0)); c[2] = c8_from(tex_texel(g, unit, x0, y0 + 1)); c[3] = c8_from(tex_texel(g, unit, x0 + 1, y0 + 1));
  }
  float wt[4] = {(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty};
  float r = 0, gg = 0, b = 0, a = 0;
  for (int i = 0; i < 4; i++) { r += c[i].r * wt[i]; gg += c[i].g * wt[i]; b += c[i].b * wt[i]; a += c[i].a * wt[i]; }
  C8 o = {f2u8(r + 0.5f), f2u8(gg + 0.5f), f2u8(b + 0.5f), f2u8(a + 0.5f)};
  return o;
}

#define DIV255(x) (((x) + 1 + ((x) >> 8)) >> 8) /* x / 255 exato para 0 <= x <= 65025 */

static inline C8 op_rgb(C8 c, int op) { /* operando de cor: devolve r, g, b já transformados (o alfa fica de fora) */
  C8 o = c;
  switch (op) {
  case 0: break;
  case 1: o.r = (uint8_t)(255 - c.r); o.g = (uint8_t)(255 - c.g); o.b = (uint8_t)(255 - c.b); break;
  case 2: o.r = o.g = o.b = c.a; break;
  case 3: o.r = o.g = o.b = (uint8_t)(255 - c.a); break;
  case 4: o.g = o.b = c.r; break;
  case 5: o.r = o.g = o.b = (uint8_t)(255 - c.r); break;
  case 8: o.r = o.b = c.g; break;
  case 9: o.r = o.g = o.b = (uint8_t)(255 - c.g); break;
  case 12: o.r = o.g = c.b; break;
  case 13: o.r = o.g = o.b = (uint8_t)(255 - c.b); break;
  default: break;
  }
  return o;
}
static inline int op_a(C8 c, int op) {
  switch (op) { case 0: return c.a; case 1: return 255 - c.a; case 2: return c.r; case 3: return 255 - c.r; case 4: return c.g; case 5: return 255 - c.g; case 6: return c.b; case 7: return 255 - c.b; default: return c.a; }
}

static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }

/* combina um canal: `x0..x2` são os três operandos; devolve o resultado antes da escala */
static inline int tev_comb(int op, int x0, int x1, int x2) {
  switch (op) {
  case 0: return x0;
  case 1: { int p = x0 * x1; return DIV255(p); }
  case 2: return imin(x0 + x1, 255);
  case 3: return imax(imin(x0 + x1 - 128, 255), 0);
  case 4: { int p = x0 * x2 + x1 * (255 - x2); return DIV255(p); }
  case 5: return imax(x0 - x1, 0);
  case 8: { int p = x0 * x1; return imin(DIV255(p) + x2, 255); }
  case 9: { int p = imin(x0 + x1, 255) * x2; return imin(DIV255(p), 255); }
  default: return x0;
  }
}

/* diagnóstico (rastro do pixel de teste): onde a amostra (u, v) da unidade cai e o que o bloco ETC1 daquele texel contém */
static void tex_debug(const N3DS *n, Worker *wk, int unit, float u, float v) {
  const TexU *t = &wk->tu[unit];
  if (!t->base) { fprintf(stderr, "[tex] unidade %d sem base", unit); fputc(10, stderr); return; }
  bool bx, by;
  int x = wrap_coord(f2i(floorf(u * (float)t->w)), t->w, t->ws, &bx), y = wrap_coord(f2i(floorf(v * (float)t->h)), t->h, t->wt, &by);
  uint32_t ry = (uint32_t)(t->h - 1 - y), tile = (ry >> 3) * (((uint32_t)t->w + 7) >> 3) + ((uint32_t)x >> 3), bi = ((ry >> 2) & 1) * 2 + (((uint32_t)x >> 2) & 1);
  const uint8_t *blk = t->base + (tile * 4 + bi) * (t->fmt == 0xD ? 16 : 8);
  long dv = (long)(t->base - n->vram), df = (long)(t->base - n->fcram);
  fprintf(stderr, "[tex] unidade %d fmt=%X %dx%d ws=%d wt=%d linear=%d base=%s+%lX texel(%d,%d) borda=%d ry=%u tile=%u bloco=%u bytes=%02X%02X%02X%02X%02X%02X%02X%02X cor=%08X", unit, t->fmt, t->w, t->h, t->ws, t->wt, t->linear ? 1 : 0,
          dv >= 0 && dv < (long)VRAM_SIZE ? "VRAM" : df >= 0 && df < (long)FCRAM_SIZE ? "FCRAM" : "?", dv >= 0 && dv < (long)VRAM_SIZE ? dv : df, x, y, bx || by, ry, tile, bi, blk[0], blk[1], blk[2], blk[3], blk[4], blk[5], blk[6], blk[7], tex_fetch((TexU *)t, (uint32_t)x, ry));
  fputc(10, stderr);
}

/* combinadores: devolve a cor do fragmento */
static C8 run_tev(Pica *g, Worker *wk, const float *u0, const float *u1, const float *u2, C8 primary, C8 pfrag, C8 secondary) {
  if (g->tev_fast == 3) return primary;
  if (g->tev_fast == 1) return tex_sample(wk, 0, u0[0], u0[1]);
  if (g->tev_fast == 2) {
    C8 t = tex_sample(wk, 0, u0[0], u0[1]);
    int r = t.r * primary.r, gg = t.g * primary.g, b = t.b * primary.b, a = t.a * primary.a;
    C8 o = {(uint8_t)DIV255(r), (uint8_t)DIV255(gg), (uint8_t)DIV255(b), (uint8_t)DIV255(a)};
    return o;
  }
  C8 sv[7]; /* 0 primária, 1 primária do fragmento, 2 secundária, 3 a 6 as texturas; 0xD é o buffer, 0xE a constante do estágio, e os demais seletores valem o resultado anterior */
  sv[0] = primary;
  sv[1] = pfrag;                    /* cor primária do fragmento: a difusa da iluminação, ou a do vértice com a iluminação desligada */
  sv[2] = secondary;
  C8 black = {0, 0, 0, 255};
  sv[3] = sv[4] = sv[5] = sv[6] = black;
  if (g->tex_used & 1) { sv[3] = sv[6] = tex_sample(wk, 0, u0[0], u0[1]); }
  if (g->tex_used & 2) sv[4] = tex_sample(wk, 1, u1[0], u1[1]);
  if (g->tex_used & 4) sv[5] = tex_sample(wk, 2, u2[0], u2[1]);
  C8 prev = {0, 0, 0, 0}, buf = c8_from(g->regs[0xFD]), kc;
  /* o seletor vira um ponteiro (só os do estágio são lidos); seletores sem uso, 7 a 12 e 0xF, valem o anterior */
#define SRC(sel) ((sel) <= 6 ? &sv[sel] : (sel) == 0xD ? &buf : (sel) == 0xE ? &kc : &prev)
  for (int st = 0; st < 6; st++) {
    if (g->tev_skip[st]) continue;
    const TevCfg *t = &g->tev[st];
    kc.r = t->cst[0]; kc.g = t->cst[1]; kc.b = t->cst[2]; kc.a = t->cst[3];
    C8 srcs[3];
    for (int i = 0; i < 3; i++) {
      const C8 *rc = SRC(t->rs[i]), *ac = SRC(t->as[i]);
      srcs[i] = t->ro[i] ? op_rgb(*rc, t->ro[i]) : *rc;
      srcs[i].a = t->ao[i] ? (uint8_t)op_a(*ac, t->ao[i]) : ac->a;
    }
    int rop = t->rop, aop = t->aop, rs = t->rscale, as = t->ascale;
    C8 out;
    if (rop == 6 || rop == 7) { /* produto escalar de cor, de 3 componentes */
      int d = ((srcs[0].r * 2 - 255) * (srcs[1].r * 2 - 255) + (srcs[0].g * 2 - 255) * (srcs[1].g * 2 - 255) + (srcs[0].b * 2 - 255) * (srcs[1].b * 2 - 255)) / 255;
      d = imax(0, imin(255, d));
      out.r = out.g = out.b = (uint8_t)d;
      out.a = (uint8_t)d;
    } else {
      out.r = (uint8_t)imin(255, tev_comb(rop, srcs[0].r, srcs[1].r, srcs[2].r) << rs);
      out.g = (uint8_t)imin(255, tev_comb(rop, srcs[0].g, srcs[1].g, srcs[2].g) << rs);
      out.b = (uint8_t)imin(255, tev_comb(rop, srcs[0].b, srcs[1].b, srcs[2].b) << rs);
    }
    if (rop != 7) out.a = (uint8_t)imin(255, tev_comb(aop == 6 || aop == 7 ? 0 : aop, srcs[0].a, srcs[1].a, srcs[2].a) << as);
    if (t->updc) { buf.r = out.r; buf.g = out.g; buf.b = out.b; }
    if (t->upda) buf.a = out.a;
    prev = out;
  }
#undef SRC
  return prev;
}

/* ---- framebuffer */
static bool cmp_func(int f, uint32_t a, uint32_t b) {
  switch (f) { case 0: return false; case 1: return true; case 2: return a == b; case 3: return a != b; case 4: return a < b; case 5: return a <= b; case 6: return a > b; default: return a >= b; }
}

static uint32_t fb_index(uint32_t x, uint32_t y, uint32_t w) { return (y >> 3) * (w >> 3) * 64 + (x >> 3) * 64 + morton8(x, y); }

static int blend_factor(int f, C8 s, C8 d, C8 k, int ch) { /* ch: 0 r, 1 g, 2 b, 3 a */
  int sv = ch == 0 ? s.r : ch == 1 ? s.g : ch == 2 ? s.b : s.a, dv = ch == 0 ? d.r : ch == 1 ? d.g : ch == 2 ? d.b : d.a, kv = ch == 0 ? k.r : ch == 1 ? k.g : ch == 2 ? k.b : k.a;
  switch (f) {
  case 0: return 0; case 1: return 255; case 2: return sv; case 3: return 255 - sv; case 4: return dv; case 5: return 255 - dv;
  case 6: return s.a; case 7: return 255 - s.a; case 8: return d.a; case 9: return 255 - d.a;
  case 10: return kv; case 11: return 255 - kv; case 12: return k.a; case 13: return 255 - k.a;
  case 14: return ch == 3 ? 255 : imin(s.a, 255 - d.a);
  default: return 255;
  }
}

static int blend_eq(int eq, int s, int sf, int d, int df) {
  int a = s * sf / 255, b = d * df / 255;
  switch (eq) { case 0: return imin(255, a + b); case 1: return imax(0, a - b); case 2: return imax(0, b - a); case 3: return imin(s, d); case 4: return imax(s, d); default: return imin(255, a + b); }
}

static uint32_t logic_op(int op, uint32_t s, uint32_t d) {
  switch (op) {
  case 0: return 0; case 1: return s & d; case 2: return s & ~d; case 3: return s; case 4: return 0xFFFFFFFFu; case 5: return ~s; case 6: return d; case 7: return ~d;
  case 8: return ~(s & d); case 9: return s | d; case 10: return ~(s | d); case 11: return s ^ d; case 12: return ~(s ^ d); case 13: return ~s & d; case 14: return s | ~d; default: return ~s | d;
  }
}

typedef struct { uint8_t *color, *depth; uint32_t w, h; int cfmt, dfmt, cbytes; bool flip; } FB;

/* guarda o intervalo de VRAM física de um alvo de renderização (cor ou profundidade) */
static void rt_note(Pica *g, uint32_t lo, uint32_t len) {
  if (lo < 0x18000000u || lo >= 0x18000000u + VRAM_SIZE || !len) return;
  for (int i = 0; i < g->rt_n; i++) if (g->rt_lo[i] == lo) { if (lo + len > g->rt_hi[i]) g->rt_hi[i] = lo + len; return; }
  int i = g->rt_n < 16 ? g->rt_n++ : 0; /* cheio: recomeça pelo primeiro */
  g->rt_lo[i] = lo;
  g->rt_hi[i] = lo + len;
}

static bool fb_setup(N3DS *n, Pica *g, FB *f) {
  uint32_t dim = g->regs[0x11E];
  f->w = dim & 0x7FF; f->h = ((dim >> 12) & 0x3FF) + 1;
  f->cfmt = (int)((g->regs[0x117] >> 16) & 7);
  f->dfmt = (int)(g->regs[0x116] & 3);
  f->cbytes = f->cfmt == 0 ? 4 : f->cfmt == 1 ? 3 : 2; /* RGBA8, RGB8 (B, G, R) e os de 16 bits */
  f->flip = (dim >> 24) & 1; /* com o bit ligado a imagem fica de cabeça para baixo na memória: a linha 0 da tela é a última do buffer (as telas) */
  uint32_t cl = (g->regs[0x11D] & 0x0FFFFFFF) << 3, dl = (g->regs[0x11C] & 0x0FFFFFFF) << 3;
  f->color = phys_raw(n, cl, f->w * f->h * f->cbytes);
  int dbytes = f->dfmt == 0 ? 2 : f->dfmt == 2 ? 3 : 4;
  f->depth = phys_raw(n, dl, f->w * f->h * dbytes);
  rt_note(g, cl, f->w * f->h * (uint32_t)f->cbytes);
  rt_note(g, dl, f->w * f->h * (uint32_t)dbytes);
  return f->w && f->h && f->color;
}

static uint32_t fb_read_color(const FB *f, uint32_t x, uint32_t y) {
  if (f->flip) y = f->h - 1 - y;
  const uint8_t *p = f->color + (size_t)fb_index(x, y, f->w) * f->cbytes;
  if (f->cfmt == 0) return p[3] | (p[2] << 8) | (p[1] << 16) | ((uint32_t)p[0] << 24);
  if (f->cfmt == 1) return p[2] | (p[1] << 8) | (p[0] << 16) | 0xFF000000u;
  uint32_t v = p[0] | (p[1] << 8), r, g, b, a = 255;
  if (f->cfmt == 2) { r = (v >> 11) & 31; g = (v >> 6) & 31; b = (v >> 1) & 31; a = (v & 1) * 255; r = r << 3 | r >> 2; g = g << 3 | g >> 2; b = b << 3 | b >> 2; }
  else if (f->cfmt == 3) { r = (v >> 11) & 31; g = (v >> 5) & 63; b = v & 31; r = r << 3 | r >> 2; g = g << 2 | g >> 4; b = b << 3 | b >> 2; }
  else { r = ((v >> 12) & 15) * 17; g = ((v >> 8) & 15) * 17; b = ((v >> 4) & 15) * 17; a = (v & 15) * 17; }
  return r | (g << 8) | (b << 16) | (a << 24);
}

static void fb_write_color(const FB *f, uint32_t x, uint32_t y, uint32_t c) {
  if (f->flip) y = f->h - 1 - y;
  uint8_t *p = f->color + (size_t)fb_index(x, y, f->w) * f->cbytes;
  uint32_t r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255, a = c >> 24;
  if (f->cfmt == 0) { p[3] = (uint8_t)r; p[2] = (uint8_t)g; p[1] = (uint8_t)b; p[0] = (uint8_t)a; return; }
  if (f->cfmt == 1) { p[2] = (uint8_t)r; p[1] = (uint8_t)g; p[0] = (uint8_t)b; return; }
  uint32_t v;
  if (f->cfmt == 2) v = ((r >> 3) << 11) | ((g >> 3) << 6) | ((b >> 3) << 1) | (a >> 7);
  else if (f->cfmt == 3) v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
  else v = ((r >> 4) << 12) | ((g >> 4) << 8) | ((b >> 4) << 4) | (a >> 4);
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
}

static uint32_t fb_read_depth(const FB *f, uint32_t x, uint32_t y, uint8_t *stencil) {
  if (f->flip) y = f->h - 1 - y;
  if (!f->depth) { *stencil = 0; return 0; }
  size_t i = fb_index(x, y, f->w);
  if (f->dfmt == 0) { const uint8_t *p = f->depth + i * 2; *stencil = 0; return (uint32_t)(p[0] | (p[1] << 8)) << 8; } /* em 24 bits, como o valor do fragmento (depth_to_int): sem replicar os bits, para a mesma profundidade comparar igual */
  if (f->dfmt == 2) { const uint8_t *p = f->depth + i * 3; *stencil = 0; return p[0] | (p[1] << 8) | (p[2] << 16); }
  const uint8_t *p = f->depth + i * 4; *stencil = p[3]; return p[0] | (p[1] << 8) | (p[2] << 16);
}
static void fb_write_depth(const FB *f, uint32_t x, uint32_t y, uint32_t d, uint8_t st, bool wd, bool ws) {
  if (f->flip) y = f->h - 1 - y;
  if (!f->depth) return;
  size_t i = fb_index(x, y, f->w);
  if (f->dfmt == 0) { if (wd) { uint8_t *p = f->depth + i * 2; uint32_t v = d >> 8; p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); } return; }
  if (f->dfmt == 2) { if (wd) { uint8_t *p = f->depth + i * 3; p[0] = (uint8_t)d; p[1] = (uint8_t)(d >> 8); p[2] = (uint8_t)(d >> 16); } return; }
  uint8_t *p = f->depth + i * 4;
  if (wd) { p[0] = (uint8_t)d; p[1] = (uint8_t)(d >> 8); p[2] = (uint8_t)(d >> 16); }
  if (ws) p[3] = st;
}

static uint32_t depth_to_int(const FB *f, float z) {
  if (!(z > 0)) z = 0; /* inclui NaN */
  if (z > 1) z = 1;
  return f->dfmt == 0 ? (uint32_t)(z * 65535.0f + 0.5f) << 8 : (uint32_t)(z * 16777215.0f + 0.5f);
}

static int stencil_op_apply(int op, int v, int ref) {
  switch (op) { case 0: return v; case 1: return 0; case 2: return ref; case 3: return imin(255, v + 1); case 4: return imax(0, v - 1); case 5: return ~v & 255; case 6: return (v + 1) & 255; default: return (v - 1) & 255; }
}

/* a máscara de escrita do buffer de estêncil (bits 8 a 15 do registrador do teste de estêncil): só os bits dela mudam */
static uint8_t sten_mask(int old, int nw, uint32_t st) {
  int m = (int)((st >> 8) & 255);
  return (uint8_t)((nw & m) | (old & ~m & 255));
}

static void shade_fragment(N3DS *n, Pica *g, Worker *wk, const FB *fb, int x, int y, const SV *a, const SV *b, const SV *c, float l0, float l1, float l2, float depth) {
  /* interpolação com correção de perspectiva: os pesos usam 1/w de cada vértice */
  float p0 = l0 * a->w, p1 = l1 * b->w, p2 = l2 * c->w, s = p0 + p1 + p2;
  if (s == 0) return;
  float is = 1.0f / s;
  p0 *= is; p1 *= is; p2 *= is;
#define LERP(f) (p0 * a->f + p1 * b->f + p2 * c->f)
  /* só o que o combinador lê é interpolado: o atalho 1 (só a textura 0) não usa a cor, o 3 (só a cor) não usa textura e o caso geral só as unidades de textura em uso */
  const int fast = g->tev_fast;
  const bool need_col = fast != 1, need_t0 = fast == 1 || fast == 2 || (fast == 0 && (g->tex_used & 1)), need_t1 = fast == 0 && (g->tex_used & 2), need_t2 = fast == 0 && (g->tex_used & 4);
  float col[4] = {0, 0, 0, 0}, t0[2] = {0, 0}, t1[2] = {0, 0}, t2[2] = {0, 0};
  if (need_col) { col[0] = LERP(col[0]); col[1] = LERP(col[1]); col[2] = LERP(col[2]); col[3] = LERP(col[3]); }
  if (need_t0) { t0[0] = LERP(tc[0][0]); t0[1] = LERP(tc[0][1]); }
  if (need_t1) { t1[0] = LERP(tc[1][0]); t1[1] = LERP(tc[1][1]); }
  if (need_t2) { t2[0] = LERP(tc[2][0]); t2[1] = LERP(tc[2][1]); }
  float lq[4], lv[3];
  if (g->light_on) { for (int k = 0; k < 4; k++) lq[k] = LERP(quat[k]); for (int k = 0; k < 3; k++) lv[k] = LERP(view[k]); }
#undef LERP
  C8 primary = {0, 0, 0, 0};
  if (need_col) primary = (C8){(uint8_t)(fminf(fmaxf(col[0], 0), 1) * 255 + 0.5f), (uint8_t)(fminf(fmaxf(col[1], 0), 1) * 255 + 0.5f), (uint8_t)(fminf(fmaxf(col[2], 0), 1) * 255 + 0.5f), (uint8_t)(fminf(fmaxf(col[3], 0), 1) * 255 + 0.5f)};
  C8 secondary = {0, 0, 0, 0}, pfrag = primary;
  if (g->light_on) {
    uint8_t lo[8];
    pica_light_frag(g, lq, lv, lo);
    pfrag = (C8){lo[0], lo[1], lo[2], lo[3]};
    secondary = (C8){lo[4], lo[5], lo[6], lo[7]};
  }
  C8 frag = run_tev(g, wk, t0, t1, t2, primary, pfrag, secondary);
  if (n->trace_gpu && x == 100 && y == 100 && (g->tex_used & 1)) tex_debug(n, wk, 0, t0[0], t0[1]);
  if (n->trace_gpu && x == 100 && y == 100) fprintf(stderr, "[frag] uv0=(%g %g) texel0=%08X pfrag=%02X%02X%02X%02X sec=%02X%02X%02X%02X primario=%02X%02X%02X%02X frag=%02X%02X%02X%02X cfg80=%08X tev0=%08X,%08X,%08X blend=%08X,%08X dcm=%08X tex0 dim=%08X param=%08X addr=%08X fmt=%08X", t0[0], t0[1], (g->tex_used & 1) ? (unsigned)tex_sample(wk, 0, t0[0], t0[1]).r : 0u, pfrag.r, pfrag.g, pfrag.b, pfrag.a, secondary.r, secondary.g, secondary.b, secondary.a, primary.r, primary.g, primary.b, primary.a, frag.r, frag.g, frag.b, frag.a, g->regs[0x80], g->regs[0xC0], g->regs[0xC1], g->regs[0xC2], g->regs[0x100], g->regs[0x101], g->regs[0x107], g->regs[0x82], g->regs[0x83], g->regs[0x85], g->regs[0x8E]), fputc(10, stderr);
  /* teste de alfa */
  uint32_t at = g->regs[0x104];
  if (at & 1) { if (!cmp_func((int)((at >> 4) & 7), frag.a, (at >> 8) & 255)) return; }
  uint32_t dcm = g->regs[0x107];
  /* estêncil */
  uint32_t st = g->regs[0x105];
  bool sten_on = (st & 1) && fb->dfmt == 3;
  bool wdepth = ((dcm >> 12) & 1) && (g->regs[0x115] & 2);
  /* a profundidade só é lida com teste de profundidade ou de estêncil ligado e só é convertida se vai ser comparada ou escrita (a interface da tela de baixo não usa nenhum dos dois) */
  uint8_t sold = 0;
  uint32_t dold = (dcm & 1) || sten_on ? fb_read_depth(fb, (uint32_t)x, (uint32_t)y, &sold) : 0;
  uint32_t dnew = (dcm & 1) || wdepth ? depth_to_int(fb, depth) : 0;
  bool spass = true;
  if (sten_on) spass = cmp_func((int)((st >> 4) & 7), ((st >> 16) & 255) & ((st >> 24) & 255), sold & ((st >> 24) & 255));
  uint32_t so = g->regs[0x106];
  if (sten_on && !spass) { fb_write_depth(fb, (uint32_t)x, (uint32_t)y, 0, sten_mask(sold, stencil_op_apply((int)(so & 7), sold, (int)((st >> 16) & 255)), st), false, true); return; }
  bool dpass = true;
  if (dcm & 1) dpass = cmp_func((int)((dcm >> 4) & 7), dnew, dold);
  if (sten_on && !dpass) { fb_write_depth(fb, (uint32_t)x, (uint32_t)y, 0, sten_mask(sold, stencil_op_apply((int)((so >> 4) & 7), sold, (int)((st >> 16) & 255)), st), false, true); return; }
  if (!dpass) return;
  bool wsten = sten_on && (g->regs[0x115] & 1);
  if (wdepth || wsten) fb_write_depth(fb, (uint32_t)x, (uint32_t)y, dnew, sten_on ? sten_mask(sold, stencil_op_apply((int)((so >> 8) & 7), sold, (int)((st >> 16) & 255)), st) : sold, wdepth, wsten);
  if ((g->regs[0x113] & 0xF) == 0) return;
  if (g->blend_std && ((g->regs[0x107] >> 8) & 15) == 15) { /* mistura padrão com a máscara de cor cheia */
    if (frag.a == 0) { wk->frags++; return; }  /* transparente: o pixel não muda (a profundidade já foi escrita acima) */
    if (frag.a == 255) { fb_write_color(fb, (uint32_t)x, (uint32_t)y, frag.r | (frag.g << 8) | (frag.b << 16) | 0xFF000000u); wk->frags++; return; }
    { /* alfa parcial: a mesma conta do caminho geral (soma de s*a/255 e d*(255-a)/255 em cada canal), sem os fatores e a equação decididos a cada canal */
      C8 dd = c8_from(fb_read_color(fb, (uint32_t)x, (uint32_t)y));
      int sa = frag.a, da = 255 - sa;
      fb_write_color(fb, (uint32_t)x, (uint32_t)y, (uint32_t)imin(255, frag.r * sa / 255 + dd.r * da / 255) | ((uint32_t)imin(255, frag.g * sa / 255 + dd.g * da / 255) << 8) |
                                                  ((uint32_t)imin(255, frag.b * sa / 255 + dd.b * da / 255) << 16) | ((uint32_t)imin(255, frag.a * sa / 255 + dd.a * da / 255) << 24));
      wk->frags++;
      return;
    }
  }
  uint32_t dst = fb_read_color(fb, (uint32_t)x, (uint32_t)y);
  C8 d = c8_from(dst), o;
  if ((g->regs[0x100] >> 8) & 1) {
    uint32_t bf = g->regs[0x101];
    C8 k = c8_from(g->regs[0x103]);
    int sfr = (int)((bf >> 16) & 15), dfr = (int)((bf >> 20) & 15), sfa = (int)((bf >> 24) & 15), dfa = (int)((bf >> 28) & 15), er = (int)(bf & 7), ea = (int)((bf >> 8) & 7);
    int ch_s[4] = {frag.r, frag.g, frag.b, frag.a}, ch_d[4] = {d.r, d.g, d.b, d.a}, res[4];
    for (int i = 0; i < 4; i++) {
      int sf = blend_factor(i == 3 ? sfa : sfr, frag, d, k, i), df = blend_factor(i == 3 ? dfa : dfr, frag, d, k, i);
      res[i] = blend_eq(i == 3 ? ea : er, ch_s[i], sf, ch_d[i], df);
    }
    o.r = (uint8_t)res[0]; o.g = (uint8_t)res[1]; o.b = (uint8_t)res[2]; o.a = (uint8_t)res[3];
  } else {
    uint32_t sc = frag.r | (frag.g << 8) | (frag.b << 16) | ((uint32_t)frag.a << 24);
    o = c8_from(logic_op((int)(g->regs[0x102] & 15), sc, dst));
  }
  uint32_t outc = o.r | (o.g << 8) | (o.b << 16) | ((uint32_t)o.a << 24);
  if (!((dcm >> 8) & 1)) outc = (outc & ~0xFFu) | (dst & 0xFF);
  if (!((dcm >> 9) & 1)) outc = (outc & ~0xFF00u) | (dst & 0xFF00);
  if (!((dcm >> 10) & 1)) outc = (outc & ~0xFF0000u) | (dst & 0xFF0000);
  if (!((dcm >> 11) & 1)) outc = (outc & 0x00FFFFFFu) | (dst & 0xFF000000u);
  fb_write_color(fb, (uint32_t)x, (uint32_t)y, outc);
  wk->frags++;
}

static float edge(float ax, float ay, float bx, float by, float px, float py) { return (px - ax) * (by - ay) - (py - ay) * (bx - ax); }

static void raster_triangle(N3DS *n, Pica *g, Worker *wk, const FB *fb, const SV *a, const SV *b, const SV *c, int band_y0, int band_y1) {
  float area = edge(a->x, a->y, b->x, b->y, c->x, c->y);
  if (area == 0 || area != area) return; /* sem área, ou com coordenada NaN: nada a desenhar */
  int cull = (int)(g->regs[0x040] & 3);
  /* edge() devolve o NEGATIVO do produto vetorial (b-a)x(c-a): area > 0 é sentido HORÁRIO com y para cima. 1 = manter horário, 2 = manter anti-horário
   * (medido: com os sentidos ao contrário todo modelo 3D com culling sumia e só ficavam as peças sem culling, como a bola e os logotipos) */
  if (cull == 1 && area < 0) return;
  if (cull == 2 && area > 0) return;
  float minx = fminf(a->x, fminf(b->x, c->x)), maxx = fmaxf(a->x, fmaxf(b->x, c->x)), miny = fminf(a->y, fminf(b->y, c->y)), maxy = fmaxf(a->y, fmaxf(b->y, c->y));
  int x0 = f2i(floorf(minx)), x1 = f2i(ceilf(maxx)), y0 = f2i(floorf(miny)), y1 = f2i(ceilf(maxy));
  int sx0 = 0, sy0 = 0, sx1 = (int)fb->w - 1, sy1 = (int)fb->h - 1;
  if ((g->regs[0x065] & 3) == 3) {
    sx0 = (int)(g->regs[0x066] & 0x3FF); sy0 = (int)((g->regs[0x066] >> 16) & 0x3FF); sx1 = (int)(g->regs[0x067] & 0x3FF); sy1 = (int)((g->regs[0x067] >> 16) & 0x3FF);
    if (sx1 > (int)fb->w - 1) sx1 = (int)fb->w - 1;
    if (sy1 > (int)fb->h - 1) sy1 = (int)fb->h - 1;
  }
  bool excl = (g->regs[0x065] & 3) == 1; /* recorte "só fora": o retângulo, com os cantos incluídos, não é desenhado */
  int ex0 = (int)(g->regs[0x066] & 0x3FF), ey0 = (int)((g->regs[0x066] >> 16) & 0x3FF), ex1 = (int)(g->regs[0x067] & 0x3FF), ey1 = (int)((g->regs[0x067] >> 16) & 0x3FF);
  if (x0 < sx0) x0 = sx0;
  if (y0 < sy0) y0 = sy0;
  if (x1 > sx1) x1 = sx1;
  if (y1 > sy1) y1 = sy1;
  if (y0 < band_y0) y0 = band_y0;
  if (y1 > band_y1 - 1) y1 = band_y1 - 1;
  if (y0 > y1) return;
  float inv = 1.0f / area;
  if (n->trace_gpu) fprintf(stderr, "[tri] (%.1f,%.1f) (%.1f,%.1f) (%.1f,%.1f) z=%.3f,%.3f,%.3f", a->x, a->y, b->x, b->y, c->x, c->y, a->z, b->z, c->z), fputc(10, stderr);
  /* as três funções de aresta são lineares em (x, y): um passo por pixel e um por linha */
  float dx0 = c->y - b->y, dx1 = a->y - c->y, dx2 = b->y - a->y;
  /* regra de cobertura: o pixel cujo centro cai exatamente sobre uma aresta fica com um só dos dois triângulos que a compartilham, o que "possui" a aresta (a direção dela, com o sinal
   * trocado nos triângulos de sentido contrário, aponta para baixo, ou é horizontal e aponta para a direita); sem isso a diagonal de um quadrado era misturada duas vezes */
  float sg = area > 0 ? 1.0f : -1.0f;
  #define OWNS(dxv, dyv) (sg * (dyv) > 0 || (sg * (dyv) == 0 && sg * (dxv) > 0))
  bool own0 = OWNS(c->x - b->x, c->y - b->y), own1 = OWNS(a->x - c->x, a->y - c->y), own2 = OWNS(b->x - a->x, b->y - a->y);
  #undef OWNS
  for (int y = y0; y <= y1; y++) {
    float px = (float)x0 + 0.5f, py = (float)y + 0.5f;
    float e0 = edge(b->x, b->y, c->x, c->y, px, py), e1 = edge(c->x, c->y, a->x, a->y, px, py), e2 = edge(a->x, a->y, b->x, b->y, px, py);
    bool seen = false;
    for (int x = x0; x <= x1; x++, e0 += dx0, e1 += dx1, e2 += dx2) {
      float w0 = e0 * inv, w1 = e1 * inv, w2 = e2 * inv;
      if (w0 < 0 || w1 < 0 || w2 < 0 || (w0 == 0 && !own0) || (w1 == 0 && !own1) || (w2 == 0 && !own2)) { if (seen) break; continue; } /* o triângulo é convexo: saiu, a linha acabou */
      seen = true;
      if (excl && x >= ex0 && x <= ex1 && y >= ey0 && y <= ey1) continue;
      float z = w0 * a->z + w1 * b->z + w2 * c->z;
      shade_fragment(n, g, wk, fb, x, y, a, b, c, w0, w1, w2, z);
    }
  }
}

typedef struct { SV v[3]; } Tri;

/* rasteriza os triângulos acumulados do desenho, uma faixa de linhas por thread (cada pixel só é tocado por uma thread, na ordem dos triângulos) */
typedef struct { N3DS *n; Pica *g; const FB *fb; int bands, edge[PICA_MAX_WORKERS + 1]; } RasterJob; /* a faixa i vai das linhas edge[i] a edge[i + 1] - 1 */

static void raster_band(void *p, int i) {
  RasterJob *j = p;
  Worker *w = &j->g->wk[i];
  uint64_t b0 = j->n->clock_ns ? j->n->clock_ns() : 0;
  worker_prepare(w, j->g);
  int y0 = j->edge[i], y1 = j->edge[i + 1];
  const Tri *t = j->g->tris;
  for (uint32_t k = 0; k < j->g->ntris; k++) raster_triangle(j->n, j->g, w, j->fb, &t[k].v[0], &t[k].v[1], &t[k].v[2], y0, y1);
  if (j->n->clock_ns) w->ns = j->n->clock_ns() - b0;
}

enum { RASTER_AREA_PER_BAND = 4096 }; /* área de caixas (pixels) por faixa: abaixo disso acordar e esperar uma thread custa mais do que ela rasteriza */

static void raster_flush(N3DS *n, Pica *g, const FB *fb) {
  if (!g->ntris) return;
  /* as linhas que os triângulos podem tocar e uma estimativa do trabalho (a soma das áreas das caixas): um desenho pequeno roda na thread do motor, sem acordar o pool,
   * e os maiores dividem só as linhas que importam (o alvo do X tem 512 linhas e cada tela usa só parte delas) */
  const Tri *t = g->tris;
  float lo = (float)fb->h, hi = -1, area = 0, fw = (float)fb->w, fh = (float)fb->h;
  for (uint32_t k = 0; k < g->ntris; k++) {
    const SV *a = &t[k].v[0], *b = &t[k].v[1], *c = &t[k].v[2];
    float y0 = fminf(a->y, fminf(b->y, c->y)), y1 = fmaxf(a->y, fmaxf(b->y, c->y)), x0 = fminf(a->x, fminf(b->x, c->x)), x1 = fmaxf(a->x, fmaxf(b->x, c->x));
    if (!(y0 == y0 && y1 == y1 && x0 == x0 && x1 == x1)) continue; /* coordenada NaN: o raster_triangle descarta */
    y0 = fmaxf(y0, 0); y1 = fminf(y1, fh); x0 = fmaxf(x0, 0); x1 = fminf(x1, fw);
    if (y1 < y0 || x1 < x0) continue;
    if (y0 < lo) lo = y0;
    if (y1 > hi) hi = y1;
    area += (x1 - x0 + 1) * (y1 - y0 + 1);
  }
  int ylo = (int)floorf(lo), yhi = (int)ceilf(hi) + 1; /* as linhas de floor(miny) a ceil(maxy), inclusive */
  if (ylo < 0) ylo = 0;
  if (yhi > (int)fb->h) yhi = (int)fb->h;
  int rows = yhi - ylo;
  if (rows <= 0) { g->ntris = 0; return; }
  int bands = n->parallel_for && n->nthreads > 1 ? n->nthreads : 1;
  if (bands > PICA_MAX_WORKERS) bands = PICA_MAX_WORKERS;
  int by_area = (int)(area / RASTER_AREA_PER_BAND);
  if (by_area < bands) bands = by_area < 1 ? 1 : by_area;
  if (rows / 16 < bands) bands = rows / 16 < 1 ? 1 : rows / 16;
  RasterJob job = {n, g, fb, bands, {0}};
  job.edge[0] = ylo;
  job.edge[bands] = yhi;
  float *rw = bands > 1 ? calloc((size_t)rows, sizeof *rw) : NULL;
  if (rw) {
    /* as faixas não têm o mesmo número de linhas e sim o mesmo trabalho estimado: o custo de cada linha é a largura das caixas dos triângulos que a cruzam (botões e ícones
     * ocupam só parte da tela, e com faixas iguais a mais lenta ditava o tempo do desenho: a soma das faixas era 158 ms e a da mais lenta de cada desenho, 33 ms, no mundo do X) */
    float total = 0;
    for (uint32_t k = 0; k < g->ntris; k++) {
      const SV *a = &t[k].v[0], *b = &t[k].v[1], *c = &t[k].v[2];
      float y0 = fminf(a->y, fminf(b->y, c->y)), y1 = fmaxf(a->y, fmaxf(b->y, c->y)), x0 = fminf(a->x, fminf(b->x, c->x)), x1 = fmaxf(a->x, fmaxf(b->x, c->x));
      if (!(y0 == y0 && y1 == y1 && x0 == x0 && x1 == x1)) continue;
      x0 = fmaxf(x0, 0); x1 = fminf(x1, fw);
      if (x1 < x0) continue;
      int r0 = (int)floorf(fmaxf(y0, (float)ylo)) - ylo, r1 = (int)ceilf(fminf(y1, (float)(yhi - 1))) - ylo;
      for (int r = r0 < 0 ? 0 : r0; r <= r1 && r < rows; r++) { rw[r] += x1 - x0 + 1; total += x1 - x0 + 1; }
    }
    float acc = 0;
    int r = 0;
    for (int i = 1; i < bands; i++) {
      float goal = total * (float)i / (float)bands;
      while (r < rows && acc + rw[r] <= goal) acc += rw[r++];
      job.edge[i] = ylo + r;
    }
    free(rw);
  } else {
    for (int i = 1; i < bands; i++) job.edge[i] = ylo + i * rows / bands;
  }
  if (bands > 1) n->parallel_for(raster_band, &job, bands); else raster_band(&job, 0);
  { uint64_t sum = 0, mx = 0; for (int i = 0; i < bands; i++) { g->frags += g->wk[i].frags; g->tot_frags += g->wk[i].frags; sum += g->wk[i].ns; if (g->wk[i].ns > mx) mx = g->wk[i].ns; } n->prof_pica_ns[3] += sum; n->prof_pica_ns[4] += mx; }
  g->ntris = 0;
}

/* recorta o triângulo contra z + w >= 0 e z <= 0 e o rasteriza */
static void draw_triangle(N3DS *n, Pica *g, const FB *fb, const CV *v0, const CV *v1, const CV *v2) {
  CV in[3] = {*v0, *v1, *v2}, buf[12];
  int cnt = 3;
  CV *cur = in, tmp[12];
  for (int plane = 0; plane < 2; plane++) {
    CV *out = plane == 0 ? buf : tmp;
    int oc = 0;
    for (int i = 0; i < cnt; i++) {
      const CV *p = &cur[i], *q = &cur[(i + 1) % cnt];
      float dp = plane == 0 ? p->p[2] + p->p[3] : -p->p[2], dq = plane == 0 ? q->p[2] + q->p[3] : -q->p[2];
      bool ip = dp >= 0, iq = dq >= 0;
      if (ip) out[oc++] = *p;
      if (ip != iq) { float t = dp / (dp - dq); cv_lerp(p, q, t, &out[oc++]); }
      if (oc > 10) break;
    }
    cur = out; cnt = oc;
    if (cnt < 3) return;
  }
  SV sv[12];
  for (int i = 0; i < cnt; i++) cv_to_sv(g, &cur[i], &sv[i]);
  (void)fb;
  for (int i = 1; i + 1 < cnt; i++) {
    if (g->ntris == g->tris_cap) {
      uint32_t nc = g->tris_cap ? g->tris_cap * 2 : 256;
      void *p = realloc(g->tris, (size_t)nc * sizeof(Tri));
      if (!p) return;
      g->tris = p; g->tris_cap = nc;
    }
    Tri *t = (Tri *)g->tris + g->ntris++;
    t->v[0] = sv[0]; t->v[1] = sv[i]; t->v[2] = sv[i + 1];
  }
}

/* O estágio de geometria de um desenho: `vso` são as saídas do shader de vértices de cada entrada. No modo ponto (0) o shader roda uma vez por vértice; é o único que algum
 * jogo usou (X, Y, OR e AS). Nos modos de primitiva variável (1) e fixa (2) o hardware entrega os vértices de entrada em registradores de uniforme, a partir do registrador
 * inicial da primitiva (bit 8 de 0x289 e o campo de 0x252; descrição do libctru), e não nos de entrada: o que está aqui, vários vértices seguidos nos registradores de entrada
 * (o número vem de 0x254 e 0x252), é uma aproximação sem verificação e provavelmente errada. */
static void trace_unit(const ShUnit *u, const char *head, const char *code, const char *desc, const char *unif) {
  fprintf(stderr, "[%s] entrada=%03X bool=%04X int=%08X,%08X,%08X,%08X\n", head, u->entry, u->bools, u->ints[0], u->ints[1], u->ints[2], u->ints[3]);
  uint32_t last = 4095;
  while (last > u->entry && !u->code[last]) last--;
  for (uint32_t pc = 0; pc <= last; pc++) fprintf(stderr, "[%s] %03X %08X\n", code, pc, u->code[pc]);
  for (int i = 0; i < 128; i++) if (u->desc[i]) fprintf(stderr, "[%s] %02X %08X\n", desc, i, u->desc[i]);
  for (int i = 0; i < 96; i++) { const float *f = u->fconst[i]; if (f[0] != 0 || f[1] != 0 || f[2] != 0 || f[3] != 0) fprintf(stderr, "[%s] c%d = %g %g %g %g\n", unif, i, f[0], f[1], f[2], f[3]); }
}

static void gs_stage(N3DS *n, Pica *g, const FB *fb, V4 (*vso)[16], uint32_t count) {
  GsEmit e;
  memset(&e, 0, sizeof e);
  int stride = (int)(g->regs[0x289] & 15) + 1, mode = (int)(g->regs[0x252] & 3);
  int per = mode == 2 ? (int)((g->regs[0x252] >> 8) & 15) + 1 : mode == 1 ? (int)(g->regs[0x254] & 15) + 1 : 1;
  if (per * stride > 16) per = 16 / stride;
  if (n->trace_gpu) fprintf(stderr, "[gs] modo=%d entrada=%03X vertices por primitiva=%d atributos por vertice=%d bool=%04X int=%08X,%08X,%08X,%08X\n", mode, g->gs.entry, per, stride, g->gs.bools, g->gs.ints[0], g->gs.ints[1], g->gs.ints[2], g->gs.ints[3]);
  for (uint32_t i = 0; i + (uint32_t)per <= count; i += (uint32_t)per) {
    V4 attr[16];
    int na = 0;
    for (int k = 0; k < per; k++) for (int j = 0; j < stride && na < 16; j++) attr[na++] = vso[i + (uint32_t)k][j];
    gs_run(g, &e, attr, na);
  }
  if (n->trace_gpu) fprintf(stderr, "[gs] triangulos emitidos=%u\n", e.nt);
  for (uint32_t t = 0; t < e.nt; t++) draw_triangle(n, g, fb, &e.tri[t][0], &e.tri[t][1], &e.tri[t][2]);
  free(e.tri);
}

/* o laço de vértices de um desenho: carrega, roda o shader e linearização; os blocos [count*k/chunks, count*(k+1)/chunks) são independentes */
enum { VTX_PER_CHUNK = 192 }; /* vértices por bloco: o shader interpretado custa ~1 us por vértice, e acordar uma thread, algumas centenas de us */
typedef struct { N3DS *n; Pica *g; CV *cv; V4 (*vso)[16]; uint32_t count, first; const uint8_t *idx; bool indexed, idx16; int chunks; } VtxJob;

static void vtx_chunk(void *p, int k) {
  VtxJob *j = p;
  N3DS *n = j->n;
  Pica *g = j->g;
  uint32_t i0 = (uint32_t)((uint64_t)j->count * (uint32_t)k / (uint32_t)j->chunks), i1 = (uint32_t)((uint64_t)j->count * (uint32_t)(k + 1) / (uint32_t)j->chunks);
  for (uint32_t i = i0; i < i1; i++) {
    uint32_t vi = j->indexed ? (j->idx16 ? (uint32_t)(j->idx[2 * i] | (j->idx[2 * i + 1] << 8)) : j->idx[i]) : j->first + i;
    V4 in[16], out[16];
    Vtx vt;
    if (!load_vertex(n, g, vi, in)) { memset(&j->cv[i], 0, sizeof j->cv[i]); if (j->vso) memset(j->vso[i], 0, sizeof j->vso[i]); continue; }
    run_vertex_shader(g, in, out);
    if (j->vso) memcpy(j->vso[i], out, sizeof j->vso[i]);
    for (int q = 0; q < 16; q++) memcpy(vt.a[q], out[q].v, 16);
    vtx_to_cv(g, &vt, &j->cv[i]);
    if (n->trace_gpu) fprintf(stderr, "[vtx] i=%u in0=(%g %g %g %g) out0=(%g %g %g %g) clip=(%g %g %g %g) outmap0=%08X total=%u v3=(%g %g %g %g) cor=(%g %g %g %g)", vi, in[0].v[0], in[0].v[1], in[0].v[2], in[0].v[3], out[0].v[0], out[0].v[1], out[0].v[2], out[0].v[3], j->cv[i].p[0], j->cv[i].p[1], j->cv[i].p[2], j->cv[i].p[3], g->regs[0x50], g->regs[0x4F], in[3].v[0], in[3].v[1], in[3].v[2], in[3].v[3], j->cv[i].a[8], j->cv[i].a[9], j->cv[i].a[10], j->cv[i].a[11]), fputc(10, stderr);
  }
}

/* PN_DRAWDUMP=pasta e PN_DRAWFRAME=N: no quadro N grava o alvo de renderização (RGB, como está na memória, sem girar) depois de cada desenho, em pasta/dd_000.ppm, dd_001.ppm...
 * (para achar qual desenho deixa uma cena escura ou apaga outra) */
static void draw_dump(N3DS *n, const FB *fb) {
  static const char *dir;
  static long frame = -2;
  static int idx;
  if (frame == -2) { dir = getenv("PN_DRAWDUMP"); frame = getenv("PN_DRAWFRAME") ? atol(getenv("PN_DRAWFRAME")) : -1; }
  if (!dir || (long)n->frames != frame) return;
  char path[512];
  snprintf(path, sizeof path, "%s/dd_%03d.ppm", dir, idx++);
  FILE *f = fopen(path, "wb");
  if (!f) return;
  fprintf(f, "P6 %u %u 255", fb->w, fb->h);
  fputc(10, f);
  for (uint32_t y = 0; y < fb->h; y++) for (uint32_t x = 0; x < fb->w; x++) { uint32_t c = fb_read_color(fb, x, y); fputc(c & 255, f); fputc((c >> 8) & 255, f); fputc((c >> 16) & 255, f); }
  fclose(f);
}

static void draw(N3DS *n, Pica *g, bool indexed) {
  FB fb;
  g->tot_draws++;
  if (n->trace_services) fprintf(stderr, "[gpu] desenho %s n=%u fbdim=%08X cor=%08X prof=%08X topo=%u entrada=%u\n", indexed ? "elements" : "arrays", g->regs[0x228], g->regs[0x11E], g->regs[0x11D], g->regs[0x11C], (g->regs[0x25E] >> 8) & 3, g->vs.entry);
  if (n->trace_gpu) fprintf(stderr, "[attr] loc=%08X fl=%08X fh=%08X b0=%08X,%08X,%08X nattr=%u perm=%08X,%08X vstart=%u", g->regs[0x200], g->regs[0x201], g->regs[0x202], g->regs[0x203], g->regs[0x204], g->regs[0x205], g->regs[0x242], g->regs[0x2BB], g->regs[0x2BC], g->regs[0x22A]), fputc(10, stderr);
  if (!fb_setup(n, g, &fb)) { if (n->trace_services) fprintf(stderr, "[gpu] framebuffer invalido\n"); return; }
  if (n->trace_gpu) { /* os programas dos shaders e os uniformes, para quem for decifrar um desenho */
    trace_unit(&g->vs, "sh", "shcode", "desc", "unif");
    if ((g->regs[0x229] & 3) == 2) trace_unit(&g->gs, "gsh", "gscode", "gdesc", "gunif");
  }
  uint64_t pt0 = n->clock_ns ? n->clock_ns() : 0;
  tex_setup(n, g);
  g->light_on = pica_light_enabled(g);
  if (g->light_on) pica_light_prepare(g);
  if (n->trace_gpu && g->light_on) { /* as luzes que o motor decodificou para este desenho */
    fprintf(stderr, "[luz] n=%d ambiente global=(%g %g %g)", g->lc_n, g->lc_ga[0], g->lc_ga[1], g->lc_ga[2]); fputc(10, stderr);
    for (int i = 0; i < g->lc_n; i++) {
      const LightC *l = &g->lc[i];
      fprintf(stderr, "[luz]   %d dir=%d dois-lados=%d pos/dir=(%g %g %g) dif=(%g %g %g) amb=(%g %g %g) esp0=(%g %g %g) esp1=(%g %g %g)", i, l->dir, l->two, l->lv[0], l->lv[1], l->lv[2], l->cd[0], l->cd[1], l->cd[2], l->ca[0], l->ca[1], l->ca[2], l->c0[0], l->c0[1], l->c0[2], l->c1[0], l->c1[1], l->c1[2]); fputc(10, stderr);
    }
  }
  if (g->light_on) g->tev_fast = 0; /* os atalhos do combinador não conhecem a cor primária do fragmento nem a secundária */
  uint32_t count = g->regs[0x228];
  if (count > 65536) return;
  uint32_t first = g->regs[0x22A];
  const uint8_t *idx = NULL;
  bool idx16 = false;
  if (indexed) {
    uint32_t ic = g->regs[0x227];
    idx16 = (ic >> 31) & 1;
    uint32_t base = attr_base(g) + (ic & 0x0FFFFFFF);
    idx = phys(n, base, count * (idx16 ? 2 : 1));
    if (!idx) return;
  }
  uint64_t pt1 = n->clock_ns ? n->clock_ns() : 0;
  int topo = (int)((g->regs[0x25E] >> 8) & 3);
  CV *cv = malloc(sizeof(CV) * (count ? count : 1));
  bool use_gs = (g->regs[0x229] & 3) == 2; /* GEOSTAGE_CONFIG: 2 liga o shader de geometria */
  V4 (*vso)[16] = use_gs ? malloc(sizeof *vso * (count ? count : 1)) : NULL;
  if (!cv || (use_gs && !vso)) { free(cv); free(vso); return; }
  /* o shader de vértices de cada vértice é independente: com vértices bastantes para compensar acordar as threads, o laço roda em blocos no pool */
  VtxJob vj = {n, g, cv, vso, count, first, idx, indexed, idx16, 1};
  int vch = n->parallel_for && n->nthreads > 1 && !n->trace_gpu ? (int)(count / VTX_PER_CHUNK) : 1;
  if (vch > n->nthreads) vch = n->nthreads;
  if (vch > 1) { vj.chunks = vch; n->parallel_for(vtx_chunk, &vj, vch); } else vtx_chunk(&vj, 0);
  if (use_gs) gs_stage(n, g, &fb, vso, count);
  else if (topo == 0 || topo == 3) { for (uint32_t i = 0; i + 2 < count; i += 3) draw_triangle(n, g, &fb, &cv[i], &cv[i + 1], &cv[i + 2]); }
  else if (topo == 1) { for (uint32_t i = 0; i + 2 < count; i++) { if (i & 1) draw_triangle(n, g, &fb, &cv[i + 1], &cv[i], &cv[i + 2]); else draw_triangle(n, g, &fb, &cv[i], &cv[i + 1], &cv[i + 2]); } }
  else { for (uint32_t i = 1; i + 1 < count; i++) draw_triangle(n, g, &fb, &cv[0], &cv[i], &cv[i + 1]); }
  free(vso);
  free(cv);
  uint64_t pt2 = n->clock_ns ? n->clock_ns() : 0;
  { uint32_t f0 = g->frags; raster_flush(n, g, &fb);
    if (n->clock_ns) { uint64_t pt3 = n->clock_ns(); n->prof_pica_ns[0] += pt1 - pt0; n->prof_pica_ns[1] += pt2 - pt1; n->prof_pica_ns[2] += pt3 - pt2; }
    draw_dump(n, &fb);
    if (n->trace_services) fprintf(stderr, "[gpu]   fragmentos=%u tex=%08X dim0=%08X fmt0=%08X addr0=%08X blend=%08X,%08X tev0=%08X,%08X,%08X,%08X cull=%08X depth=%08X alpha=%08X light=%08X fog=%08X l6=%08X gs=%08X,%08X,%08X topo=%u\n", g->frags - f0, g->regs[0x80], g->regs[0x82], g->regs[0x8E], g->regs[0x85], g->regs[0x100], g->regs[0x101], g->regs[0xC0], g->regs[0xC1], g->regs[0xC2], g->regs[0xC3], g->regs[0x40], g->regs[0x107], g->regs[0x104], g->regs[0x8F], g->regs[0xE0], g->regs[0x1C6], g->regs[0x289], g->regs[0x251], g->regs[0x229], topo); }
}

/* modo imediato: o jogo manda os atributos do vértice pelos registradores de atributo fixo (índice 15) em vez de ler um buffer; ao completar um vértice
 * ele passa pelo shader e entra na montagem de primitivas (lista, tira ou leque) como num desenho comum. Os vídeos e os fundos das telas de título usam isto. */
static void imm_vertex(N3DS *n, Pica *g) {
  FB fb;
  if (!fb_setup(n, g, &fb)) return;
  V4 in[16], out[16];
  permute_inputs(g, (const V4 *)g->imm_attr, in);
  run_vertex_shader(g, in, out);
  Vtx vt;
  for (int k = 0; k < 16; k++) memcpy(vt.a[k], out[k].v, 16);
  CV cv;
  vtx_to_cv(g, &vt, &cv);
  int topo = (int)((g->regs[0x25E] >> 8) & 3);
  CV *q = (CV *)g->imm_cv;
  if (topo == 2 && g->imm_nv >= 3) g->imm_nv = 2; /* leque: o primeiro vértice fica */
  else if (topo == 1 && g->imm_nv >= 3) { q[0] = q[1]; q[1] = q[2]; g->imm_nv = 2; } /* tira: desliza */
  else if ((topo == 0 || topo == 3) && g->imm_nv >= 3) g->imm_nv = 0;
  q[g->imm_nv++] = cv;
  if (g->imm_nv == 3) {
    tex_setup(n, g);
    uint32_t f0 = g->frags; (void)f0;
    if (topo == 1 && (g->imm_tri & 1)) draw_triangle(n, g, &fb, &q[1], &q[0], &q[2]);
    else draw_triangle(n, g, &fb, &q[0], &q[1], &q[2]);
      raster_flush(n, g, &fb);
    g->imm_tri++;
  }
}

/* ------------------------------------------------------------------ registradores */
/* os registradores de uma unidade de shader: a de geometria começa em 0x280 e a de vértices em 0x2B0, com a mesma disposição (`r` é o deslocamento na unidade) */
static void unit_reg(ShUnit *u, uint32_t r, uint32_t val) {
  switch (r) {
  case 0x00: u->bools = val & 0xFFFF; break;
  case 0x01: case 0x02: case 0x03: case 0x04: u->ints[r - 1] = val; break;
  case 0x0A: u->entry = val & 0xFFFF; break;
  case 0x10: u->fu_idx = val & 0x7F; u->fu_f32 = (val >> 31) & 1; u->fu_n = 0; break;
  case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17: case 0x18:
    u->fu_buf[u->fu_n++] = val;
    if (u->fu_f32 && u->fu_n == 4) {
      u->fu_n = 0;
      if (u->fu_idx < 96) for (int i = 0; i < 4; i++) { uint32_t b = u->fu_buf[3 - i]; memcpy(&u->fconst[u->fu_idx][i], &b, 4); }
      u->fu_idx++;
    } else if (!u->fu_f32 && u->fu_n == 3) {
      u->fu_n = 0;
      uint32_t w0 = u->fu_buf[0], w1 = u->fu_buf[1], w2 = u->fu_buf[2];
      if (u->fu_idx < 96) {
        u->fconst[u->fu_idx][3] = f24_to_f32((w0 >> 8) & 0xFFFFFF); u->fconst[u->fu_idx][2] = f24_to_f32(((w0 & 0xFF) << 16) | (w1 >> 16));
        u->fconst[u->fu_idx][1] = f24_to_f32(((w1 & 0xFFFF) << 8) | (w2 >> 24)); u->fconst[u->fu_idx][0] = f24_to_f32(w2 & 0xFFFFFF);
      }
      u->fu_idx++;
    }
    break;
  case 0x1B: u->code_idx = val & 0xFFF; break;
  case 0x1C: case 0x1D: case 0x1E: case 0x1F: case 0x20: case 0x21: case 0x22: case 0x23:
    if (u->code_idx < 4096) u->code[u->code_idx] = val;
    u->code_idx++;
    break;
  case 0x25: u->desc_idx = val & 0xFFF; break;
  case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x2D:
    if (u->desc_idx < 128) u->desc[u->desc_idx] = val;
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
  if (id >= 0x280 && id < 0x2B0) unit_reg(&g->gs, id - 0x280, val);
  else if (id >= 0x2B0 && id < 0x2E0) unit_reg(&g->vs, id - 0x2B0, val);
  switch (id) {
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
  const uint32_t *cur = buf;
  uint32_t words = size / 4, i = 0;
  int jumps = 0;
  g->jump = false;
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
      const uint8_t *nb = jumps++ < 4096 && g->jump_size >= 8 ? phys(n, g->jump_pa, g->jump_size) : NULL; /* como as texturas: o Sun e o Moon escrevem endereços virtuais */
      if (!nb) break;
      cur = (const uint32_t *)nb;
      words = g->jump_size / 4;
      i = 0;
    }
  }
  free(buf);
  if (n->trace_gpu && g->frags) { FB fb; if (fb_setup(n, g, &fb)) fprintf(stderr, "[lista] fim: px(100,200)=%08X frags=%u", fb_read_color(&fb, 100, 200), g->frags), fputc(10, stderr); }
  if (getenv("DUMPLIST") && g->frags) { FB fb; if (fb_setup(n, g, &fb)) { FILE *f = fopen(getenv("DUMPLIST"), "wb"); if (f) { fprintf(f, "P6 %u %u 255 ", fb.w, fb.h); for (uint32_t y = 0; y < fb.h; y++) for (uint32_t x = 0; x < fb.w; x++) { uint32_t c = fb_read_color(&fb, x, y); fputc(c & 255, f); fputc((c >> 8) & 255, f); fputc((c >> 16) & 255, f); } fclose(f); } } }
}

void pica_stat_reset(N3DS *n) { if (n->gpu) n->gpu->tot_frags = n->gpu->tot_draws = 0; }
uint64_t pica_stat(const N3DS *n, int which) { return !n->gpu ? 0 : which ? n->gpu->tot_draws : n->gpu->tot_frags; }

void pica_free(N3DS *n) {
  if (n->gpu) { for (int w = 0; w < PICA_MAX_WORKERS; w++) for (int u = 0; u < 3; u++) { free(n->gpu->wk[w].tu[u].pix); free(n->gpu->wk[w].tu[u].tvalid); } free(n->gpu->tris); }
  free(n->gpu);
  n->gpu = NULL;
}
