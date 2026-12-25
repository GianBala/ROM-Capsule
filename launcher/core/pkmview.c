#include "pkmview.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lang.h"
#include "pkmgb.h"
#include "pkmold.h"

#define PKN_FLIM_X 12 /* na geração 7 o quadro é maior que o ícone: medido em todos os ícones dos quatro jogos, ele ocupa 40 x 30 a partir daqui */
#define PKN_FLIM_Y 1
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* onde estão os ícones e os textos: o pacote dos ícones, o dos textos e o arquivo de cada lista */
static const char *const ITENS[] = {[PKN_G_DP] = "itemtool/itemdata/item_icon.narc", [PKN_G_PT] = "itemtool/itemdata/item_icon.narc", [PKN_G_HGSS] = "a/0/1/8", [PKN_G_BW] = "a/0/2/5", [PKN_G_B2W2] = "a/0/2/5",
  [PKN_G_XY] = "a/0/9/4", [PKN_G_ORAS] = "a/0/9/2", [PKN_G_SM] = "a/0/6/1", [PKN_G_USUM] = "a/0/6/1"};
static const struct { const char *icons, *text; int idx[PKN_TXTS]; } CFG[] = {
  [PKN_G_DP] = {"poketool/icongra/poke_icon.narc", "msgdata/msg.narc", {362, 344, 552, 190, 588, 382, 384, 383, -1}}, [PKN_G_PT] = {"poketool/icongra/pl_poke_icon.narc", "msgdata/pl_msg.narc", {412, 392, 610, 202, 647, 433, 435, 434, -1}},
  [PKN_G_HGSS] = {"a/0/2/0", "a/0/2/7", {237, 222, 720, 34, 750, 279, 281, 280, -1}},
  [PKN_G_BW] = {"a/0/0/7", "a/0/0/2", {70, 54, 182, 24, 203, 89, 92, 90, 91}},   [PKN_G_B2W2] = {"a/0/0/7", "a/0/0/2", {90, 64, 374, 27, 403, 109, 112, 110, 111}},
  [PKN_G_XY] = {"a/0/9/3", "a/0/7/4", {80, 98, 34, 47, 14, 72, 68, 70, 69}},    [PKN_G_ORAS] = {"a/0/9/1", "a/0/7/3", {98, 116, 37, 51, 15, 90, 85, 87, 86}},
  [PKN_G_SM] = {"a/0/6/2", "a/0/3/2", {55, 36, 96, 87, 113, 67, 70, 68, 69}},    [PKN_G_USUM] = {"a/0/6/2", "a/0/3/2", {60, 40, 101, 92, 118, 72, 75, 73, 74}}};

static int texto(PknView *v, const PknPack *p, int kind, int idx) { /* um arquivo de texto: cada linha tem a sua chave */
  PknBuf b = {0}; int ret = -1;
  if (idx < 0 || idx >= p->count) return -1;
  const uint8_t *d = p->d + p->at[idx][0]; size_t n = p->at[idx][1];
  if (pkn_group_gen(v->group) > 5 && n && d[0] == 0x11) { if (pkn_lz11(d, n, &b)) return -1; d = b.d; n = b.n; }
  if (n < 16) goto fim;
  int cnt = r16(d + 2); uint64_t o = r32(d + 12);
  if (!cnt || cnt > 1023 || o + 4 + 8ull * (unsigned)cnt > n || !(v->txt[kind] = calloc((size_t)cnt, PKN_TXT_MAX))) goto fim;
  v->ntxt[kind] = cnt;
  for (int i = 0; i < cnt; i++) {
    uint64_t s = o + r32(d + o + 4 + 8 * i); int l = r16(d + o + 8 + 8 * i); uint16_t q = (uint16_t)(0x7C89 + i * 0x2983);
    uint8_t w[2 * PKN_TXT_MAX] = {0};
    if (s + 2ull * (unsigned)l > n) goto fim;
    for (int j = 0; j < l && j < PKN_TXT_MAX - 1; j++) {
      uint16_t c = r16(d + s + 2 * j) ^ q;
      w[2 * j] = (uint8_t)c; w[2 * j + 1] = (uint8_t)(c >> 8);
      q = (uint16_t)(q << 3 | q >> 13);
    }
    pkn_utf16_to_utf8(w, PKN_TXT_MAX, v->txt[kind][i], PKN_TXT_MAX);
  }
  ret = 0;
fim:
  pkn_buf_free(&b);
  return ret;
}
static const uint8_t *acha(const PknBuf *c, const uint8_t *pat, size_t pn, size_t precisa) { /* a única posição par de `pat`, com `precisa` bytes à frente */
  const uint8_t *r = NULL;
  for (size_t i = 0; i + precisa <= c->n; i += 2) if (c->d[i] == pat[0] && !memcmp(c->d + i, pat, pn)) { if (r) return NULL; r = c->d + i; }
  return r;
}

static int icones_ds(PknView *v, const PknTables *t, const PknBuf *code) {
  static const uint8_t SIG[] = {0x00, 0x11, 0x11, 0x11, 0, 0, 0, 0, 0x22, 0x22, 0x11, 0x11, 0, 0x11, 0x22, 0x22, 0, 0, 0, 0x22, 0x11, 0, 0, 0x22};
  const PknPack *p = &v->icons;
  const uint8_t *tab = acha(code, SIG, sizeof SIG, sizeof v->pal);
  if (!tab || p->at[0][1] < 0x28 + 96) return -1;
  memcpy(v->pal, tab, sizeof v->pal);
  for (int i = 0; i < 48; i++) v->color[i] = r16(p->d + p->at[0][0] + 0x28 + 2 * i);
  while (v->first < p->count && (p->at[v->first][1] < 4 || memcmp(p->d + p->at[v->first][0], "RGCN", 4))) v->first++;
  if (v->first + 2 * 650 > p->count || !(v->form = calloc(1024, sizeof *v->form))) return -1;
  for (int s = 1; s <= t->max_species; s++) { /* as formas com ícone próprio: a posição está nos dados da espécie; a do Arceus é zero, porque ele não muda */
    const uint8_t *q = pkn_personal(t, s, 0);
    int pos = r16(q + 0x1E);
    if (q[0x20] < 2 || (!pos && s != 201)) continue;
    v->form_first[s] = (uint16_t)pos; v->form_count[s] = q[0x20];
  }
  return 0;
}
static int icones_3ds(PknView *v, const PknTables *t, const PknBuf *code) { /* 16 bytes por espécie: ícone do macho, da fêmea, endereço da lista das formas e quantas são */
  static const uint8_t SIG[] = {1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  const uint8_t *tab = acha(code, SIG, sizeof SIG, 16 * (size_t)t->max_species); int n = 0;
  if (!tab || !(v->icon = calloc((size_t)t->max_species + 1, sizeof *v->icon)) || !(v->form = calloc(1024, sizeof *v->form))) return -1;
  for (int s = 1; s <= t->max_species; s++, tab += 16) {
    uint32_t a = r32(tab + 4); int q = r16(tab + 12);
    v->icon[s][0] = r16(tab); v->icon[s][1] = r16(tab + 2);
    if (a < 0x100000 || q < 2 || q > 64) continue; /* o código é carregado em 0x100000 */
    a -= 0x100000;
    if ((uint64_t)a + 2 * (unsigned)q > code->n || n + q > 1024) return -1;
    v->form_first[s] = (uint16_t)n; v->form_count[s] = (uint8_t)q;
    for (int i = 0; i < q; i++) v->form[n++] = r16(code->d + a + 2 * i);
  }
  return 0;
}

static int texto4(PknView *v, const PknPack *p, int kind, int idx) { /* geração 4: uma chave por arquivo, misturada ao número da linha */
  if (idx >= p->count || p->at[idx][1] < 4) return -1;
  const uint8_t *d = p->d + p->at[idx][0]; size_t n = p->at[idx][1];
  int cnt = r16(d); uint32_t k = r16(d + 2);
  if (!cnt || cnt > 1023 || 4 + 8 * (size_t)cnt > n || !(v->txt[kind] = calloc((size_t)cnt, PKN_TXT_MAX))) return -1;
  v->ntxt[kind] = cnt;
  for (int i = 1; i <= cnt; i++) {
    uint32_t q = k * 0x2FDu * (uint32_t)i & 0xFFFF, o, l; uint8_t w[2 * PKN_TXT_MAX];
    q |= q << 16; o = r32(d + 8 * i - 4) ^ q; l = r32(d + 8 * i) ^ q;
    if (o > n || l > (n - o) / 2) return -1;
    memset(w, 0xFF, sizeof w);
    uint16_t x = (uint16_t)(0x91BD3u * (uint32_t)i);
    for (uint32_t j = 0; j < l && j < PKN_TXT_MAX - 1; j++, x = (uint16_t)(x + 0x493D)) { unsigned c = r16(d + o + 2 * j) ^ x; w[2 * j] = (uint8_t)c; w[2 * j + 1] = (uint8_t)(c >> 8); }
    pkn_text4(w, PKN_TXT_MAX, v->txt[kind][i - 1], PKN_TXT_MAX);
  }
  return 0;
}
static int icones_4(PknView *v, const PknBuf *code) { /* arquivo 0: as paletas; do 7 em diante, um por ícone */
  static const uint8_t SIG[] = {0, 1, 1, 1, 0, 0, 0, 0, 2, 2, 1, 1, 0, 1, 2, 2, 0, 0, 0, 2, 1, 0, 0, 2};
  const PknPack *p = &v->icons; int n = p->count - 7;
  const uint8_t *tab = n < 533 || n > (int)sizeof v->pal ? NULL : acha(code, SIG, sizeof SIG, (size_t)n), *q;
  if (!tab) return -1;
  memcpy(v->pal, tab, (size_t)n);
  v->first = 7;
  if (!(q = pkn_find(p->d + p->at[0][0], p->at[0][1], (const uint8_t *)"TTLP", 4, 0x18 + 96))) return -1;
  for (int i = 0; i < 48; i++) v->color[i] = r16(q + 0x18 + 2 * i);
  return 0;
}

/* ---- GBA: a ROM é um bloco só; cada tabela é achada pelas suas primeiras linhas */
static const uint8_t *acha3(const PknBuf *c, const char *a, const char *b, size_t passo, size_t linhas) { /* a tabela de textos cujas linhas 1 e 2 são estas; devolve a linha 0 */
  const char *s[2] = {a, b}; uint8_t e[2][24]; size_t n[2];
  for (int k = 0; k < 2; k++) {
    for (n[k] = 0; s[k][n[k]]; n[k]++) e[k][n[k]] = s[k][n[k]] == ' ' ? 0 : (uint8_t)(0xBB + s[k][n[k]] - 'A');
    e[k][n[k]++] = 0xFF;
  }
  for (const uint8_t *p = c->d; (p = pkn_find(p, c->n - (size_t)(p - c->d), e[0], n[0], passo * (linhas - 1))); p++)
    if ((size_t)(p - c->d) >= passo && !memcmp(p + passo, e[1], n[1])) return p - passo;
  return NULL;
}
static int lista3(PknView *v, int kind, int n) { v->ntxt[kind] = n; return (v->txt[kind] = calloc((size_t)n, PKN_TXT_MAX)) ? 0 : -1; }
static int carrega3(PknView *v, const PknTables *t, const PknBuf *c) {
  const uint8_t *p, *fim = c->d + c->n; int jp = t->lang == 1;
  if (lista3(v, PKN_TXT_SPECIES, 387) || lista3(v, PKN_TXT_ITEM, 377) || lista3(v, PKN_TXT_ABILITY, 78) || lista3(v, PKN_TXT_NATURE, 25) || lista3(v, PKN_TXT_MOVE, 355)) return -1;
  for (int s = 1; s <= 386; s++) pkn_text3(t->raw_name[t->internal[s]], 11, jp, v->txt[PKN_TXT_SPECIES][s], PKN_TXT_MAX);
  if (!(p = acha3(c, "MASTER BALL", "ULTRA BALL", 44, 377))) return -1;
  for (int i = 1; i < 377; i++) pkn_text3(p + 44 * i, 14, jp, v->txt[PKN_TXT_ITEM][i], PKN_TXT_MAX);
  if (!(p = acha3(c, "STENCH", "DRIZZLE", 13, 78))) return -1;
  for (int i = 1; i < 78; i++) pkn_text3(p + 13 * i, 13, jp, v->txt[PKN_TXT_ABILITY][i], PKN_TXT_MAX);
  if (!(p = acha3(c, "POUND", "KARATE CHOP", 13, 355))) return -1;
  for (int i = 1; i < 355; i++) pkn_text3(p + 13 * i, 13, jp, v->txt[PKN_TXT_MOVE][i], PKN_TXT_MAX);
  if (!(p = acha3(c, "HARDY", "LONELY", 6, 2))) return -1; /* as naturezas vêm em seguida, cada uma do seu tamanho */
  p += 6;
  for (int i = 0; i < 25; i++) {
    const uint8_t *e = memchr(p, 0xFF, (size_t)(fim - p));
    if (!e || e - p > 12) return -1;
    pkn_text3(p, 12, jp, v->txt[PKN_TXT_NATURE][i], PKN_TXT_MAX);
    p = e + 1;
  }
  /* os ícones: 440 endereços, a paleta de cada um e as três paletas, cada uma com a sua etiqueta */
  memcpy(v->internal, t->internal, sizeof v->internal);
  for (size_t o = 440 * 5; o + 24 <= c->n; o += 4) {
    if (r32(c->d + o + 4) != 56000 || r32(c->d + o + 12) != 56001 || r32(c->d + o + 20) != 56002) continue;
    const uint8_t *pal = c->d + o - 440, *end = pal - 440 * 4;
    if (!(v->icons.d = malloc(440 * 512)) || !(v->icons.at = malloc(440 * sizeof *v->icons.at))) return -1;
    v->icons.n = 440 * 512; v->icons.count = 440;
    memcpy(v->pal, pal, 440);
    for (int k = 0; k < 3; k++) {
      uint32_t a = r32(c->d + o + 8 * k) - 0x08000000u;
      if (a > c->n - 32) return -1;
      for (int i = 0; i < 16; i++) v->color[16 * k + i] = r16(c->d + a + 2 * i);
    }
    for (int i = 0; i < 440; i++) {
      uint32_t a = r32(end + 4 * i) - 0x08000000u;
      if (a > c->n - 512) return -1;
      memcpy(v->icons.d + 512 * i, c->d + a, 512);
      v->icons.at[i][0] = 512 * (uint32_t)i; v->icons.at[i][1] = 512;
    }
    return 0;
  }
  return -1;
}

/* ---- os lugares de encontro */
static int igual3(const PknBuf *c, uint32_t a, const char *s) {
  a -= 0x08000000u;
  if (a >= c->n || strlen(s) > c->n - a) return 0;
  for (; *s; s++, a++) if (c->d[a] != (uint8_t)(0xBB + *s - 'A')) return 0;
  return 1;
}
static void lugar3(const PknBuf *c, uint32_t a, char *out) { /* no Ruby e no Sapphire o nome das cidades tem um avanço no meio, e o do esconderijo, a equipe do jogo */
  uint8_t b[24]; int k = 0; a -= 0x08000000u;
  if (a >= c->n) return;
  for (size_t i = a; i < c->n && c->d[i] != 0xFF && k < 22; i++) {
    int x = c->d[i];
    if (x == 0xFD) { const char *q = c->d[0xAE] == 'V' ? "MAGMA" : "AQUA"; for (; *q && k < 22; q++) b[k++] = (uint8_t)(0xBB + *q - 'A'); i++; }
    else if (x == 0xFC) { i++; b[k++] = 0; while (i + 1 < c->n && !c->d[i + 1]) i++; }
    else b[k++] = (uint8_t)x;
  }
  b[k] = 0xFF;
  pkn_text3(b, 24, 0, out, PKN_TXT_MAX);
}
static void lugares3(PknView *v, const PknBuf *c) { /* a tabela do mapa da região: em Hoenn, a posição e o endereço do nome; em Kanto, só o endereço, a partir do lugar 88 */
  int k = v->group == PKN_G_FRLG, passo = k ? 4 : 8, ini = k ? 88 : 0, n = k ? 197 : v->group == PKN_G_E ? 213 : 88;
  for (size_t o = 0; o + (size_t)(passo * (n - ini)) <= c->n; o += 4) {
    const uint8_t *p = c->d + o;
    if (!igual3(c, r32(p), k ? "PALLET" : "LITTLEROOT") || !igual3(c, r32(p + passo), k ? "VIRIDIAN" : "OLDALE") || !igual3(c, r32(p + 2 * passo), k ? "PEWTER" : "DEWFORD")) continue;
    if (lista3(v, PKN_TXT_PLACE, n)) return;
    for (int i = ini; i < n; i++) lugar3(c, r32(p + passo * (i - ini)), v->txt[PKN_TXT_PLACE][i]);
    return;
  }
}

/* ---- os ícones dos itens. Sem eles a tela usa um desenho genérico, então nada aqui impede a ROM de abrir */
static void bolas_gba(PknView *v, const PknBuf *c) { /* o Ruby e o Sapphire só têm o desenho das doze bolas, o da batalha: 16 x 16, com a etiqueta 55000 em diante. Vão para o quadro de 24 x 24 dos itens */
  static const uint8_t ITEM[12] = {4, 3, 5, 2, 1, 6, 7, 8, 9, 10, 11, 12};
  uint32_t im = 0, pa = 0;
  for (size_t o = 0; o + 96 <= c->n && !(im && pa); o += 4) {
    int a = !im, b = !pa;
    for (int i = 0; i < 12 && (a || b); i++) { uint32_t w = r32(c->d + o + 8 * i + 4), e = 55000u + (unsigned)i; if (w != (e << 16 | 384)) a = 0; if (w != e) b = 0; }
    if (a) im = (uint32_t)o; else if (b) pa = (uint32_t)o;
  }
  if (!im || !pa || !(v->items.d = calloc(13, 320)) || !(v->item = calloc(13, sizeof *v->item))) return;
  v->items.n = 13 * 320;
  for (int i = 0; i < 12; i++) {
    uint8_t q[128], *d = v->items.d + 320 * ITEM[i]; uint32_t a = r32(c->d + im + 8 * i) - 0x08000000u, b = r32(c->d + pa + 8 * i) - 0x08000000u;
    if (a >= c->n || b >= c->n || pkn_lz10(c->d + a, c->n - a, q, 128) || pkn_lz10(c->d + b, c->n - b, d + 288, 32)) return;
    for (int k = 0; k < 4; k++) memcpy(d + 32 * (k / 2 * 3 + k % 2), q + 32 * k, 32);
  }
  v->nitem = 13;
}
static void itens_gba(PknView *v, const PknBuf *c) { /* pares de endereços: a imagem de 24 x 24 e a paleta, comprimidas */
#define PONTA(p, z) (r32(p) >= 0x08000000u && r32(p) - 0x08000000u < c->n - 4 && r32(c->d + r32(p) - 0x08000000u) == ((uint32_t)(z) << 8 | 0x10))
  size_t o = 0; int n = 0;
  if (c->n < 0x10000) return;
  for (; o + 8 * 375 <= c->n; o += 4) { for (n = 0; n < 377 && o + 8 * (size_t)n + 8 <= c->n && PONTA(c->d + o + 8 * n, 288) && PONTA(c->d + o + 8 * n + 4, 32); n++) {} if (n >= 375) break; }
#undef PONTA
  if (n < 375) { bolas_gba(v, c); return; }
  if (!(v->items.d = malloc((size_t)n * 320)) || !(v->item = calloc((size_t)n, sizeof *v->item))) return;
  v->items.n = (size_t)n * 320;
  for (int i = 0; i < n; i++) for (int k = 0; k < 2; k++) {
    uint32_t a = r32(c->d + o + 8 * i + 4 * k) - 0x08000000u;
    if (pkn_lz10(c->d + a, c->n - a, v->items.d + 320 * i + (k ? 288 : 0), k ? 32 : 288)) return;
  }
  v->nitem = n;
}
static void itens(PknView *v, PknRom *r, const PknTables *t, const PknBuf *c) {
  static const uint8_t S5[] = {2, 0, 3, 0, 4, 0, 5, 0, 6, 0, 7, 0, 8, 0, 9, 0, 10, 0, 11, 0, 12, 0, 13, 0}, S6[] = {0, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0, 4, 0, 0, 0, 5, 0, 0, 0, 6, 0, 0, 0, 7, 0, 0, 0, 8, 0, 0, 0};
  int g = pkn_group_gen(v->group), n = g == 4 || g == 5 ? t->nitems : v->ntxt[PKN_TXT_ITEM]; const uint8_t *q = NULL;
  if (n < 2 || pkn_rom_pack(r, ITENS[v->group], &v->items) || (g == 4 && !t->item_icon) || !(v->item = calloc((size_t)n, sizeof *v->item))) return;
  if (g > 4) { /* no código, do item 0 em diante: no DS, o arquivo da imagem e o da paleta; no 3DS, um arquivo só. Há outras listas 0, 1, 2...: nesta, o item 0 é o ícone vazio, do fim do pacote */
    size_t sn = g == 5 ? sizeof S5 : sizeof S6;
    for (q = c->d; (q = pkn_find(q, c->n - (size_t)(q - c->d), g == 5 ? S5 : S6, sn, 4 * (size_t)(n - 1))) && (q - c->d < 4 || (q - c->d) % 4 || r16(q - 4) >= v->items.count || r16(q - 4) + 4 < v->items.count); q++) {}
  }
  if (g > 4 && !q) return;
  for (int i = 1; i < n; i++) for (int k = 0; k < 2; k++) v->item[i][k] = g == 4 ? t->item_icon[i][k] : g == 5 ? r16(q + 4 * (i - 1) + 2 * k) : k ? 0 : r16(q + 4 * (i - 1));
  v->nitem = n;
}

int pkn_view_load(PknRom *r, const PknTables *t, PknView *v, char *err, size_t errn) {
  PknPack p = {0}; PknBuf code = {0};
  memset(v, 0, sizeof *v);
  v->group = pkn_rom_group(r); v->nspecies = t->max_species;
  if (pkn_group_gen(v->group) < 3) {
    if (pkn_gb_view_load(r, t, v)) goto ruim;
    return 0;
  }
  if (pkn_group_gen(v->group) == 3) {
    if (pkn_rom_code(r, &code) || carrega3(v, t, &code)) goto ruim;
    itens_gba(v, &code); lugares3(v, &code);
    pkn_buf_free(&code);
    return 0;
  }
  if (t->max_species > 1022 || pkn_rom_pack(r, CFG[v->group].text, &p)) goto ruim;
  for (int k = 0; k < PKN_TXTS; k++) if (CFG[v->group].idx[k] >= 0 && (pkn_group_gen(v->group) == 4 ? texto4 : texto)(v, &p, k, CFG[v->group].idx[k]) && k < PKN_TXT_PLACE) goto ruim; /* sem os nomes dos lugares a tela mostra a região */
  pkn_pack_free(&p);
  if (pkn_rom_pack(r, CFG[v->group].icons, &v->icons) || v->icons.count < 2 || pkn_rom_code(r, &code)) goto ruim;
  if (pkn_group_gen(v->group) == 4 ? icones_4(v, &code) : pkn_group_gen(v->group) == 5 ? icones_ds(v, t, &code) : icones_3ds(v, t, &code)) goto ruim;
  itens(v, r, t, &code);
  pkn_buf_free(&code);
  return 0;
ruim:
  pkn_pack_free(&p); pkn_buf_free(&code); pkn_view_free(v);
  snprintf(err, errn, "%s", PKN_T("Não consegui ler os ícones e os nomes na ROM. Ela pode ser de outra região ou estar danificada.", "Could not read the icons and names in the ROM. It may be from another region or damaged."));
  return -1;
}
void pkn_view_free(PknView *v) {
  pkn_pack_free(&v->icons); pkn_pack_free(&v->items);
  free(v->icon); free(v->item); free(v->form);
  for (int k = 0; k < PKN_TXTS; k++) free(v->txt[k]);
  memset(v, 0, sizeof *v);
}
const char *pkn_view_text(const PknView *v, int kind, int i) { return kind >= 0 && kind < PKN_TXTS && i >= 0 && i < v->ntxt[kind] ? v->txt[kind][i] : ""; }
int pkn_view_place(const PknView *v, int l, char *out, size_t n) {
  static const struct { int gen, ini, kind; } F[] = {{4, 3000, PKN_TXT_PLACE3}, {4, 2000, PKN_TXT_PLACE2}, {5, 60001, PKN_TXT_PLACE4}, {5, 40001, PKN_TXT_PLACE3}, {5, 30001, PKN_TXT_PLACE2}};
  int g = pkn_group_gen(v->group), k = PKN_TXT_PLACE; const char *s;
  for (size_t i = 0; g > 3 && k == PKN_TXT_PLACE && i < sizeof F / sizeof *F; i++) if ((F[i].gen == 4) == (g == 4) && l >= F[i].ini) { k = F[i].kind; l -= F[i].ini; }
  s = pkn_view_text(v, k, l);
  if (!((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z') || (*s & 0x80 && strncmp(s, "\xEF\xBC\x8D", 3) && strncmp(s, "\xE2\x80", 2) && strcmp(s, "\xC4\x80")))) return -1; /* os números sem uso têm traços */
  snprintf(out, n, "%s", s);
  if (n && *out >= 'a' && *out <= 'z') *out = (char)(*out - 32); /* no 3DS os nomes vêm com o artigo em minúscula, para o meio da frase */
  return 0;
}

static void cor(uint8_t *o, unsigned r, unsigned g, unsigned b, unsigned a) { o[0] = (uint8_t)(r * 255 / 31); o[1] = (uint8_t)(g * 255 / 31); o[2] = (uint8_t)(b * 255 / 31); o[3] = a ? 255 : 0; }

static int desenha(const PknView *v, const uint8_t *d, int pal, uint8_t *o, int *w, int *h) { /* 32 x 32 em 16 azulejos de 16 cores; o arquivo tem dois quadros, um embaixo do outro */
  if (pal > 2) return -1;
  *w = *h = 32;
  for (int n = 0; n < 1024; n++) {
    int c = d[n / 2] >> 4 * (n & 1) & 15, q = n >> 6, x = q % 4 * 8 + (n & 7), y = q / 4 * 8 + (n >> 3 & 7);
    if (c) { uint16_t p = v->color[16 * pal + c]; cor(o + 4 * (32 * y + x), p & 31, p >> 5 & 31, p >> 10 & 31, 1); }
  }
  return 0;
}
static int icone_3(const PknView *v, const PknMonInfo *m, uint8_t *o, int *w, int *h) { /* o ovo e as letras do Unown vêm depois das espécies */
  int i = m->egg ? 412 : m->species > 386 ? 0 : m->species == 201 && m->form > 0 && m->form < 28 ? 412 + m->form : v->internal[m->species];
  return i ? desenha(v, v->icons.d + v->icons.at[i][0], v->pal[i], o, w, h) : -1;
}
static int icone_4(const PknView *v, const PknMonInfo *m, uint8_t *o, int *w, int *h) { /* depois das espécies: os dois ovos e as outras formas */
  static const struct { uint16_t sp, em; uint8_t n; } F[] = {{386, 496, 3}, {201, 500, 27}, {412, 527, 2}, {413, 529, 2}, {422, 531, 1}, {423, 532, 1}, {487, 533, 1}, {492, 534, 1}, {479, 535, 5}};
  int i = m->egg ? 494 + (m->species == 490) : m->species;
  if (!m->egg && m->form) for (size_t k = 0; k < sizeof F / sizeof *F; k++) if (F[k].sp == m->species && m->form <= F[k].n) i = F[k].em + m->form - 1;
  if (v->first + i >= v->icons.count) i = m->species; /* o Diamond e o Pearl não têm as formas mais novas */
  int k = v->first + i; size_t n = v->icons.at[k][1];
  const uint8_t *a = v->icons.d + v->icons.at[k][0], *d = pkn_find(a, n, (const uint8_t *)"RAHC", 4, 0x20 + 512);
  return d ? desenha(v, d + 0x20, v->pal[i], o, w, h) : -1;
}
static int icone_ds(const PknView *v, const PknMonInfo *m, uint8_t *o, int *w, int *h) {
  int b2 = v->group == PKN_G_B2W2, ovo = b2 ? 683 : 650, i = m->species, f = m->gender == 1;
  if (m->egg) { i = ovo + (m->species == 490); f = 0; } /* o do Manaphy é outro */
  else if (m->form > 0 && m->form < v->form_count[m->species]) { i = ovo + 2 + v->form_first[m->species] + m->form - 1; f = 0; }
  int k = v->first + 2 * i, pi = i + (b2 && i >= ovo ? 2 : 0); /* na tabela das paletas do Black 2 e do White 2 os ovos e as formas estão duas posições adiante */
  if (f && k + 1 < v->icons.count && v->icons.at[k + 1][1]) k++; else f = 0;
  if (k >= v->icons.count || v->icons.at[k][1] < 0x30 + 512 || pi >= (int)sizeof v->pal) return -1;
  const uint8_t *d = v->icons.d + v->icons.at[k][0] + 0x30;
  return desenha(v, d, f ? v->pal[pi] >> 4 : v->pal[pi] & 15, o, w, h);
}
static int icone_3ds(const PknView *v, const PknMonInfo *m, uint8_t *o, int *w, int *h) {
  int i = m->egg ? v->icons.count - 1 : m->form < v->form_count[m->species] ? v->form[v->form_first[m->species] + m->form] : v->icon[m->species][m->gender == 1];
  PknBuf b = {0}; int ret = -1;
  if (i < 1 || i >= v->icons.count) return -1;
  const uint8_t *d = v->icons.d + v->icons.at[i][0]; size_t n = v->icons.at[i][1];
  if (n && d[0] == 0x11) { if (pkn_lz11(d, n, &b)) return -1; d = b.d; n = b.n; }
  *w = 40; *h = 30;
  int g6 = pkn_group_gen(v->group) == 6, nc = 0; const uint8_t *px = d;
  if (g6) { /* CLIM: as cores, depois os índices, em azulejos de 8 x 8 na ordem de Morton, num quadro de 64 x 32 */
    if (n < 4) goto fim;
    nc = r16(d + 2); px = d + 4 + 2 * nc;
    if (!nc || nc > 256 || 4 + 2 * (size_t)nc + (nc <= 16 ? 1024 : 2048) > n) goto fim;
  } else if (n < 4096) goto fim; /* FLIM: cores diretas, num quadro de 32 x 64 deitado */
  for (int k = 0; k < 2048; k++) {
    int q = k >> 6, x = (k & 1) | (k >> 1 & 2) | (k >> 2 & 4), y = (k >> 1 & 1) | (k >> 2 & 2) | (k >> 3 & 4); uint16_t p;
    if (g6) { int c = nc <= 16 ? px[k / 2] >> 4 * (1 - (k & 1)) & 15 : px[k]; x += q % 8 * 8; y += q / 8 * 8; if (c >= nc) continue; p = r16(d + 4 + 2 * c); }
    else { int a = q / 4 * 8 + y, e = 31 - (q % 4 * 8 + x); x = a - PKN_FLIM_X; y = e - PKN_FLIM_Y; p = r16(d + 2 * k); }
    if (x >= 0 && x < 40 && y >= 0 && y < 30 && (p & 1)) cor(o + 4 * (40 * y + x), p >> 11, p >> 6 & 31, p >> 1 & 31, 1);
  }
  ret = 0;
fim:
  pkn_buf_free(&b);
  return ret;
}
static int item_cru(const PknView *v, int item, uint8_t *o) {
  int g = pkn_group_gen(v->group);
  memset(o, 0, PKN_ITEM_W * PKN_ITEM_W * 4);
  if (item < 1 || item >= v->nitem) return -1;
  if (g < 6) { /* azulejos de 16 cores: 3 x 3 no GBA e 4 x 4 no DS */
    int l = g == 3 ? 3 : 4, m = g == 3 ? 4 : 0, a = v->item[item][0], b = v->item[item][1]; const uint8_t *d, *p;
    if (g == 3) { d = v->items.d + 320 * item; p = d + 288; }
    else {
      if (a >= v->items.count || b >= v->items.count || v->items.at[a][1] < 0x30 + 512 || v->items.at[b][1] < 0x28 + 32) return -1;
      d = v->items.d + v->items.at[a][0] + 0x30; p = v->items.d + v->items.at[b][0] + 0x28;
    }
    for (int k = 0; k < l * l * 64; k++) {
      int c = d[k / 2] >> 4 * (k & 1) & 15, q = k >> 6, x = m + q % l * 8 + (k & 7), y = m + q / l * 8 + (k >> 3 & 7);
      if (c) { uint16_t w = r16(p + 2 * c); cor(o + 4 * (32 * y + x), w & 31, w >> 5 & 31, w >> 10 & 31, 1); }
    }
    return 0;
  }
  int i = v->item[item][0], ret = -1, nc = 0; PknBuf b = {0};
  if (i >= v->items.count) return -1;
  const uint8_t *d = v->items.d + v->items.at[i][0], *px; size_t n = v->items.at[i][1];
  if (n && d[0] == 0x11) { if (pkn_lz11(d, n, &b)) return -1; d = b.d; n = b.n; }
  px = d;
  if (g == 6) {
    if (n < 4) goto fim;
    nc = r16(d + 2); px = d + 4 + 2 * nc;
    if (!nc || nc > 256 || 4 + 2 * (size_t)nc + (nc <= 16 ? 512 : 1024) > n) goto fim;
  } else if (n < 2048) goto fim;
  for (int k = 0; k < 1024; k++) { /* o mesmo formato dos ícones dos Pokémon, num quadro de 32 x 32 */
    int q = k >> 6, x = q % 4 * 8 + ((k & 1) | (k >> 1 & 2) | (k >> 2 & 4)), y = q / 4 * 8 + ((k >> 1 & 1) | (k >> 2 & 2) | (k >> 3 & 4)); uint16_t p;
    if (g == 6) { int c = nc <= 16 ? px[k / 2] >> 4 * (1 - (k & 1)) & 15 : px[k]; if (c >= nc) continue; p = r16(d + 4 + 2 * c); }
    else { int a = y; y = 31 - x; x = a; p = r16(d + 2 * k); }
    if (p & 1) cor(o + 4 * (32 * y + x), p >> 11, p >> 6 & 31, p >> 1 & 31, 1);
  }
  ret = 0;
fim:
  pkn_buf_free(&b);
  return ret;
}
int pkn_view_item(const PknView *v, int item, uint8_t o[PKN_ITEM_W * PKN_ITEM_W * 4]) {
  enum { W = PKN_ITEM_W }; int x0 = W, y0 = W, x1 = -1, y1 = -1; uint8_t t[W * W * 4];
  if (item_cru(v, item, t)) return -1;
  for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) if (t[4 * (y * W + x) + 3]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  memset(o, 0, W * W * 4);
  if (x1 < 0) return -1;
  int dx = (W - (x1 - x0 + 1)) / 2, dy = (W - (y1 - y0 + 1)) / 2; /* cada jogo encosta o desenho num canto diferente do quadro */
  for (int y = y0; y <= y1; y++) memcpy(o + 4 * ((y - y0 + dy) * W + dx), t + 4 * (y * W + x0), 4 * (size_t)(x1 - x0 + 1));
  return 0;
}
int pkn_view_icon(const PknView *v, const PknMonInfo *m, uint8_t rgba[PKN_ICON_W * PKN_ICON_H * 4], int *w, int *h) {
  if (m->species < 1 || m->species > v->nspecies || m->form < 0) return -1;
  memset(rgba, 0, PKN_ICON_W * PKN_ICON_H * 4);
  int g = pkn_group_gen(v->group);
  return (g < 3 ? pkn_gb_view_icon : g == 3 ? icone_3 : g == 4 ? icone_4 : g == 5 ? icone_ds : icone_3ds)(v, m, rgba, w, h);
}
