#include "pkmconv.h"

#include <string.h>

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void w16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, v & 0xFFFF); w16(p + 2, v >> 16); }

/* os dados são quatro partes iguais, embaralhadas em uma de 24 ordens (todas as permutações, em ordem crescente) e cifradas com um gerador linear congruente de 32 bits */
static void ordem(unsigned s, int o[4]) {
  int livre[4] = {0, 1, 2, 3}; unsigned f[4] = {6, 2, 1, 1};
  for (int i = 0; i < 4; i++) {
    unsigned k = s / f[i]; s %= f[i];
    if (i == 3) k = 0;
    o[i] = livre[k];
    for (unsigned j = k; j < 3; j++) livre[j] = livre[j + 1];
  }
}
static void cifra(uint8_t *d, size_t n, uint32_t s) {
  for (size_t i = 0; i < n; i += 2) { s = s * 0x41C64E6Du + 0x6073u; d[i] ^= (uint8_t)(s >> 16); d[i + 1] ^= (uint8_t)(s >> 24); }
}
static unsigned soma(const uint8_t *d, size_t n) { unsigned c = 0; for (size_t i = 0; i < n; i += 2) c += r16(d + i); return c & 0xFFFF; }
static int abre(const uint8_t *enc, uint8_t *out, size_t parte, uint32_t semente) {
  uint8_t d[4 * 56]; int o[4]; size_t z = 0;
  while (z < 8 + 4 * parte && !enc[z]) z++;
  if (z == 8 + 4 * parte) { memset(out, 0, z); return 0; } /* tudo zero, sem cifra: também é uma vaga vazia */
  memcpy(d, enc + 8, 4 * parte);
  cifra(d, 4 * parte, semente);
  ordem((r32(enc) >> 13 & 31) % 24, o);
  memcpy(out, enc, 8);
  for (int k = 0; k < 4; k++) memcpy(out + 8 + parte * (size_t)o[k], d + parte * (size_t)k, parte);
  if (soma(d, 4 * parte) != r16(enc + 6)) return -1;
  return r16(out + 8) ? 1 : 0;
}
int pkn_mon5_open(const uint8_t enc[PKN_MON5], uint8_t out[PKN_MON5]) { return abre(enc, out, 32, r16(enc + 6)); }
int pkn_mon67_open(const uint8_t enc[PKN_MON67], uint8_t out[PKN_MON67]) { return abre(enc, out, 56, r32(enc)); }
void pkn_mon5_empty(uint8_t enc[PKN_MON5]) { memset(enc, 0, PKN_MON5); cifra(enc + 8, PKN_MON5 - 8, 0); }
void pkn_mon67_seal(const uint8_t u[PKN_MON67], uint8_t enc[PKN_MON67]) {
  uint8_t d[4 * 56]; int o[4];
  uint32_t ec = r32(u);
  ordem((ec >> 13 & 31) % 24, o);
  for (int k = 0; k < 4; k++) memcpy(d + 56 * k, u + 8 + 56 * o[k], 56);
  w32(enc, ec); w16(enc + 4, 0); w16(enc + 6, soma(d, sizeof d));
  cifra(d, sizeof d, ec);
  memcpy(enc + 8, d, sizeof d);
}

/* ---- nível: a experiência que cada curva de crescimento pede */
static long exp_do(int curva, long n) {
  long q = n * n * n;
  switch (curva) {
    case 0: return q;
    case 1: return n <= 50 ? q * (100 - n) / 50 : n <= 68 ? q * (150 - n) / 100 : n <= 98 ? q * ((1911 - 10 * n) / 3) / 500 : q * (160 - n) / 100;
    case 2: return n <= 15 ? q * ((n + 1) / 3 + 24) / 50 : n <= 36 ? q * (n + 14) / 50 : q * (n / 2 + 32) / 50;
    case 3: return 6 * q / 5 - 15 * n * n + 100 * n - 140;
    case 4: return 4 * q / 5;
    default: return 5 * q / 4;
  }
}
static int nivel(int curva, uint32_t xp) { int n = 1; while (n < 100 && (long)xp >= exp_do(curva, n + 1)) n++; return n; }

void pkn_mon_info(const uint8_t *u, int size, const PknTables *t, PknMonInfo *o) {
  int g5 = size == PKN_MON5;
  memset(o, 0, sizeof *o);
  uint8_t f = u[g5 ? 0x40 : 0x1D];
  uint32_t iv = r32(u + (g5 ? 0x38 : 0x74)), pid = r32(u + (g5 ? 0 : 0x18));
  o->species = r16(u + 8); o->item = r16(u + 0xA);
  o->form = f >> 3; o->gender = f & 4 ? 2 : f >> 1 & 1;
  o->lang = u[g5 ? 0x17 : 0xE3];
  o->egg = iv >> 30 & 1; o->nicknamed = iv >> 31 & 1;
  o->ability = u[g5 ? 0x15 : 0x14]; o->nature = u[g5 ? 0x41 : 0x1C];
  o->shiny = (r16(u + 0xC) ^ r16(u + 0xE) ^ (pid & 0xFFFF) ^ (pid >> 16)) < (g5 ? 8u : 16u);
  const uint8_t *p = pkn_personal(t, o->species, o->form);
  o->level = p ? nivel(p[0x15], r32(u + 0x10)) : 0;
  pkn_utf16_to_utf8(u + (g5 ? 0x48 : 0x40), g5 ? 11 : 13, o->name, sizeof o->name);
  pkn_utf16_to_utf8(u + (g5 ? 0x68 : 0xB0), g5 ? 8 : 13, o->ot, sizeof o->ot);
}

/* ---- fitas: a posição de cada uma no formato novo; as de concurso e as da Battle Tower viram contagem (conferidas uma a uma no Black 2) */
enum { CONC = 100, BAT = 101 };
static const struct { uint8_t t, n; } R3[] = {{CONC, 20}, {1, 1}, {BAT, 2}, {18, 1}, {7, 1}, {33, 1}, {34, 1}, {35, 1}, {22, 1}, {23, 1}, {24, 1}, {25, 1}},
  R4[] = {{2, 1}, {BAT, 6}, {8, 1}, {9, 1}, {10, 1}, {11, 1}, {12, 1}, {13, 1}, {14, 1}, {15, 1}, {16, 1}, {17, 1}, {19, 1}, {20, 1}, {28, 1}, {21, 1}, {36, 1}, {29, 1}, {30, 1}, {31, 1}, {32, 1}, {26, 1}, {27, 1}};
static int uns(uint32_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
static void fitas(const uint8_t *p, uint8_t *u) {
  uint64_t v = 0; int conc = uns(r32(p + 0x60) & 0xFFFFF), bat = 0;
  for (int k = 0; k < 2; k++) {
    uint32_t r = k ? r32(p + 0x24) & 0xFFFFFFF : r32(p + 0x3C); unsigned b = 0;
    for (size_t i = 0; i < (k ? sizeof R4 / sizeof *R4 : sizeof R3 / sizeof *R3); i++) {
      int t = k ? R4[i].t : R3[i].t, n = k ? R4[i].n : R3[i].n; uint32_t x = r >> b & ((1u << n) - 1);
      if (t == CONC) conc += uns(x);
      else if (t == BAT) bat += uns(x);
      else if (x) v |= 1ull << t;
      b += (unsigned)n;
    }
  }
  if (conc) v |= 1ull << 37;
  if (bat) v |= 1ull << 38;
  for (int i = 0; i < 6; i++) u[0x30 + i] = (uint8_t)(v >> 8 * i);
  u[0x38] = (uint8_t)conc; u[0x39] = (uint8_t)bat;
}

static void nome(uint8_t *out, const uint8_t *p, int n, int lang) { /* ♂ e ♀ têm códigos próprios em cada geração; em japonês o 3DS usa os do Unicode */
  for (int i = 0; i < n && i < 12; i++) {
    unsigned c = r16(p + 2 * i);
    if (c == 0xFFFF) break;
    if (c == 0x246D) c = 0xE08E;
    if (c == 0x246E) c = 0xE08F;
    if (lang == 1) c = c == 0xE08E ? 0x2642 : c == 0xE08F ? 0x2640 : c;
    w16(out + 2 * i, c);
  }
}

int pkn_convert_5_to_67(const uint8_t p[PKN_MON5], const PknTables *src, const PknTables *dst, const PknTrainer *to, uint8_t u[PKN_MON67]) {
  int g7 = pkn_group_gen(dst->group) == 7, sp = r16(p + 8), item = r16(p + 0xA), f = p[0x40] >> 3, lang = p[0x17];
  if (item && (sp == 487 || sp == 493 || sp == 649)) f = 0; /* a forma vinha do item, que fica no DS */
  const uint8_t *P = pkn_personal(dst, sp, f), *P5 = pkn_personal(src, sp, f);
  if (!P || !P5) return -1;
  memset(u, 0, PKN_MON67);
  uint32_t pid = r32(p), iv = r32(p + 0x38); unsigned x = r16(p + 0xC) ^ r16(p + 0xE) ^ (pid & 0xFFFF) ^ (pid >> 16);
  w32(u, pid);
  if (x >= 8 && x < 16) pid ^= 0x80000000u; /* o 3DS dobrou a chance de brilho: sem isto ele viraria brilhante */
  memcpy(u + 8, p + 8, 2); memcpy(u + 0xC, p + 0xC, 8); /* espécie, IDs e experiência; o item não vai */
  /* habilidade: a oculta fica na vaga oculta; a comum, na vaga em que o destino a tem ou, se não a tem mais, na vaga de antes */
  int ab = p[0x15], v = p[0x42] & 1 ? 2 : P[0x18] == ab ? 0 : P[0x19] == ab ? 1 : P5[0x18] == ab ? 0 : 1;
  if (!P[0x18 + v]) v = 0;
  u[0x14] = P[0x18 + v]; u[0x15] = (uint8_t)(1 << v);
  if (g7) { unsigned m = 0; for (int i = 0; i < 6; i++) m |= (p[0x16] >> i & 1u) << 2 * i; w16(u + 0x16, m); } /* na 7 cada marca tem duas cores */
  else u[0x2A] = p[0x16];
  w32(u + 0x18, pid);
  u[0x1C] = p[0x41]; u[0x1D] = (uint8_t)((p[0x40] & 7) | f << 3);
  for (int i = 0; i < 6; i++) u[0x1E + i] = p[0x18 + i] > 252 ? 252 : p[0x18 + i];
  memcpy(u + 0x24, p + 0x1E, 6);
  u[0x2B] = p[0x82];
  fitas(p, u);
  if (iv >> 31 || lang >= PKN_LANGS || !dst->names[lang]) nome(u + 0x40, p + 0x48, 11, lang);
  else for (int i = 0; i < 12; i++) w16(u + 0x40 + 2 * i, dst->names[lang][sp][i]); /* sem apelido: o nome da espécie como o 3DS escreve naquele idioma */
  for (int i = 0; i < 4; i++) {
    int mv = r16(p + 0x28 + 2 * i), up = p[0x34 + i] > 3 ? 3 : p[0x34 + i];
    if (mv >= dst->nmoves) return -1;
    w16(u + 0x5A + 2 * i, (unsigned)mv);
    if (mv) { u[0x62 + i] = (uint8_t)(dst->pp[mv] * (5 + up) / 5); u[0x66 + i] = (uint8_t)up; }
  }
  w32(u + 0x74, iv);
  /* o treinador que recebe, com a amizade de recém-chegado e a lembrança neutra */
  memcpy(u + 0x78, to->name, 24);
  u[0x92] = to->sex; u[0x93] = 1; u[0x94] = to->region; u[0x95] = to->country;
  u[0xA2] = P[0x14]; u[0xA4] = 1; u[0xA5] = 4;
  /* o treinador original, os locais e as datas */
  nome(u + 0xB0, p + 0x68, 8, lang);
  u[0xCA] = P[0x14];
  memcpy(u + 0xD1, p + 0x78, 6); /* datas do ovo e do encontro */
  memcpy(u + 0xD8, p + 0x7E, 4); /* locais */
  u[0xDC] = p[0x83]; u[0xDD] = p[0x84]; u[0xDE] = g7 ? 0 : p[0x85]; u[0xDF] = p[0x5F];
  u[0xE0] = to->country; u[0xE1] = to->region; u[0xE2] = to->console; u[0xE3] = (uint8_t)lang;
  return 0;
}
