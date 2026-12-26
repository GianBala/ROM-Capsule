#include "pkmold.h"

#include <stdlib.h>
#include <string.h>

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void w16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, v & 0xFFFF); w16(p + 2, v >> 16); }

/* ---- letras */
unsigned pkn_char4(int c) { /* os trechos em que os dois códigos andam juntos; as sílabas coreanas ficam de fora (a ordem delas é outra, e só a ROM da geração 5 a tem) */
  static const uint16_t T[][3] = {
    {0x1, 0x3000, 1}, {0x2, 0x3041, 77}, {0x4f, 0x308f, 1}, {0x50, 0x3092, 2}, {0x52, 0x30a1, 77}, {0x9f, 0x30ef, 1}, {0xa0, 0x30f2, 2}, {0xa2, 0xff10, 10}, {0xac, 0xff21, 26},
    {0xc6, 0xff41, 26}, {0xe1, 0xff01, 1}, {0xe2, 0xff1f, 1}, {0xe3, 0x3001, 2}, {0xe5, 0x2026, 1}, {0xe6, 0x30fb, 1}, {0xe7, 0xff0f, 1}, {0xe8, 0x300c, 4}, {0xec, 0xff08, 2},
    {0xee, 0x2642, 1}, {0xef, 0x2640, 1}, {0xf0, 0xff0b, 1}, {0xf1, 0x30fc, 1}, {0xf2, 0xd7, 1}, {0xf3, 0xf7, 1}, {0xf4, 0xff1d, 1}, {0xf5, 0xff5e, 1}, {0xf6, 0xff1a, 2},
    {0xf8, 0xff0e, 1}, {0xf9, 0xff0c, 1}, {0xfa, 0x2660, 1}, {0xfb, 0x2663, 1}, {0xfc, 0x2665, 2}, {0xfe, 0x2605, 1}, {0xff, 0x25ce, 1}, {0x100, 0x25cb, 1}, {0x101, 0x25a1, 1},
    {0x102, 0x25b3, 1}, {0x103, 0x25c7, 1}, {0x104, 0xff20, 1}, {0x105, 0x266a, 1}, {0x106, 0xff05, 1}, {0x107, 0x2600, 4}, {0x10b, 0x2460, 7}, {0x121, 0x30, 10}, {0x12b, 0x41, 26},
    {0x145, 0x61, 26}, {0x15f, 0xc0, 64}, {0x19f, 0x152, 2}, {0x1a9, 0xa1, 1}, {0x1aa, 0xbf, 1}, {0x1ab, 0x21, 1}, {0x1ac, 0x3f, 1}, {0x1ad, 0x2c, 1}, {0x1ae, 0x2e, 1},
    {0x1af, 0x2026, 1}, {0x1b0, 0xb7, 1}, {0x1b1, 0x2f, 1}, {0x1b2, 0x2018, 2}, {0x1b4, 0x201c, 3}, {0x1b7, 0xab, 1}, {0x1b8, 0xbb, 1}, {0x1b9, 0x28, 2}, {0x1bb, 0x2642, 1},
    {0x1bc, 0x2640, 1}, {0x1bd, 0x2b, 1}, {0x1be, 0x2d, 1}, {0x1bf, 0x2a, 1}, {0x1c0, 0x23, 1}, {0x1c1, 0x3d, 1}, {0x1c2, 0x26, 1}, {0x1c3, 0x7e, 1}, {0x1c4, 0x3a, 2},
    {0x1d0, 0x40, 1}, {0x1d2, 0x25, 1}, {0x1de, 0x20, 1}};
  for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (c >= T[i][0] && c < T[i][0] + T[i][2]) return (unsigned)(T[i][1] + c - T[i][0]);
  return 0;
}
unsigned pkn_char3(int c, int jp) {
  static const uint8_t KANA[80] = {2, 4, 6, 8, 10, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31, 33, 36, 38, 40, 42, 43, 44, 45, 46, 47, 50, 53, 56, 59, 62, 63, 64, 65, 66, 68, 70, 72, 73, 74,
                                   75, 76, 77, 79, 82, 83, 1, 3, 5, 7, 9, 67, 69, 71, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, 32, 34, 37, 39, 41, 48, 51, 54, 57, 60, 49, 52, 55, 58, 61, 35};
  static const uint16_t LAT[] = {0xC0, 0xC1, 0xC2, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0, 0xCE, 0xCF, 0xD2, 0xD3, 0xD4, 0x152, 0xD9, 0xDA, 0xDB, 0xD1, 0xDF, 0xE0, 0xE1, 0, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB,
                                 0xEC, 0, 0xEE, 0xEF, 0xF2, 0xF3, 0xF4, 0x153, 0xF9, 0xFA, 0xFB, 0xF1, 0xBA, 0xAA, 0, 0x26, 0x2B};
  static const uint16_t SIM[] = {'!', '?', '.', '-', 0xB7, 0x2026, 0x201C, 0x201D, 0x2018, 0x2019, 0x2642, 0x2640, '$', ',', 0xD7, '/'}; /* de 0xAB a 0xBA */
  static const uint16_t FIM[] = {':', 0xC4, 0xD6, 0xDC, 0xE4, 0xF6, 0xFC}; /* de 0xF0 a 0xF6 */
  if (!c) return ' ';
  if (jp && c <= 160) return 0x3040u + KANA[(c - 1) % 80] + (c > 80 ? 0x60 : 0);
  if (!jp && c <= (int)(sizeof LAT / sizeof *LAT)) return LAT[c - 1];
  if (c >= 0xA1 && c <= 0xAA) return (unsigned)('0' + c - 0xA1);
  if (jp && c == 0xAE) return 0x30FC;
  if (jp && c == 0xAD) return 0x3002;
  if (c >= 0xAB && c <= 0xBA) return SIM[c - 0xAB];
  if (c >= 0xBB && c <= 0xD4) return (unsigned)('A' + c - 0xBB);
  if (c >= 0xD5 && c <= 0xEE) return (unsigned)('a' + c - 0xD5);
  if (c >= 0xF0 && c <= 0xF6) return FIM[c - 0xF0];
  return !jp && c == 0x5C ? '(' : !jp && c == 0x5D ? ')' : !jp && c == 0x5B ? '%' : 0;
}
static size_t poe(char *o, size_t k, size_t n, unsigned c) { /* mais uma letra em UTF-8; sem espaço, para */
  if (k + 4 > n) return k;
  if (c < 0x80) o[k++] = (char)c;
  else if (c < 0x800) { o[k++] = (char)(0xC0 | c >> 6); o[k++] = (char)(0x80 | (c & 63)); }
  else { o[k++] = (char)(0xE0 | c >> 12); o[k++] = (char)(0x80 | (c >> 6 & 63)); o[k++] = (char)(0x80 | (c & 63)); }
  return k;
}
void pkn_text3(const uint8_t *p, int max, int jp, char *out, size_t n) {
  size_t k = 0;
  for (int i = 0; i < max && p[i] != 0xFF; i++) { unsigned c = pkn_char3(p[i], jp); k = poe(out, k, n, c ? c : '?'); }
  if (n) out[k] = 0;
}
void pkn_text4(const uint8_t *p, int max, char *out, size_t n) {
  size_t k = 0;
  for (int i = 0; i < max && r16(p + 2 * i) != 0xFFFF; i++) { unsigned c = pkn_char4(r16(p + 2 * i)); k = poe(out, k, n, c ? c : '?'); }
  if (n) out[k] = 0;
}

/* ---- tabelas das ROMs */
const uint8_t *pkn_find(const uint8_t *d, size_t n, const uint8_t *pat, size_t pn, size_t precisa) {
  if (precisa < pn) precisa = pn;
  if (n < precisa) return NULL;
  for (const uint8_t *p = d, *fim = d + n - precisa + 1; p < fim && (p = memchr(p, pat[0], (size_t)(fim - p))); p++) if (!memcmp(p, pat, pn)) return p;
  return NULL;
}
static int idioma(const char *cod) { static const char L[] = "?JEFIDUSK"; const char *p = strchr(L + 1, cod[3]); return p && cod[3] ? (int)(p - L) : 0; }

int pkn_tables_gen3(PknRom *r, PknTables *t) {
  static const uint8_t NAT[] = {1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6, 0, 7, 0, 8, 0, 9, 0, 10, 0}, PER[] = {45, 49, 49, 45, 65, 65, 12, 3, 45}, /* o Bulbasaur */
    NOME[] = {0xBC, 0xCF, 0xC6, 0xBC, 0xBB, 0xCD, 0xBB, 0xCF, 0xCC, 0xFF, 0x00, 0xC3, 0xD0, 0xD3, 0xCD, 0xBB, 0xCF, 0xCC, 0xFF}; /* BULBASAUR, IVYSAUR */
  PknBuf c;
  int ret = -1;
  if (pkn_rom_code(r, &c)) return -1;
  t->per_size = 28; t->nper = 412; t->max_species = 386; t->lang = idioma(pkn_rom_code_str(r));
  t->deoxys_form = t->group == PKN_G_RS ? 0 : t->group == PKN_G_E ? 3 : pkn_rom_code_str(r)[2] == 'R' ? 1 : 2;
  t->version = t->group == PKN_G_E ? 3 : t->group == PKN_G_RS ? 1 + (pkn_rom_code_str(r)[2] == 'V') : 4 + (pkn_rom_code_str(r)[2] == 'G');
  const uint8_t *p = c.d, *q; /* há mais de uma lista que começa por 1, 2, 3: a certa pula do 251 para as espécies da geração 3 fora de ordem */
  while ((p = pkn_find(p, c.n - (size_t)(p - c.d), NAT, sizeof NAT, 2 * 411)) && !(r16(p + 2 * 276) == 252 && r16(p + 2 * 277) == 253 && r16(p + 2 * 278) == 254)) p++;
  if (!p || !(t->national = calloc(412, sizeof *t->national))) goto fim;
  for (int i = 1; i < 412; i++) {
    int s = r16(p + 2 * (i - 1));
    if (s < 1 || s > 386 || t->internal[s]) continue; /* os números 252 a 276 não são de ninguém */
    t->national[i] = (uint16_t)s; t->internal[s] = (uint16_t)i;
  }
  for (int s = 1; s <= 386; s++) if (!t->internal[s]) goto fim;
  if (!(p = pkn_find(c.d, c.n, PER, sizeof PER, 28 * 411)) || p - c.d < 28 || !(t->personal = malloc(412 * 28))) goto fim;
  memcpy(t->personal, p - 28, 412 * 28);
  static const uint8_t DEOXYS[4][6] = {{50, 150, 50, 150, 150, 50}, {50, 180, 20, 150, 180, 20}, {50, 70, 160, 90, 70, 160}, {50, 95, 90, 180, 95, 90}};
  memcpy(t->personal + 28 * t->internal[386], DEOXYS[t->deoxys_form], 6); /* a tabela tem sempre a forma normal: a do jogo está à parte, no código */
  static const uint8_t GOLPES[] = {0, 40, 0, 100, 35}, GOLPE2[] = {43, 50, 1, 100, 25}; /* o Pound e o Karate Chop, em linhas de 12 bytes: efeito, força, tipo, acerto e PP */
  for (q = c.d; (q = pkn_find(q, c.n - (size_t)(q - c.d), GOLPES, sizeof GOLPES, 354 * 12)) && memcmp(q + 12, GOLPE2, sizeof GOLPE2); q++) {}
  if (!q || q - c.d < 12 || pkn_load_move_types(t, q - 12, 355, 12, 2) || !(t->pp = calloc(355, 1))) goto fim;
  t->nmoves = 355;
  for (int i = 1; i < 355; i++) t->pp[i] = q[12 * (i - 1) + 4];
  if (!(q = pkn_find(c.d, c.n, NOME, sizeof NOME, 11 * 411)) || q - c.d < 11 || !(t->raw_name = malloc(412 * 11))) goto fim;
  memcpy(t->raw_name, q - 11, 412 * 11);
  ret = 0;
fim:
  pkn_buf_free(&c);
  return ret;
}

static void le_letras(const PknBuf *c, PknTables *t) { /* a tabela começa pelo código 0, que o Diamond e o Pearl preenchem de um jeito e os outros de outro */
  static const uint8_t SIG[] = {3, 0, 3, 0, 5, 0, 5, 0, 7, 0, 7, 0, 9, 0, 9, 0};
  const uint8_t *p = c->d;
  while (!t->letters[1][0] && (p = pkn_find(p, c->n - (size_t)(p - c->d), SIG, sizeof SIG, 246 * 4))) {
    if (p - c->d >= 4 && r16(p + 4 * (0xBB - 1) + 2) == 0x12B && r16(p + 4 * (0xD5 - 1) + 2) == 0x145) for (int i = 1; i < 247; i++) { t->letters[i][0] = r16(p + 4 * (i - 1)); t->letters[i][1] = r16(p + 4 * (i - 1) + 2); }
    p++;
  }
}
static void le_proibidos(const PknBuf *c, PknTables *t) { /* os oito golpes de HM em u32 e, 0x40 adiante, os itens, até um zero */
  static const uint8_t SIG[] = {15, 0, 0, 0, 19, 0, 0, 0, 57, 0, 0, 0, 70, 0, 0, 0, 148, 0, 0, 0, 249, 0, 0, 0, 127, 0, 0, 0, 0x23, 1, 0, 0};
  const uint8_t *p = pkn_find(c->d, c->n, SIG, sizeof SIG, 0x42), *fim = c->d + c->n;
  if (!p) return;
  int n = 0;
  for (const uint8_t *q = p + 0x40; q + 2 <= fim && r16(q); q += 2) { if (n == 256 || r16(q) > 400) return; t->no_item[n++] = r16(q); }
  if (n < 100) return;
  for (int i = 0; i < 8; i++) t->no_move[i] = r16(p + 4 * i);
  t->nno_item = n;
}
int pkn_tables_gen4(PknRom *r, PknTables *t) {
  static const struct { const char *per, *mov, *item; int nitems; } CFG[] = {
    [PKN_G_DP] = {"poketool/personal/personal.narc", "poketool/waza/waza_tbl.narc", "itemtool/itemdata/item_data.narc", 465},
    [PKN_G_PT] = {"poketool/personal/pl_personal.narc", "poketool/waza/pl_waza_tbl.narc", "itemtool/itemdata/pl_item_data.narc", 468},
    [PKN_G_HGSS] = {"a/0/0/2", "a/0/1/1", "a/0/1/7", 537}};
  static const uint8_t ITENS[] = {1, 0, 2, 0, 3, 0, 1, 0, 2, 0, 4, 0, 5, 0, 2, 0, 3, 0, 6, 0, 7, 0, 3, 0}; /* o arquivo de dados, os dois do ícone e o número no GBA dos itens 1, 2 e 3 */
  PknPack p = {0}; PknBuf c = {0};
  t->per_size = 44; t->max_species = 493; t->lang = idioma(pkn_rom_code_str(r));
  int pearl = !memcmp(pkn_rom_code_str(r), "APA", 3); /* o Pearl tem uma lista só dele */
  if (pkn_rom_pack(r, pearl ? "poketool/personal_pearl/personal.narc" : CFG[t->group].per, &p) || p.count < 494 || !(t->personal = calloc((size_t)p.count, 44))) goto ruim;
  for (int i = 1; i < p.count; i++) { if (p.at[i][1] < 44) goto ruim; memcpy(t->personal + 44 * i, p.d + p.at[i][0], 44); }
  t->nper = p.count;
  pkn_pack_free(&p);
  if (pkn_rom_pack(r, CFG[t->group].mov, &p) || p.count < 468 || !(t->pp = calloc((size_t)p.count, 1)) || !(t->move_type = malloc(468))) goto ruim;
  t->nmove_type = 468; memset(t->move_type, PKN_TYPE_NONE, 468);
  for (int i = 1; i < p.count; i++) if (p.at[i][1] > 6) { t->pp[i] = p.d[p.at[i][0] + 6]; if (i < 468) t->move_type[i] = (uint8_t)pkn_type_of(4, p.d[p.at[i][0] + 4]); }
  t->nmoves = 468; /* a tabela tem linhas sem golpe depois do Shadow Force */
  pkn_pack_free(&p);
  t->nitems = CFG[t->group].nitems; t->nfrom3 = 377;
  if (pkn_rom_code(r, &c) || pkn_rom_pack(r, CFG[t->group].item, &p) || !(t->pocket = malloc((size_t)t->nitems)) || !(t->item_icon = calloc((size_t)t->nitems, sizeof *t->item_icon)) || !(t->item_from3 = calloc((size_t)t->nfrom3, sizeof *t->item_from3))) goto ruim;
  const uint8_t *q = pkn_find(c.d, c.n, ITENS, sizeof ITENS, 8 * (size_t)(t->nitems - 1));
  if (!q) goto ruim;
  memset(t->pocket, 0xFF, (size_t)t->nitems);
  for (int i = 1; i < t->nitems; i++, q += 8) {
    int f = r16(q), velho = r16(q + 6);
    t->item_icon[i][0] = r16(q + 2); t->item_icon[i][1] = r16(q + 4);
    if (f > 0 && f < p.count && p.at[f][1] >= 10) t->pocket[i] = r16(p.d + p.at[f][0] + 8) >> 7 & 7; /* os números sem item apontam para o arquivo 0 */
    if (velho && velho < t->nfrom3 && !t->item_from3[velho]) t->item_from3[velho] = (uint16_t)i;
  }
  pkn_pack_free(&p);
  /* o Pal Park é uma parte do código à parte, exceto as letras no Diamond e no Pearl */
  for (int i = 0; ; i++) {
    le_letras(&c, t);
    if (!t->nno_item) le_proibidos(&c, t);
    pkn_buf_free(&c);
    if (t->letters[1][0] && t->nno_item) return 0;
    if (pkn_rom_overlay(r, i, &c)) break;
  }
ruim:
  pkn_pack_free(&p); pkn_buf_free(&c);
  return -1;
}

/* O Poké Transfer é um programa que o Black e o White mandam ao outro DS; as letras das duas gerações estão nele, em pares (UTF-16, código da 4), na ordem do UTF-16. */
int pkn_tables_gen5(PknRom *r, PknTables *t) {
  static const uint8_t SIG[] = {0x00, 0x30, 1, 0, 0x41, 0x30, 2, 0, 0x42, 0x30, 3, 0};
  PknPack p = {0}; PknBuf f = {0}, c = {0}; int ret = -1, n = 0;
  if (pkn_rom_pack(r, "a/0/2/1", &p) || p.count < 560 || !(t->pp = calloc((size_t)p.count, 1)) || !(t->move_type = malloc((size_t)p.count))) goto fim;
  t->nmove_type = p.count; memset(t->move_type, PKN_TYPE_NONE, (size_t)p.count);
  for (int i = 1; i < p.count; i++) if (p.at[i][1] > 5) { t->pp[i] = p.d[p.at[i][0] + 5]; t->move_type[i] = (uint8_t)pkn_type_of(5, p.d[p.at[i][0]]); }
  t->nmoves = p.count;
  if (pkn_rom_file(r, "dl_rom/child_r_eng.srl", &f) || f.n < 0x200) goto fim;
  uint32_t o = r32(f.d + 0x20), z = r32(f.d + 0x2C);
  if ((uint64_t)o + z > f.n || pkn_blz(f.d + o, z, &c)) goto fim;
  const uint8_t *q = pkn_find(c.d, c.n, SIG, sizeof SIG, 2800 * 4);
  t->ncharset = 0x1200;
  if (!q || !(t->charset = calloc((size_t)t->ncharset, sizeof *t->charset))) goto fim;
  for (; q + 4 <= c.d + c.n && n < 2815; q += 4, n++) {
    int cod = r16(q + 2);
    if (!cod || cod >= t->ncharset) goto fim;
    if (!t->charset[cod]) t->charset[cod] = r16(q);
  }
  if (t->charset[0x12B] == 'A' && t->charset[0x1111]) ret = 0;
fim:
  pkn_pack_free(&p); pkn_buf_free(&f); pkn_buf_free(&c);
  return ret;
}

/* ---- saves da geração 3: 14 setores de 4 KiB em cada uma das duas cópias, com número, soma, marca e contador no fim; as caixas são os setores 5 a 13, seguidos. Aqui elas ficam num
 * espaço contínuo depois do arquivo, e voltam para os setores em pkn_seal_gen3. */
#define SET 0x1000u
#define PC3 (8 * 0xF80 + 0x7D0)
static unsigned soma3(const uint8_t *p) { uint32_t s = 0; for (int i = 0; i < 0xF80; i += 4) s += r32(p + i); return ((s >> 16) + s) & 0xFFFF; }
static int copia3(const uint8_t *d, uint32_t set[14], uint32_t *cont) {
  unsigned tem = 0;
  for (uint32_t k = 0; k < 14; k++) {
    const uint8_t *p = d + SET * k; int id = r16(p + 0xFF4);
    if (r32(p + 0xFF8) != 0x08012025 || id > 13 || tem >> id & 1 || soma3(p) != r16(p + 0xFF6)) return 0;
    tem |= 1u << id; set[id] = SET * k; *cont = r32(p + 0xFFC);
  }
  return 1;
}
static int atual3(const PknSave *s, uint32_t set[14]) { /* a cópia que o jogo leria: a do contador maior */
  uint32_t a[14], b[14], ca = 0, cb = 0;
  int va = copia3(s->file, a, &ca), vb = copia3(s->file + 14 * SET, b, &cb);
  if (!va && !vb) return -1;
  int seg = vb && (!va || (int32_t)(cb - ca) > 0);
  for (int i = 0; i < 14; i++) set[i] = seg ? 14 * SET + b[i] : a[i];
  return 0;
}
static int novo(const PknSave *s, size_t n) { for (size_t i = 0; i < n; i++) if (s->file[i] != 0xFF && s->file[i]) return 0; return 1; }
PknSaveStatus pkn_parse_gen3(PknSave *s) {
  uint32_t set[14];
  if (!s->file_n) return PKN_SV_EMPTY;
  if (s->file_n < 0x20000) return PKN_SV_DAMAGED;
  if (atual3(s, set)) return novo(s, 28 * SET) ? PKN_SV_EMPTY : PKN_SV_DAMAGED;
  uint8_t *b = realloc(s->file, s->file_n + PC3);
  if (!b) return PKN_SV_IO;
  s->file = b; s->extra = PC3;
  s->m = b + s->file_n; s->m_n = PC3; s->gen = b + set[0];
  for (uint32_t k = 0; k < 9; k++) memcpy(s->m + 0xF80 * k, b + set[5 + k], k < 8 ? 0xF80 : 0x7D0);
  s->boxes = 14; s->slot_size = 80; s->box_off = 4; s->box_step = 30 * 80;
  return PKN_SV_OK;
}
void pkn_seal_gen3(PknSave *s) {
  uint32_t set[14];
  if (atual3(s, set)) return;
  for (uint32_t k = 0; k < 9; k++) {
    uint8_t *p = s->file + set[5 + k];
    memcpy(p, s->m + 0xF80 * k, k < 8 ? 0xF80 : 0x7D0);
    w16(p + 0xFF6, soma3(p));
  }
}

static int ligado(const uint8_t *l, int bit) { return l[bit >> 3] >> (bit & 7) & 1; }
static void poe_bit(uint8_t *l, int bit, int v) { l[bit >> 3] = (uint8_t)((l[bit >> 3] & ~(1 << (bit & 7))) | (v & 1) << (bit & 7)); }

/* A Pokédex da geração 3: os pegos e uma lista dos vistos no bloco 0, mais duas cópias dos vistos nos blocos 1 a 4 (um espaço só, cortado em setores), onde também estão os sinais e as
 * variáveis do jogo. A soma do setor é refeita logo depois de cada mudança: é por ela que atual3 acha a cópia em uso. */
typedef struct { uint16_t visto1, visto2, sinais, tem, vars, var, nacional, valor; uint8_t marca, onde; } Dex3;
static Dex3 dex3(PknGroup g) {
  return g == PKN_G_RS ? (Dex3){0x938, 0x3A8C, 0x1220, 0x801, 0x1340, 0x46, 0x836, 0x302, 0xDA, 0x1A} : g == PKN_G_E ? (Dex3){0x988, 0x3B24, 0x1270, 0x861, 0x139C, 0x46, 0x896, 0x302, 0xDA, 0x1A}
                       : (Dex3){0x5F8, 0x3A18, 0xEE0, 0x829, 0x1000, 0x4E, 0x840, 0x6258, 0xB9, 0x1B};
}
static uint8_t *em3(const PknSave *s, const uint32_t set[14], unsigned off) { return s->file + set[1 + off / 0xF80] + off % 0xF80; }
int pkn_gen3_has_dex(const PknSave *s) {
  uint32_t set[14]; Dex3 x = dex3(s->group);
  return !atual3(s, set) && ligado(em3(s, set, x.sinais + (unsigned)x.tem / 8), x.tem & 7);
}
int pkn_in_hoenn(int sp) {
  static const uint8_t VELHOS[] = {25, 26, 27, 28, 37, 38, 39, 40, 41, 42, 43, 44, 45, 54, 55, 63, 64, 65, 66, 67, 68, 72, 73, 74, 75, 76, 81, 82, 84, 85, 88, 89, 100, 101, 109, 110, 111, 112, 116, 117, 118, 119, 120,
    121, 127, 129, 130, 169, 170, 171, 172, 174, 177, 178, 182, 183, 184, 202, 203, 214, 218, 219, 222, 227, 230, 231, 232};
  for (size_t i = 0; i < sizeof VELHOS; i++) if (VELHOS[i] == sp) return 1;
  return sp > 251 && sp < 387;
}
void pkn_dex_gen3(PknSave *s, const PknTables *t, const uint8_t *u) {
  uint32_t set[14]; Dex3 x = dex3(s->group); int in = r16(u + 32), sp = in < t->nper ? t->national[in] : 0, bit = sp - 1;
  if (sp < 1 || sp > 386 || atual3(s, set)) return;
  uint8_t *z = s->gen;
  if (!ligado(z + 0x5C, bit)) { if (sp == 201) memcpy(z + 0x1C, u, 4); if (sp == 327) memcpy(z + 0x20, u, 4); } /* a letra do Unown e as manchas do Spinda que a Pokédex mostra */
  poe_bit(z + 0x28, bit, 1); poe_bit(z + 0x5C, bit, 1);
  poe_bit(em3(s, set, x.visto1), bit, 1); poe_bit(em3(s, set, x.visto2), bit, 1);
  if (s->group == PKN_G_RS && !pkn_in_hoenn(sp) && z[x.onde] != x.marca) { /* no Ruby e no Sapphire é a chegada de um Pokémon de fora que liga a Pokédex Nacional */
    z[x.onde] = x.marca;
    w16(em3(s, set, x.vars + 2u * x.var), x.valor);
    poe_bit(em3(s, set, x.sinais + (unsigned)x.nacional / 8), x.nacional & 7, 1);
  }
  for (int i = 0; i < 5; i++) { uint8_t *p = s->file + set[i]; w16(p + 0xFF6, soma3(p)); }
}

/* ---- saves da geração 4: em cada metade do cartucho, um bloco geral (treinador, mochila, Pokédex) e um das caixas, cada um com contador e soma; o jogo grava ora numa metade, ora na
 * outra. As alterações são feitas no par em uso, no lugar. */
typedef struct { uint32_t gen_n, box, box_n; int rodape; uint32_t box_off, box_step, nome, treinador, bolsa, dex; } Fmt4;
static const Fmt4 F4[] = {
  [PKN_G_DP] = {0xC100, 0xC100, 0x121E0, 20, 4, 0xFF0, 4 + 18 * 0xFF0, 0x64, 0x624, 0x12DC},
  [PKN_G_PT] = {0xCF2C, 0xCF2C, 0x121E4, 20, 4, 0xFF0, 4 + 18 * 0xFF0, 0x68, 0x630, 0x1328},
  [PKN_G_HGSS] = {0xF628, 0xF700, 0x12310, 16, 0, 0x1000, 0x12008, 0x64, 0x644, 0x12B8}};
#define DEX_MARCA 0xBEEFCAFEu
static int bloco4(const uint8_t *p, uint32_t n, int rodape, int id) {
  const uint8_t *f = p + n - 12;
  return r32(f) == n && r32(f + 4) == 0x20060623 && r16(f + 8) == id && pkn_crc_ccitt(p, n - (unsigned)rodape) == r16(f + 10);
}
PknSaveStatus pkn_parse_gen4(PknSave *s) {
  const Fmt4 *f = &F4[s->group]; uint8_t *g = NULL, *b = NULL; uint32_t cg = 0, cb = 0; int par = 0;
  if (!s->file_n) return PKN_SV_EMPTY;
  if (s->file_n != 0x80000) return PKN_SV_DAMAGED;
  for (uint32_t h = 0; h < 2; h++) {
    uint8_t *p = s->file + 0x40000 * h; uint32_t c = r32(p + f->gen_n - 16);
    if (bloco4(p, f->gen_n, f->rodape, 0) && (!g || (int32_t)(c - cg) > 0)) { g = p; cg = c; }
  }
  if (g) for (uint32_t h = 0; h < 2; h++) { /* das duas cópias das caixas vale a que o bloco geral indica; se nenhuma, a mais nova */
    uint8_t *p = s->file + 0x40000 * h + f->box; uint32_t c = r32(p + f->box_n - 16);
    if (!bloco4(p, f->box_n, f->rodape, 1)) continue;
    int esta = r32(p + f->box_n - (unsigned)f->rodape) == r32(g + f->gen_n - (unsigned)f->rodape);
    if (!b || esta > par || (esta == par && (int32_t)(c - cb) > 0)) { b = p; cb = c; par = esta; }
  }
  if (!g || !b) return novo(s, s->file_n) ? PKN_SV_EMPTY : PKN_SV_DAMAGED;
  if (r32(g + f->dex) != DEX_MARCA) return PKN_SV_DAMAGED;
  s->gen = g; s->m = b; s->m_n = f->box_n;
  s->boxes = 18; s->slot_size = 136; s->box_off = f->box_off; s->box_step = f->box_step;
  return PKN_SV_OK;
}
void pkn_seal_gen4(PknSave *s) {
  const Fmt4 *f = &F4[s->group];
  w16(s->gen + f->gen_n - 2, pkn_crc_ccitt(s->gen, f->gen_n - (unsigned)f->rodape));
  w16(s->m + f->box_n - 2, pkn_crc_ccitt(s->m, f->box_n - (unsigned)f->rodape));
}
void pkn_old_box_name(const PknSave *s, int box, char *out, size_t n) {
  if (s->slot_size == 80) pkn_text3(s->m + 4 + 14 * 30 * 80 + 9 * box, 9, 0, out, n);
  else pkn_text4(s->m + F4[s->group].nome + 40 * box, 20, out, n);
}
void pkn_old_trainer(const PknSave *s, char *out, size_t n) {
  if (s->slot_size == 80) pkn_text3(s->gen, 7, 0, out, n);
  else pkn_text4(s->gen + F4[s->group].treinador, 8, out, n);
}

int pkn_bag_gen4(PknSave *s, const PknTables *t, int item, int add) { /* posição e tamanho de cada bolso: a função do jogo que os escolhe */
  static const uint16_t P[2][8][2] = {{{0, 165}, {0x51C, 40}, {0x6BC, 15}, {0x35C, 100}, {0x5BC, 64}, {0x4EC, 12}, {0x6F8, 30}, {0x294, 50}},
                                      {{0, 165}, {0x520, 40}, {0x6C0, 24}, {0x35C, 101}, {0x5C0, 64}, {0x4F0, 12}, {0x720, 30}, {0x294, 50}}};
  if (item < 1 || item >= t->nitems || t->pocket[item] > 7) return 0;
  int bolso = t->pocket[item];
  const uint16_t *q = P[s->group == PKN_G_HGSS][bolso];
  uint8_t *b = s->gen + F4[s->group].bolsa + q[0], *vaga = NULL;
  for (int i = 0; i < q[1]; i++, b += 4) {
    int id = r16(b), n = r16(b + 2);
    if (id == item) { if (n >= (bolso == 3 ? 99 : 999)) return 0; if (add) w16(b + 2, (unsigned)n + 1); return 1; }
    if (!id && !n && !vaga) vaga = b;
  }
  if (!vaga) return 0;
  if (add) { w16(vaga, (unsigned)item); w16(vaga + 2, 1); }
  return 1;
}

/* ---- Pokédex. As duas funções refazem o que o jogo faz quando captura um Pokémon (lido no código do Diamond, Platinum, HeartGold, Black e White 2). */
static void liga(uint8_t *l, int bit) { l[bit >> 3] |= (uint8_t)(1 << (bit & 7)); }
/* listas curtas das formas vistas, na ordem em que apareceram: `n` vagas de `w` bits, com tudo ligado = vaga livre */
static void lista(uint8_t *p, int n, int w, int visto, unsigned f) {
  uint32_t v = p[0], m = (1u << w) - 1; int i = 0, longa = n * w > 8;
  if (longa) v = r32(p);
  if (visto) for (; i < n && (v >> w * i & m) != m; i++) if ((v >> w * i & m) == f) return;
  if (i == n) return;
  v = (v & ~(m << w * i)) | (f & m) << w * i;
  if (longa) w32(p, v); else p[0] = (uint8_t)v;
}
static void par_de_formas(uint8_t *p, int visto, int f) { /* só duas formas: dois bits iguais = só uma vista */
  int a = *p & 1, b = *p >> 1 & 1;
  if (visto && (a == f || (a != b && b == f))) return;
  if (visto && a != b) return;
  poe_bit(p, visto ? 1 : 0, f);
  if (!visto) poe_bit(p, 1, f);
}
static void unown(uint8_t *l, int f) { for (int i = 0; i < 28; i++) { if (l[i] == f) return; if (l[i] == 0xFF) { l[i] = (uint8_t)f; return; } } }

void pkn_dex_gen4(PknSave *s, const PknTables *t, const uint8_t *u) {
  static const uint16_t DP_LANG[14] = {23, 25, 54, 77, 120, 129, 202, 214, 215, 216, 228, 278, 287, 315};
  static const int8_t LANG[9] = {-1, 0, 1, 2, 4, 3, -1, 5, -1}; /* aqui o alemão vem antes do italiano */
  uint8_t *d = s->gen + F4[s->group].dex;
  int sp = r16(u + 8), bit = sp - 1, form = u[0x40] >> 3, dp = s->group == PKN_G_DP, hg = s->group == PKN_G_HGSS, ml = u[0x17] < 9 ? LANG[u[0x17]] : -1;
  const uint8_t *per = pkn_personal(t, sp, 0);
  if (!per) return;
  int gen = per[16] == 255 ? 2 : per[16] == 254 ? 1 : per[16] && u[0] < per[16], fem = gen == 1; /* o jogo o calcula de novo, em vez de ler o que está no Pokémon */
  int visto = ligado(d + 0x44, bit);
  if (!visto) { if (sp == 327) memcpy(d + 0x104, u, 4); poe_bit(d + 0x84, bit, fem); poe_bit(d + 0xC4, bit, fem); }
  else if (ligado(d + 0x84, bit) != gen) poe_bit(d + 0xC4, bit, fem);
  switch (sp) {
    case 201: unown(d + 0x10C, form); if (hg) unown(d + 0x128, form); break;
    case 422: case 423: par_de_formas(d + 0x108 + sp - 422, visto, form & 1); break;
    case 412: case 413: lista(d + 0x10A + sp - 412, 3, 2, visto, (unsigned)form & 3); break;
    case 386: { /* quatro meios-bytes, no fim de duas listas; aqui o jogo não olha se já foi visto */
      uint8_t *b[2] = {d + 0x43, d + 0x83};
      for (int i = 0; i < 4; i++) {
        int x = b[i / 2][0] >> 4 * (i & 1) & 15;
        if (x == form) break;
        if (x == 15) { b[i / 2][0] = (uint8_t)((b[i / 2][0] & (i & 1 ? 0x0F : 0xF0)) | form << 4 * (i & 1)); break; }
      }
      break;
    }
    case 479: if (!dp) lista(d + (hg ? 0x338 : 0x31C), 6, 3, visto, (unsigned)form & 7); break;
    case 492: case 487: if (!dp) par_de_formas(d + (hg ? 0x33C : 0x320) + (sp == 487), visto, form & 1); break;
    case 172: if (hg) lista(d + 0x33E, 3, 2, visto, form ? 2u : gen ? 1u : 0u); break;
    default: break;
  }
  if (ml >= 0) {
    if (dp) { for (int i = 0; i < 14; i++) if (DP_LANG[i] == sp) d[0x129 + i] |= (uint8_t)(1 << ml); }
    else d[(hg ? 0x144 : 0x128) + sp] |= (uint8_t)(1 << ml);
  }
  if (hg && u[0x17] != 2) d[0x335] = 1;
  liga(d + 4, bit); liga(d + 0x44, bit);
}

typedef struct { uint16_t off, forma, forma_b, exib, exib_b, lang, spinda; } Dex5;
static Dex5 dex5(PknGroup g) { return g == PKN_G_BW ? (Dex5){0x1600, 0x2FC, 0x305, 0x30E, 0x317, 0x320, 0x4D0} : (Dex5){0x1400, 0x2FC, 0x307, 0x312, 0x31D, 0x328, 0x4D8}; }
void pkn_dex_gen5(PknSave *s, const PknTables *t, const uint8_t *u) {
  static const uint16_t F[][2] = {{201, 28}, {386, 4}, {492, 2}, {487, 2}, {479, 6}, {422, 2}, {423, 2}, {412, 3}, {413, 3}, {351, 4}, {421, 2}, {585, 4}, {586, 4}, {648, 2}, {555, 2}, {550, 2},
                                  {646, 3}, {647, 2}, {642, 2}, {641, 2}, {645, 2}}; /* a ordem das formas nas listas; as cinco últimas só no Black 2 e no White 2 */
  Dex5 x = dex5(s->group);
  uint8_t *d = s->m + 0x20000 + x.off;
  int sp = r16(u + 8), bit = sp - 1, form = u[0x40] >> 3, k = (u[0x40] & 6) == 2, nf = s->group == PKN_G_BW ? 16 : 21, first = -1, cnt = 1, tem = 0, lang = u[0x17];
  uint32_t pid = r32(u);
  int bri = (r16(u + 0xC) ^ r16(u + 0xE) ^ (pid & 0xFFFF) ^ (pid >> 16)) < 8;
  if (sp < 1 || sp > t->max_species) return;
  for (int i = 0, n = 0; i < nf; n += F[i++][1]) if (F[i][0] == sp) { first = n; cnt = F[i][1]; }
  if (form >= cnt) form = 0;
  for (int i = 0; i < 4; i++) tem |= ligado(d + 0x5C + 0x54 * i, bit);
  if (!tem) { /* o primeiro que aparece passa a ser o exibido */
    for (int i = 0; i < 4; i++) poe_bit(d + 0x1AC + 0x54 * i, bit, 0);
    liga(d + 0x1AC + 0x54 * (k + 2 * bri), bit);
    if (first >= 0) {
      for (int i = 0; i < cnt; i++) { poe_bit(d + x.exib, first + i, 0); poe_bit(d + x.exib_b, first + i, 0); }
      liga(d + (bri ? x.exib_b : x.exib), first + form);
    }
  }
  if (sp == 327 && !r32(d + x.spinda)) memcpy(d + x.spinda, u, 4);
  liga(d + 0x5C + 0x54 * (k + 2 * bri), bit);
  if (first >= 0) {
    int todas = sp == 351 || sp == 421 || sp == 555 || sp == 648; /* formas que só existem em batalha: o jogo conta todas */
    for (int i = 0; i < cnt; i++) if (todas || i == form) liga(d + (bri ? x.forma_b : x.forma), first + i);
  }
  if (sp <= 493 && lang >= 1 && lang <= 8 && lang != 6) liga(d + x.lang, bit * 7 + (lang > 6 ? lang - 2 : lang - 1));
  liga(d + 8, bit);
}
int pkn_old_national(const PknSave *s) { /* a Pokédex Nacional, que o Pal Park e o Poké Transfer exigem */
  if (pkn_group_gen(s->group) == 3) { Dex3 x = dex3(s->group); return s->gen[x.onde] == x.marca; }
  if (pkn_group_gen(s->group) == 5) return s->m[0x20000 + dex5(s->group).off + 4] & 1;
  return s->gen[F4[s->group].dex + (s->group == PKN_G_DP ? 0x139 : s->group == PKN_G_PT ? 0x31B : 0x337)] == 1;
}
