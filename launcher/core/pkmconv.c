#include "pkmconv.h"

#include <string.h>

#include "pkmgb.h"
#include "pkmold.h"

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
  if (z == 8 + 4 * parte) { memset(out, 0, z); return 0; } /* tudo zero, sem cifra: aqui conta como vaga vazia, mas no 3DS o jogo mostra um ovo (pkn_mon67_empty) */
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
void pkn_mon67_empty(uint8_t enc[PKN_MON67]) { static const uint8_t nada[PKN_MON67]; pkn_mon67_seal(nada, enc); }

/* o de GBA: o cabeçalho fica em claro e as quatro partes são cifradas com uma chave só, sem gerador */
static int abre_mon3(const uint8_t *enc, uint8_t *out) {
  uint8_t d[48]; int o[4], z = 0;
  while (z < PKN_MON3 && !enc[z]) z++;
  if (z == PKN_MON3) { memset(out, 0, PKN_MON3); return 0; }
  uint32_t pid = r32(enc), k = pid ^ r32(enc + 4);
  for (int i = 0; i < 48; i += 4) w32(d + i, r32(enc + 32 + i) ^ k);
  ordem(pid % 24, o);
  memcpy(out, enc, 32);
  for (int i = 0; i < 4; i++) memcpy(out + 32 + 12 * o[i], d + 12 * i, 12);
  if (soma(d, 48) != r16(enc + 0x1C)) return -1;
  return r16(out + 32) ? 1 : 0;
}
static void fecha_mon3(const uint8_t *u, uint8_t *enc) {
  uint8_t d[48]; int o[4]; uint32_t pid = r32(u), k = pid ^ r32(u + 4);
  ordem(pid % 24, o);
  for (int i = 0; i < 4; i++) memcpy(d + 12 * i, u + 32 + 12 * o[i], 12);
  memcpy(enc, u, 32); w16(enc + 0x1C, soma(d, 48));
  for (int i = 0; i < 48; i += 4) w32(enc + 32 + i, r32(d + i) ^ k);
}
static void fecha_mon5(const uint8_t *u, uint8_t *enc) {
  uint8_t d[4 * 32]; int o[4];
  ordem((r32(u) >> 13 & 31) % 24, o);
  for (int k = 0; k < 4; k++) memcpy(d + 32 * k, u + 8 + 32 * o[k], 32);
  memcpy(enc, u, 4); w16(enc + 4, 0); w16(enc + 6, soma(d, sizeof d));
  cifra(d, sizeof d, r16(enc + 6));
  memcpy(enc + 8, d, sizeof d);
}
int pkn_mon_open(PknGroup g, const uint8_t *enc, uint8_t *out) {
  int n = pkn_group_gen(g);
  if (n < 3) return pkn_gb_open(n, enc, out);
  return n == 3 ? abre_mon3(enc, out) : n < 6 ? pkn_mon5_open(enc, out) : pkn_mon67_open(enc, out);
}
void pkn_mon_seal(PknGroup g, const uint8_t *u, uint8_t *enc) {
  int n = pkn_group_gen(g);
  if (n < 3) memcpy(enc, u, PKN_MONGB); else if (n == 3) fecha_mon3(u, enc); else if (n < 6) fecha_mon5(u, enc); else pkn_mon67_seal(u, enc);
}
void pkn_mon_empty(PknGroup g, uint8_t *enc) {
  int n = pkn_group_gen(g);
  if (n > 5) pkn_mon67_empty(enc); else if (n > 3) pkn_mon5_empty(enc); else memset(enc, 0, n < 3 ? PKN_MONGB : PKN_MON3);
}

/* ---- nível: a experiência que cada curva de crescimento pede */
long pkn_level_exp(int curva, long n) {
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
int pkn_level(int curva, uint32_t xp) { int n = 1; while (n < 100 && (long)xp >= pkn_level_exp(curva, n + 1)) n++; return n; }

/* o que nas gerações 3 e 4 sai do número de personalidade */
static int genero(int proporcao, uint32_t pid) { return proporcao == 255 ? 2 : proporcao == 254 ? 1 : proporcao && (int)(pid & 255) < proporcao; }
static int forma3(int sp, uint32_t pid, const PknTables *t) {
  return sp == 201 ? (int)(((pid >> 24 & 3) << 6 | (pid >> 16 & 3) << 4 | (pid >> 8 & 3) << 2 | (pid & 3)) % 28) : sp == 386 ? t->deoxys_form : 0;
}
static int especie3(const PknTables *t, int interno) { return interno > 0 && interno < t->nper ? t->national[interno] : 0; }
static int brilha(uint32_t ids, uint32_t pid) { return ((ids & 0xFFFF) ^ (ids >> 16) ^ (pid & 0xFFFF) ^ (pid >> 16)) < 8; }
static int apelido3(const uint8_t *u, const PknTables *t) { /* 0 = o nome é o da espécie, no idioma do cartucho */
  const uint8_t *a = u + 8, *b = t->raw_name[r16(u + 32)];
  if (u[0x12] != t->lang) return 1;
  for (int i = 0; i < 10; i++) { if (a[i] != b[i]) return 1; if (a[i] == 0xFF) return 0; }
  return b[10] != 0xFF;
}
/* Os stats das gerações 3 a 7: bases, potenciais e esforço vêm nesta ordem, PS primeiro e a velocidade antes dos especiais. */
static void stats(PknMonInfo *o, const uint8_t *base, uint32_t iv, const uint8_t *ev, unsigned treinado) {
  static const int BIT[6] = {0, 1, 2, 5, 3, 4}; /* a ordem dos bits do treino especial (geração 7), em que a velocidade é a última */
  for (int i = 0; i < 6; i++) {
    int v = (2 * base[i] + (treinado >> BIT[i] & 1 ? 31 : (int)(iv >> 5 * i & 31)) + ev[i] / 4) * o->level / 100;
    o->iv[i] = (int)(iv >> 5 * i & 31); o->ev[i] = ev[i];
    if (!i) { o->stats[0] = o->species == 292 ? 1 : v + o->level + 10; continue; } /* o Shedinja tem sempre 1 */
    v += 5;
    if (o->nature / 5 != o->nature % 5) { if (o->nature / 5 == i - 1) v = v * 110 / 100; else if (o->nature % 5 == i - 1) v = v * 90 / 100; }
    o->stats[i] = v;
  }
}
void pkn_mon_types(const PknTables *t, PknMonInfo *o) {
  pkn_types(t, o->species, o->form, o->types);
  for (int i = 0; i < 4; i++) o->move_type[i] = o->moves[i] > 0 && o->moves[i] < t->nmove_type ? t->move_type[o->moves[i]] : PKN_TYPE_NONE;
}
int pkn_region(int o) {
  static const uint8_t R[42] = {[1] = PKN_HOENN, [2] = PKN_HOENN, [3] = PKN_HOENN, [4] = PKN_KANTO, [5] = PKN_KANTO, [7] = PKN_JOHTO, [8] = PKN_JOHTO, [10] = PKN_SINNOH, [11] = PKN_SINNOH, [12] = PKN_SINNOH,
    [20] = PKN_UNOVA, [21] = PKN_UNOVA, [22] = PKN_UNOVA, [23] = PKN_UNOVA, [24] = PKN_KALOS, [25] = PKN_KALOS, [26] = PKN_HOENN, [27] = PKN_HOENN, [30] = PKN_ALOLA, [31] = PKN_ALOLA, [32] = PKN_ALOLA, [33] = PKN_ALOLA,
    [35] = PKN_KANTO, [36] = PKN_KANTO, [37] = PKN_KANTO, [38] = PKN_KANTO, [39] = PKN_JOHTO, [40] = PKN_JOHTO, [41] = PKN_JOHTO};
  return o > 0 && o < 42 ? R[o] : PKN_REGION_NONE;
}
static int origem_gen(int o) { return o < 1 ? 0 : o < 6 || o == 15 ? 3 : o < 13 ? 4 : o < 20 ? 0 : o < 24 ? 5 : o < 28 ? 6 : o < 34 ? 7 : o == 34 ? 0 : o < 39 ? 1 : 2; }
static int bola(int gen, int b) { /* as primeiras são os itens 1 a 16; as do HeartGold e do SoulSilver, a Dream Ball e a Beast Ball vieram depois */
  if (b < 1 || b > (gen == 3 ? 12 : gen == 4 ? 24 : gen < 7 ? 25 : 26)) return 0;
  return b < 17 ? b : b < 25 ? 475 + b : b == 25 ? 576 : 851;
}
static void data(PknMonInfo *o, const uint8_t *d) { /* ano, mês e dia */
  if (d[0] < 100 && d[1] >= 1 && d[1] <= 12 && d[2] >= 1 && d[2] <= 31) { o->met_date[0] = d[2]; o->met_date[1] = d[1]; o->met_date[2] = 2000 + d[0]; }
}
static void encontro3(const uint8_t *u, const PknTables *t, PknMonInfo *o) {
  int org = r16(u + 0x46), kanto = t->group == PKN_G_FRLG, l = u[0x45];
  o->ball = bola(3, org >> 11 & 15); o->origin = org >> 7 & 15; o->met_level = org & 127; o->hatched = !o->met_level && !o->egg; o->place = l;
  /* a numeração é uma só: até 87, Hoenn; dali em diante Kanto; de 197 em diante, os lugares novos do Emerald. O nome de cada um só está nos jogos da região dele e no Emerald */
  o->met = l == 254 ? PKN_MET_TRADE : l == 255 ? PKN_MET_EVENT : l == 253 ? PKN_MET_GIFT : t->group == PKN_G_E || kanto == (l >= 88 && l < 197) ? PKN_MET_PLACE : PKN_MET_REGION;
}
static void encontro(const uint8_t *u, const PknTables *t, PknMonInfo *o) {
  int gen = pkn_group_gen(t->group), g5 = gen < 6, pt = t->group == PKN_G_PT || t->group == PKN_G_HGSS;
  int l = r16(u + (g5 ? 0x80 : 0xDA)), ovo = r16(u + (g5 ? 0x7E : 0xD8));
  if (pt && r16(u + 0x46)) l = r16(u + 0x46); /* os lugares que o Diamond e o Pearl não têm ficam aqui */
  if (pt && r16(u + 0x44)) ovo = r16(u + 0x44);
  if (o->egg) l = ovo; /* o encontro fica vazio (ou com a troca) até ele chocar */
  o->origin = u[g5 ? 0x5F : 0xDF]; o->met_level = u[g5 ? 0x84 : 0xDD] & 127; o->hatched = ovo && !o->egg;
  o->ball = bola(gen, pt && u[0x86] ? u[0x86] : u[g5 ? 0x83 : 0xDC]);
  o->place = l; data(o, u + (g5 ? 0x7B : 0xD4) - (o->egg ? 3 : 0));
  o->met = origem_gen(o->origin) && origem_gen(o->origin) != gen ? PKN_MET_REGION : l ? PKN_MET_PLACE : PKN_MET_NONE;
}
static void info3(const uint8_t *u, const PknTables *t, PknMonInfo *o) {
  uint32_t pid = r32(u), iv = r32(u + 0x48); const uint8_t *p;
  o->species = especie3(t, r16(u + 32)); o->item = r16(u + 34); o->lang = u[0x12];
  o->egg = iv >> 30 & 1; o->nature = (int)(pid % 25); o->shiny = brilha(r32(u + 4), pid);
  if (!(p = pkn_personal(t, o->species, 0))) return;
  o->form = forma3(o->species, pid, t); o->gender = genero(p[16], pid);
  o->ability = iv >> 31 && p[23] ? p[23] : p[22]; o->nicknamed = apelido3(u, t);
  o->level = pkn_level(p[19], r32(u + 36));
  for (int i = 0; i < 4; i++) { o->moves[i] = r16(u + 44 + 2 * i); o->pp[i] = u[52 + i]; }
  o->exp = r32(u + 36); o->friendship = u[41]; o->hatch = o->egg ? u[41] : 0; o->pokerus = u[0x44];
  stats(o, p, iv, u + 56, 0);
  encontro3(u, t, o);
  pkn_mon_types(t, o);
  pkn_text3(u + 8, 10, o->lang == 1, o->name, sizeof o->name);
  pkn_text3(u + 0x14, 7, o->lang == 1, o->ot, sizeof o->ot);
}
void pkn_mon_info(const uint8_t *u, const PknTables *t, PknMonInfo *o) {
  int gen = pkn_group_gen(t->group), g5 = gen < 6;
  memset(o, 0, sizeof *o);
  if (gen < 3) { pkn_gb_info(u, t, o); return; }
  if (gen == 3) { info3(u, t, o); return; }
  uint8_t f = u[g5 ? 0x40 : 0x1D];
  uint32_t iv = r32(u + (g5 ? 0x38 : 0x74)), pid = r32(u + (g5 ? 0 : 0x18));
  o->species = r16(u + 8); o->item = r16(u + 0xA);
  o->form = f >> 3; o->gender = f & 4 ? 2 : f >> 1 & 1;
  o->lang = u[g5 ? 0x17 : 0xE3];
  o->egg = iv >> 30 & 1; o->nicknamed = iv >> 31 & 1;
  o->ability = u[g5 ? 0x15 : 0x14]; o->nature = gen == 4 ? (int)(pid % 25) : u[g5 ? 0x41 : 0x1C];
  o->shiny = (r16(u + 0xC) ^ r16(u + 0xE) ^ (pid & 0xFFFF) ^ (pid >> 16)) < (g5 ? 8u : 16u);
  const uint8_t *p = pkn_personal(t, o->species, o->form);
  o->level = p ? pkn_level(p[gen == 4 ? 0x13 : 0x15], r32(u + 0x10)) : 0;
  for (int i = 0; i < 4; i++) { o->moves[i] = r16(u + (g5 ? 0x28 : 0x5A) + 2 * i); o->pp[i] = u[(g5 ? 0x30 : 0x62) + i]; }
  o->exp = r32(u + 0x10); o->friendship = g5 ? u[0x14] : u[u[0x93] ? 0xA2 : 0xCA];
  o->pokerus = u[g5 ? 0x82 : 0x2B];
  o->hatch = o->egg ? o->friendship : 0; /* no ovo, a amizade é o contador */
  if (!g5) o->memories = u[0x38] + u[0x39];
  encontro(u, t, o);
  pkn_mon_types(t, o);
  if (p) stats(o, p, iv, u + (g5 ? 0x18 : 0x1E), gen == 7 ? u[0xDE] : 0);
  if (gen == 4) { pkn_text4(u + 0x48, 11, o->name, sizeof o->name); pkn_text4(u + 0x68, 8, o->ot, sizeof o->ot); return; }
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

static int mesmo_nome(const uint8_t *a, const uint8_t *b) { /* até o fim do texto: depois dele pode haver sobras */
  for (int i = 0; i < 12; i++) { if (r16(a + 2 * i) != r16(b + 2 * i)) return 0; if (!r16(a + 2 * i)) break; }
  return 1;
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

/* Quem está com ele passa a ser `to`. Se é o próprio treinador original, ele volta para as mãos dele, com a amizade de antes. */
static void recebe67(uint8_t *u, const PknTables *dst, const PknTrainer *to, int lembra) {
  const uint8_t *P = pkn_personal(dst, r16(u + 8), u[0x1D] >> 3);
  if (u[0x77] >> 6 & 1) return; /* o ovo é de quem o chocar */
  if (!memcmp(u + 0xC, to->id, 4) && u[0xDD] >> 7 == (to->sex & 1) && mesmo_nome(u + 0xB0, to->name)) { u[0x93] = 0; return; }
  u[0x93] = 1;
  if (u[0x92] != to->sex || !mesmo_nome(u + 0x78, to->name)) {
    memset(u + 0x78, 0, 26);
    memcpy(u + 0x78, to->name, 24);
    u[0x92] = to->sex; u[0xA2] = P ? P[0x14] : 70; u[0xA3] = 0;
    memset(u + 0xA4, 0, 6);
    if (lembra) { u[0xA4] = 1; u[0xA5] = 4; }
  }
  if (u[0x94] != to->region || u[0x95] != to->country) { memmove(u + 0x96, u + 0x94, 8); u[0x94] = to->region; u[0x95] = to->country; } /* os cinco últimos lugares do mundo por onde passou */
}
int pkn_convert_6_to_7(const uint8_t p[PKN_MON67], const PknTables *src, const PknTables *dst, const PknTrainer *to, uint8_t u[PKN_MON67]) {
  int sp = r16(p + 8), f = p[0x1D] >> 3, ab = p[0x14], v = p[0x15] & 4 ? 2 : p[0x15] & 2 ? 1 : 0; unsigned m = 0;
  if (r16(p + 0xA) && (sp == 487 || sp == 493 || sp == 649)) f = 0; /* a forma vinha do item, que não vai */
  const uint8_t *P = pkn_personal(dst, sp, f), *P6 = pkn_personal(src, sp, f);
  if (!P || !P6) return -1;
  memcpy(u, p, PKN_MON67);
  w16(u + 0xA, 0);
  u[0x1D] = (uint8_t)((p[0x1D] & 7) | f << 3);
  if (v < 2 && P6[0x18] != P6[0x19] && (ab == P6[0x18] || ab == P6[0x19])) v = ab == P6[0x19]; /* a vaga pela própria habilidade, se der */
  if (!P[0x18 + v]) v = 0;
  u[0x14] = P[0x18 + v]; u[0x15] = (uint8_t)(1 << v); /* a que a espécie tem nesta vaga no destino: a do Gengar mudou */
  for (int i = 0; i < 6; i++) m |= (p[0x2A] >> i & 1u) << 2 * i; /* as marcas ganharam duas cores e outro lugar, onde a 6 contava os golpes no saco de treino */
  w16(u + 0x16, m); u[0x2A] = 0;
  u[0xDE] = 0; /* era o tipo de terreno do encontro, só da geração 4; na 7 são os IVs treinados */
  for (int i = 0; i < 4; i++) {
    int mv = r16(p + 0x5A + 2 * i), up = p[0x66 + i] > 3 ? 3 : p[0x66 + i];
    if (mv >= dst->nmoves) return -1;
    u[0x62 + i] = mv ? (uint8_t)(dst->pp[mv] * (5 + up) / 5) : 0;
    if (r16(p + 0x6A + 2 * i) >= dst->nmoves) w16(u + 0x6A + 2 * i, 0);
  }
  recebe67(u, dst, to, 1);
  return 0;
}
int pkn_is_z_crystal(int i) { return (i >= 776 && i <= 836 && (i < 795 || i > 797)) || (i >= 921 && i <= 932) || i == 947; }
int pkn_convert_same(PknGroup g, const uint8_t *p, const PknTables *dst, const PknTrainer *to, uint8_t *u) {
  static const uint8_t N[8] = {0, PKN_MONGB, PKN_MONGB, PKN_MON3, PKN_MON5, PKN_MON5, PKN_MON67, PKN_MON67};
  int gen = pkn_group_gen(g);
  memcpy(u, p, N[gen]);
  if (gen < 6) return 0;
  if (gen == 7 && pkn_is_z_crystal(r16(u + 0xA))) w16(u + 0xA, 0);
  recebe67(u, dst, to, gen == 6);
  return 0;
}

/* ---- 3 para 4: o que o Pal Park grava quando o Pokémon é capturado lá */
static unsigned letra34(const PknTables *t, int c, int lang) {
  static const uint16_t ABRE[9] = {0xEA, 0xEA, 0x1B4, 0x1B7, 0x1B4, 0x1B6, 0xEA, 0x1B4, 0xEA}, FECHA[9] = {0xEB, 0xEB, 0x1B5, 0x1B8, 0x1B5, 0x1B4, 0xEB, 0x1B5, 0xEB};
  if (!c) return lang == 1 ? 1 : 0x1DE;
  if (lang == 1) return t->letters[c][0];
  if (c == 0xB1 || c == 0xB2) return (c == 0xB1 ? ABRE : FECHA)[lang < 9 ? lang : 0]; /* as aspas mudam com o idioma */
  return t->letters[c][1];
}
static void nome34(const PknTables *t, uint8_t *out, int cabe, const uint8_t *p, int n, int lang) { /* cabe: letras do campo, com o fim */
  int k = 0;
  memset(out, 0xFF, 2 * (size_t)cabe);
  while (k < n && p[k] != 0xFF && p[k] < 0xF7) { w16(out + 2 * k, letra34(t, p[k], lang)); k++; }
  if (k < n && p[k] != 0xFF) for (int i = 0; i < cabe - 1 && i < 10; i++) w16(out + 2 * i, 0x1AC); /* um código sem letra: o jogo troca o nome inteiro por interrogações */
}
int pkn_convert_3_to_4(const uint8_t u[PKN_MON3], const PknTables *src, const PknTables *dst, PknDate hoje, uint8_t q[PKN_MON5]) {
  uint32_t pid = r32(u), iv = r32(u + 0x48), rb = r32(u + 0x4C), fitas4 = 0;
  int sp = especie3(src, r16(u + 32)), it = r16(u + 34), lang = u[0x12], org = r16(u + 0x46);
  const uint8_t *a = pkn_personal(src, sp, 0), *b = pkn_personal(dst, sp, 0);
  if (!a || !b || it >= dst->nfrom3) return -1;
  memset(q, 0, PKN_MON5);
  w32(q, pid); w16(q + 8, (unsigned)sp); w16(q + 0xA, it ? dst->item_from3[it] : 0);
  memcpy(q + 0xC, u + 4, 4); memcpy(q + 0x10, u + 36, 4);
  q[0x14] = 70; q[0x15] = iv >> 31 && a[23] ? a[23] : a[22]; q[0x16] = u[0x1B]; q[0x17] = (uint8_t)lang;
  memcpy(q + 0x18, u + 0x38, 12); /* esforço e concurso */
  for (int i = 0; i < 4; i++) {
    int m = r16(u + 0x2C + 2 * i), up = u[40] >> 2 * i & 3;
    if (m >= dst->nmoves) return -1;
    w16(q + 0x28 + 2 * i, (unsigned)m);
    q[0x30 + i] = m ? (uint8_t)(dst->pp[m] * (5 + up) / 5) : 0; q[0x34 + i] = (uint8_t)up;
  }
  w32(q + 0x38, (iv & 0x3FFFFFFF) | (apelido3(u, src) ? 0x80000000u : 0));
  for (int k = 0; k < 5; k++) { unsigned v = rb >> 3 * k & 7; if (v < 5) fitas4 |= ((1u << v) - 1) << 4 * k; } /* a contagem de cada concurso vira uma fita por nível */
  w32(q + 0x3C, fitas4 | (rb >> 15 & 0xFFF) << 20);
  q[0x40] = (uint8_t)(rb >> 31 | (unsigned)genero(b[16], pid) << 1 | (unsigned)forma3(sp, pid, src) << 3);
  nome34(dst, q + 0x48, 11, u + 8, 10, lang);
  nome34(dst, q + 0x68, 8, u + 0x14, 7, lang);
  q[0x5F] = org >> 7 & 15;
  q[0x7B] = (uint8_t)(hoje.year - 2000); q[0x7C] = (uint8_t)hoje.month; q[0x7D] = (uint8_t)hoje.day;
  w16(q + 0x80, 55); /* "Pal Park" */
  if (dst->group != PKN_G_DP) w16(q + 0x46, 55);
  q[0x82] = u[0x44]; q[0x83] = org >> 11 & 15;
  q[0x84] = (uint8_t)(pkn_level(b[19], r32(u + 36)) | (org >> 8 & 0x80));
  if (dst->group == PKN_G_HGSS) q[0x86] = org >> 11 & 15;
  return 0;
}

/* ---- 4 para 5: o Poké Transfer. O item volta para a mochila de origem (quem chama cuida disso). */
static void nome45(const PknTables *t, uint8_t *q, int cabe) { /* o que vem depois do fim fica como estava: o jogo não o troca */
  for (int i = 0; i < cabe; i++) {
    int c = r16(q + 2 * i);
    if (c == 0xFFFF) break;
    w16(q + 2 * i, c < t->ncharset && t->charset[c] ? t->charset[c] : '?');
  }
  w16(q + 2 * (cabe - 1), 0xFFFF);
}
int pkn_convert_4_to_5(const uint8_t p[PKN_MON5], const PknTables *src, const PknTables *dst, PknDate hoje, uint8_t q[PKN_MON5]) {
  uint32_t pid = r32(p); int sp = r16(p + 8), loc = r16(p + 0x80), novo = 30001;
  const uint8_t *a = pkn_personal(src, sp, 0);
  if (!a || !pkn_personal(dst, sp, 0)) return -1;
  memcpy(q, p, PKN_MON5);
  if (r16(p + 0xA) && (sp == 487 || sp == 493)) { q[0x40] &= 7; q[0x15] = a[23] && (pid & 1) ? a[23] : a[22]; } /* a forma vinha do item */
  w16(q + 0xA, 0);
  q[0x14] = 70; q[0x41] = (uint8_t)(pid % 25); memset(q + 0x44, 0, 4);
  if ((p[0x5F] == 7 || p[0x5F] == 8) && p[0x86]) q[0x83] = p[0x86]; /* as bolas do HeartGold e do SoulSilver ficavam num campo à parte */
  w16(q + 0x86, 0);
  nome45(dst, q + 0x48, 11); nome45(dst, q + 0x68, 8);
  if ((loc == 3008 || loc == 3060) && (p[0x40] & 1)) { /* os Pokémon de evento que abrem os encontros do Zorua e do Zoroark */
    if (sp == 251) novo = 30010;
    else if (sp >= 243 && sp <= 245 && brilha(r32(p + 0xC), pid)) novo = 30012;
  }
  w16(q + 0x80, (unsigned)novo);
  q[0x7B] = (uint8_t)(hoje.year - 2000); q[0x7C] = (uint8_t)hoje.month; q[0x7D] = (uint8_t)hoje.day;
  q[0x84] = (uint8_t)((p[0x84] & 0x80) | pkn_level(a[19], r32(p + 0x10)));
  for (int i = 0; i < 4; i++) {
    int m = r16(p + 0x28 + 2 * i);
    if (m >= dst->nmoves) return -1;
    q[0x30 + i] = m ? (uint8_t)(dst->pp[m] * (5 + p[0x34 + i]) / 5) : 0;
  }
  q[0x40] = (uint8_t)((q[0x40] & 0xF9) | genero(a[16], pid) << 1);
  return 0;
}
