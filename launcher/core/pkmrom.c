#include "pkmrom.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lang.h"
#include "pack.h"
#include "pkmgb.h"
#include "pkmold.h"
#include "plat.h"

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t r64(const uint8_t *p) { return r32(p) | (uint64_t)r32(p + 4) << 32; }
#define LIMITE_ARQUIVO (256u << 20) /* o maior arquivo que se aceita ler de uma vez */

struct PknRom {
  FILE *f; char *path;
  uint64_t base, size;    /* onde a ROM começa no arquivo e o tamanho dela */
  PknGroup group;
  char code[17];
  /* DS */
  uint32_t fnt, fnt_n, fat, fat_n, ovt, ovt_n;
  uint8_t *names, *alloc;
  /* 3DS */
  uint64_t exefs, romfs3, fdata;
  int code_packed;
  uint8_t *dirs, *files; uint32_t dirs_n, files_n;
};

int pkn_group_gen(PknGroup g) { return g == PKN_G_NONE ? 0 : g >= PKN_G_RB ? (g <= PKN_G_Y ? 1 : 2) : g <= PKN_G_FRLG ? 3 : g <= PKN_G_HGSS ? 4 : g <= PKN_G_B2W2 ? 5 : g <= PKN_G_ORAS ? 6 : 7; }
PknGroup pkn_group_of_game(const char *id) {
  static const struct { const char *id; PknGroup g; } T[] = {
    {"pokemon-red", PKN_G_RB}, {"pokemon-blue", PKN_G_RB}, {"pokemon-yellow", PKN_G_Y}, {"pokemon-gold", PKN_G_GS}, {"pokemon-silver", PKN_G_GS}, {"pokemon-crystal", PKN_G_C},
    {"pokemon-ruby", PKN_G_RS}, {"pokemon-sapphire", PKN_G_RS}, {"pokemon-emerald", PKN_G_E}, {"pokemon-firered", PKN_G_FRLG}, {"pokemon-leafgreen", PKN_G_FRLG},
    {"pokemon-diamond", PKN_G_DP}, {"pokemon-pearl", PKN_G_DP}, {"pokemon-platinum", PKN_G_PT}, {"pokemon-heartgold", PKN_G_HGSS}, {"pokemon-soulsilver", PKN_G_HGSS},
    {"pokemon-black", PKN_G_BW}, {"pokemon-white", PKN_G_BW}, {"pokemon-black2", PKN_G_B2W2}, {"pokemon-white2", PKN_G_B2W2}, {"pokemon-x", PKN_G_XY}, {"pokemon-y", PKN_G_XY},
    {"pokemon-omegaruby", PKN_G_ORAS}, {"pokemon-alphasapphire", PKN_G_ORAS}, {"pokemon-sun", PKN_G_SM}, {"pokemon-moon", PKN_G_SM}, {"pokemon-ultrasun", PKN_G_USUM}, {"pokemon-ultramoon", PKN_G_USUM}};
  for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (!strcmp(T[i].id, id)) return T[i].g;
  return PKN_G_NONE;
}

void pkn_buf_free(PknBuf *b) { free(b->d); b->d = NULL; b->n = 0; }
void pkn_pack_free(PknPack *p) { free(p->d); free(p->at); memset(p, 0, sizeof *p); }

static int rd_at(FILE *f, uint64_t off, void *out, size_t n) {
#ifdef _WIN32
  if (_fseeki64(f, (long long)off, SEEK_SET)) return -1;
#else
  if (fseeko(f, (off_t)off, SEEK_SET)) return -1;
#endif
  return fread(out, 1, n, f) == n ? 0 : -1;
}
static int rd(PknRom *r, uint64_t off, void *out, size_t n) { return off > r->size || n > r->size - off ? -1 : rd_at(r->f, r->base + off, out, n); }
static uint8_t *rd_new(PknRom *r, uint64_t off, uint64_t n) {
  if (!n || n > LIMITE_ARQUIVO) return NULL;
  uint8_t *b = malloc((size_t)n);
  if (b && rd(r, off, b, (size_t)n)) { free(b); b = NULL; }
  return b;
}

/* ---- compressões */
int pkn_lz11(const uint8_t *d, size_t n, PknBuf *out) {
  out->d = NULL; out->n = 0;
  if (n < 5 || d[0] != 0x11) return -1;
  size_t total = r32(d) >> 8, p = 4, o = 0;
  if (!total) { if (n < 9) return -1; total = r32(d + 4); p = 8; }
  if (!total || total > LIMITE_ARQUIVO) return -1;
  uint8_t *b = malloc(total);
  if (!b) return -1;
  while (o < total) {
    if (p >= n) goto ruim;
    int f = d[p++];
    for (int k = 7; k >= 0 && o < total; k--) {
      if (f >> k & 1) {
        size_t len, back;
        if (p >= n) goto ruim;
        int a = d[p] >> 4;
        if (p + (a == 0 ? 3u : a == 1 ? 4u : 2u) > n) goto ruim;
        if (a == 0) { len = ((d[p] & 15u) << 4 | d[p + 1] >> 4) + 0x11; back = (d[p + 1] & 15u) << 8 | d[p + 2]; p += 3; }
        else if (a == 1) { len = ((d[p] & 15u) << 12 | (unsigned)d[p + 1] << 4 | d[p + 2] >> 4) + 0x111; back = (d[p + 2] & 15u) << 8 | d[p + 3]; p += 4; }
        else { len = (size_t)a + 1; back = (d[p] & 15u) << 8 | d[p + 1]; p += 2; }
        if (++back > o) goto ruim;
        for (; len && o < total; len--, o++) b[o] = b[o - back];
      } else { if (p >= n) goto ruim; b[o++] = d[p++]; }
    }
  }
  out->d = b; out->n = total;
  return 0;
ruim:
  free(b);
  return -1;
}

int pkn_blz(const uint8_t *d, size_t n, PknBuf *out) {
  out->d = NULL; out->n = 0;
  if (n < 8) return -1;
  uint32_t a = r32(d + n - 8), extra = r32(d + n - 4);
  if (!extra) { if (!(out->d = malloc(n))) return -1; memcpy(out->d, d, n); out->n = n; return 0; } /* não comprimido */
  if ((a >> 24) > n || (a & 0xFFFFFF) > n || extra > LIMITE_ARQUIVO) return -1;
  size_t i = n - (a >> 24), ini = n - (a & 0xFFFFFF), o = n + extra;
  if (i < ini) return -1;
  uint8_t *b = malloc(o);
  if (!b) return -1;
  memcpy(b, d, n);
  out->n = o;
  while (i > ini) {
    int c = b[--i];
    for (int k = 0; k < 8 && i > ini; k++, c <<= 1) {
      if (c & 0x80) {
        if (i < ini + 2) goto ruim;
        i -= 2;
        unsigned v = b[i] | b[i + 1] << 8, len = (v >> 12) + 3; size_t dist = (v & 0xFFF) + 3;
        for (; len; len--) { if (!o || o - 1 + dist >= out->n) goto ruim; o--; b[o] = b[o + dist]; }
      } else { if (!o) goto ruim; b[--o] = b[--i]; }
      if (o < i) goto ruim; /* escreveria por cima do que ainda falta ler */
    }
  }
  out->d = b;
  return 0;
ruim:
  free(b);
  out->n = 0;
  return -1;
}

/* ---- pacotes de arquivos */
static int pack_new(PknPack *p, PknBuf *b, int count) {
  p->d = b->d; p->n = b->n; b->d = NULL;
  p->count = count;
  p->at = calloc(count ? (size_t)count : 1, sizeof *p->at);
  return p->at ? 0 : -1;
}
static int pack_open(PknBuf *b, PknPack *p) {
  memset(p, 0, sizeof *p);
  const uint8_t *d = b->d; size_t n = b->n;
  if (n >= 0x1C && !memcmp(d, "NARC", 4)) {
    uint32_t fat = 0x10 + r32(d + 0x14), cnt = r32(d + 0x18);
    if (cnt > 65535 || 0x1C + 8ull * cnt > n || (uint64_t)fat + 8 > n) return -1;
    uint64_t dat = (uint64_t)fat + r32(d + fat + 4) + 8;
    if (dat > n || pack_new(p, b, (int)cnt)) return -1;
    for (uint32_t i = 0; i < cnt; i++) {
      uint64_t x = dat + r32(p->d + 0x1C + 8 * i), y = dat + r32(p->d + 0x20 + 8 * i);
      if (x > y || y > n) return -1;
      p->at[i][0] = (uint32_t)x; p->at[i][1] = (uint32_t)(y - x);
    }
    return 0;
  }
  if (n >= 0x1C && !memcmp(d, "CRAG", 4)) {
    uint32_t h = r32(d + 4), base = r32(d + 0x10);
    if ((uint64_t)h + 12 > n) return -1;
    uint32_t cnt = r16(d + h + 8); uint64_t fatb = (uint64_t)h + r32(d + h + 4) + 12;
    if ((uint64_t)h + 12 + 4ull * cnt > n || pack_new(p, b, (int)cnt)) return -1;
    for (uint32_t i = 0; i < cnt; i++) {
      uint64_t q = fatb + r32(p->d + h + 12 + 4 * i);
      if (q + 16 > n) return -1;
      uint64_t x = (uint64_t)base + r32(p->d + q + 4); uint32_t len = r32(p->d + q + 12);
      if (x + len > n) return -1;
      p->at[i][0] = (uint32_t)x; p->at[i][1] = len;
    }
    return 0;
  }
  return -1;
}

/* ---- sistema de arquivos */
static int nds_file(PknRom *r, const char *path, uint64_t *off, uint64_t *size) {
  uint32_t dir = 0;
  for (;;) {
    const char *e = strchr(path, '/');
    size_t len = e ? (size_t)(e - path) : strlen(path);
    if (8 * (uint64_t)dir + 8 > r->fnt_n) return -1;
    uint32_t o = r32(r->names + 8 * dir), id = r16(r->names + 8 * dir + 4);
    int achou = 0;
    while (o < r->fnt_n && r->names[o]) {
      int g = r->names[o]; uint32_t l = g & 127;
      if ((uint64_t)o + 1 + l + (g & 128 ? 2 : 0) > r->fnt_n) return -1;
      int igual = l == len && !memcmp(r->names + o + 1, path, len);
      o += 1 + l;
      if (g & 128) { if (igual && e) { dir = r16(r->names + o) & 0xFFF; achou = 1; break; } o += 2; }
      else {
        if (igual && !e) {
          if (8 * (uint64_t)id + 8 > r->fat_n) return -1;
          uint32_t a = r32(r->alloc + 8 * id), b = r32(r->alloc + 8 * id + 4);
          if (b < a) return -1;
          *off = a; *size = b - a;
          return 0;
        }
        id++;
      }
    }
    if (!achou) return -1;
    path = e + 1;
  }
}
static int nome16(const uint8_t *m, uint32_t n, const char *s, size_t len) {
  if (n != 2 * len) return 0;
  for (size_t i = 0; i < len; i++) if (m[2 * i] != (uint8_t)s[i] || m[2 * i + 1]) return 0;
  return 1;
}
static int n3ds_file(PknRom *r, const char *path, uint64_t *off, uint64_t *size) {
  uint32_t dir = 0;
  for (;;) {
    const char *e = strchr(path, '/');
    size_t len = e ? (size_t)(e - path) : strlen(path);
    if ((uint64_t)dir + 24 > r->dirs_n) return -1;
    uint32_t o = r32(r->dirs + dir + (e ? 8 : 12)); const uint8_t *m = e ? r->dirs : r->files; uint32_t mn = e ? r->dirs_n : r->files_n, cab = e ? 24 : 32, voltas = 0;
    for (;;) {
      if (o == 0xFFFFFFFFu || (uint64_t)o + cab > mn || ++voltas > 100000) return -1;
      uint32_t nl = r32(m + o + cab - 4);
      if ((uint64_t)o + cab + nl > mn) return -1;
      if (nome16(m + o + cab, nl, path, len)) break;
      o = r32(m + o + 4);
    }
    if (!e) { *off = r->fdata + r64(m + o + 8); *size = r64(m + o + 16); return 0; }
    dir = o; path = e + 1;
  }
}
int pkn_rom_file(PknRom *r, const char *path, PknBuf *out) {
  uint64_t o = 0, z = 0;
  out->d = NULL; out->n = 0;
  if (pkn_group_gen(r->group) <= 3 || (pkn_group_gen(r->group) <= 5 ? nds_file : n3ds_file)(r, path, &o, &z)) return -1;
  if (!(out->d = rd_new(r, o, z))) return -1;
  out->n = (size_t)z;
  return 0;
}
int pkn_rom_pack(PknRom *r, const char *path, PknPack *out) {
  PknBuf b;
  memset(out, 0, sizeof *out);
  if (pkn_rom_file(r, path, &b)) return -1;
  int e = pack_open(&b, out);
  pkn_buf_free(&b);
  if (e) pkn_pack_free(out);
  return e;
}

int pkn_rom_index_at(PknRom *r, const uint32_t (*at)[2], int count, PknIndex *out) {
  memset(out, 0, sizeof *out);
  size_t n = strlen(r->path) + 1;
  if (count < 1 || !(out->path = malloc(n)) || !(out->at = calloc((size_t)count, sizeof *out->at)) || pkn_file_size(r->path, &out->size)) { pkn_index_free(out); return -1; }
  memcpy(out->path, r->path, n);
  out->count = count;
  for (int i = 0; at && i < count; i++) {
    if (at[i][0] > r->size || at[i][1] > r->size - at[i][0]) { pkn_index_free(out); return -1; }
    out->at[i][0] = r->base + at[i][0]; out->at[i][1] = at[i][1];
  }
  return 0;
}
int pkn_rom_index(PknRom *r, const char *path, PknIndex *out) { /* só o cabeçalho do pacote é lido */
  uint64_t o = 0, z = 0; uint8_t h[0x1C], *x = NULL, *q = NULL; int g = pkn_group_gen(r->group), ret = -1;
  memset(out, 0, sizeof *out);
  if (g <= 3 || (g <= 5 ? nds_file : n3ds_file)(r, path, &o, &z) || o > r->size || z > r->size - o || z < sizeof h || rd(r, o, h, sizeof h)) return -1;
  if (!memcmp(h, "NARC", 4)) {
    uint32_t cnt = r32(h + 0x18), fat = 0x10 + r32(h + 0x14); uint8_t w[8];
    if (cnt > 65535 || rd(r, o + fat, w, 8) || !(x = rd_new(r, o + 0x1C, 8ull * cnt)) || pkn_rom_index_at(r, NULL, (int)cnt, out)) goto fim;
    uint64_t dat = (uint64_t)fat + r32(w + 4) + 8;
    for (uint32_t i = 0; i < cnt; i++) {
      uint32_t a = r32(x + 8 * i), b = r32(x + 8 * i + 4);
      if (a > b || dat + b > z) goto fim;
      out->at[i][0] = r->base + o + dat + a; out->at[i][1] = b - a;
    }
  } else if (!memcmp(h, "CRAG", 4)) {
    uint32_t c = r32(h + 4), base = r32(h + 0x10); uint8_t w[12];
    if (rd(r, o + c, w, 12)) return -1;
    uint32_t cnt = r16(w + 8), fb = r32(w + 4), fn; uint8_t y[12];
    if (rd(r, o + c + fb, y, 12) || (fn = r32(y + 4)) < 12 || !(x = rd_new(r, o + c + 12, 4ull * cnt)) || !(q = rd_new(r, o + c + fb + 12, fn - 12)) || pkn_rom_index_at(r, NULL, (int)cnt, out)) goto fim;
    for (uint32_t i = 0; i < cnt; i++) {
      uint32_t e = r32(x + 4 * i);
      if ((uint64_t)e + 16 > fn - 12) goto fim;
      uint64_t a = (uint64_t)base + r32(q + e + 4); uint32_t len = r32(q + e + 12);
      if (a + len > z) goto fim;
      out->at[i][0] = r->base + o + a; out->at[i][1] = len;
    }
  } else return -1;
  ret = 0;
fim:
  free(x); free(q);
  if (ret) pkn_index_free(out);
  return ret;
}
int pkn_index_read(const PknIndex *x, int i, PknBuf *out) {
  uint64_t z; int e = -1; FILE *f;
  out->d = NULL; out->n = 0;
  if (i < 0 || i >= x->count || !x->at[i][1] || x->at[i][1] > LIMITE_ARQUIVO || pkn_file_size(x->path, &z) || z != x->size || !(f = pkn_fopen(x->path, "rb"))) return -1; /* outro tamanho = o jogo foi montado de novo */
  if ((out->d = malloc((size_t)x->at[i][1])) && !(e = rd_at(f, x->at[i][0], out->d, (size_t)x->at[i][1]))) out->n = (size_t)x->at[i][1];
  fclose(f);
  if (e) pkn_buf_free(out);
  return e;
}
void pkn_index_free(PknIndex *x) { free(x->path); free(x->at); memset(x, 0, sizeof *x); }

int pkn_rom_code(PknRom *r, PknBuf *out) {
  uint8_t h[0x200]; uint64_t off = 0, n = 0; int packed = r->code_packed;
  out->d = NULL; out->n = 0;
  if (pkn_group_gen(r->group) <= 3) { off = 0; n = r->size; packed = 0; }
  else if (pkn_group_gen(r->group) <= 5) {
    if (rd(r, 0, h, 0x40)) return -1;
    off = r32(h + 0x20); n = r32(h + 0x2C); packed = 1;
  } else {
    if (rd(r, r->exefs, h, sizeof h)) return -1;
    for (int i = 0; i < 8; i++) if (!memcmp(h + 16 * i, ".code\0\0\0", 8)) { off = r->exefs + 0x200 + r32(h + 16 * i + 8); n = r32(h + 16 * i + 12); }
  }
  uint8_t *d = rd_new(r, off, n);
  if (!d) return -1;
  if (pkn_group_gen(r->group) == 4) { /* o Diamond, o Pearl e o Platinum não comprimem: a marca do SDK diz, no próprio código, onde a parte comprimida acaba (0 = não há) */
    size_t i = 8;
    while (i + 4 <= n && r32(d + i) != 0xDEC00621u) i += 4;
    if (i + 4 > n) { free(d); return -1; }
    packed = r32(d + i - 8) != 0;
  }
  if (!packed) { out->d = d; out->n = (size_t)n; return 0; }
  int e = pkn_blz(d, (size_t)n, out);
  free(d);
  return e;
}
int pkn_rom_overlay(PknRom *r, int i, PknBuf *out) {
  uint8_t w[32], f[8];
  out->d = NULL; out->n = 0;
  if (i < 0 || (uint64_t)i * 32 + 32 > r->ovt_n || rd(r, r->ovt + 32u * (unsigned)i, w, sizeof w)) return -1;
  uint32_t id = r32(w + 24), z = r32(w + 28);
  if (8 * (uint64_t)id + 8 > r->fat_n) return -1;
  memcpy(f, r->alloc + 8 * id, 8);
  uint32_t a = r32(f), b = r32(f + 4);
  if (b < a) return -1;
  if (a == b) { out->d = calloc(1, 1); return out->d ? 0 : -1; }
  uint8_t *d = rd_new(r, a, b - a);
  if (!d) return -1;
  if (!(z >> 24 & 1)) { out->d = d; out->n = b - a; return 0; }
  z &= 0xFFFFFF;
  int e = z > b - a ? -1 : pkn_blz(d, z, out);
  free(d);
  return e;
}

static int open_nds(PknRom *r) {
  uint8_t h[0x60];
  if (rd(r, 0, h, sizeof h)) return -1;
  memcpy(r->code, h + 0xC, 4);
  static const struct { char c[4]; PknGroup g; } T[] = {{"ADA", PKN_G_DP}, {"APA", PKN_G_DP}, {"CPU", PKN_G_PT}, {"IPK", PKN_G_HGSS}, {"IPG", PKN_G_HGSS}, {"IRB", PKN_G_BW}, {"IRA", PKN_G_BW}, {"IRE", PKN_G_B2W2}, {"IRD", PKN_G_B2W2}};
  for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (!memcmp(r->code, T[i].c, 3)) r->group = T[i].g;
  if (!r->group) return -1;
  r->fnt = r32(h + 0x40); r->fnt_n = r32(h + 0x44); r->fat = r32(h + 0x48); r->fat_n = r32(h + 0x4C);
  r->ovt = r32(h + 0x50); r->ovt_n = r32(h + 0x54);
  r->names = rd_new(r, r->fnt, r->fnt_n);
  r->alloc = rd_new(r, r->fat, r->fat_n);
  return r->names && r->alloc ? 0 : -1;
}
static int open_gba(PknRom *r, const uint8_t *h) {
  static const struct { char c[4]; PknGroup g; } T[] = {{"AXV", PKN_G_RS}, {"AXP", PKN_G_RS}, {"BPE", PKN_G_E}, {"BPR", PKN_G_FRLG}, {"BPG", PKN_G_FRLG}};
  if (h[0xB2] != 0x96) return -1;
  memcpy(r->code, h + 0xAC, 4);
  for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (!memcmp(r->code, T[i].c, 3)) r->group = T[i].g;
  return r->group ? 0 : -1;
}
static int open_gb(PknRom *r, const uint8_t *h) { /* o cartucho em japonês tem outras tabelas e outro save */
  static const struct { const char *c; PknGroup g; } T[] = {{"POKEMON RED", PKN_G_RB}, {"POKEMON BLUE", PKN_G_RB}, {"POKEMON YELLOW", PKN_G_Y}, {"POKEMON_GLD", PKN_G_GS}, {"POKEMON_SLV", PKN_G_GS}, {"PM_CRYSTAL", PKN_G_C}};
  if (h[0x104] != 0xCE || h[0x105] != 0xED || !h[0x14A]) return -1;
  memcpy(r->code, h + 0x134, 15);
  for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (!strncmp(r->code, T[i].c, strlen(T[i].c))) r->group = T[i].g;
  return r->group ? 0 : -1;
}
static int open_3ds(PknRom *r, const uint8_t *ncsd) {
  static const struct { char c[4]; PknGroup g; } T[] = {{"EKJ", PKN_G_XY}, {"EK2", PKN_G_XY}, {"ECR", PKN_G_ORAS}, {"ECL", PKN_G_ORAS}, {"BND", PKN_G_SM}, {"BNE", PKN_G_SM}, {"A2A", PKN_G_USUM}, {"A2B", PKN_G_USUM}};
  uint64_t p = (uint64_t)r32(ncsd + 0x120) * 0x200;
  uint8_t h[0x200], x[16];
  if (rd(r, p, h, sizeof h) || memcmp(h + 0x100, "NCCH", 4)) return -1;
  memcpy(r->code, h + 0x150, 16);
  r->code[16] = 0;
  for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (!memcmp(r->code + 6, T[i].c, 3)) r->group = T[i].g;
  if (!r->group || !(h[0x18F] & 4)) return -1; /* bit 2 = sem criptografia: os motores também só aceitam assim */
  r->exefs = p + (uint64_t)r32(h + 0x1A0) * 0x200;
  uint64_t fs = p + (uint64_t)r32(h + 0x1B0) * 0x200;
  if (rd(r, p + 0x200, x, 16)) return -1;
  r->code_packed = x[0xD] & 1;
  uint8_t iv[0x60], l3[0x28];
  if (rd(r, fs, iv, sizeof iv) || memcmp(iv, "IVFC", 4)) return -1;
  uint32_t lg = r32(iv + 0x4C);
  if (lg > 20) return -1;
  uint64_t bl = 1ull << lg;
  r->romfs3 = fs + (0x60 + (uint64_t)r32(iv + 8) + bl - 1) / bl * bl;
  if (rd(r, r->romfs3, l3, sizeof l3)) return -1;
  r->dirs_n = r32(l3 + 0x10); r->files_n = r32(l3 + 0x20);
  r->dirs = rd_new(r, r->romfs3 + r32(l3 + 0x0C), r->dirs_n);
  r->files = rd_new(r, r->romfs3 + r32(l3 + 0x1C), r->files_n);
  r->fdata = r->romfs3 + r32(l3 + 0x24);
  return r->dirs && r->files ? 0 : -1;
}

PknRom *pkn_rom_open(const char *path, char *err, size_t errn) {
  PknRom *r = calloc(1, sizeof *r);
  uint8_t h[0x200];
  char e[256];
  if (!r || !(r->path = malloc(strlen(path) + 1))) { free(r); return NULL; }
  strcpy(r->path, path);
  if (pkn_file_size(path, &r->size) || !(r->f = pkn_fopen(path, "rb"))) { snprintf(err, errn, PKN_T("Não consegui abrir a ROM do jogo: %s", "Could not open the game ROM: %s"), path); goto fim; }
  PknPackInfo in;
  if (pkn_trailer_read(r->f, r->size, &in, e, sizeof e) == PKN_TRAILER_OK) { r->base = in.rom_offset; r->size = in.rom_size; }
  if (rd(r, 0, h, sizeof h) || (memcmp(h + 0x100, "NCSD", 4) ? open_gb(r, h) && open_gba(r, h) && open_nds(r) : open_3ds(r, h))) {
    snprintf(err, errn, PKN_T("A ROM não é de um jogo que a transferência conhece, ou está danificada: %s", "The ROM is not from a game that transfers support, or it is damaged: %s"), path);
    goto fim;
  }
  return r;
fim:
  pkn_rom_close(r);
  return NULL;
}
void pkn_rom_close(PknRom *r) {
  if (!r) return;
  if (r->f) fclose(r->f);
  free(r->names); free(r->alloc); free(r->dirs); free(r->files); free(r->path);
  free(r);
}
PknGroup pkn_rom_group(const PknRom *r) { return r->group; }
const char *pkn_rom_code_str(const PknRom *r) { return r->code; }

/* ---- tabelas */
static int nomes(PknRom *r, PknTables *t, const char *path, int idx, int lang) { /* os nomes das espécies estão num arquivo de texto cifrado com uma chave por linha */
  PknPack p; PknBuf b = {0};
  if (pkn_rom_pack(r, path, &p)) return -1;
  int ret = -1;
  if (idx >= p.count) goto fim;
  const uint8_t *d = p.d + p.at[idx][0]; size_t n = p.at[idx][1];
  if (n && d[0] == 0x11) { if (pkn_lz11(d, n, &b)) goto fim; d = b.d; n = b.n; }
  if (n < 16) goto fim;
  int cnt = r16(d + 2); uint64_t o = r32(d + 12);
  if (r16(d) != 1 || cnt <= t->max_species || cnt > 1023 || o + 4 + 8ull * (unsigned)cnt > n) goto fim;
  if (t->nspecies && t->nspecies != cnt) goto fim;
  t->nspecies = cnt;
  if (!(t->names[lang] = calloc((size_t)cnt, sizeof *t->names[lang]))) goto fim;
  for (int i = 0; i < cnt; i++) {
    uint64_t s = o + r32(d + o + 4 + 8 * i); int l = r16(d + o + 8 + 8 * i); uint16_t q = (uint16_t)(0x7C89 + i * 0x2983);
    if (s + 2ull * (unsigned)l > n) goto fim;
    for (int j = 0; j < l && j < PKN_NAME_MAX; j++) {
      uint16_t c = r16(d + s + 2 * j) ^ q;
      if (!c) break;
      t->names[lang][i][j] = c;
      q = (uint16_t)(q << 3 | q >> 13);
    }
  }
  ret = 0;
fim:
  pkn_buf_free(&b);
  pkn_pack_free(&p);
  return ret;
}

static const uint8_t *acha(const uint8_t *d, size_t n, const uint8_t *pat, size_t pn) { /* a primeira posição par de `pat` em `d` */
  for (size_t i = 0; i + pn <= n; i += 2) if (d[i] == pat[0] && !memcmp(d + i, pat, pn)) return d + i;
  return NULL;
}

/* A ordem das formas nas listas da Pokédex está no código do jogo: trincas (espécie, quantas, é mega) na geração 6 e pares na 7. As tabelas são achadas pelo começo. */
static int tabela_formas(const PknBuf *c, PknTables *t) {
  static const uint8_t P6[] = {201, 0, 28, 0, 0, 0, 0x82, 1, 4, 0, 0, 0}, P7[] = {3, 0, 2, 0, 6, 0, 3, 0, 9, 0, 2, 0};
  int g6 = pkn_group_gen(t->group) == 6, st = g6 ? 6 : 4, n = 0, ant = 0;
  const uint8_t *p = acha(c->d, c->n, g6 ? P6 : P7, sizeof P6), *fim = c->d + c->n;
  if (!p) return -1;
  for (; p + st <= fim; p += st) {
    int sp = r16(p), q = r16(p + 2);
    if (!sp || sp > t->max_species || t->form_count[sp] || q < 1 || q > 64 || (!g6 && sp < ant)) break; /* o fim não tem marca: na 7 a tabela é crescente e a seguinte recomeça */
    ant = sp;
    t->form_first[sp] = (uint16_t)n; t->form_count[sp] = (uint8_t)q;
    n += g6 ? q : q - 1;
  }
  return n > 100 ? 0 : -1;
}

/* A chave RSA do save está no código em DER: SubjectPublicKeyInfo (a pública) e RSAPrivateKey (a privada). Vale o par em que p × q = módulo, o que se confere aqui pelo módulo igual. */
static const uint8_t *der_int(const uint8_t *p, const uint8_t *fim, const uint8_t **v, size_t *n) {
  if (p + 2 > fim || p[0] != 2) return NULL;
  size_t l = p[1]; p += 2;
  if (l & 0x80) { size_t k = l & 0x7F; if (k > 2 || p + k > fim) return NULL; for (l = 0; k; k--) l = l << 8 | *p++; }
  if (l > (size_t)(fim - p)) return NULL;
  *v = p; *n = l;
  p += l;
  while (*n && !**v) { ++*v; --*n; }
  return p;
}
static int chave(const PknBuf *c, PknTables *t) {
  static const uint8_t SPKI[] = {0x30, 0x7c, 0x30, 0x0d, 6, 9, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 1, 1, 1, 5, 0, 3, 0x6b, 0, 0x30, 0x68, 2, 0x61, 0};
  const uint8_t *fim = c->d + c->n;
  for (const uint8_t *p = c->d; p + 8 < fim; p++) {
    if (p[0] != 0x30 || p[1] != 0x82 || p[4] != 2 || p[5] != 1 || p[6] != 0 || p[7] != 2) continue;
    const uint8_t *v[4], *q = p + 4; size_t n[4]; int i;
    for (i = 0; i < 4 && q; i++) q = der_int(q, fim, &v[i], &n[i]);
    if (!q || n[1] != 96 || n[3] > 96) continue;
    for (const uint8_t *s = c->d; s + 0x7E <= fim; s++) {
      if (s[0] != 0x30 || memcmp(s, SPKI, sizeof SPKI) || memcmp(s + 0x19, v[1], 96)) continue;
      memcpy(t->sign_pub, s, 0x7E); memcpy(t->sign_n, v[1], 96);
      memset(t->sign_d, 0, 96); memcpy(t->sign_d + 96 - n[3], v[3], n[3]);
      t->has_sign = 1;
      return 0;
    }
  }
  return -1;
}

int pkn_tables_load(PknRom *r, PknTables *t, char *err, size_t errn) {
  static const struct { const char *per; int per_size; const char *moves; int text, first, names; } CFG[] = {
    [PKN_G_BW] = {"a/0/1/6", 60, NULL, 0, 0, 0},           [PKN_G_B2W2] = {"a/0/1/6", 76, NULL, 0, 0, 0},
    [PKN_G_XY] = {"a/2/1/8", 64, "a/2/1/2", 7, 2, 80},     [PKN_G_ORAS] = {"a/1/9/5", 80, "a/1/8/9", 7, 1, 98},
    [PKN_G_SM] = {"a/0/1/7", 84, "a/0/1/1", 3, 0, 55},     [PKN_G_USUM] = {"a/0/1/7", 84, "a/0/1/1", 3, 0, 60}};
  static const uint8_t LANG[] = {0, 1, 2, 3, 4, 5, 7, 8}; /* a ordem dos arquivos de texto: japonês em kana (não usado) e em kanji, inglês, francês, italiano, alemão, espanhol, coreano */
  PknPack p = {0}; PknBuf code = {0};
  memset(t, 0, sizeof *t);
  t->group = r->group;
  int g5 = pkn_group_gen(r->group) == 5;
  if (pkn_group_gen(r->group) < 5) { if ((pkn_group_gen(r->group) < 3 ? pkn_tables_gb : pkn_group_gen(r->group) == 3 ? pkn_tables_gen3 : pkn_tables_gen4)(r, t)) goto ruim; return 0; }
  t->per_size = CFG[r->group].per_size;
  t->max_species = g5 ? 649 : r->group <= PKN_G_ORAS ? 721 : r->group == PKN_G_SM ? 802 : 807;
  if (pkn_rom_pack(r, CFG[r->group].per, &p) || p.count < 2) goto ruim;
  if (g5) {
    for (int i = 1; i < p.count; i++) if ((int)p.at[i][1] != t->per_size) { p.count = i; break; } /* o último arquivo é outra tabela */
    if (p.count < 650 || !(t->personal = calloc((size_t)p.count, (size_t)t->per_size))) goto ruim;
    for (int i = 1; i < p.count; i++) memcpy(t->personal + i * t->per_size, p.d + p.at[i][0], (size_t)t->per_size);
    t->nper = p.count;
    pkn_pack_free(&p);
    if (pkn_rom_pack(r, "a/0/2/4", &p) || p.count < 600 || !(t->pocket = calloc((size_t)p.count, 1))) goto ruim;
    for (int i = 1; i < p.count; i++) {
      if (p.at[i][1] < 10) goto ruim;
      t->pocket[i] = r16(p.d + p.at[i][0] + 8) >> 7 & 7;
    }
    t->nitems = p.count;
    pkn_pack_free(&p);
    if (pkn_tables_gen5(r, t)) goto ruim;
    return 0;
  }
  t->nper = (int)p.at[p.count - 1][1] / t->per_size; /* o último arquivo é a tabela inteira */
  if (t->nper <= t->max_species || !(t->personal = malloc((size_t)t->nper * (size_t)t->per_size))) goto ruim;
  memcpy(t->personal, p.d + p.at[p.count - 1][0], (size_t)t->nper * (size_t)t->per_size);
  pkn_pack_free(&p);

  if (pkn_rom_pack(r, CFG[r->group].moves, &p)) goto ruim;
  const uint8_t *m = p.d + p.at[0][0]; size_t mn = p.count == 1 ? p.at[0][1] : 0; /* um arquivo por golpe (X e Y) ou todos num "WD" com os inícios em u32 */
  t->nmoves = p.count == 1 ? mn >= 4 ? r16(m + 2) : 0 : p.count;
  if (t->nmoves < 560 || (mn && 8 + 4ull * (unsigned)t->nmoves > mn) || !(t->pp = calloc((size_t)t->nmoves, 1)) || !(t->move_type = malloc((size_t)t->nmoves))) goto ruim;
  t->nmove_type = t->nmoves;
  memset(t->move_type, PKN_TYPE_NONE, (size_t)t->nmoves);
  for (int i = 0; i < t->nmoves; i++) {
    const uint8_t *q = NULL;
    if (mn) { uint32_t o = r32(m + 4 + 4 * i); if ((uint64_t)o + 6 <= mn) q = m + o; }
    else if (p.at[i][1] > 5) q = p.d + p.at[i][0];
    if (q) { t->pp[i] = q[5]; if (i) t->move_type[i] = (uint8_t)pkn_type_of(6, q[0]); }
  }
  pkn_pack_free(&p);
  if (pkn_group_gen(r->group) == 6) { /* o mesmo registro de 36 bytes do DS */
    if (pkn_rom_pack(r, r->group == PKN_G_XY ? "a/2/2/0" : "a/1/9/7", &p) || p.count < 700 || !(t->pocket = calloc((size_t)p.count, 1))) goto ruim;
    for (int i = 1; i < p.count; i++) {
      if (p.at[i][1] < 10) goto ruim;
      t->pocket[i] = r16(p.d + p.at[i][0] + 8) >> 7 & 7;
    }
    t->nitems = p.count;
    pkn_pack_free(&p);
  }
  for (int j = 1; j < 8; j++) {
    char path[32];
    snprintf(path, sizeof path, "a/0/%d/%d", CFG[r->group].text, CFG[r->group].first + j);
    if (nomes(r, t, path, CFG[r->group].names, LANG[j])) goto ruim;
  }
  if (pkn_rom_code(r, &code) || tabela_formas(&code, t) || (pkn_group_gen(r->group) == 7 && chave(&code, t))) goto ruim;
  pkn_buf_free(&code);
  return 0;
ruim:
  pkn_pack_free(&p); pkn_buf_free(&code);
  pkn_tables_free(t);
  snprintf(err, errn, "%s", PKN_T("Não consegui ler os dados do jogo na ROM. Ela pode ser de outra região ou estar danificada.", "Could not read the game data in the ROM. It may be from another region or damaged."));
  return -1;
}
void pkn_tables_free(PknTables *t) {
  free(t->personal); free(t->pp); free(t->pocket); free(t->national); free(t->raw_name); free(t->item_from3); free(t->charset); free(t->move_type); free(t->item_icon);
  for (int i = 0; i < PKN_LANGS; i++) free(t->names[i]);
  memset(t, 0, sizeof *t);
}
int pkn_lz10(const uint8_t *d, size_t n, uint8_t *out, size_t need) {
  size_t p = 4, o = 0;
  if (n < 5 || d[0] != 0x10 || r32(d) >> 8 < need) return -1;
  while (o < need) {
    if (p >= n) return -1;
    for (int f = d[p++], k = 7; k >= 0 && o < need; k--) {
      if (f >> k & 1) {
        if (p + 2 > n) return -1;
        size_t len = (d[p] >> 4) + 3u, back = ((d[p] & 15u) << 8 | d[p + 1]) + 1u;
        if (back > o) return -1;
        for (p += 2; len && o < need; len--, o++) out[o] = out[o - back];
      } else { if (p >= n) return -1; out[o++] = d[p++]; }
    }
  }
  return 0;
}

int pkn_type_of(int gen, int v) { /* nas gerações 1 e 2 os especiais começam no 20; nas 3 e 4 o 9 é o "???"; o Fada só existe da 6 em diante */
  if (gen < 3) return v < 6 ? v : v >= 7 && v <= 9 ? v - 1 : v >= 20 && v <= 27 ? v - 11 : PKN_TYPE_NONE;
  if (gen < 5) return v < 9 ? v : v > 9 && v < 18 ? v - 1 : PKN_TYPE_NONE;
  return v >= 0 && v < PKN_TYPE_NONE ? v : PKN_TYPE_NONE;
}
int pkn_load_move_types(PknTables *t, const uint8_t *rows, int n, int step, int at) {
  if (!(t->move_type = malloc((size_t)n))) return -1;
  t->nmove_type = n;
  for (int i = 0; i < n; i++) t->move_type[i] = (uint8_t)(i ? pkn_type_of(pkn_group_gen(t->group), rows[i * step + at]) : PKN_TYPE_NONE);
  return 0;
}
void pkn_types(const PknTables *t, int sp, int f, int out[2]) {
  const uint8_t *p = pkn_personal(t, sp, f); int gen = pkn_group_gen(t->group);
  out[0] = out[1] = PKN_TYPE_NONE;
  if (!p) return;
  if (gen > 3 && (sp == 493 || sp == 773)) { out[0] = out[1] = pkn_type_of(gen, f); return; } /* o Arceus e o Silvally: o número da forma é o do tipo */
  p += gen == 2 ? 7 : 6;
  for (int i = 0; i < 2; i++) out[i] = pkn_type_of(gen, p[i]);
}
const uint8_t *pkn_personal(const PknTables *t, int sp, int f) {
  if (sp < 1 || sp > t->max_species) return NULL;
  if (t->national && t->per_size == 28 && pkn_group_gen(t->group) == 3) return t->personal + t->internal[sp] * t->per_size; /* na geração 3 as linhas seguem o número interno */
  if (sp >= t->nper) return NULL;
  if (f && pkn_group_gen(t->group) == 4) { /* as linhas das formas vêm depois das espécies e de duas dos ovos, sem nada na espécie que aponte para elas */
    static const struct { int sp, n, linha; } F[] = {{386, 3, 496}, {413, 2, 499}, {487, 1, 501}, {492, 1, 502}, {479, 5, 503}};
    for (size_t i = 0; i < sizeof F / sizeof *F; i++) if (F[i].sp == sp && f <= F[i].n && F[i].linha + f - 1 < t->nper) return t->personal + (F[i].linha + f - 1) * t->per_size;
    return t->personal + sp * t->per_size;
  }
  const uint8_t *p = t->personal + sp * t->per_size;
  if (t->per_size < 0x22) return p; /* gerações 1 e 2: sem formas */
  int i = r16(p + 0x1C);
  if (f && i && f < p[0x20] && i + f - 1 < t->nper) return t->personal + (i + f - 1) * t->per_size;
  return p;
}
