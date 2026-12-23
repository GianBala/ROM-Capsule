/* Iluminação por fragmento do PICA200: a decodificação dos registradores das luzes e das tabelas (LUT) de distribuição, reflexão, Fresnel e atenuação. As cores primária (difusa) e
 * secundária (especular) de cada fragmento saem de pica_rast.inc (light8), oito pixels por vez. */
#include <math.h>
#include <string.h>

#include "pica_rast.h"

enum { S_D0 = 1, S_D1 = 2, S_FR = 4, S_RB = 8, S_RG = 16, S_RR = 32, S_SP = 64 }; /* os samplers que cada configuração de iluminação oferece */

bool pica_light_enabled(const Pica *g) { return (g->regs[0x8F] & 1) && !(g->regs[0x1C6] & 1); }

/* cada escrita nos registradores de dados grava a próxima entrada da tabela escolhida em 0x1C5 (índice nos bits 0-7, tabela nos bits 8-12) */
void pica_light_lut_write(Pica *g, uint32_t val) {
  uint32_t cfg = g->regs[0x1C5], idx = cfg & 0xFF, type = (cfg >> 8) & 0x1F;
  if (type < 24) { g->light_lut[type][idx] = val & 0xFFFFFF; g->lut_dirty = true; }
  g->regs[0x1C5] = (cfg & ~0xFFu) | ((idx + 1) & 0xFF);
}

float f16_to_f32(uint32_t v) {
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

static bool supported(int config, int s) {
  static const uint8_t M[9] = {S_RR | S_D0 | S_SP, S_RR | S_FR | S_SP, S_RR | S_D0 | S_D1, S_D0 | S_D1 | S_FR | S_SP, S_RR | S_RG | S_RB | S_D0 | S_D1 | S_SP,
                               S_RR | S_RG | S_RB | S_D0 | S_FR | S_SP, S_RR | S_D0 | S_D1 | S_FR | S_SP, 0, S_RR | S_RG | S_RB | S_D0 | S_D1 | S_FR | S_SP};
  return config >= 0 && config <= 8 && (M[config] & s);
}

static float scale_of(uint32_t sel) {
  switch (sel & 7) { case 0: return 1; case 1: return 2; case 2: return 4; case 3: return 8; case 6: return 0.25f; case 7: return 0.5f; default: return 1; }
}

/* `pos` é a posição do seletor nos três registradores (0x1D0: um bit, ligado = com sinal; 0x1D1: a entrada; 0x1D2: a escala); `off` é o bit de 0x1C4 que desliga a tabela */
static LutUse use_of(const uint32_t *r, int config, int samp, int pos, int off) {
  LutUse u = {supported(config, samp) && !((r[0x1C4] >> off) & 1), !((r[0x1D0] >> (pos + 1)) & 1), (int)((r[0x1D1] >> pos) & 7), scale_of(r[0x1D2] >> pos)};
  return u;
}

void pica_light_prepare(Pica *g) {
  const uint32_t *r = g->regs;
  uint32_t cfg1 = r[0x1C4];
  int nl = (int)(r[0x1C2] & 7);
  LightS *l = &g->ls;
  uint32_t cfg0 = r[0x1C3];
  l->n = nl + 1;
  l->config = (int)((cfg0 >> 4) & 15);
  for (int i = 0; i <= nl; i++) {
    LightC *c = &l->c[i];
    int num = (int)((r[0x1D9] >> (4 * i)) & 7);
    const uint32_t *L = &r[0x140 + num * 0x10];
    c->num = num;
    c->dir = L[9] & 1; c->two = (L[9] >> 1) & 1; c->geo0 = (L[9] >> 2) & 1; c->geo1 = (L[9] >> 3) & 1;
    c->dist_off = (cfg1 >> (24 + num)) & 1;
    c->shadow = !((cfg1 >> num) & 1);
    c->spot_on = !((cfg1 >> (8 + num)) & 1) && supported(l->config, S_SP);
    c->lv[0] = f16_to_f32(L[4] & 0xFFFF); c->lv[1] = f16_to_f32(L[4] >> 16); c->lv[2] = f16_to_f32(L[5] & 0xFFFF);
    c->da[0] = f20(L[10] & 0xFFFFF); c->da[1] = f20(L[11] & 0xFFFFF);
    for (int k = 0; k < 3; k++) {
      uint32_t raw = k == 0 ? L[6] & 0x1FFF : k == 1 ? (L[6] >> 16) & 0x1FFF : L[7] & 0x1FFF;
      c->spot[k] = (float)((int)(raw << 19) >> 19) / 2047.0f;
    }
    color10(L[0], c->c0); color10(L[1], c->c1); color10(L[2], c->cd); color10(L[3], c->ca);
  }
  color10(r[0x1C0], l->ga);
  l->d0 = use_of(r, l->config, S_D0, 0, 16);
  l->d1 = use_of(r, l->config, S_D1, 4, 17);
  l->sp = use_of(r, l->config, S_SP, 8, 18); /* cada luz tem o seu próprio bit de desligar (spot_on) */
  l->fr = use_of(r, l->config, S_FR, 12, 19);
  l->rb = use_of(r, l->config, S_RB, 16, 22);
  l->rg = use_of(r, l->config, S_RG, 20, 21);
  l->rr = use_of(r, l->config, S_RR, 24, 20);
  l->fr_d = (cfg0 >> 2) & 1; l->fr_s = (cfg0 >> 3) & 1;
  l->shadow = cfg0 & 1; l->sh_pri = (cfg0 >> 16) & 1; l->sh_sec = (cfg0 >> 17) & 1; l->sh_inv = (cfg0 >> 18) & 1; l->sh_alpha = (cfg0 >> 19) & 1;
  l->bump_tex = (int)((cfg0 >> 22) & 3); l->sh_tex = (int)((cfg0 >> 24) & 3);
  l->hi_clamp = (cfg0 >> 27) & 1;
  l->bump = (int)((cfg0 >> 28) & 3);
  if (l->bump == 3) l->bump = 0;
  l->renorm = !((cfg0 >> 30) & 1);
  /* cada entrada: o valor em 0.0.12 e a diferença em 0.0.11 mais um bit de sinal */
  for (int t = 0; t < 24; t++) for (int i = 0; i < 256; i++) {
    uint32_t raw = g->light_lut[t][i];
    float d = (float)((raw >> 12) & 0x7FF) / 2047.0f;
    g->lutf[t][i][0] = (float)(raw & 0xFFF) / 4095.0f;
    g->lutf[t][i][1] = (raw >> 23) & 1 ? -d : d;
  }
  l->lut = (const float (*)[256][2])g->lutf;
}

void pica_light_frag(const Pica *g, const float quat[4], const float view[3], uint8_t out[8]) { pica_rast_ops()->light1(&g->ls, quat, view, out); }
