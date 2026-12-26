#include "pkmgb.h"

#include <stdlib.h>
#include <string.h>

#include "hash.h"
#include "pkmold.h"

static unsigned b16(const uint8_t *p) { return (unsigned)p[0] << 8 | p[1]; } /* nos dados do Pokémon o byte alto vem primeiro */
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static void w16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

/* onde fica cada campo na vaga (o 0 é o byte da lista) */
#define NOVA 253 /* o ovo, na lista da geração 2 */
enum { A_SP = 1, A_HP = 2, A_LV = 4, A_ST = 5, A_TIPO = 6, A_CAP = 8, A_GOLPE = 9, A_ID = 13, A_EXP = 15, A_EV = 18, A_DV = 28, A_PP = 30, A_OT = 34, A_NOME = 45 };
enum { B_SP = 1, B_ITEM = 2, B_GOLPE = 3, B_ID = 7, B_EXP = 9, B_EV = 12, B_DV = 22, B_PP = 24, B_AMIZADE = 28, B_VIRUS = 29, B_ORIGEM = 30, B_LV = 32, B_OT = 33, B_NOME = 44 };

/* ---- letras (jogos em inglês; os acentos são os dos jogos europeus que usam o mesmo código) */
static unsigned letra(int c, int gen) {
  if (c >= 0x80 && c <= 0x99) return (unsigned)('A' + c - 0x80);
  if (c >= 0xA0 && c <= 0xB9) return (unsigned)('a' + c - 0xA0);
  if (c >= 0xF6) return (unsigned)('0' + c - 0xF6);
  switch (c) {
    case 0x1F: case 0x7F: return ' ';    case 0x9A: return '(';    case 0x9B: return ')';    case 0x9C: return ':';    case 0x9D: return ';';    case 0x9E: return '[';    case 0x9F: return ']';
    case 0xBA: return 0xE9;   case 0xE0: return '\'';   case 0xE3: return '-';    case 0xE6: return '?';    case 0xE7: return '!';    case 0xE8: return '.';    case 0xEF: return 0x2642;
    case 0xF0: return 0xA5;   case 0xF1: return 0xD7;   case 0xF2: return '.';    case 0xF3: return '/';    case 0xF4: return ',';    case 0xF5: return 0x2640;
    default: break;
  }
  static const uint16_t ACENTO[6] = {0xC4, 0xD6, 0xDC, 0xE4, 0xF6, 0xFC};
  return gen == 2 && c >= 0xC0 && c <= 0xC5 ? ACENTO[c - 0xC0] : 0;
}
static void texto(const uint8_t *p, int max, int gen, char *out, size_t n) { /* para no 0x50; algumas letras valem duas */
  static const char *const JUNTAS[] = {"'d", "'l", "'m", "'r", "'s", "'t", "'v"};
  uint8_t w[2 * 48]; int k = 0;
  for (int i = 0; i < max && p[i] != 0x50 && k < 40; i++) {
    int c = p[i]; const char *s = NULL;
    if (gen == 2 && c >= 0xD0 && c <= 0xD6) s = JUNTAS[c - 0xD0];
    else if (gen == 1 && c >= 0xBB && c <= 0xBF) s = JUNTAS[(const int[]){0, 1, 4, 5, 6}[c - 0xBB]];
    else if (gen == 1 && (c == 0xE4 || c == 0xE5)) s = JUNTAS[c == 0xE4 ? 3 : 2];
    else if (c == 0xE1) s = "PK"; else if (c == 0xE2) s = "MN";
    else if (c == 0x5D) s = "TRAINER"; /* o treinador dos que vêm de troca dentro do jogo */
    if (s) for (; *s; s++) w16(w + 2 * k++, (unsigned)*s); else { unsigned u = letra(c, gen); w16(w + 2 * k++, u ? u : 0xFFFD); }
  }
  w16(w + 2 * k, 0);
  pkn_utf16_to_utf8(w, k + 1, out, n);
}

/* ---- ROM: cada tabela é achada pelo começo dela, então a versão do jogo não importa */
static const uint8_t *acha(const PknBuf *c, const uint8_t *p, size_t n, size_t precisa) { return pkn_find(c->d, c->n, p, n, precisa); }
static const uint8_t ORDEM[] = {112, 115, 32, 35, 21, 100, 34, 80}, BASE1[] = {1, 45, 49, 49, 45, 65, 22, 3, 45, 64}, MEW1[] = {151, 100, 100, 100, 100, 100, 24, 24, 45, 64},
                     GOLPES[] = {0x8F, 0x8E, 0x94, 0x8D, 0x83, 0x50, 0x8A, 0x80, 0x91, 0x80, 0x93, 0x84, 0x7F}, /* POUND, KARATE */
                     NOMES1[] = {0x91, 0x87, 0x98, 0x83, 0x8E, 0x8D, 0x50, 0x50, 0x50, 0x50}, CORES1[] = {0x10, 0x16, 0x16, 0x16, 0x12, 0x12, 0x12, 0x13, 0x13, 0x13},
                     BASE2[] = {1, 45, 49, 49, 45, 65, 65, 22, 3, 45, 64}, NOMES2[] = {0x81, 0x94, 0x8B, 0x81, 0x80, 0x92, 0x80, 0x94, 0x91, 0x50}, CORES2[] = {0xEC, 0x2F, 0x5F, 0x19, 0x94, 0x2F, 0x5F, 0x19},
                     BOLSOS2[] = {0, 0, 0, 0, 0x40, 3, 6, 0xB0, 4, 0, 0, 0x40, 3, 6}, /* a Master Ball e a Ultra Ball: preço, efeito, valor, o que se pode fazer, bolso e menus */
                     ITENS2[] = {0x8C, 0x80, 0x92, 0x93, 0x84, 0x91, 0x7F, 0x81, 0x80, 0x8B, 0x8B, 0x50}, TROCA2[] = {0x19, 0x92, 0x2D, 0x53};
static const uint8_t DADOS1[] = {1, 0, 40, 0, 255, 35, 2, 0, 50, 0, 255, 25}, DADOS2[] = {1, 0, 40, 0, 255, 35, 0, 2, 0, 50, 1, 255, 25, 0}; /* os golpes 1 e 2: número, efeito, força, tipo, acerto e PP (e a chance, na 2) */
int pkn_tables_gb(PknRom *r, PknTables *t) {
  PknBuf c = {0}; const uint8_t *p, *q; int ret = -1, g1 = pkn_group_gen(t->group) == 1;
  if (pkn_rom_code(r, &c)) return -1;
  t->lang = 2;
  static const struct { const char *c; int v; } VER[] = {{"POKEMON RED", 35}, {"POKEMON BLUE", 36}, {"POKEMON YELLOW", 38}, {"POKEMON_GLD", 39}, {"POKEMON_SLV", 40}, {"PM_CRYSTAL", 41}}; /* o número de cada jogo na geração 7 */
  for (size_t i = 0; i < sizeof VER / sizeof *VER; i++) if (!strncmp(pkn_rom_code_str(r), VER[i].c, strlen(VER[i].c))) t->version = VER[i].v;
  t->max_species = g1 ? 151 : 251; t->per_size = g1 ? 28 : 32; t->nper = t->max_species + 1; t->nmoves = g1 ? 166 : 252;
  if (!(t->personal = calloc((size_t)t->nper, (size_t)t->per_size)) || !(t->raw_name = calloc(256, sizeof *t->raw_name)) || !(t->national = calloc(256, sizeof *t->national))) goto fim;
  if (g1) {
    if (!(p = acha(&c, ORDEM, sizeof ORDEM, 190)) || !(q = acha(&c, NOMES1, sizeof NOMES1, 1900))) goto fim;
    for (int i = 1; i <= 190; i++) {
      int n = p[i - 1];
      memcpy(t->raw_name[i], q + 10 * (i - 1), 10); t->raw_name[i][10] = 0x50;
      if (n > 151) goto fim;
      if (n) { t->national[i] = (uint16_t)n; t->internal[n] = (uint16_t)i; } /* 0 = um dos números sem Pokémon */
    }
    for (int i = 1; i <= 151; i++) if (!t->internal[i]) goto fim;
    if (!(p = acha(&c, BASE1, sizeof BASE1, 28 * 151))) goto fim;
    memcpy(t->personal + 28, p, 28 * 150);
    if (!(q = p[28 * 150] == 151 ? p + 28 * 150 : acha(&c, MEW1, sizeof MEW1, 28))) goto fim; /* no Red e no Blue o Mew está à parte */
    memcpy(t->personal + 28 * 151, q, 28);
  } else {
    if (!(p = acha(&c, BASE2, sizeof BASE2, 32 * 251)) || !(q = acha(&c, NOMES2, sizeof NOMES2, 2510))) goto fim;
    memcpy(t->personal + 32, p, 32 * 251);
    for (int i = 1; i <= 251; i++) { t->national[i] = t->internal[i] = (uint16_t)i; memcpy(t->raw_name[i], q + 10 * (i - 1), 10); t->raw_name[i][10] = 0x50; }
    if (!(p = acha(&c, TROCA2, sizeof TROCA2, 40))) goto fim; /* o que a Time Capsule põe no lugar de alguns números: pares até um zero */
    if (!(t->item_from3 = calloc(256, sizeof *t->item_from3))) goto fim;
    t->nfrom3 = 256;
    for (int i = 0; i < 256; i++) t->item_from3[i] = (uint16_t)i;
    for (int i = 0; i < 20 && p[2 * i]; i++) t->item_from3[p[2 * i]] = p[2 * i + 1];
    if (!(p = acha(&c, BOLSOS2, sizeof BOLSOS2, 7 * 255)) || !(t->pocket = calloc(256, 1))) goto fim;
    t->nitems = 256;
    for (int i = 1; i < 256; i++) t->pocket[i] = p[7 * (i - 1) + 5];
  }
  for (int i = 1; i <= t->max_species; i++) if (t->personal[i * t->per_size] != i) goto fim;
  int linha = g1 ? 6 : 7;
  if (!(p = g1 ? acha(&c, DADOS1, sizeof DADOS1, 165 * 6) : acha(&c, DADOS2, sizeof DADOS2, 251 * 7)) || p - c.d < linha || pkn_load_move_types(t, p - linha, t->nmoves, linha, 3)) goto fim;
  ret = 0;
fim:
  pkn_buf_free(&c);
  return ret;
}

/* ---- saves. Geração 1: o banco 1 tem o jogador, o grupo e a caixa de agora; os bancos 2 e 3, as doze caixas, e a de agora só vai para lá quando o jogador troca de caixa. Geração 2: a
 * caixa de agora está nos dois lugares, e o resto do save tem uma segunda cópia, inteira no Crystal e em cinco pedaços no Gold e no Silver. */
typedef struct { uint32_t caixa, ativa, nomes, dex, dex_n, fim, soma; } FmtB;
static const FmtB *fmtb(const PknSave *s) {
  static const FmtB F[] = {{0x284C, 0x30C0, 0, 0x25A3, 19, 0x3523, 0x3523}, {0x2724, 0x2D6C, 0x2727, 0x2A4C, 32, 0x2D69, 0x2D69}, {0x2700, 0x2D10, 0x2703, 0x2A27, 32, 0x2B83, 0x2D0D}};
  return &F[pkn_group_gen(s->group) == 1 ? 0 : s->group == PKN_G_GS ? 1 : 2];
}
static const uint16_t COPIA_GS[][3] = {{0x2009, 0x15C7, 0x226}, {0x222F, 0x3D96, 0x1AA}, {0x23D9, 0x0C6B, 0x47D}, {0x2856, 0x7E39, 0x34}, {0x288A, 0x10E8, 0x4DF}, {0, 0, 0}}, COPIA_C[][3] = {{0x2009, 0x1209, 0xB7A}, {0, 0, 0}};
#define G1(s) (pkn_group_gen((s)->group) == 1)
#define DADOS(s) (G1(s) ? 33 : 32)
#define TAM_CAIXA(s) (G1(s) ? 0x462u : 0x450u)
#define INICIADAS 0x80 /* o bit do número da caixa que diz, na geração 1, que o jogador já trocou de caixa: antes disso o jogo apaga as doze na primeira troca */
static uint8_t *caixa(const PknSave *s, int i) { return s->file + (i < s->boxes / 2 ? 0x4000u : 0x6000u) + TAM_CAIXA(s) * (unsigned)(i % (s->boxes / 2)); }
static unsigned soma2(const uint8_t *d, uint32_t a, uint32_t b) { unsigned c = 0; for (; a < b; a++) c += d[a]; return c & 0xFFFF; }
static uint8_t soma1(const uint8_t *d, size_t n) { unsigned c = 0; while (n--) c += *d++; return (uint8_t)~c; }
static int nome_ok(const uint8_t *p) { return memchr(p, 0x50, 11) != NULL; }

static int le_caixa(const PknSave *s, const uint8_t *b, int i) { /* da lista para as vagas; -1 se ela não faz sentido */
  int n = b[0], z = DADOS(s);
  if (n > PKN_BOXGB) return -1;
  for (int k = 0; k < n; k++) {
    uint8_t *v = pkn_save_slot(s, i, k);
    if (!b[1 + k] || b[1 + k] == 0xFF) return -1;
    v[0] = b[1 + k];
    memcpy(v + 1, b + 22 + z * k, (size_t)z);
    memcpy(v + 1 + z, b + 22 + z * 20 + 11 * k, 11);
    memcpy(v + 12 + z, b + 22 + z * 20 + 220 + 11 * k, 11);
  }
  return 0;
}
static void grava_caixa(const PknSave *s, uint8_t *b, int i) {
  int n = 0, z = DADOS(s);
  for (int k = 0; k < PKN_BOXGB; k++) {
    const uint8_t *v = pkn_save_slot(s, i, k);
    if (!v[0]) continue;
    b[1 + n] = v[0];
    memcpy(b + 22 + z * n, v + 1, (size_t)z);
    memcpy(b + 22 + z * 20 + 11 * n, v + 1 + z, 11);
    memcpy(b + 22 + z * 20 + 220 + 11 * n, v + 12 + z, 11);
    n++;
  }
  b[0] = (uint8_t)n; b[1 + n] = 0xFF;
}
static int igual(const PknSave *s, const uint8_t *b, int i) { /* a caixa do save já tem exatamente estas vagas? */
  int n = 0, z = DADOS(s);
  for (int k = 0; k < PKN_BOXGB; k++) {
    const uint8_t *v = pkn_save_slot(s, i, k);
    if (!v[0]) continue;
    if (n >= b[0] || b[1 + n] != v[0] || memcmp(b + 22 + z * n, v + 1, (size_t)z) || memcmp(b + 22 + z * 20 + 11 * n, v + 1 + z, 11) || memcmp(b + 242 + z * 20 + 11 * n, v + 12 + z, 11)) return 0;
    n++;
  }
  return n == b[0];
}

PknSaveStatus pkn_parse_gb(PknSave *s) {
  const FmtB *f = fmtb(s); uint8_t *d = s->file; size_t i = 0;
  while (i < s->file_n && (d[i] == 0xFF || !d[i])) i++;
  if (i == s->file_n) return PKN_SV_EMPTY;
  if (s->file_n < 0x8000 || s->file_n > 0x8100) return PKN_SV_DAMAGED; /* depois dos 32 KiB pode vir o relógio */
  s->boxes = G1(s) ? 12 : 14; s->slots = PKN_BOXGB; s->slot_size = PKN_MONGB; s->box_off = 0; s->box_step = PKN_BOXGB * PKN_MONGB;
  if (G1(s)) {
    if (!nome_ok(d + 0x2598)) return PKN_SV_EMPTY; /* é o que o jogo olha para saber se há um save: o resto da memória ele usa de rascunho */
    if (soma1(d + 0x2598, 0xF8B) != d[f->soma]) return PKN_SV_DAMAGED;
  } else {
    const uint16_t (*c)[3] = s->group == PKN_G_GS ? COPIA_GS : COPIA_C;
    uint32_t outra = s->group == PKN_G_GS ? 0x7E6D : 0x1F0D;
    if (soma2(d, 0x2009, f->fim) != r16(d + f->soma) || d[0x2008] != 99) {
      unsigned x = 0;
      for (int k = 0; c[k][2]; k++) x += soma2(d, c[k][1], (uint32_t)c[k][1] + c[k][2]);
      if ((x & 0xFFFF) != r16(d + outra) || !nome_ok(d + c[0][1] + 2)) return d[0x2008] == 99 || nome_ok(d + 0x200B) ? PKN_SV_DAMAGED : PKN_SV_EMPTY;
      for (int k = 0; c[k][2]; k++) memcpy(d + c[k][0], d + c[k][1], c[k][2]); /* a segunda cópia está boa: é a que o jogo usaria */
      d[0x2008] = 99; w16(d + f->soma, x);
    }
  }
  s->extra = (size_t)s->boxes * s->box_step;
  uint8_t *b = realloc(s->file, s->file_n + s->extra);
  if (!b) return PKN_SV_IO;
  s->file = d = b; s->m = b + s->file_n; s->m_n = s->extra;
  memset(s->m, 0, s->extra);
  int agora = d[f->caixa] & 0x7F, tem = !G1(s) || d[f->caixa] & INICIADAS;
  if (agora >= s->boxes) return PKN_SV_DAMAGED;
  for (int k = 0; k < s->boxes; k++) if (k == agora ? le_caixa(s, d + f->ativa, k) : tem && le_caixa(s, caixa(s, k), k)) return PKN_SV_DAMAGED;
  return PKN_SV_OK;
}
void pkn_seal_gb(PknSave *s) {
  const FmtB *f = fmtb(s); uint8_t *d = s->file; int agora = d[f->caixa] & 0x7F, mexe = 0;
  if (G1(s)) {
    for (int k = 0; k < 12; k++) if (k != agora) mexe |= d[f->caixa] & INICIADAS ? !igual(s, caixa(s, k), k) : !igual(s, (const uint8_t[]){0}, k);
    if (mexe && !(d[f->caixa] & INICIADAS)) { /* o mesmo que o jogo faz na primeira troca de caixa: as doze vazias e o bit ligado */
      for (int k = 0; k < 12; k++) { caixa(s, k)[0] = 0; caixa(s, k)[1] = 0xFF; }
      d[f->caixa] |= INICIADAS;
    }
    if (mexe) {
      for (int k = 0; k < 12; k++) if (k != agora && !igual(s, caixa(s, k), k)) grava_caixa(s, caixa(s, k), k);
      for (unsigned b = 0x4000; b <= 0x6000; b += 0x2000) { /* a soma do banco e a de cada caixa */
        d[b + 6 * 0x462] = soma1(d + b, 6 * 0x462);
        for (unsigned k = 0; k < 6; k++) d[b + 6 * 0x462 + 1 + k] = soma1(d + b + 0x462 * k, 0x462);
      }
    }
    if (!igual(s, d + f->ativa, agora)) grava_caixa(s, d + f->ativa, agora);
    d[f->soma] = soma1(d + 0x2598, 0xF8B);
  } else {
    for (int k = 0; k < 14; k++) if (!igual(s, caixa(s, k), k)) grava_caixa(s, caixa(s, k), k);
    if (!igual(s, d + f->ativa, agora)) grava_caixa(s, d + f->ativa, agora);
    unsigned x = soma2(d, 0x2009, f->fim);
    const uint16_t (*c)[3] = s->group == PKN_G_GS ? COPIA_GS : COPIA_C;
    for (int k = 0; c[k][2]; k++) memcpy(d + c[k][1], d + c[k][0], c[k][2]);
    w16(d + f->soma, x); w16(d + (s->group == PKN_G_GS ? 0x7E6D : 0x1F0D), x);
  }
  for (int k = 0; k < s->boxes; k++) { /* as vagas ficam como o jogo as mostrará: sem buracos */
    int n = 0;
    for (int j = 0; j < PKN_BOXGB; j++) {
      uint8_t *v = pkn_save_slot(s, k, j), *w = pkn_save_slot(s, k, n);
      if (!v[0]) continue;
      if (v != w) { memcpy(w, v, PKN_MONGB); memset(v, 0, PKN_MONGB); }
      n++;
    }
  }
}
void pkn_gb_box_name(const PknSave *s, int box, char *out, size_t n) {
  if (G1(s)) { if (n) *out = 0; return; } /* na geração 1 elas não têm nome */
  texto(s->file + fmtb(s)->nomes + 9 * box, 9, 2, out, n);
}
void pkn_gb_trainer(const PknSave *s, char *out, size_t n) { texto(s->file + (G1(s) ? 0x2598 : 0x200B), 11, G1(s) ? 1 : 2, out, n); }
int pkn_gb_has_dex(const PknSave *s) { /* o que o menu do jogo consulta para mostrar a Pokédex */
  return G1(s) ? s->file[0x29F7] >> 5 & 1 : s->file[s->group == PKN_G_GS ? 0x23D9 : 0x23DA] & 1;
}
void pkn_gb_dex(PknSave *s, int sp) {
  const FmtB *f = fmtb(s); int b = sp - 1;
  if (sp < 1 || sp > (G1(s) ? 151 : 251)) return;
  for (unsigned k = 0; k < 2; k++) s->file[f->dex + f->dex_n * k + (unsigned)(b >> 3)] |= (uint8_t)(1 << (b & 7)); /* os capturados e, em seguida, os vistos */
}

/* A mochila da geração 2: os TMs são só quantidades, e os outros bolsos, listas de pares sem buracos, com 0xFF no fim. O item que passa de 99 abre outra pilha, como no jogo; se a mochila
 * está cheia, ele vai para o PC do jogador. Os itens importantes (bolso 2) ninguém segura. */
static int guarda2(uint8_t *l, int vagas, int item, int add) {
  int n = l[0];
  if (n > vagas || l[1 + 2 * n] != 0xFF) return 0;
  for (int i = 0; i < n; i++) if (l[1 + 2 * i] == item && l[2 + 2 * i] < 99) { if (add) l[2 + 2 * i]++; return 1; }
  if (n == vagas) return 0;
  if (add) { l[0]++; l[1 + 2 * n] = (uint8_t)item; l[2 + 2 * n] = 1; l[3 + 2 * n] = 0xFF; }
  return 1;
}
int pkn_bag_gen2(PknSave *s, const PknTables *t, int item, int add) {
  uint8_t *b = s->file + (s->group == PKN_G_GS ? 0x23E6 : 0x23E7);
  if (G1(s) || !t->pocket || item < 1 || item > 254) return 0;
  if (t->pocket[item] == 4) { /* os números 195 e 220, no meio dos TMs, não são de nenhum */
    uint8_t *q = b + item - 191 - (item > 195) - (item > 220);
    if (item < 191 || item > 249 || item == 195 || item == 220 || *q >= 99) return 0;
    if (add) ++*q;
    return 1;
  }
  if (t->pocket[item] != 1 && t->pocket[item] != 3) return 0;
  return (t->pocket[item] == 1 ? guarda2(b + 0x39, 20, item, add) : guarda2(b + 0x7E, 12, item, add)) || guarda2(b + 0x98, 50, item, add);
}

/* ---- um Pokémon */
int pkn_gb_open(int gen, const uint8_t *v, uint8_t *u) {
  memcpy(u, v, PKN_MONGB);
  if (!v[0]) return 0;
  int lv = v[gen == 1 ? A_LV : B_LV];
  if ((v[1] != v[0] && !(gen == 2 && v[0] == NOVA)) || lv < 1 || lv > 100) return -1;
  return nome_ok(v + (gen == 1 ? A_OT : B_OT)) && nome_ok(v + (gen == 1 ? A_NOME : B_NOME)) ? 1 : -1;
}
int pkn_gb_is_mail(int item) { return item == 158 || (item >= 181 && item <= 189); }
static int mesmo_nome(const uint8_t *a, const uint8_t *b) { for (int i = 0; i < 11; i++) { if (a[i] != b[i]) return 0; if (a[i] == 0x50) return 1; } return 1; }
static int raiz(unsigned v) { int r = 0; while (r < 255 && (unsigned)(r * r) < v) r++; return r; }
/* o potencial dos PS sai do último bit dos outros quatro */
static int potencial(int dv, int i) { return i ? dv >> (16 - 4 * i) & 15 : (dv >> 12 & 1) << 3 | (dv >> 8 & 1) << 2 | (dv >> 4 & 1) << 1 | (dv & 1); }
void pkn_gb_info(const uint8_t *u, const PknTables *t, PknMonInfo *o) {
  int gen = pkn_group_gen(t->group), g1 = gen == 1, dv = (int)b16(u + (g1 ? A_DV : B_DV)), a = dv >> 12;
  o->species = t->national[u[1]]; o->lang = t->lang; o->gender = 2; o->nature = o->ability = -1;
  o->level = u[g1 ? A_LV : B_LV]; o->nicknamed = !mesmo_nome(u + (g1 ? A_NOME : B_NOME), t->raw_name[u[1]]);
  texto(u + (g1 ? A_OT : B_OT), 11, gen, o->ot, sizeof o->ot);
  texto(u + (g1 ? A_NOME : B_NOME), 11, gen, o->name, sizeof o->name);
  const uint8_t *p = pkn_personal(t, o->species, 0);
  const uint8_t *g = u + (g1 ? A_GOLPE : B_GOLPE); /* golpes, número do treinador, experiência, esforço e DVs */
  for (int i = 0; i < 4; i++) { o->moves[i] = g[i]; o->pp[i] = u[(g1 ? A_PP : B_PP) + i] & 63; }
  o->exp = (uint32_t)g[6] << 16 | b16(g + 7); o->friendship = g1 ? -1 : u[B_AMIZADE]; o->pokerus = g1 ? 0 : u[B_VIRUS];
  for (int i = 0; i < 6; i++) { int k = i > 4 ? 4 : i; o->iv[i] = potencial(dv, k); o->ev[i] = (int)b16(u + (g1 ? A_EV : B_EV) + 2 * k); }
  for (int i = 0; p && i < 6; i++) { /* o potencial e o esforço dos dois especiais são os mesmos; na geração 1 a base também */
    int k = i > 4 ? 4 : i, v = ((p[1 + (g1 ? k : i)] + potencial(dv, k)) * 2 + raiz(b16(u + (g1 ? A_EV : B_EV) + 2 * k)) / 4) * o->level / 100;
    o->stats[i] = v + (i ? 5 : o->level + 10);
  }
  pkn_mon_types(t, o);
  if (g1) return;
  o->item = u[B_ITEM]; o->egg = u[0] == NOVA; o->shiny = (dv & 0xFFF) == 0xAAA && a & 2;
  if (t->group == PKN_G_C && (u[B_ORIGEM] || u[B_ORIGEM + 1] & 127)) { /* só o Crystal anota a captura: a hora e o nível num byte, o sexo do treinador e o lugar no outro */
    int l = u[B_ORIGEM + 1] & 127;
    o->met_level = u[B_ORIGEM] & 63; o->hatched = o->met_level == 1; o->place = l; /* quem sai de um ovo fica com 1 */
    o->met = l == 126 ? PKN_MET_GIFT : l == 127 ? PKN_MET_EVENT : l ? PKN_MET_PLACE : PKN_MET_NONE;
  }
  if (o->egg) { o->hatch = o->friendship; o->met = PKN_MET_NONE; o->met_level = o->hatched = 0; }
  if (p) o->gender = p[13] == 255 ? 2 : p[13] == 254 ? 1 : a <= p[13] >> 4 && p[13]; /* sai do ataque, não de um número à parte */
  if (o->species == 201) o->form = ((dv >> 13 & 3) << 6 | (dv >> 9 & 3) << 4 | (dv >> 5 & 3) << 2 | (dv >> 1 & 3)) / 10;
}

/* ---- a Time Capsule */
static int evolui(int sp) { return sp == 64 || sp == 67 || sp == 75 || sp == 93 ? sp + 1 : sp; } /* os que evoluem por troca sem precisar de item; com item, ela não deixa */
static void batiza(uint8_t *nome, const PknTables *t, int antes, int depois) { /* só muda o nome de quem não tem apelido */
  if (!mesmo_nome(nome, t->raw_name[antes])) return;
  memcpy(nome, t->raw_name[depois], 11);
}
int pkn_convert_1_to_2(const uint8_t *u, const PknTables *src, const PknTables *dst, uint8_t *o) {
  int sp = src->national[u[A_SP]], item = dst->item_from3[u[A_CAP]], ev = item == 112 ? sp : evolui(sp); /* a Everstone segura a evolução */
  if (!pkn_personal(src, sp, 0) || !pkn_personal(dst, ev, 0)) return -1;
  memset(o, 0, PKN_MONGB);
  o[0] = o[B_SP] = (uint8_t)ev; o[B_ITEM] = (uint8_t)item;
  memcpy(o + B_GOLPE, u + A_GOLPE, 21); /* golpes, número do treinador, experiência, esforço e DVs vêm na mesma ordem */
  memcpy(o + B_PP, u + A_PP, 4);
  o[B_AMIZADE] = 70; o[B_LV] = u[A_LV];
  memcpy(o + B_OT, u + A_OT, 22);
  batiza(o + B_NOME, dst, sp, ev);
  return 0;
}
int pkn_convert_2_to_1(const uint8_t *u, const PknTables *src, const PknTables *dst, uint8_t *o) {
  int sp = u[B_SP], ev = evolui(sp); const uint8_t *p;
  if (!pkn_personal(src, sp, 0) || !pkn_personal(dst, sp, 0) || !(p = pkn_personal(dst, ev, 0))) return -1;
  memset(o, 0, PKN_MONGB);
  o[0] = o[A_SP] = (uint8_t)dst->internal[ev];
  o[A_LV] = u[B_LV]; o[A_TIPO] = p[6]; o[A_TIPO + 1] = p[7];
  o[A_CAP] = u[B_ITEM]; /* o item fica escondido no byte da captura, e volta a aparecer se ele voltar */
  memcpy(o + A_GOLPE, u + B_GOLPE, 21);
  memcpy(o + A_PP, u + B_PP, 4);
  unsigned hp = (unsigned)potencial((int)b16(u + B_DV), 0);
  hp = ((p[1] + hp) * 2 + (unsigned)raiz(b16(u + B_EV)) / 4) * u[B_LV] / 100 + u[B_LV] + 10;
  o[A_HP] = (uint8_t)(hp >> 8); o[A_HP + 1] = (uint8_t)hp; /* na caixa da geração 2 a vida não é guardada: ele sai dela com a vida cheia */
  memcpy(o + A_OT, u + B_OT, 22);
  batiza(o + A_NOME, dst, dst->internal[sp], dst->internal[ev]);
  return 0;
}

/* ---- 2 para 3. Nenhum jogo faz esta passagem: as regras são nossas, tiradas da ida do Virtual Console para a geração 7 (seção 3.12 do levantamento) */
int pkn_item_2_to_3(int item) { /* o mesmo item, achado pelo nome nas duas ROMs; as dez frutas de antes viram as que têm o mesmo efeito. 0 = não há (ou é um TM, que lá ensina outro golpe) */
  static const uint8_t PAR[] = {
    0, 1, 2, 179, 3, 4, 0, 0, 94, 14, 15, 16, 17, 18, 19, 20, 21, 22, 13, 85, 86, 37, 95, 96, 97, 0, 63, 64, 65, 66, 222, 67, 68, 78, 98,
    223, 110, 80, 23, 24, 25, 73, 83, 84, 74, 0, 26, 27, 28, 75, 0, 76, 77, 79, 0, 0, 0, 182, 0, 0, 0, 0, 69, 34, 35, 36, 0, 0, 0, 0,
    0, 0, 29, 183, 135, 0, 203, 210, 133, 137, 136, 211, 187, 140, 134, 0, 103, 104, 188, 0, 0, 189, 0, 0, 190, 209, 214, 0, 207, 0, 0, 0, 206, 0, 0,
    225, 194, 212, 208, 141, 106, 107, 195, 213, 0, 0, 0, 205, 224, 196, 0, 30, 31, 32, 33, 204, 197, 0, 0, 0, 0, 108, 109, 0, 0, 0, 0, 0, 215, 44,
    198, 0, 0, 199, 216, 0, 200, 0, 0, 0, 138, 201, 0, 0, 0, 0, 45, 0, 0, 0, 0, 0, 0, 202, 0, 0, 0, 0, 0, 93, 0, 0, 218, 139, 142};
  return item > 0 && item < (int)sizeof PAR ? PAR[item] : 0;
}
static int letra3(unsigned u) { /* uma letra no código do GBA */
  if (u == '\'') u = 0x2019;
  if (u == '[' || u == ']') u = u == '[' ? '(' : ')';
  for (int c = 0; c < 0xF7; c++) if (pkn_char3(c, 0) == u) return c;
  return 0xAC; /* interrogação */
}
static void nome3(uint8_t *o, int cabe, const uint8_t *p) { /* as letras juntas viram duas, e o que não couber fica de fora */
  static const char *const JUNTAS[] = {"'d", "'l", "'m", "'r", "'s", "'t", "'v"}; int k = 0;
  memset(o, 0xFF, (size_t)cabe);
  for (int i = 0; i < 11 && p[i] != 0x50 && k < cabe; i++) {
    int c = p[i]; const char *s = c == 0xE1 ? "PK" : c == 0xE2 ? "MN" : c == 0x5D ? "TRAINER" : c >= 0xD0 && c <= 0xD6 ? JUNTAS[c - 0xD0] : NULL; unsigned u = letra(c, 2);
    if (s) for (; *s && k < cabe; s++) o[k++] = (uint8_t)letra3((unsigned)*s); else o[k++] = (uint8_t)(u ? letra3(u) : 0xAC);
  }
}
int pkn_convert_2_to_3(const uint8_t *m, const PknTables *src, const PknTables *dst, uint8_t u[PKN_MON3]) {
  PknMonInfo inf = {0}; uint8_t h[32]; PknSha256 c;
  pkn_gb_info(m, src, &inf);
  int sp = inf.species, dv = (int)b16(m + B_DV); const uint8_t *P = pkn_personal(dst, sp, 0), *g = m + B_GOLPE; unsigned id = b16(m + B_ID), pps = 0; uint32_t pid = 0, iv = 0;
  if (!P || inf.egg) return -1;
  pkn_sha256_init(&c); pkn_sha256_update(&c, m, PKN_MONGB); pkn_sha256_final(&c, h);
  /* o número de personalidade decide natureza, sexo, brilho e a letra do Unown: procura-se um que dê os que ele já tem, a partir de uma conta sobre ele mesmo, para refazer dar sempre o mesmo */
  uint32_t r = h[0] | (uint32_t)h[1] << 8 | (uint32_t)h[2] << 16 | (uint32_t)h[3] << 24; int achou = 0;
  for (int k = 0; k < 1 << 22 && !achou; k++) {
    r = r * 0x41C64E6Du + 0x6073u; unsigned lo = r >> 16;
    r = r * 0x41C64E6Du + 0x6073u; unsigned hi = inf.shiny ? lo ^ id ^ (r >> 29) : r >> 16;
    pid = (uint32_t)hi << 16 | lo;
    achou = pid % 25 == inf.exp % 25 && (inf.gender > 1 || P[16] < 1 || P[16] > 253 || ((int)(pid & 255) < P[16]) == inf.gender) && ((id ^ hi ^ lo) < 8) == inf.shiny &&
            (sp != 201 || (int)(((pid >> 24 & 3) << 6 | (pid >> 16 & 3) << 4 | (pid >> 8 & 3) << 2 | (pid & 3)) % 28) == inf.form);
  }
  if (!achou) return -1;
  memset(u, 0, PKN_MON3);
  w16(u, pid & 0xFFFF); w16(u + 2, pid >> 16); w16(u + 4, id); /* o número secreto não existia: fica zero */
  if (inf.nicknamed || dst->lang != src->lang) nome3(u + 8, 10, m + B_NOME); else memcpy(u + 8, dst->raw_name[dst->internal[sp]], 10);
  u[0x12] = (uint8_t)src->lang; u[0x13] = 2; /* 2: há um Pokémon aqui */
  nome3(u + 0x14, 7, m + B_OT);
  w16(u + 32, dst->internal[sp]); w16(u + 34, (unsigned)pkn_item_2_to_3(m[B_ITEM])); w16(u + 36, inf.exp & 0xFFFF); w16(u + 38, inf.exp >> 16);
  for (int i = 0, k = 0; i < 4; i++) {
    int up = m[B_PP + i] >> 6;
    if (!g[i]) continue;
    if (g[i] >= dst->nmoves) return -1;
    w16(u + 44 + 2 * k, g[i]); u[52 + k] = (uint8_t)(dst->pp[g[i]] * (5 + up) / 5); pps |= (unsigned)up << 2 * k; k++;
  }
  u[40] = (uint8_t)pps; u[41] = P[18]; /* o esforço fica zero: lá a conta é outra */
  for (int i = 0; i < 6; i++) iv |= (uint32_t)(2 * potencial(dv, i > 4 ? 4 : i) + 1) << 5 * i;
  if (P[23] && P[23] != P[22]) iv |= (pid & 1) << 31; /* a segunda habilidade, quando há, sai do último bit, como em quem é capturado lá */
  w16(u + 72, iv & 0xFFFF); w16(u + 74, iv >> 16);
  u[0x45] = 254; /* veio de uma troca: Johto não está na lista de lugares */
  w16(u + 0x46, (unsigned)(inf.level & 127) | (unsigned)dst->version << 7 | 4u << 11 | (src->group == PKN_G_C ? (m[B_ORIGEM + 1] & 0x80u) << 8 : 0)); /* nível, jogo, Poké Ball e o sexo do treinador, que só o Crystal guarda */
  if (sp == 151) u[0x4F] = 0x80; /* sem este bit o Mew não obedece */
  return 0;
}

/* ---- do Virtual Console para a geração 7 */
int pkn_gb_is_gift_mew(const uint8_t *u, int gen) { static const uint8_t GF[] = {0x86, 0x85, 0x50}; return b16(u + (gen == 1 ? A_ID : B_ID)) == 22796 && !memcmp(u + (gen == 1 ? A_OT : B_OT), GF, 3); }
static void nome7(uint8_t *out, const uint8_t *p, int gen) { /* 12 letras do 3DS, que tem códigos próprios para macho e fêmea; as letras duplas viram duas */
  static const char *const JUNTAS[] = {"'d", "'l", "'m", "'r", "'s", "'t", "'v"}; int k = 0;
  for (int i = 0; i < 11 && p[i] != 0x50 && k < 12; i++) {
    int c = p[i]; const char *s = c == 0xE1 ? "PK" : c == 0xE2 ? "MN" : c == 0x5D ? "Trainer" : NULL; unsigned u = letra(c, gen);
    if (gen == 2 && c >= 0xD0 && c <= 0xD6) s = JUNTAS[c - 0xD0];
    if (gen == 1 && c >= 0xBB && c <= 0xBF) s = JUNTAS[(const int[]){0, 1, 4, 5, 6}[c - 0xBB]];
    if (gen == 1 && (c == 0xE4 || c == 0xE5)) s = JUNTAS[c == 0xE4 ? 3 : 2];
    if (s) { for (; *s && k < 12; s++) w16(out + 2 * k++, (unsigned)*s); continue; }
    w16(out + 2 * k++, !u ? '?' : u == 0x2642 ? 0xE08E : u == 0x2640 ? 0xE08F : u);
  }
}
int pkn_convert_vc_to_7(const uint8_t *m, const PknTables *src, const PknTables *dst, const PknTrainer *to, PknDate hoje, uint8_t u[PKN_MON67]) {
  int g1 = pkn_group_gen(src->group) == 1; PknMonInfo inf = {0};
  pkn_gb_info(m, src, &inf);
  int sp = inf.species; const uint8_t *P = pkn_personal(dst, sp, 0), *g = m + (g1 ? A_GOLPE : B_GOLPE), *pp = m + (g1 ? A_PP : B_PP);
  if (!P || inf.egg) return -1;
  uint32_t ex = (uint32_t)g[6] << 16 | b16(g + 7); unsigned dv = b16(g + 19), a = dv >> 12, sorte[8]; uint8_t h[32]; PknSha256 c;
  int lv = pkn_level(P[0x15], ex), brilha = (dv & 0xFFF) == 0xAAA && a & 2, evento = sp == 151 || sp == 251;
  pkn_sha256_init(&c); pkn_sha256_update(&c, m, PKN_MONGB); pkn_sha256_update(&c, to->name, sizeof to->name); pkn_sha256_final(&c, h);
  for (int i = 0; i < 8; i++) sorte[i] = h[4 * i] | (unsigned)h[4 * i + 1] << 8 | (unsigned)h[4 * i + 2] << 16 | (unsigned)h[4 * i + 3] << 24;
  memset(u, 0, PKN_MON67);
  memcpy(u, h, 4); w16(u + 8, (unsigned)sp);
  w16(u + 0xC, b16(g + 4)); /* o número secreto não existia: fica zero */
  uint32_t e0 = lv > 1 ? (uint32_t)pkn_level_exp(P[0x15], lv) : 0; /* a experiência volta ao começo do nível */ w16(u + 0x10, e0 & 0xFFFF); w16(u + 0x12, e0 >> 16);
  int ab = P[0x1A] != P[0x18] ? 2 : 0; /* a oculta; quem não tem uma própria repete a primeira na tabela, e fica com a comum */
  u[0x14] = P[0x18 + ab]; u[0x15] = (uint8_t)(1 << ab);
  unsigned pb = sorte[1] & 0xFFFF, pa = sorte[1] >> 16, id = b16(g + 4), x = pa ^ pb ^ id; /* brilhante se x < 16 */
  if (brilha) pa = pb ^ id; else if (x < 16) pa ^= 0x8000;
  w16(u + 0x18, pb); w16(u + 0x1A, pa);
  u[0x1C] = (uint8_t)(ex % 25);
  int r = P[0x12], fem = r == 255 ? 2 : r == 254 ? 1 : r && (int)a <= r >> 4; /* sai do DV de ataque, como na geração 2 */
  u[0x1D] = (uint8_t)(evento | fem << 1 | (sp == 201 ? inf.form : 0) << 3);
  if (inf.nicknamed || !dst->names[2]) nome7(u + 0x40, m + (g1 ? A_NOME : B_NOME), g1 ? 1 : 2);
  else for (int i = 0; i < 12; i++) w16(u + 0x40 + 2 * i, dst->names[2][sp][i]);
  for (int i = 0, k = 0; i < 4; i++) {
    int mv = g[i], up = pp[i] >> 6;
    if (!mv) continue;
    if (mv >= dst->nmoves) return -1;
    w16(u + 0x5A + 2 * k, (unsigned)mv); u[0x62 + k] = (uint8_t)(dst->pp[mv] * (5 + up) / 5); u[0x66 + k] = (uint8_t)up; k++;
  }
  uint32_t iv = (uint32_t)inf.nicknamed << 31; int cheio = 0;
  for (int i = 0; i < 6; i++) iv |= (sorte[2] >> 5 * i & 31) << 5 * i;
  for (unsigned i = 0, n = evento ? 5 : 3; n; i++) { /* três no máximo, cinco no Mew e no Celebi: quais, também por sorteio */
    int q = (int)((sorte[3 + i % 4] >> 4 * (i / 4 % 8) & 15) + i / 32) % 6;
    if (cheio >> q & 1) continue;
    cheio |= 1 << q; iv |= 31u << 5 * q; n--;
  }
  w16(u + 0x74, iv & 0xFFFF); w16(u + 0x76, iv >> 16);
  memcpy(u + 0x78, to->name, 24);
  u[0x92] = to->sex; u[0x93] = 1; u[0x94] = to->region; u[0x95] = to->country;
  u[0xA2] = P[0x14]; u[0xA4] = 1; u[0xA5] = 4;
  nome7(u + 0xB0, m + (g1 ? A_OT : B_OT), g1 ? 1 : 2);
  u[0xCA] = P[0x14];
  u[0xD4] = (uint8_t)(hoje.year - 2000); u[0xD5] = (uint8_t)hoje.month; u[0xD6] = (uint8_t)hoje.day;
  w16(u + 0xDA, g1 ? 30013 : 30017); /* "the Kanto region" e "the Johto region" */
  u[0xDC] = 4; u[0xDD] = (uint8_t)(lv | (src->group == PKN_G_C ? m[B_ORIGEM + 1] & 0x80 : 0)); /* só o Crystal guarda o sexo do treinador */
  u[0xDF] = (uint8_t)src->version;
  u[0xE0] = to->country; u[0xE1] = to->region; u[0xE2] = to->console; u[0xE3] = 2;
  return 0;
}

/* ---- imagens: estes jogos não têm ícones por espécie, então a tela mostra o desenho de frente, o mesmo da Pokédex */
typedef struct { const uint8_t *d; size_t n, i; int b, fim; } Bits;
static int bit(Bits *s) {
  if (s->i >= s->n) { s->fim = 1; return 0; }
  int v = s->d[s->i] >> (7 - s->b) & 1;
  if (++s->b == 8) { s->b = 0; s->i++; }
  return v;
}
static int plano(Bits *s, uint8_t *o, int w, int h) { /* pares de bits de cima para baixo, em colunas de dois: trechos de zeros contados e trechos literais */
  int total = w / 2 * h, k = 0, literal = bit(s);
  while (k < total && !s->fim) {
    if (literal) {
      int a = bit(s), b = bit(s);
      if (!a && !b) { literal = 0; continue; }
      o[k % h * w + k / h * 2] = (uint8_t)a; o[k % h * w + k / h * 2 + 1] = (uint8_t)b; k++;
    } else {
      int z = 1, v = 0; /* z - 1 uns e um zero, e depois z bits */
      while (z < 16 && bit(s)) z++;
      for (int i = 0; i < z; i++) v = v << 1 | bit(s);
      k += (1 << z) - 1 + v;
      literal = 1;
    }
  }
  return s->fim ? -1 : 0;
}
static void acumula(uint8_t *o, int w, int h) { for (int y = 0; y < h; y++) for (int x = 1; x < w; x++) o[y * w + x] ^= o[y * w + x - 1]; }
static int desenho1(const uint8_t *d, size_t n, uint8_t *px, int *w, int *h) { /* px: 56 x 56, um byte por ponto */
  uint8_t pl[2][56 * 56]; Bits s = {d, n, 1, 0, 0};
  if (n < 3 || (*w = (d[0] >> 4) * 8) > 56 || (*h = (d[0] & 15) * 8) > 56 || !*w || !*h) return -1;
  memset(pl, 0, sizeof pl);
  int um = bit(&s), modo = 0;
  if (plano(&s, pl[um], *w, *h)) return -1;
  if (bit(&s)) modo = 1 + bit(&s);
  if (plano(&s, pl[!um], *w, *h)) return -1;
  acumula(pl[um], *w, *h);
  if (modo != 1) acumula(pl[!um], *w, *h);
  if (modo) for (int i = 0; i < *w * *h; i++) pl[!um][i] ^= pl[um][i];
  for (int i = 0; i < *w * *h; i++) px[i] = (uint8_t)(pl[0][i] | pl[1][i] << 1);
  return 0;
}
static size_t solta2(const uint8_t *d, size_t n, uint8_t *o, size_t max) { /* a compressão da geração 2; devolve quantos bytes saíram */
  size_t i = 0, k = 0;
  while (i < n && d[i] != 0xFF && k < max) {
    int c = d[i] >> 5; size_t l = (d[i] & 31u) + 1;
    if (c == 7) { if (i + 1 >= n) break; c = d[i] >> 2 & 7; l = ((d[i] & 3u) << 8 | d[i + 1]) + 1; i++; }
    i++;
    if (l > max - k) l = max - k;
    if (c == 0) { if (l > n - i) break; memcpy(o + k, d + i, l); i += l; }
    else if (c == 1) { if (i >= n) break; memset(o + k, d[i++], l); }
    else if (c == 2) { if (i + 2 > n) break; for (size_t j = 0; j < l; j++) o[k + j] = d[i + (j & 1)]; i += 2; }
    else if (c == 3) memset(o + k, 0, l);
    else { /* repete o que já saiu: igual, com os bits virados ou de trás para a frente */
      size_t a;
      if (i >= n) break;
      if (d[i] & 0x80) { a = (d[i] & 0x7Fu) + 1; i++; if (a > k) break; a = k - a; } else { if (i + 2 > n) break; a = b16(d + i); i += 2; }
      if (a >= k || c == 7) break;
      for (size_t j = 0; j < l; j++) {
        if (c == 6) { if (j > a) return k; o[k + j] = o[a - j]; continue; }
        uint8_t v = o[a + j];
        if (c == 5) { v = (uint8_t)(v >> 4 | v << 4); v = (uint8_t)((v & 0xCC) >> 2 | (v & 0x33) << 2); v = (uint8_t)((v & 0xAA) >> 1 | (v & 0x55) << 1); }
        o[k + j] = v;
      }
    }
    k += l;
  }
  return k;
}

static int nomes(const PknBuf *c, const uint8_t *sig, size_t nsig, int n, int gen, PknView *v, int kind) { /* uma lista do 1 em diante: cada nome do seu tamanho, com o 0x50 no fim */
  const uint8_t *p = acha(c, sig, nsig, (size_t)n);
  if (!p || !(v->txt[kind] = calloc((size_t)n, PKN_TXT_MAX))) return -1;
  v->ntxt[kind] = n;
  for (int i = 1; i < n; i++) {
    const uint8_t *e = memchr(p, 0x50, (size_t)(c->d + c->n - p));
    if (!e || e - p > 20) return -1;
    texto(p, 20, gen, v->txt[kind][i], PKN_TXT_MAX);
    p = e + 1;
  }
  return 0;
}
static void lugares2(PknView *v, const PknBuf *c) { /* no Crystal: a posição no mapa e o endereço do nome, no mesmo banco; o lugar 1 é a primeira cidade */
  static const uint8_t NB[] = {0x8D, 0x84, 0x96, 0x7F, 0x81, 0x80, 0x91, 0x8A, 0x1F, 0x93, 0x8E, 0x96, 0x8D, 0x50};
  for (const uint8_t *p = c->d; (p = pkn_find(p, c->n - (size_t)(p - c->d), NB, sizeof NB, 0)); p++) {
    size_t a = (size_t)(p - c->d), b = a / 0x4000 * 0x4000; const uint8_t *d = c->d + b;
    if (b + 0x4000 > c->n) return;
    for (int i = 6; i < 0x4000 - 4 * 95; i++) if (r16(d + i) == 0x4000 + a - b) {
      if (!(v->txt[PKN_TXT_PLACE] = calloc(96, PKN_TXT_MAX))) return;
      v->ntxt[PKN_TXT_PLACE] = 96;
      for (int k = 1; k < 96; k++) { unsigned e = r16(d + i + 4 * (k - 1)); if (e >= 0x4000 && e < 0x7FE0) texto(d + e - 0x4000, 24, 2, v->txt[PKN_TXT_PLACE][k], PKN_TXT_MAX); }
      return;
    }
  }
}
int pkn_gb_view_load(PknRom *r, const PknTables *t, PknView *v) { /* a ROM inteira fica na memória (1 ou 2 MiB); gb[] = onde começam as tabelas dela */
  PknBuf c; const uint8_t *p; int g1 = pkn_group_gen(t->group) == 1;
  if (pkn_rom_code(r, &c)) return -1;
  v->icons.d = c.d; v->icons.n = c.n;
  if (!(v->txt[PKN_TXT_SPECIES] = calloc((size_t)t->max_species + 1, PKN_TXT_MAX))) return -1;
  v->ntxt[PKN_TXT_SPECIES] = t->max_species + 1;
  for (int i = 1; i <= t->max_species; i++) { texto(t->raw_name[t->internal[i]], 10, g1 ? 1 : 2, v->txt[PKN_TXT_SPECIES][i], PKN_TXT_MAX); v->internal[i] = t->internal[i]; }
  if (nomes(&c, GOLPES, sizeof GOLPES, t->nmoves, g1 ? 1 : 2, v, PKN_TXT_MOVE)) return -1;
  if (g1) {
    if (!(p = acha(&c, CORES1, sizeof CORES1, 152 + 8 * 40))) return -1; /* o número da paleta de cada espécie e, em seguida, as paletas do Super Game Boy */
    v->gb[1] = (uint32_t)(p - c.d);
    for (int i = 1; i <= 151; i++) { /* o endereço vem dos dados da espécie; o banco, do número interno (as faixas estão no código que abre o desenho) */
      int in = t->internal[i], b = i == 151 && v->group == PKN_G_RB ? 1 : in == 0xB6 ? 0xB : in < 0x1F ? 9 : in < 0x4A ? 0xA : in < 0x74 ? 0xB : in < 0x99 ? 0xC : 0xD;
      unsigned a = r16(t->personal + 28 * i + 11);
      if (a < 0x4000 || a > 0x7FFF || c.d[(size_t)b * 0x4000 + a - 0x4000] != t->personal[28 * i + 10]) return -1; /* o desenho repete o tamanho que está nos dados */
      v->form_first[i] = (uint16_t)a; v->form_count[i] = (uint8_t)b;
    }
    return 0;
  }
  int cr = v->group == PKN_G_C;
  if (!(p = acha(&c, CORES2, sizeof CORES2, 8 * 254))) return -1;
  v->gb[1] = (uint32_t)(p - c.d) - 8;
  v->gb[0] = cr ? 0x120000 : 0x48000; v->gb[2] = cr ? 0x124000 : 0x7C000;
  if (c.n < 0x200000) return -1;
  static const uint8_t OVO[] = {0xFE, NOVA, 0x20, 0x0C, 0x21}; /* no Gold e no Silver o endereço do ovo está no código: "se é o ovo, este endereço e este banco" */
  if (!cr) {
    if (!(p = acha(&c, OVO, sizeof OVO, 9)) || p[7] != 0x3E || p[8] > 0x7F || r16(p + 5) < 0x4000 || r16(p + 5) > 0x7FFF) return -1;
    v->gb[3] = (uint32_t)p[8] * 0x4000 + r16(p + 5) - 0x4000;
  }
  for (int i = 1; i <= 251; i++) v->form_count[i] = t->personal[32 * i + 17] & 15; /* o lado do desenho, em azulejos */
  if (cr) lugares2(v, &c);
  return nomes(&c, ITENS2, sizeof ITENS2, 256, 2, v, PKN_TXT_ITEM);
}
static int banco2(const PknView *v, int b) { return v->group == PKN_G_C ? b + 0x36 : b == 0x13 ? 0x1F : b == 0x14 ? 0x20 : b == 0x1F ? 0x2E : b; } /* o número gravado na tabela não é o de verdade */
int pkn_gb_view_icon(const PknView *v, const PknMonInfo *m, uint8_t *rgba, int *w, int *h) {
  uint8_t px[56 * 56] = {0}, q[56 * 56] = {0}; uint16_t cor[4]; int dw, dh; const uint8_t *d = v->icons.d;
  if (pkn_group_gen(v->group) == 1) {
    size_t a = (size_t)v->form_count[m->species] * 0x4000 + v->form_first[m->species] - 0x4000;
    if (a >= v->icons.n || desenho1(d + a, v->icons.n - a, px, &dw, &dh)) return -1;
    const uint8_t *p = d + v->gb[1] + 152 + 8 * d[v->gb[1] + (unsigned)m->species];
    if (p + 8 > d + v->icons.n) return -1;
    for (int i = 0; i < 4; i++) cor[i] = r16(p + 2 * i);
  } else {
    int un = m->species == 201 && !m->egg, sp = m->egg ? NOVA : m->species; const uint8_t /* o ovo do Crystal está na posição do número dele */
                  *e = d + (un ? v->gb[2] + 6u * (unsigned)(m->form % 26) : v->gb[0] + 6u * (unsigned)(sp - 1)), *p = d + v->gb[1] + 8 * sp + (m->shiny && !m->egg ? 4 : 0);
    size_t a = (size_t)banco2(v, e[0]) * 0x4000 + r16(e + 1); uint8_t o[784];
    int z = m->egg ? 5 : v->form_count[m->species];
    if (m->egg && v->gb[3]) a = v->gb[3] + 0x4000u;
    if (((r16(e + 1) < 0x4000 || r16(e + 1) > 0x7FFF) && a != v->gb[3] + 0x4000u) || z < 1 || z > 7 || (a -= 0x4000) >= v->icons.n || solta2(d + a, v->icons.n - a, o, (size_t)(z * z * 16)) < (size_t)(z * z * 16)) return -1;
    dw = dh = 8 * z;
    for (int i = 0; i < z * z; i++) for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) px[(i % z * 8 + y) * dw + i / z * 8 + x] = (uint8_t)((o[16 * i + 2 * y] >> (7 - x) & 1) | (o[16 * i + 2 * y + 1] >> (7 - x) & 1) << 1);
    cor[0] = 0x7FFF; cor[1] = r16(p); cor[2] = r16(p + 2); cor[3] = 0;
  }
  *w = *h = 56;
  int ex = (56 - dw) / 2 / 8 * 8, ey = 56 - dh; /* no meio e apoiado embaixo, como na tela do jogo */
  for (int y = 0; y < dh; y++) memcpy(q + 56 * (ey + y) + ex, px + dw * y, (size_t)dw);
  /* o branco de fora vira transparente, a partir das bordas; o de dentro do desenho fica */
  static const int V[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  uint16_t fila[56 * 56]; int a = 0, b = 0;
  for (int i = 0; i < 56 * 56; i++) if ((i < 56 || i >= 55 * 56 || i % 56 == 0 || i % 56 == 55) && !q[i]) { q[i] = 4; fila[b++] = (uint16_t)i; }
  while (a < b) {
    int i = fila[a++];
    for (int k = 0; k < 4; k++) {
      int x = i % 56 + V[k][0], y = i / 56 + V[k][1];
      if (x >= 0 && x < 56 && y >= 0 && y < 56 && !q[y * 56 + x]) { q[y * 56 + x] = 4; fila[b++] = (uint16_t)(y * 56 + x); }
    }
  }
  for (int i = 0; i < 56 * 56; i++) {
    if (q[i] > 3) continue;
    unsigned c = cor[q[i]]; uint8_t *o = rgba + 4 * i;
    o[0] = (uint8_t)((c & 31) * 255 / 31); o[1] = (uint8_t)((c >> 5 & 31) * 255 / 31); o[2] = (uint8_t)((c >> 10 & 31) * 255 / 31); o[3] = 255;
  }
  return 0;
}
