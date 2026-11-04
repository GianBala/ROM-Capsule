/* Iluminação por fragmento do PICA200: as luzes, as tabelas (LUT) de distribuição, reflexão, Fresnel e atenuação, e as cores primária (difusa) e secundária
 * (especular) que o combinador de textura recebe. A conta vem da documentação pública dos registradores (3dbrew) e do comportamento medido no Azahar; o código
 * é próprio. Não há sombras nem mapa de normais (bump): o desenho continua, com o normal da superfície, e o que usar isso sai sem esses termos. */
#include <math.h>
#include <string.h>

#include "pica.h"

enum { S_D0 = 1, S_D1 = 2, S_FR = 4, S_RB = 8, S_RG = 16, S_RR = 32, S_SP = 64 }; /* os samplers que cada configuração de iluminação oferece */
enum { T_D0 = 0, T_D1 = 1, T_FR = 3, T_RB = 4, T_RG = 5, T_RR = 6, T_SP = 8, T_DA = 16 }; /* número da tabela */
enum { IN_NH, IN_VH, IN_NV, IN_LN, IN_SP, IN_CP };

bool pica_light_enabled(const Pica *g) { return (g->regs[0x8F] & 1) && !(g->regs[0x1C6] & 1); }

/* cada escrita nos registradores de dados grava a próxima entrada da tabela escolhida em 0x1C5 (índice nos bits 0-7, tabela nos bits 8-12) */
void pica_light_lut_write(Pica *g, uint32_t val) {
  uint32_t cfg = g->regs[0x1C5], idx = cfg & 0xFF, type = (cfg >> 8) & 0x1F;
  if (type < 24) g->light_lut[type][idx] = val & 0xFFFFFF;
  g->regs[0x1C5] = (cfg & ~0xFFu) | ((idx + 1) & 0xFF);
}

static float f16(uint32_t v) {
  int s = (v >> 15) & 1, e = (v >> 10) & 31, m = v & 1023;
  float r = e == 0 ? ldexpf((float)m, -24) : e == 31 ? (m ? NAN : INFINITY) : ldexpf((float)(1024 + m), e - 25);
  return s ? -r : r;
}

static float f20(uint32_t v) {
  int s = (v >> 19) & 1, e = (v >> 12) & 0x7F, m = v & 0xFFF;
  float r = e == 0 && m == 0 ? 0.0f : ldexpf((float)(4096 + m), e - 63 - 12);
  return s ? -r : r;
}

static void color10(uint32_t v, float *o) { o[0] = ((v >> 20) & 0x3FF) / 255.0f; o[1] = ((v >> 10) & 0x3FF) / 255.0f; o[2] = (v & 0x3FF) / 255.0f; }
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void norm3(float *v) { float l = sqrtf(dot3(v, v)); if (l > 0) { v[0] /= l; v[1] /= l; v[2] /= l; } }
static float clampf(float x, float lo, float hi) { return !(x >= lo) ? lo : x > hi ? hi : x; } /* NaN vira o limite de baixo: o resultado vira índice de tabela */

/* v + d * delta, com o valor em 0.0.12 e a diferença em 0.0.11 mais um bit de sinal */
static float lut_at(const Pica *g, int table, int idx, float delta) {
  uint32_t raw = g->light_lut[table][idx & 255];
  float v = (float)(raw & 0xFFF) / 4095.0f, d = (float)((raw >> 12) & 0x7FF) / 2047.0f;
  if ((raw >> 23) & 1) d = -d;
  return v + d * delta;
}

static bool supported(int config, int s) {
  static const uint8_t M[9] = {S_RR | S_D0 | S_SP, S_RR | S_FR | S_SP, S_RR | S_D0 | S_D1, S_D0 | S_D1 | S_FR | S_SP, S_RR | S_RG | S_RB | S_D0 | S_D1 | S_SP,
                               S_RR | S_RG | S_RB | S_D0 | S_FR | S_SP, S_RR | S_D0 | S_D1 | S_FR | S_SP, 0, S_RR | S_RG | S_RB | S_D0 | S_D1 | S_FR | S_SP};
  return config >= 0 && config <= 8 && (M[config] & s);
}

static float scale_of(uint32_t sel) {
  switch (sel & 7) { case 0: return 1; case 1: return 2; case 2: return 4; case 3: return 8; case 6: return 0.25f; case 7: return 0.5f; default: return 1; }
}

/* Entrada da tabela: o produto escalar escolhido, no intervalo (-1, 1), vira o índice. abs: só a parte positiva (ou o módulo, nas luzes de dois lados) em 256 passos;
 * sem abs: de -1 a 1 em passos de 1/128, com as entradas negativas nas posições 128 a 255 da tabela. */
static float lut_lookup(const Pica *g, int table, float r, bool abs, bool two_sided, float scale) {
  int idx;
  float delta;
  if (abs) {
    r = two_sided ? fabsf(r) : (r > 0 ? r : 0);
    idx = (int)clampf(floorf(r * 256), 0, 255);
    delta = r * 256 - (float)idx;
  } else {
    int s = (int)clampf(floorf(r * 128), -128, 127);
    delta = r * 128 - (float)s;
    idx = s & 255;
  }
  return scale * lut_at(g, table, idx, delta);
}

/* os vetores do ponto e da luz de que as entradas das tabelas saem */
typedef struct { const float *N, *T, *V, *Lv, *Hn, *spot; int config; } LIn;

static float light_input(const LIn *c, int sel) {
  switch (sel) {
  case IN_NH: return dot3(c->N, c->Hn);
  case IN_VH: return dot3(c->V, c->Hn);
  case IN_NV: return dot3(c->N, c->V);
  case IN_LN: return dot3(c->Lv, c->N);
  case IN_SP: return dot3(c->Lv, c->spot);
  default: { /* CP: só na configuração 7, a metade do vetor projetada no plano da superfície, contra a tangente */
    if (c->config != 8) return 0;
    float d = dot3(c->N, c->Hn), h2[3] = {c->Hn[0] - c->N[0] * d, c->Hn[1] - c->N[1] * d, c->Hn[2] - c->N[2] * d};
    return dot3(h2, c->T);
  }
  }
}

/* o valor de um sampler: sel = entrada escolhida, o bit de abs vem invertido no registrador (bit ligado = com sinal) */
static float sampler(const Pica *g, const LIn *c, bool usable, uint32_t sel, bool abs_bit, bool two_sided, uint32_t scale_sel, int table, float dflt) {
  if (!usable) return dflt;
  return lut_lookup(g, table, light_input(c, (int)(sel & 7)), !abs_bit, two_sided, scale_of(scale_sel));
}

void pica_light_prepare(Pica *g) {
  const uint32_t *r = g->regs;
  uint32_t cfg1 = r[0x1C4];
  int nl = (int)(r[0x1C2] & 7);
  g->lc_n = nl + 1;
  for (int i = 0; i <= nl; i++) {
    LightC *c = &g->lc[i];
    int num = (int)((r[0x1D9] >> (4 * i)) & 7);
    const uint32_t *L = &r[0x140 + num * 0x10];
    c->num = num;
    c->dir = L[9] & 1; c->two = (L[9] >> 1) & 1; c->geo0 = (L[9] >> 2) & 1; c->geo1 = (L[9] >> 3) & 1;
    c->dist_off = (cfg1 >> (24 + num)) & 1;
    c->lv[0] = f16(L[4] & 0xFFFF); c->lv[1] = f16(L[4] >> 16); c->lv[2] = f16(L[5] & 0xFFFF);
    c->da[0] = f20(L[10] & 0xFFFFF); c->da[1] = f20(L[11] & 0xFFFFF);
    for (int k = 0; k < 3; k++) {
      uint32_t raw = k == 0 ? L[6] & 0x1FFF : k == 1 ? (L[6] >> 16) & 0x1FFF : L[7] & 0x1FFF;
      c->spot[k] = (float)((int)(raw << 19) >> 19) / 2047.0f;
    }
    color10(L[0], c->c0); color10(L[1], c->c1); color10(L[2], c->cd); color10(L[3], c->ca);
  }
  color10(r[0x1C0], g->lc_ga);
}

void pica_light_frag(const Pica *g, const float qin[4], const float vin[3], uint8_t out[8]) {
  const uint32_t *r = g->regs;
  uint32_t cfg0 = r[0x1C3], cfg1 = r[0x1C4], absr = r[0x1D0], inr = r[0x1D1], scr = r[0x1D2];
  int config = (int)((cfg0 >> 4) & 15);
  float q[4] = {qin[0], qin[1], qin[2], qin[3]};
  float ql = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  if (ql > 0) for (int i = 0; i < 4; i++) q[i] /= ql; else { q[0] = q[1] = q[2] = 0; q[3] = 1; }
  /* o normal (0,0,1) e a tangente (1,0,0) da superfície, girados pelo quatérnion: v + 2 q x (q x v + w v) */
  float N[3] = {0, 0, 1}, T[3] = {1, 0, 0};
  for (int k = 0; k < 2; k++) {
    float *v = k ? T : N, c1[3] = {q[1] * v[2] - q[2] * v[1], q[2] * v[0] - q[0] * v[2], q[0] * v[1] - q[1] * v[0]};
    float t[3] = {c1[0] + q[3] * v[0], c1[1] + q[3] * v[1], c1[2] + q[3] * v[2]};
    float c2[3] = {q[1] * t[2] - q[2] * t[1], q[2] * t[0] - q[0] * t[2], q[0] * t[1] - q[1] * t[0]};
    for (int i = 0; i < 3; i++) v[i] += 2 * c2[i];
  }
  float V[3] = {vin[0], vin[1], vin[2]};
  norm3(V);
  float dsum[4] = {0, 0, 0, 1}, ssum[4] = {0, 0, 0, 1};
  int nl = g->lc_n - 1;
  for (int i = 0; i <= nl; i++) {
    const LightC *lc = &g->lc[i];
    int num = lc->num;
    bool directional = lc->dir, two_sided = lc->two, geo0 = lc->geo0, geo1 = lc->geo1;
    float Lv[3] = {lc->lv[0], lc->lv[1], lc->lv[2]};
    if (!directional) for (int k = 0; k < 3; k++) Lv[k] += V[k];
    float len = sqrtf(dot3(Lv, Lv));
    norm3(Lv);
    float H[3] = {V[0] + Lv[0], V[1] + Lv[1], V[2] + Lv[2]}, Hn[3] = {H[0], H[1], H[2]};
    norm3(Hn);
    float dist = 1;
    if (!lc->dist_off) {
      float s = clampf(lc->da[1] * len + lc->da[0], 0, 1);
      int idx = (int)clampf(floorf(s * 256), 0, 255);
      dist = lut_at(g, T_DA + num, idx, s * 256 - (float)idx);
    }
    LIn in = {N, T, V, Lv, Hn, lc->spot, config};
    float spot = sampler(g, &in, !((cfg1 >> (8 + num)) & 1) && supported(config, S_SP), inr >> 8, (absr >> 9) & 1, two_sided, scr >> 8, T_SP + num, 1.0f);
    float d0 = sampler(g, &in, !((cfg1 >> 16) & 1) && supported(config, S_D0), inr >> 0, (absr >> 1) & 1, two_sided, scr >> 0, T_D0, 1.0f);
    float d1 = sampler(g, &in, !((cfg1 >> 17) & 1) && supported(config, S_D1), inr >> 4, (absr >> 5) & 1, two_sided, scr >> 4, T_D1, 1.0f);
    float rr = sampler(g, &in, !((cfg1 >> 20) & 1) && supported(config, S_RR), inr >> 24, (absr >> 25) & 1, two_sided, scr >> 24, T_RR, 1.0f);
    float rg = sampler(g, &in, !((cfg1 >> 21) & 1) && supported(config, S_RG), inr >> 20, (absr >> 21) & 1, two_sided, scr >> 20, T_RG, rr);
    float rb = sampler(g, &in, !((cfg1 >> 22) & 1) && supported(config, S_RB), inr >> 16, (absr >> 17) & 1, two_sided, scr >> 16, T_RB, rr);
    float sp0[3], sp1[3], refl[3] = {rr, rg, rb};
    const float *c0 = lc->c0, *c1 = lc->c1, *cd = lc->cd, *ca = lc->ca;
    for (int k = 0; k < 3; k++) { sp0[k] = d0 * c0[k]; sp1[k] = d1 * refl[k] * c1[k]; }
    if (i == nl) { /* o Fresnel vai para o alfa, só com a última luz */
      float fr = sampler(g, &in, !((cfg1 >> 19) & 1) && supported(config, S_FR), inr >> 12, (absr >> 13) & 1, two_sided, scr >> 12, T_FR, -1.0f);
      if (fr >= 0) { if ((cfg0 >> 2) & 1) dsum[3] = fr; if ((cfg0 >> 3) & 1) ssum[3] = fr; }
    }
    float ndl = dot3(Lv, N);
    ndl = two_sided ? fabsf(ndl) : (ndl > 0 ? ndl : 0);
    float ch = ((cfg0 >> 27) & 1) ? (ndl == 0 ? 0.0f : 1.0f) : 1.0f;
    if (geo0 || geo1) {
      float g2 = dot3(H, H);
      g2 = g2 == 0 ? 0 : fminf(ndl / g2, 1.0f);
      for (int k = 0; k < 3; k++) { if (geo0) sp0[k] *= g2; if (geo1) sp1[k] *= g2; }
    }
    for (int k = 0; k < 3; k++) {
      dsum[k] += (cd[k] * ndl + ca[k]) * dist * spot;
      ssum[k] += (sp0[k] + sp1[k]) * ch * dist * spot;
    }
  }
  for (int k = 0; k < 3; k++) dsum[k] += g->lc_ga[k];
  for (int k = 0; k < 4; k++) { out[k] = (uint8_t)(clampf(dsum[k], 0, 1) * 255); out[4 + k] = (uint8_t)(clampf(ssum[k], 0, 1) * 255); }
}
