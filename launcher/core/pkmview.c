#include "pkmview.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lang.h"

#define PKN_FLIM_X 12 /* na geração 7 o quadro é maior que o ícone: medido em todos os ícones dos quatro jogos, ele ocupa 40 x 30 a partir daqui */
#define PKN_FLIM_Y 1
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* onde estão os ícones e os textos: o pacote dos ícones, o dos textos e o arquivo de cada lista */
static const struct { const char *icons, *text; int idx[PKN_TXTS]; } CFG[] = {
  [PKN_G_BW] = {"a/0/0/7", "a/0/0/2", {70, 54, 182, 24}},   [PKN_G_B2W2] = {"a/0/0/7", "a/0/0/2", {90, 64, 374, 27}},
  [PKN_G_XY] = {"a/0/9/3", "a/0/7/4", {80, 98, 34, 47}},    [PKN_G_ORAS] = {"a/0/9/1", "a/0/7/3", {98, 116, 37, 51}},
  [PKN_G_SM] = {"a/0/6/2", "a/0/3/2", {55, 36, 96, 87}},    [PKN_G_USUM] = {"a/0/6/2", "a/0/3/2", {60, 40, 101, 92}}};

static int texto(PknView *v, const PknPack *p, int kind, int idx) { /* um arquivo de texto: cada linha tem a sua chave */
  PknBuf b = {0}; int ret = -1;
  if (idx >= p->count) return -1;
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

int pkn_view_load(PknRom *r, const PknTables *t, PknView *v, char *err, size_t errn) {
  PknPack p = {0}; PknBuf code = {0};
  memset(v, 0, sizeof *v);
  v->group = pkn_rom_group(r); v->nspecies = t->max_species;
  if (t->max_species > 1022 || pkn_rom_pack(r, CFG[v->group].text, &p)) goto ruim;
  for (int k = 0; k < PKN_TXTS; k++) if (texto(v, &p, k, CFG[v->group].idx[k])) goto ruim;
  pkn_pack_free(&p);
  if (pkn_rom_pack(r, CFG[v->group].icons, &v->icons) || v->icons.count < 2 || pkn_rom_code(r, &code)) goto ruim;
  if (pkn_group_gen(v->group) == 5 ? icones_ds(v, t, &code) : icones_3ds(v, t, &code)) goto ruim;
  pkn_buf_free(&code);
  return 0;
ruim:
  pkn_pack_free(&p); pkn_buf_free(&code); pkn_view_free(v);
  snprintf(err, errn, "%s", PKN_T("Não consegui ler os ícones e os nomes na ROM. Ela pode ser de outra região ou estar danificada.", "Could not read the icons and names in the ROM. It may be from another region or damaged."));
  return -1;
}
void pkn_view_free(PknView *v) {
  pkn_pack_free(&v->icons);
  free(v->icon); free(v->form);
  for (int k = 0; k < PKN_TXTS; k++) free(v->txt[k]);
  memset(v, 0, sizeof *v);
}
const char *pkn_view_text(const PknView *v, int kind, int i) { return kind >= 0 && kind < PKN_TXTS && i >= 0 && i < v->ntxt[kind] ? v->txt[kind][i] : ""; }

static void cor(uint8_t *o, unsigned r, unsigned g, unsigned b, unsigned a) { o[0] = (uint8_t)(r * 255 / 31); o[1] = (uint8_t)(g * 255 / 31); o[2] = (uint8_t)(b * 255 / 31); o[3] = a ? 255 : 0; }

static int icone_ds(const PknView *v, const PknMonInfo *m, uint8_t *o, int *w, int *h) { /* 32 x 32 em 16 azulejos de 16 cores; o arquivo tem dois quadros, um embaixo do outro */
  int b2 = v->group == PKN_G_B2W2, ovo = b2 ? 683 : 650, i = m->species, f = m->gender == 1;
  if (m->egg) { i = ovo + (m->species == 490); f = 0; } /* o do Manaphy é outro */
  else if (m->form > 0 && m->form < v->form_count[m->species]) { i = ovo + 2 + v->form_first[m->species] + m->form - 1; f = 0; }
  int k = v->first + 2 * i, pi = i + (b2 && i >= ovo ? 2 : 0); /* na tabela das paletas do Black 2 e do White 2 os ovos e as formas estão duas posições adiante */
  if (f && k + 1 < v->icons.count && v->icons.at[k + 1][1]) k++; else f = 0;
  if (k >= v->icons.count || v->icons.at[k][1] < 0x30 + 512 || pi >= (int)sizeof v->pal) return -1;
  const uint8_t *d = v->icons.d + v->icons.at[k][0] + 0x30;
  int pal = f ? v->pal[pi] >> 4 : v->pal[pi] & 15;
  if (pal > 2) return -1;
  *w = *h = 32;
  for (int n = 0; n < 1024; n++) {
    int c = d[n / 2] >> 4 * (n & 1) & 15, q = n >> 6, x = q % 4 * 8 + (n & 7), y = q / 4 * 8 + (n >> 3 & 7);
    if (c) { uint16_t p = v->color[16 * pal + c]; cor(o + 4 * (32 * y + x), p & 31, p >> 5 & 31, p >> 10 & 31, 1); }
  }
  return 0;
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
int pkn_view_icon(const PknView *v, const PknMonInfo *m, uint8_t rgba[PKN_ICON_W * PKN_ICON_H * 4], int *w, int *h) {
  if (m->species < 1 || m->species > v->nspecies || m->form < 0) return -1;
  memset(rgba, 0, PKN_ICON_W * PKN_ICON_H * 4);
  return pkn_group_gen(v->group) == 5 ? icone_ds(v, m, rgba, w, h) : icone_3ds(v, m, rgba, w, h);
}
