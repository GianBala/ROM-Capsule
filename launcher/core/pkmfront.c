#include "pkmfront.h"

#include <stdlib.h>
#include <string.h>

#include "pkmold.h"

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static const struct { const char *img, *other, *model; } CFG[] = {
  [PKN_G_DP] = {"poketool/pokegra/pokegra.narc", "poketool/pokegra/otherpoke.narc", NULL}, [PKN_G_PT] = {"poketool/pokegra/pl_pokegra.narc", "poketool/pokegra/pl_otherpoke.narc", NULL},
  [PKN_G_HGSS] = {"a/0/0/4", "a/1/1/4", NULL}, [PKN_G_BW] = {"a/0/0/4", NULL, NULL}, [PKN_G_B2W2] = {"a/0/0/4", NULL, NULL},
  [PKN_G_XY] = {NULL, NULL, "a/0/0/7"}, [PKN_G_ORAS] = {"a/2/6/3", NULL, "a/0/0/8"}, [PKN_G_SM] = {"a/2/4/0", NULL, "a/0/9/4"}, [PKN_G_USUM] = {"a/2/4/4", NULL, "a/0/9/4"}};

/* 3DS: os desenhos seguem a lista dos modelos, menos nestas espécies, que têm desenhos a mais ou a menos. Vistas uma a uma; e a soma tem de dar o número de desenhos da ROM (pkn_front_load). */
static const struct { uint16_t sp; int8_t oras, sm, usum; } EXTRA[] = {{716, 1, 1, 1}, {744, 0, 0, 1}, {752, 0, 0, -1}, {754, 0, -1, -1}, {758, 0, -1, -1}, {775, 0, 1, 1}, {777, 0, 0, -1}};
static int extra(PknGroup g, int below, int *own) { /* quantos desenhos a mais há antes da espécie `below`, e nela */
  int n = 0; *own = 0;
  if (g == PKN_G_XY) return 0;
  for (size_t i = 0; i < sizeof EXTRA / sizeof *EXTRA; i++) {
    int d = g == PKN_G_ORAS ? EXTRA[i].oras : g == PKN_G_SM ? EXTRA[i].sm : EXTRA[i].usum;
    if (EXTRA[i].sp < below) n += d; else if (EXTRA[i].sp == below) *own = d;
  }
  return n;
}

/* ---- GBA: a tabela dos desenhos traz endereço, tamanho e o número interno; a das paletas, endereço e etiqueta (0 a 439; as brilhantes, 500 a 939) */
#define N3 440
static int load3(PknRom *r, PknFront *f) {
  PknBuf c = {0}; uint32_t (*at)[2] = calloc(3 * N3, sizeof *at), pos[3] = {0}; int ret = -1;
  if (!at || pkn_rom_code(r, &c)) goto fim;
  for (size_t o = 0; o + 8 * N3 <= c.n; o += 4) {
    const uint8_t *t = c.d + o; uint32_t tag = r32(t + 4); int k = tag == 0x800 ? 0 : tag == 0 ? 1 : tag == 500 ? 2 : -1, i = 0;
    if (k < 0 || t[3] != 8) continue;
    for (; i < N3; i++) {
      uint32_t a = r32(t + 8 * i) - 0x08000000u;
      if (a > c.n - 4 || c.d[a] != 0x10 || r32(t + 8 * i + 4) != (k ? tag + (uint32_t)i : (uint32_t)i << 16 | 0x800)) break;
      if (k ? (r32(c.d + a) >> 8) < 32 : (r32(c.d + a) >> 8) < 0x800) break;
    }
    if (i < N3 || (pos[k] && !(k == 0 && f->group == PKN_G_E))) continue; /* a primeira tabela é a de frente; no Emerald é a última, com os dois quadros da animação */
    pos[k] = (uint32_t)o;
  }
  if (!pos[0] || !pos[1] || !pos[2]) goto fim;
  for (int k = 0; k < 3; k++) for (int i = 0; i < N3; i++) {
    uint32_t a = r32(c.d + pos[k] + 8 * i) - 0x08000000u, z = k ? 160 : 0x2800;
    at[k * N3 + i][0] = a; at[k * N3 + i][1] = z < c.n - a ? z : (uint32_t)(c.n - a);
  }
  ret = pkn_rom_index_at(r, (const uint32_t (*)[2])at, 3 * N3, &f->img);
fim:
  free(at); pkn_buf_free(&c);
  return ret;
}

enum { RB = 1, YE = 2, GO = 4, SI = 8, CR = 16 }; /* PknFront.gb e HOLES */
int pkn_front_load(PknRom *r, PknFront *f) {
  memset(f, 0, sizeof *f);
  f->group = pkn_rom_group(r);
  int g = pkn_group_gen(f->group); PknBuf b = {0};
  if (g && g < 3) { /* o desenho é o mesmo do ícone; só a lista de acertos muda de um jogo para o outro, e o Gold e o Silver têm desenhos diferentes */
    f->gb = f->group == PKN_G_RB ? RB : f->group == PKN_G_Y ? YE : f->group == PKN_G_C ? CR : GO;
    if (f->gb == GO && !pkn_rom_code(r, &b)) { if (b.n > 0x144 && !memcmp(b.d + 0x134, "POKEMON_SLV", 11)) f->gb = SI; pkn_buf_free(&b); }
    return 0;
  }
  if (g == 3) { if (load3(r, f)) goto ruim; return 0; }
  if (CFG[f->group].img && pkn_rom_index(r, CFG[f->group].img, &f->img)) goto ruim;
  if (CFG[f->group].other && pkn_rom_index(r, CFG[f->group].other, &f->other)) goto ruim;
  if (g == 4 && (f->img.count < 6 * 494 || f->other.count < 211)) goto ruim;
  if (g == 5 && f->img.count < 20 * 712) goto ruim;
  if (g < 6) return 0;
  if (pkn_rom_index(r, CFG[f->group].model, &f->model) || pkn_index_read(&f->model, 0, &b)) goto ruim;
  int n = 0, m = 0; /* a lista acaba onde o primeiro modelo não é mais o seguinte ao da espécie anterior */
  while (4 * (size_t)n + 4 <= b.n && r16(b.d + 4 * n) == m && b.d[4 * n + 2]) m += b.d[4 * n++ + 2];
  int own, eggs = n ? b.d[4 * n - 2] : 0; /* a última linha é a do ovo */
  if (n < 722 || (f->img.count && f->img.count != 1 + 2 * (m - eggs + extra(f->group, n, &own)))) { pkn_buf_free(&b); goto ruim; }
  f->forms = b.d; f->nforms = n - 1;
  return 0;
ruim:
  pkn_front_free(f);
  return -1;
}
void pkn_front_free(PknFront *f) {
  pkn_index_free(&f->img); pkn_index_free(&f->other); pkn_index_free(&f->model);
  free(f->forms);
  memset(f, 0, sizeof *f);
}
int pkn_front_slow(const PknFront *f) { return pkn_group_gen(f->group) > 5; }

/* ---- as imagens */
static int img_new(PknImg *g, int w, int h) { g->w = w; g->h = h; return (g->px = calloc((size_t)w * (size_t)h, 4)) ? 0 : -1; }
static int trim(PknImg *g) { /* tira a margem transparente */
  int x0 = g->w, x1 = -1, y0 = g->h, y1 = -1;
  for (int y = 0; y < g->h; y++) for (int x = 0; x < g->w; x++) if (g->px[4 * (y * g->w + x) + 3]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  if (x1 < 0) { pkn_img_free(g); return -1; }
  int w = x1 - x0 + 1, h = y1 - y0 + 1;
  for (int y = 0; y < h; y++) memmove(g->px + 4 * (size_t)y * (size_t)w, g->px + 4 * ((size_t)(y0 + y) * (size_t)g->w + (size_t)x0), 4 * (size_t)w);
  g->w = w; g->h = h;
  return 0;
}
static void put(PknImg *g, int x, int y, const uint8_t *pal, int c) { /* a cor 0 é a transparente */
  if (!c) return;
  uint16_t p = r16(pal + 2 * c); uint8_t *o = g->px + 4 * (y * g->w + x);
  o[0] = (uint8_t)((p & 31) * 255 / 31); o[1] = (uint8_t)((p >> 5 & 31) * 255 / 31); o[2] = (uint8_t)((p >> 10 & 31) * 255 / 31); o[3] = 255;
}
static void tiles(PknImg *g, const uint8_t *d, int x0, int y0, int w, int h, const uint8_t *pal) { /* w x h azulejos de 8 x 8, dois pontos por byte */
  for (int i = 0; i < w * h * 64; i++) { int t = i >> 6; put(g, x0 + t % w * 8 + (i & 7), y0 + t / w * 8 + (i >> 3 & 7), pal, d[i / 2] >> 4 * (i & 1) & 15); }
}
static const uint8_t *chunk(const PknBuf *b, const char *tag, size_t head, size_t need) { const uint8_t *p = b->n ? pkn_find(b->d, b->n, (const uint8_t *)tag, 4, head + need) : NULL; return p ? p + head : NULL; }
static int unpack(PknBuf *b) { /* os arquivos do DS e do 3DS podem ou não estar comprimidos */
  PknBuf o;
  if (!b->n || b->d[0] != 0x11) return b->n ? 0 : -1;
  if (pkn_lz11(b->d, b->n, &o)) return -1;
  pkn_buf_free(b); *b = o;
  return 0;
}
static int load(const PknIndex *x, int i, PknBuf *b) { if (pkn_index_read(x, i, b)) return -1; if (unpack(b)) { pkn_buf_free(b); return -1; } return 0; }

static int lz10(const PknBuf *b, uint8_t *out, size_t need) { /* enche `out` até `need`; -1 se os dados acabam antes */
  size_t p = 4, o = 0;
  if (b->n < 5 || b->d[0] != 0x10 || r32(b->d) >> 8 < need) return -1;
  while (o < need) {
    if (p >= b->n) return -1;
    for (int f = b->d[p++], k = 7; k >= 0 && o < need; k--) {
      if (f >> k & 1) {
        if (p + 2 > b->n) return -1;
        size_t len = (b->d[p] >> 4) + 3u, back = ((b->d[p] & 15u) << 8 | b->d[p + 1]) + 1u;
        if (back > o) return -1;
        for (p += 2; len && o < need; len--, o++) out[o] = out[o - back];
      } else { if (p >= b->n) return -1; out[o++] = b->d[p++]; }
    }
  }
  return 0;
}
static int draw3(const PknFront *f, const PknView *v, const PknMonInfo *m, PknImg *out) {
  int i = m->egg ? 412 : m->species > 386 ? 0 : m->species == 201 && m->form > 0 && m->form < 28 ? 412 + m->form : v->internal[m->species], ret = -1; uint8_t px[0x1000], pal[32]; PknBuf a, b;
  if (i < 1 || i >= N3 || pkn_index_read(&f->img, i, &a)) return -1;
  if (!pkn_index_read(&f->img, N3 * (m->shiny && !m->egg ? 2 : 1) + i, &b)) {
    /* o Deoxys do Emerald, do FireRed e do LeafGreen: o segundo quadro é a forma do cartucho */
    int second = !m->egg && m->species == 386 && m->form && a.n > 4 && r32(a.d) >> 8 >= 0x1000;
    if (!lz10(&b, pal, 32) && !lz10(&a, px, second ? 0x1000 : 0x800) && !img_new(out, 64, 64)) { tiles(out, px + (second ? 0x800 : 0), 0, 0, 8, 8, pal); ret = trim(out); }
    pkn_buf_free(&b);
  }
  pkn_buf_free(&a);
  return ret;
}

static int cell4(const PknFront *f, const PknIndex *x, int i, int ip, PknImg *out) { /* 160 x 80 pontos em linha, dois quadros lado a lado, embaralhados com o gerador de números do jogo */
  PknBuf a, b; int ret = -1;
  if (pkn_index_read(x, i, &a)) return -1;
  if (!pkn_index_read(x, ip, &b)) {
    const uint8_t *d = chunk(&a, "RAHC", 0x20, 6400), *pal = chunk(&b, "TTLP", 0x18, 32);
    if (d && pal && !img_new(out, 80, 80)) {
      int dp = f->group == PKN_G_DP; uint32_t k = r16(d + (dp ? 6398 : 0)); /* o Diamond e o Pearl vão do fim para o começo */
      for (int j = 0; j < 3200; j++, k = k * 0x41C64E6Du + 0x6073) {
        int w = dp ? 3199 - j : j, c = r16(d + 2 * w) ^ (int)(k & 0xFFFF), px = w % 40 * 4, y = w / 40;
        if (px < 80) for (int q = 0; q < 4; q++) put(out, px + q, y, pal, c >> 4 * q & 15);
      }
      ret = trim(out);
    }
    pkn_buf_free(&b);
  }
  pkn_buf_free(&a);
  return ret;
}
static int draw4(const PknFront *f, const PknMonInfo *m, PknImg *out) {
  /* as outras formas e os ovos: o desenho da forma 0, o passo entre as formas, a paleta da forma 0 e os passos da forma e do brilhante; os números das paletas contam do fim dos desenhos */
  static const struct { uint16_t sp; uint8_t n, im, step, pal, pf, ps; } F[] = {
    {386, 4, 1, 2, 0, 0, 1}, {201, 28, 9, 2, 2, 0, 1}, {351, 4, 68, 1, 4, 1, 4}, {412, 3, 73, 2, 12, 2, 1}, {413, 3, 79, 2, 18, 2, 1}, {422, 2, 86, 1, 24, 2, 1}, {423, 2, 90, 1, 28, 2, 1},
    {421, 2, 94, 1, 32, 1, 2}, {493, 18, 97, 2, 36, 2, 1}, {492, 2, 135, 2, 74, 2, 1}, {479, 6, 139, 2, 78, 2, 1}, {487, 2, 151, 2, 90, 2, 1}, {172, 2, 155, 2, 94, 2, 1}};
  int s = m->species, sh = m->shiny ? 1 : 0, first = f->group == PKN_G_DP ? 134 : f->group == PKN_G_PT ? 154 : 158;
  if (s > 493) return -1;
  if (m->egg) return cell4(f, &f->other, 132 + (s == 490), first + 72 + (s == 490), out);
  for (size_t i = 0; i < sizeof F / sizeof *F; i++) if (F[i].sp == s) {
    int k = m->form > 0 && m->form < F[i].n ? m->form : 0, im = F[i].im + F[i].step * k;
    if (im >= first) { if (F[i].im >= first) break; im = F[i].im; k = 0; } /* este jogo ainda não tem essa forma */
    return cell4(f, &f->other, im, first + F[i].pal + F[i].pf * k + F[i].ps * sh, out);
  }
  int fem = m->gender == 1, i = 6 * s + (fem ? 2 : 3); /* há espécies com um desenho só, num lugar ou no outro */
  if (!f->img.at[i][1]) i = 6 * s + (fem ? 3 : 2);
  return cell4(f, &f->img, i, 6 * s + 4 + sh, out);
}

static int draw5(const PknFront *f, const PknView *v, const PknMonInfo *m, PknImg *out) { /* 20 arquivos por espécie; os ovos e as formas vêm depois, na mesma ordem dos ícones */
  int eggs = f->group == PKN_G_B2W2 ? 683 : 650, i = m->species, fem = m->gender == 1, sh = m->shiny ? 1 : 0, ret = -1; PknBuf a, b;
  if (i > 649) return -1;
  if (m->egg) { i = eggs + (m->species == 490); fem = sh = 0; }
  else if (m->form > 0 && m->form < v->form_count[m->species]) i = eggs + 2 + v->form_first[m->species] + m->form - 1;
  int pal = 20 * i + 18 + sh;
  if (m->species == 493 && !m->egg && m->form > 0 && m->form < 17) pal = f->img.count - 32 + 2 * (m->form - 1) + sh; /* do Arceus só muda a cor */
  if (pal >= f->img.count || load(&f->img, 20 * i + (fem && f->img.at[20 * i + 1][1] ? 1 : 0), &a)) return -1;
  if (!load(&f->img, pal, &b)) {
    const uint8_t *d = chunk(&a, "RAHC", 0x20, 4608), *p = chunk(&b, "TTLP", 0x18, 32);
    if (d && p && !img_new(out, 96, 96)) { /* 96 x 96 em quatro partes */
      tiles(out, d, 0, 0, 8, 8, p); tiles(out, d + 2048, 64, 0, 4, 8, p); tiles(out, d + 3072, 0, 64, 8, 4, p); tiles(out, d + 4096, 64, 64, 4, 4, p);
      ret = trim(out);
    }
    pkn_buf_free(&b);
  }
  pkn_buf_free(&a);
  return ret;
}

static void etc_block(const uint8_t *b, uint8_t *o, int stride) { /* 4 x 4 pontos: 8 bytes de alfa e 8 de cor (ETC1, com os bytes ao contrário) */
  static const uint8_t T[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
  uint32_t lo = r32(b + 8), hi = r32(b + 12); int c[2][3];
  for (int k = 0; k < 3; k++) {
    int v = hi >> (24 - 8 * k) & 255;
    if (hi & 2) { int p = v >> 3, q = (p + ((v & 7) ^ 4) - 4) & 31; c[0][k] = p << 3 | p >> 2; c[1][k] = q << 3 | q >> 2; }
    else { c[0][k] = (v >> 4) * 17; c[1][k] = (v & 15) * 17; }
  }
  for (int x = 0; x < 4; x++) for (int y = 0; y < 4; y++) {
    int k = 4 * x + y, s = (hi & 1 ? y : x) > 1, d = T[hi >> (s ? 2 : 5) & 7][lo >> k & 1]; uint8_t *p = o + y * stride + 4 * x;
    if (lo >> (16 + k) & 1) d = -d;
    for (int j = 0; j < 3; j++) { int v = c[s][j] + d; p[j] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
    p[3] = (uint8_t)((b[k / 2] >> 4 * (k & 1) & 15) * 17);
  }
}
static int tidy(PknImg *g) { /* apaga o ruído quase invisível que alguns desenhos trazem longe do Pokémon (a faixa embaixo do Flygon) e diz se o desenho é cortado pela borda do quadro */
  int cut = 0;
  for (int y = 0; y < g->h; y++) for (int x = 0; x < g->w; x++) {
    uint8_t *a = &g->px[4 * (y * g->w + x) + 3]; int near = 0;
    if (!*a) continue;
    if (!x || !y || x == g->w - 1 || y == g->h - 1) cut = 1;
    if (*a <= 17) for (int j = y - 2; j <= y + 2; j++) for (int i = x - 2; i <= x + 2; i++) if (i >= 0 && j >= 0 && i < g->w && j < g->h && g->px[4 * (j * g->w + i) + 3] > 17) near = 1;
    if (*a <= 17 && !near) *a = 0;
  }
  return cut;
}
static int flat(const PknFront *f, int i, int *cut, PknImg *out) { /* o desenho da ficha: 128 x 128, em RGBA de 4 bits na geração 6 e em ETC1 com alfa na 7 */
  PknBuf b; int g6 = f->group == PKN_G_ORAS, ret = -1;
  if (i >= f->img.count || f->img.at[i][1] < 512 || load(&f->img, i, &b)) return -1; /* os que faltam são quadros vazios de 50 bytes */
  if (b.n >= (g6 ? 32768u : 128u + 16384) && !img_new(out, 128, 128)) {
    for (int k = 0; g6 && k < 16384; k++) {
      int t = k >> 6, x = t % 16 * 8 + ((k & 1) | (k >> 1 & 2) | (k >> 2 & 4)), y = t / 16 * 8 + ((k >> 1 & 1) | (k >> 2 & 2) | (k >> 3 & 4)); uint16_t c = r16(b.d + 2 * k);
      if (c & 15) for (int j = 0; j < 4; j++) out->px[4 * (128 * y + x) + j] = (uint8_t)((c >> (12 - 4 * j) & 15) * 17);
    }
    for (int k = 0; !g6 && k < 1024; k++) { int t = k >> 2; etc_block(b.d + 128 + 16 * k, out->px + 4 * (128 * (t / 16 * 8 + (k >> 1 & 1) * 4) + t % 16 * 8 + (k & 1) * 4), 512); }
    *cut = tidy(out); ret = trim(out);
  }
  pkn_buf_free(&b);
  return ret;
}
static int solid(const PknFront *f, int k, int base, int shiny, int size, PknImg *out) { /* o modelo k: oito arquivos na geração 6 e nove na 7 (o modelo, as texturas, as do brilhante, ..., as animações da ficha) */
  int g7 = pkn_group_gen(f->group) == 7, each = g7 ? 9 : 8, tex = g7 ? 1 : 2, mov = g7 ? 4 : 5, i = (g7 ? 1 : f->model.count % 8) + each * k, ret = -1; PknBuf m, t, a = {0};
  if (i + each > f->model.count || f->model.at[i][1] < 512 || load(&f->model, i, &m)) return -1;
  if (!load(&f->model, i + tex + shiny, &t)) {
    if (load(&f->model, i + mov, &a)) memset(&a, 0, sizeof a);
    if (k != base && !pkn_model_moves(&a)) { pkn_buf_free(&a); if (load(&f->model, i + mov - each * (k - base), &a)) memset(&a, 0, sizeof a); }
    ret = pkn_model_draw(&m, &t, &a, size, out);
    pkn_buf_free(&t); pkn_buf_free(&a);
  }
  pkn_buf_free(&m);
  return ret;
}
static int draw67(const PknFront *f, const PknMonInfo *m, int size, PknImg *out) {
  int s = m->species, g6 = pkn_group_gen(f->group) == 6, own;
  if (m->egg) { int e = r16(f->forms + 4 * f->nforms); return solid(f, e, e, 0, size, out); } /* o ovo só existe como modelo */
  if (s > f->nforms) return -1;
  const uint8_t *t = f->forms + 4 * (s - 1); int base = r16(t), n = t[2], fem = t[3] >> 1 & 1, sh = m->shiny ? 1 : 0, k = m->gender == 1 ? fem : 0;
  int at = base + extra(f->group, s, &own);
  if (m->form > 0 && m->form + fem < n + own && (t[3] & 4 || own > 0)) k = m->form + fem;
  for (;; k = 0) { /* a forma sem desenho nem modelo próprio fica com os da espécie */
    PknImg g = {0}; int cut = 0, ok = k < n + own && f->group != PKN_G_XY && !flat(f, g6 ? 1 + at + k + sh * (f->img.count / 2) : 1 + 2 * (at + k) + sh, &cut, &g);
    if (ok && !cut) { *out = g; return 0; }
    /* em cada jogo uns 90 desenhos já vêm cortados pela borda do quadro (as asas do Moltres): esses saem do modelo, que o jogo também tem */
    if (k < n && !solid(f, base + k, base, sh, size, out)) { pkn_img_free(&g); return 0; }
    if (ok) { *out = g; return 0; }
    if (!k) return -1;
  }
}
/* Game Boy: o branco do Pokémon e o do fundo são a mesma cor, e pkn_view_icon tira só o que está ligado à borda. Aqui vão os casos vistos um a um em que isso erra: um ponto do fundo preso
 * dentro do desenho (a volta da cauda do Raichu), que fica transparente, e um ponto do corpo por onde o fundo vazou (fill: a saia da Blissey), que volta a ser branco. x e y contam do desenho justo. */
static const struct { uint8_t games, sp, x, y, fill; } HOLES[] = {
  {4, 5, 34, 24, 0}, {16, 5, 35, 22, 0}, {8, 6, 7, 22, 0}, {2, 17, 15, 34, 0}, {8, 19, 25, 16, 0}, {2, 19, 29, 12, 0}, {20, 26, 32, 18, 0}, {20, 26, 42, 40, 0}, {20, 34, 14, 15, 0}, {20, 52, 29, 25,
  0}, {8, 52, 30, 18, 0}, {1, 52, 30, 21, 0}, {1, 55, 31, 13, 0}, {16, 56, 9, 8, 0}, {8, 56, 10, 8, 0}, {16, 56, 28, 8, 0}, {8, 56, 29, 8, 0}, {4, 56, 32, 13, 0}, {24, 57, 10, 11, 0}, {4, 57, 12, 10,
  0}, {20, 58, 13, 2, 1}, {1, 64, 34, 25, 0}, {8, 65, 13, 30, 0}, {8, 65, 15, 12, 0}, {8, 65, 44, 30, 0}, {8, 67, 40, 25, 0}, {8, 68, 39, 34, 0}, {8, 68, 48, 17, 0}, {8, 69, 27, 13, 0}, {8, 71, 34,
  23, 0}, {4, 71, 38, 41, 0}, {4, 71, 42, 20, 0}, {1, 73, 37, 34, 0}, {1, 78, 21, 18, 0}, {1, 82, 13, 19, 0}, {20, 82, 25, 18, 0}, {8, 85, 17, 28, 0}, {20, 85, 25, 19, 0}, {8, 85, 25, 23, 0}, {1, 87,
  32, 20, 0}, {8, 87, 32, 36, 0}, {1, 89, 33, 18, 0}, {2, 99, 43, 20, 0}, {24, 118, 15, 36, 1}, {24, 118, 16, 28, 1}, {2, 123, 36, 40, 0}, {20, 125, 37, 28, 0}, {8, 125, 39, 31, 0}, {1, 125, 40, 27,
  0}, {1, 126, 36, 19, 0}, {1, 127, 10, 23, 0}, {2, 127, 10, 28, 0}, {4, 127, 12, 30, 0}, {2, 127, 45, 23, 0}, {1, 128, 6, 11, 0}, {4, 128, 7, 25, 0}, {1, 128, 10, 11, 0}, {4, 130, 35, 32, 0}, {4,
  134, 33, 28, 0}, {24, 141, 17, 26, 0}, {24, 141, 41, 24, 0}, {8, 142, 27, 23, 0}, {1, 144, 40, 38, 0}, {4, 144, 42, 42, 0}, {2, 147, 16, 14, 0}, {4, 148, 30, 17, 0}, {24, 148, 34, 30, 0}, {16, 149,
  16, 25, 0}, {1, 149, 39, 17, 0}, {8, 150, 39, 25, 0}, {8, 171, 9, 6, 0}, {20, 185, 15, 17, 0}, {20, 185, 32, 23, 0}, {24, 190, 23, 23, 0}, {4, 190, 31, 20, 0}, {4, 198, 23, 39, 0}, {8, 208, 23, 36,
  0}, {8, 208, 26, 32, 0}, {8, 208, 35, 30, 0}, {4, 217, 17, 4, 0}, {4, 234, 7, 8, 0}, {24, 234, 9, 9, 0}, {20, 235, 18, 34, 0}, {8, 235, 21, 36, 0}, {20, 235, 22, 21, 0}, {20, 236, 29, 18, 0}, {8,
  241, 41, 22, 0}, {20, 242, 9, 37, 1}, {16, 243, 43, 21, 0}, {12, 243, 44, 20, 0}
};
static void holes(PknImg *g, int bit, int sp) {
  int w = g->w, h = g->h;
  uint8_t seen[64 * 64], out[64 * 64]; uint16_t st[64 * 64];
  if (w > 64 || h > 64) return;
  const uint8_t *hi = NULL;
  for (int i = 0; i < w * h; i++) { const uint8_t *p = g->px + 4 * i; if (p[3] && (!hi || p[0] + p[1] + p[2] > hi[0] + hi[1] + hi[2])) hi = p; }
  if (!hi) return;
  uint8_t white[4] = {hi[0], hi[1], hi[2], 255};
  for (size_t k = 0; k < sizeof HOLES / sizeof *HOLES; k++) {
    if (HOLES[k].sp != sp || !(HOLES[k].games & bit) || HOLES[k].x >= w || HOLES[k].y >= h) continue;
    int fill = HOLES[k].fill, n = 0, at = HOLES[k].y * w + HOLES[k].x;
    memset(out, 0, sizeof out);
    if (fill) { /* o fundo de verdade é aonde chega, vindo de fora, um pincel de 2 x 2: ele não passa pelas falhas de um ponto do contorno */
      uint8_t b[66 * 66] = {0}; uint16_t q[66 * 66]; int m = 0, bw = w + 1, bh = h + 1; /* b[y][x]: o pincel com o canto de baixo à direita em x, y */
#define FREE(x, y) ((x) < 0 || (y) < 0 || (x) >= w || (y) >= h || !g->px[4 * ((y) * w + (x)) + 3])
#define ROOM(x, y) (FREE((x) - 1, (y) - 1) && FREE(x, (y) - 1) && FREE((x) - 1, y) && FREE(x, y))
      for (int y = 0; y < bh; y++) for (int x = 0; x < bw; x++) if ((!x || !y || x == w || y == h) && ROOM(x, y)) { b[y * bw + x] = 1; q[m++] = (uint16_t)(y * bw + x); }
      while (m) {
        int i = q[--m], x = i % bw, y = i / bw;
        for (int e = 0; e < 4; e++) { int a = x + (e == 0) - (e == 1), c = y + (e == 2) - (e == 3); if (a >= 0 && c >= 0 && a < bw && c < bh && !b[c * bw + a] && ROOM(a, c)) { b[c * bw + a] = 1; q[m++] = (uint16_t)(c * bw + a); } }
        for (int e = 0; e < 4; e++) { int a = x - (e & 1), c = y - (e >> 1); if (a >= 0 && c >= 0 && a < w && c < h) out[c * w + a] = 1; }
      }
#undef ROOM
#undef FREE
    }
    memset(seen, 0, sizeof seen);
#define INSIDE(i) (fill ? !g->px[4 * (i) + 3] && !out[i] : g->px[4 * (i) + 3] && !memcmp(g->px + 4 * (i), white, 3))
    if (!INSIDE(at)) continue;
    int edge = 0; /* um buraco nunca chega à borda do desenho: se chega, este não é o desenho que se esperava, e nada muda */
    seen[at] = 1; st[n++] = (uint16_t)at;
    while (n) {
      int i = st[--n], x = i % w, y = i / w;
      edge |= !fill && (!x || !y || x == w - 1 || y == h - 1);
      for (int e = 0; e < 4; e++) { int a = x + (e == 0) - (e == 1), c = y + (e == 2) - (e == 3), j = c * w + a; if (a >= 0 && c >= 0 && a < w && c < h && !seen[j] && INSIDE(j)) { seen[j] = 1; st[n++] = (uint16_t)j; } }
    }
#undef INSIDE
    for (int i = 0; !edge && i < w * h; i++) if (seen[i]) { if (fill) memcpy(g->px + 4 * i, white, 4); else memset(g->px + 4 * i, 0, 4); }
  }
}

int pkn_front_draw(const PknFront *f, const PknView *v, const PknMonInfo *m, int size, PknImg *out) {
  memset(out, 0, sizeof *out);
  int g = pkn_group_gen(f->group);
  if (!g || m->species < 1 || m->species > v->nspecies || m->form < 0 || size < 16 || size > 1024) return -1;
  if (g < 3) {
    if (img_new(out, PKN_ICON_W, PKN_ICON_H)) return -1;
    if (pkn_view_icon(v, m, out->px, &out->w, &out->h)) { pkn_img_free(out); return -1; }
    if (trim(out)) return -1;
    if (!m->egg) holes(out, f->gb, m->species);
    return 0;
  }
  return g == 3 ? draw3(f, v, m, out) : g == 4 ? draw4(f, m, out) : g == 5 ? draw5(f, v, m, out) : draw67(f, m, size, out);
}
