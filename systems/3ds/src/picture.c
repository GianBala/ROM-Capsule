/* Leitura de PNG, JPEG e BMP para a câmera do 3DS. O arquivo vem de fora (arrastado para a janela), então todo tamanho e todo índice passa pelo limite antes de ser usado.
 * Fontes: RFC 1950 e 1951 (zlib e deflate), W3C PNG, ITU-T T.81 (JPEG: base e progressivo, 8 bits, Huffman) e JFIF (YCbCr); BITMAPINFOHEADER da documentação do Windows. */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compat.h"
#include "picture.h"
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

enum { SIDE_MAX = 16384, PIXELS_MAX = 40000000, FILE_MAX = 64 << 20 };

static bool size_ok(int64_t w, int64_t h) { return w > 0 && h > 0 && w <= SIDE_MAX && h <= SIDE_MAX && w * h <= PIXELS_MAX; }
static uint32_t over_white(uint32_t r, uint32_t g, uint32_t b, uint32_t a) { /* o que é transparente fica branco: é como um QR Code recortado aparece numa página */
  uint32_t k = 255 * (255 - a);
  r = (r * a + k + 127) / 255; g = (g * a + k + 127) / 255; b = (b * a + k + 127) / 255;
  return r | g << 8 | b << 16 | 0xFF000000u;
}
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static uint32_t le16(const uint8_t *p) { return (uint32_t)p[1] << 8 | p[0]; }

/* ---------- deflate ---------- */
typedef struct { const uint8_t *d; size_t n, at; uint32_t bits; int have; bool bad; } Bits;
typedef struct { uint16_t count[16], sym[288]; } Huff;

static uint32_t bits(Bits *b, int k) {
  while (b->have < k) {
    if (b->at >= b->n) { b->bad = true; return 0; }
    b->bits |= (uint32_t)b->d[b->at++] << b->have; b->have += 8;
  }
  uint32_t v = b->bits & ((1u << k) - 1);
  b->bits >>= k; b->have -= k;
  return v;
}
static bool huff_make(Huff *h, const uint8_t *len, int n) {
  uint16_t at[16] = {0};
  memset(h, 0, sizeof *h);
  for (int i = 0; i < n; i++) h->count[len[i]]++;
  h->count[0] = 0;
  int left = 1;
  for (int i = 1; i < 16; i++) { left = left * 2 - h->count[i]; if (left < 0) return false; if (i < 15) at[i + 1] = (uint16_t)(at[i] + h->count[i]); }
  for (int i = 0; i < n; i++) if (len[i]) h->sym[at[len[i]]++] = (uint16_t)i;
  return true;
}
static int huff_get(Bits *b, const Huff *h) {
  int code = 0, first = 0, at = 0;
  for (int i = 1; i < 16; i++) {
    code |= (int)bits(b, 1);
    if (b->bad) return -1;
    int k = h->count[i];
    if (code - k < first) return h->sym[at + code - first];
    at += k; first = (first + k) << 1; code <<= 1;
  }
  b->bad = true;
  return -1;
}
static bool inflate(const uint8_t *d, size_t n, uint8_t *out, size_t want) { /* zlib; o tamanho final é conhecido, e o que passar dele é erro */
  static const uint16_t LBASE[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const uint8_t LEXTRA[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const uint16_t DBASE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const uint8_t ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
  if (n < 2 || (d[0] & 15) != 8 || (d[0] << 8 | d[1]) % 31 || d[1] & 32) return false;
  Bits b = {d, n, 2, 0, 0, false};
  size_t at = 0;
  for (bool last = false; !last;) {
    last = bits(&b, 1);
    uint32_t type = bits(&b, 2);
    if (b.bad || type == 3) return false;
    if (type == 0) {
      b.bits = 0; b.have = 0;
      if (b.n - b.at < 4) return false;
      uint32_t k = le16(b.d + b.at), inv = le16(b.d + b.at + 2);
      b.at += 4;
      if ((k ^ inv) != 0xFFFF || k > b.n - b.at || k > want - at) return false;
      memcpy(out + at, b.d + b.at, k); at += k; b.at += k;
      continue;
    }
    Huff lit, dist;
    uint8_t len[320] = {0};
    if (type == 1) {
      for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      huff_make(&lit, len, 288);
      memset(len, 5, 30); huff_make(&dist, len, 30);
    } else {
      int nl = (int)bits(&b, 5) + 257, nd = (int)bits(&b, 5) + 1, nc = (int)bits(&b, 4) + 4;
      if (nl > 286 || nd > 30) return false;
      for (int i = 0; i < nc; i++) len[ORDER[i]] = (uint8_t)bits(&b, 3);
      Huff cl;
      if (b.bad || !huff_make(&cl, len, 19)) return false;
      memset(len, 0, sizeof len);
      for (int i = 0; i < nl + nd;) {
        int s = huff_get(&b, &cl), rep = 1;
        uint8_t v = 0;
        if (s < 0) return false;
        if (s < 16) v = (uint8_t)s;
        else if (s == 16) { if (!i) return false; v = len[i - 1]; rep = 3 + (int)bits(&b, 2); }
        else rep = s == 17 ? 3 + (int)bits(&b, 3) : 11 + (int)bits(&b, 7);
        if (i + rep > nl + nd) return false;
        while (rep--) len[i++] = v;
      }
      if (b.bad || !huff_make(&lit, len, nl) || !huff_make(&dist, len + nl, nd)) return false;
    }
    for (;;) {
      int s = huff_get(&b, &lit);
      if (s < 0) return false;
      if (s == 256) break;
      if (s < 256) { if (at >= want) return false; out[at++] = (uint8_t)s; continue; }
      if ((s -= 257) >= 29) return false;
      size_t k = LBASE[s] + bits(&b, LEXTRA[s]);
      if ((s = huff_get(&b, &dist)) < 0 || s >= 30) return false;
      size_t back = DBASE[s] + bits(&b, s < 4 ? 0 : s / 2 - 1);
      if (b.bad || back > at || k > want - at) return false;
      for (; k; k--, at++) out[at] = out[at - back];
    }
  }
  return at == want;
}

/* ---------- PNG ---------- */
static uint32_t *png(const uint8_t *d, size_t len, int *w, int *h) {
  if (len < 33 || memcmp(d + 12, "IHDR", 4) || be32(d + 8) != 13) return NULL;
  uint32_t W = be32(d + 16), H = be32(d + 20);
  int depth = d[24], type = d[25], lace = d[28];
  static const uint8_t CH[7] = {1, 0, 3, 1, 2, 0, 4};
  if (W > SIDE_MAX || H > SIDE_MAX || !size_ok(W, H) || type > 6 || !CH[type] || d[26] || d[27] || lace > 1) return NULL;
  if (!(depth == 8 || (depth == 16 && type != 3) || ((depth == 1 || depth == 2 || depth == 4) && (type == 0 || type == 3)))) return NULL;
  uint8_t pal[256][4];
  memset(pal, 0, sizeof pal);
  for (int i = 0; i < 256; i++) pal[i][3] = 255;
  int key[3] = {-1, -1, -1};
  uint8_t *z = malloc(len), *raw = NULL;
  uint32_t *out = NULL;
  size_t zn = 0;
  if (!z) return NULL;
  for (size_t at = 33; at + 12 <= len;) {
    uint32_t k = be32(d + at);
    const uint8_t *t = d + at + 4, *p = t + 4;
    if (k > len - at - 12) break;
    if (!memcmp(t, "PLTE", 4)) for (uint32_t i = 0; i < k / 3 && i < 256; i++) memcpy(pal[i], p + 3 * i, 3);
    if (!memcmp(t, "tRNS", 4)) {
      if (type == 3) for (uint32_t i = 0; i < k && i < 256; i++) pal[i][3] = p[i];
      else for (uint32_t i = 0; i < 3 && 2 * i + 1 < k; i++) key[i] = p[2 * i] << 8 | p[2 * i + 1];
    }
    if (!memcmp(t, "IDAT", 4)) { memcpy(z + zn, p, k); zn += k; }
    if (!memcmp(t, "IEND", 4)) break;
    at += 12 + (size_t)k;
  }
  static const uint8_t PASS[7][4] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}}; /* x, y, passo de x, passo de y */
  int ch = CH[type], bpp = ch * depth;
  size_t total = 0, px = (size_t)(bpp + 7) / 8;
  uint32_t pw[7], ph[7];
  int passes = lace ? 7 : 1;
  for (int i = 0; i < passes; i++) {
    pw[i] = lace ? (W + PASS[i][2] - 1u - PASS[i][0]) / PASS[i][2] : W;
    ph[i] = lace ? (H + PASS[i][3] - 1u - PASS[i][1]) / PASS[i][3] : H;
    if (pw[i] && ph[i]) total += (((size_t)pw[i] * (size_t)bpp + 7) / 8 + 1) * ph[i];
  }
  raw = malloc(total);
  out = malloc((size_t)W * H * 4);
  if (!raw || !out || !inflate(z, zn, raw, total)) goto bad;
  uint8_t *row = raw;
  for (int i = 0; i < passes; i++) {
    if (!pw[i] || !ph[i]) continue;
    size_t rb = ((size_t)pw[i] * (size_t)bpp + 7) / 8;
    const uint8_t *prev = NULL;
    for (uint32_t y = 0; y < ph[i]; y++, row += rb + 1) {
      uint8_t *p = row + 1;
      for (size_t x = 0; x < rb; x++) {
        int a = x >= px ? p[x - px] : 0, b = prev ? prev[x] : 0, c = prev && x >= px ? prev[x - px] : 0, add = 0;
        switch (row[0]) {
        case 0: break;
        case 1: add = a; break;
        case 2: add = b; break;
        case 3: add = (a + b) / 2; break;
        case 4: { int e = a + b - c, ea = abs(e - a), eb = abs(e - b), ec = abs(e - c); add = ea <= eb && ea <= ec ? a : eb <= ec ? b : c; break; }
        default: goto bad;
        }
        p[x] = (uint8_t)(p[x] + add);
      }
      prev = p;
      for (uint32_t x = 0; x < pw[i]; x++) {
        int v[4] = {0, 0, 0, 255};
        for (int k = 0; k < ch; k++) {
          size_t bit = (size_t)x * (size_t)bpp + (size_t)k * (size_t)depth;
          v[k] = depth == 16 ? p[bit / 8] << 8 | p[bit / 8 + 1] : depth == 8 ? p[bit / 8] : (p[bit / 8] >> (8 - depth - (int)(bit & 7))) & ((1 << depth) - 1);
        }
        uint32_t c;
        if (type == 3) c = over_white(pal[v[0]][0], pal[v[0]][1], pal[v[0]][2], pal[v[0]][3]);
        else {
          bool gray = ch < 3, clear = key[0] == v[0] && (gray || (key[1] == v[1] && key[2] == v[2]));
          int max = (1 << depth) - 1, al = ch == 4 ? v[3] : ch == 2 ? v[1] : max;
          if (clear && ch != 2 && ch != 4) al = 0;
          c = over_white((uint32_t)(v[0] * 255 / max), (uint32_t)(v[gray ? 0 : 1] * 255 / max), (uint32_t)(v[gray ? 0 : 2] * 255 / max), (uint32_t)(al * 255 / max));
        }
        if (lace) out[((size_t)PASS[i][1] + (size_t)y * PASS[i][3]) * W + PASS[i][0] + (size_t)x * PASS[i][2]] = c;
        else out[(size_t)y * W + x] = c;
      }
    }
  }
  free(z); free(raw);
  *w = (int)W; *h = (int)H;
  return out;
bad:
  free(z); free(raw); free(out);
  return NULL;
}

/* ---------- BMP ---------- */
static uint32_t *dib(const uint8_t *d, size_t len, size_t pixels, int *w, int *h) { /* d começa no cabeçalho da imagem; pixels: onde eles começam, ou 0 = logo depois dele */
  if (len < 40) return NULL;
  uint32_t head = le32(d), comp = le32(d + 16), used = le32(d + 32);
  int32_t W = (int32_t)le32(d + 4), H = (int32_t)le32(d + 8);
  int bpp = (int)le16(d + 14);
  bool down = H < 0;
  if (down) H = H == INT32_MIN ? 0 : -H;
  if (head < 40 || head > len || !size_ok(W, H) || !(comp == 0 || (comp == 3 && (bpp == 16 || bpp == 32)))) return NULL;
  if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) return NULL;
  uint32_t mask[3] = {0x7C00, 0x3E0, 0x1F};
  if (bpp == 32) { mask[0] = 0xFF0000; mask[1] = 0xFF00; mask[2] = 0xFF; }
  size_t after = head;
  if (comp == 3) {
    if (len < 52) return NULL;
    for (int i = 0; i < 3; i++) mask[i] = le32(d + 40 + 4 * i);
    if (head == 40) after += 12;
  }
  const uint8_t *pal = d + after;
  uint32_t np = bpp > 8 ? 0 : used && used <= 1u << bpp ? used : 1u << bpp;
  if (after > len || np * 4u > len - after) return NULL;
  if (!pixels) pixels = after + (np ? np : used <= 256 ? used : 0) * 4u;
  size_t stride = ((size_t)W * (size_t)bpp + 31) / 32 * 4;
  if (pixels > len || stride * (size_t)H > len - pixels) return NULL;
  int shift[3] = {0}, max[3] = {1, 1, 1};
  for (int i = 0; i < 3; i++) if (mask[i]) { while (!(mask[i] >> shift[i] & 1)) shift[i]++; uint32_t m = mask[i] >> shift[i]; if (m > 0xFFFF) return NULL; max[i] = (int)m; }
  uint32_t *out = malloc((size_t)W * (size_t)H * 4);
  if (!out) return NULL;
  for (int y = 0; y < H; y++) {
    const uint8_t *p = d + pixels + stride * (size_t)(down ? y : H - 1 - y);
    for (int x = 0; x < W; x++) {
      uint32_t r, g, b;
      if (bpp == 24) { b = p[3 * x]; g = p[3 * x + 1]; r = p[3 * x + 2]; }
      else if (bpp > 8) {
        uint32_t v = bpp == 16 ? le16(p + 2 * x) : le32(p + 4 * x);
        r = (v & mask[0]) >> shift[0]; g = (v & mask[1]) >> shift[1]; b = (v & mask[2]) >> shift[2];
        r = r * 255u / (uint32_t)max[0]; g = g * 255u / (uint32_t)max[1]; b = b * 255u / (uint32_t)max[2];
      } else {
        uint32_t i = (uint32_t)p[x * bpp / 8] >> (8 - bpp - (x * bpp & 7)) & ((1u << bpp) - 1);
        if (i >= np) i = 0;
        b = pal[4 * i]; g = pal[4 * i + 1]; r = pal[4 * i + 2];
      }
      out[(size_t)y * (size_t)W + (size_t)x] = r | g << 8 | b << 16 | 0xFF000000u;
    }
  }
  *w = W; *h = H;
  return out;
}

/* ---------- JPEG ---------- */
typedef struct { uint8_t len[17], sym[256]; int first[17], at[17]; bool ok; } JHuff;
typedef struct { int id, hs, vs, tq, dc, ac, pred, bw, bh; int16_t *coef; uint8_t *px; } JComp; /* bw, bh: em blocos, já arredondados para o MCU inteiro */
typedef struct {
  const uint8_t *d; size_t n, at;
  uint32_t bits; int have, eobrun, restart;
  uint16_t q[4][64];
  JHuff dc[4], ac[4];
  JComp c[4]; int nc, w, h, hm, vm, mw, mh;
  bool prog, bad;
} Jpeg;
static const uint8_t ZIG[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
                                35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

static int jbit(Jpeg *j) {
  if (!j->have) {
    uint32_t v = 0; /* depois do fim dos dados vêm zeros: um arquivo cortado ainda mostra o que tem */
    if (j->at < j->n) {
      v = j->d[j->at];
      if (v != 0xFF) j->at++;
      else if (j->at + 1 < j->n && j->d[j->at + 1] == 0) j->at += 2;
      else v = 0; /* um marcador: fica para quem lê os segmentos */
    }
    j->bits = v; j->have = 8;
  }
  return (int)(j->bits >> --j->have & 1);
}
static int jbits(Jpeg *j, int k) { int v = 0; while (k--) v = v << 1 | jbit(j); return v; }
static int jext(Jpeg *j, int k) { if (!k) return 0; int v = jbits(j, k); return v < 1 << (k - 1) ? v - (1 << k) + 1 : v; }
static int jsym(Jpeg *j, const JHuff *h) {
  int code = 0;
  for (int i = 1; i <= 16; i++) {
    code = code << 1 | jbit(j);
    if (code - h->first[i] < h->len[i]) return h->sym[h->at[i] + code - h->first[i]];
  }
  j->bad = true;
  return 0;
}
static bool jhuff(Jpeg *j, const uint8_t *p, size_t k) {
  while (k >= 17) {
    int total = 0, code = 0;
    if ((p[0] & 15) > 3 || p[0] >> 4 > 1) return false;
    JHuff *h = &(p[0] >> 4 ? j->ac : j->dc)[p[0] & 15];
    for (int i = 1; i <= 16; i++) { h->len[i] = p[i]; h->first[i] = code; h->at[i] = total; total += p[i]; code = (code + p[i]) << 1; }
    if (total > 256 || (size_t)total > k - 17) return false;
    memcpy(h->sym, p + 17, (size_t)total); h->ok = true;
    p += 17 + total; k -= 17 + (size_t)total;
  }
  return true;
}
static void jblock(Jpeg *j, JComp *c, int16_t *b, int ss, int se, int ah, int al) { /* um bloco de uma passagem (T.81, F.2 e G.1): na base é uma só, de 0 a 63 */
  int k = ss;
  if (!ss) {
    if (!ah) { int t = jsym(j, &j->dc[c->dc]); if (t > 15) { j->bad = true; return; } c->pred = (int16_t)(c->pred + jext(j, t)); b[0] = (int16_t)(c->pred * (1 << al)); }
    else if (jbit(j)) b[0] = (int16_t)(b[0] | 1 << al);
    k = 1;
    if (j->prog || !se) return;
  }
  const JHuff *h = &j->ac[c->ac];
  if (!ah) {
    if (j->eobrun) { j->eobrun--; return; }
    while (k <= se && !j->bad) {
      int rs = jsym(j, h), r = rs >> 4, s = rs & 15;
      if (!s) {
        if (r < 15) { if (r && j->prog) j->eobrun = (1 << r) - 1 + jbits(j, r); return; }
        k += 16; continue;
      }
      if ((k += r) > 63) { j->bad = true; return; }
      b[ZIG[k++]] = (int16_t)(jext(j, s) * (1 << al));
    }
    return;
  }
  int one = 1 << al; /* refinamento: um bit a mais para os que já existem, e os novos entram onde a corrida de zeros manda */
  if (!j->eobrun) {
    while (k <= se && !j->bad) {
      int rs = jsym(j, h), r = rs >> 4, v = 0;
      if (rs & 15) v = jbit(j) ? one : -one;
      else if (r < 15) { j->eobrun = (1 << r) + (r ? jbits(j, r) : 0); break; }
      for (; k <= se; k++) {
        int16_t *p = &b[ZIG[k]];
        if (*p) { if (jbit(j) && !(*p & one)) *p = (int16_t)(*p + (*p > 0 ? one : -one)); }
        else if (!r--) { if (v) *p = (int16_t)v; k++; break; }
      }
    }
  }
  if (j->eobrun) {
    for (; k <= se; k++) { int16_t *p = &b[ZIG[k]]; if (*p && jbit(j) && !(*p & one)) *p = (int16_t)(*p + (*p > 0 ? one : -one)); }
    j->eobrun--;
  }
}
static bool jscan(Jpeg *j, const uint8_t *p, size_t k) {
  int n = k ? p[0] : 0;
  JComp *c[4];
  if (n < 1 || n > j->nc || k < (size_t)(4 + 2 * n)) return false;
  for (int i = 0; i < n; i++) {
    c[i] = NULL;
    for (int m = 0; m < j->nc; m++) if (j->c[m].id == p[1 + 2 * i]) c[i] = &j->c[m];
    if (!c[i] || (p[2 + 2 * i] & 15) > 3 || p[2 + 2 * i] >> 4 > 3) return false;
    c[i]->dc = p[2 + 2 * i] >> 4; c[i]->ac = p[2 + 2 * i] & 15;
  }
  int ss = p[1 + 2 * n], se = p[2 + 2 * n], ah = p[3 + 2 * n] >> 4, al = p[3 + 2 * n] & 15;
  if (!j->prog) { ss = 0; se = 63; ah = al = 0; }
  if (ss > se || se > 63 || al > 13 || (ss && n > 1)) return false;
  for (int i = 0; i < n; i++) if ((!ss && !ah && !j->dc[c[i]->dc].ok) || (se && !j->ac[c[i]->ac].ok)) return false;
  j->have = 0; j->eobrun = 0;
  for (int i = 0; i < n; i++) c[i]->pred = 0;
  /* com um componente só a passagem anda pelos blocos dele, sem os que completam o MCU */
  int mw = j->mw, mh = j->mh;
  if (n == 1) { mw = ((j->w * c[0]->hs + j->hm - 1) / j->hm + 7) / 8; mh = ((j->h * c[0]->vs + j->vm - 1) / j->vm + 7) / 8; }
  for (int m = 0, left = j->restart; m < mw * mh; m++) {
    if (j->restart && !left--) {
      j->have = 0; j->eobrun = 0;
      for (int i = 0; i < n; i++) c[i]->pred = 0;
      while (j->at + 1 < j->n && !(j->d[j->at] == 0xFF && j->d[j->at + 1] && j->d[j->at + 1] != 0xFF)) j->at++;
      if (j->at + 1 >= j->n || (j->d[j->at + 1] & 0xF8) != 0xD0) return true;
      j->at += 2; left = j->restart - 1;
    }
    for (int i = 0; i < n; i++) {
      int bh = n == 1 ? 1 : c[i]->hs, bv = n == 1 ? 1 : c[i]->vs;
      for (int y = 0; y < bv; y++) for (int x = 0; x < bh; x++) jblock(j, c[i], c[i]->coef + 64 * ((size_t)(m / mw * bv + y) * (size_t)c[i]->bw + (size_t)(m % mw * bh + x)), ss, se, ah, al);
    }
    if (j->bad || (j->at + 1 >= j->n && !j->have)) { j->bad = false; return true; } /* cortado: fica o que já veio */
  }
  return true;
}
static void jidct(JComp *c, const uint16_t *q) { /* a transformada inversa direta, separada em linhas e colunas */
  float cs[8][8];
  for (int x = 0; x < 8; x++) for (int u = 0; u < 8; u++) cs[x][u] = (float)((u ? 0.5 : 0.35355339059327373) * cos((2 * x + 1) * u * 3.14159265358979323846 / 16));
  for (int by = 0; by < c->bh; by++) for (int bx = 0; bx < c->bw; bx++) {
    const int16_t *b = c->coef + 64 * ((size_t)by * (size_t)c->bw + (size_t)bx);
    float t[64], f[64];
    for (int i = 0; i < 64; i++) f[i] = (float)b[i] * q[i];
    for (int v = 0; v < 8; v++) for (int x = 0; x < 8; x++) { float s = 0; for (int u = 0; u < 8; u++) s += cs[x][u] * f[8 * v + u]; t[8 * v + x] = s; }
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
      float s = 128.5f;
      for (int v = 0; v < 8; v++) s += cs[y][v] * t[8 * v + x];
      c->px[(size_t)(by * 8 + y) * (size_t)(c->bw * 8) + (size_t)(bx * 8 + x)] = s < 0 ? 0 : s > 255 ? 255 : (uint8_t)s;
    }
  }
}
static uint8_t clamp(float v) { return v < 0 ? 0 : v > 254.5f ? 255 : (uint8_t)(v + 0.5f); }
static uint32_t *jpeg(const uint8_t *d, size_t len, int *w, int *h) {
  Jpeg *j = calloc(1, sizeof *j);
  uint32_t *out = NULL;
  int adobe = -1, scans = 0;
  if (!j) return NULL;
  j->d = d; j->n = len; j->at = 2;
  while (j->at + 4 <= len) {
    if (d[j->at] != 0xFF) { j->at++; continue; }
    int m = d[j->at + 1];
    if (m == 0xFF) { j->at++; continue; }
    if (!m || m == 1 || (m >= 0xD0 && m <= 0xD8)) { j->at += 2; continue; }
    if (m == 0xD9) break;
    size_t k = (size_t)d[j->at + 2] << 8 | d[j->at + 3];
    if (k < 2 || k > len - j->at - 2) break;
    const uint8_t *p = d + j->at + 4;
    j->at += 2 + k; k -= 2;
    if (m == 0xDB) {
      while (k >= 65) {
        int wide = p[0] >> 4, sz = wide ? 129 : 65;
        if ((p[0] & 15) > 3 || k < (size_t)sz) goto done;
        for (int i = 0; i < 64; i++) j->q[p[0] & 15][ZIG[i]] = wide ? (uint16_t)(p[1 + 2 * i] << 8 | p[2 + 2 * i]) : p[1 + i];
        p += sz; k -= (size_t)sz;
      }
    } else if (m == 0xC4) { if (!jhuff(j, p, k)) goto done; }
    else if (m == 0xDD) { if (k >= 2) j->restart = p[0] << 8 | p[1]; }
    else if (m == 0xEE) { if (k >= 12 && !memcmp(p, "Adobe", 5)) adobe = p[11]; }
    else if (m == 0xC0 || m == 0xC1 || m == 0xC2) {
      if (j->nc || k < 6 || p[0] != 8) goto done;
      j->prog = m == 0xC2; j->h = p[1] << 8 | p[2]; j->w = p[3] << 8 | p[4];
      int nc = p[5];
      if (!size_ok(j->w, j->h) || (nc != 1 && nc != 3 && nc != 4) || k < (size_t)(6 + 3 * nc)) goto done;
      j->hm = j->vm = 1;
      for (int i = 0; i < nc; i++) {
        JComp *c = &j->c[i];
        c->id = p[6 + 3 * i]; c->hs = p[7 + 3 * i] >> 4; c->vs = p[7 + 3 * i] & 15; c->tq = p[8 + 3 * i];
        if (c->hs < 1 || c->hs > 4 || c->vs < 1 || c->vs > 4 || c->tq > 3) goto done;
        if (nc == 1) c->hs = c->vs = 1;
        if (c->hs > j->hm) j->hm = c->hs;
        if (c->vs > j->vm) j->vm = c->vs;
      }
      j->mw = (j->w + 8 * j->hm - 1) / (8 * j->hm); j->mh = (j->h + 8 * j->vm - 1) / (8 * j->vm);
      j->nc = nc;
      for (int i = 0; i < nc; i++) {
        JComp *c = &j->c[i];
        c->bw = j->mw * c->hs; c->bh = j->mh * c->vs;
        c->coef = calloc((size_t)c->bw * (size_t)c->bh, 64 * sizeof(int16_t)); c->px = malloc((size_t)c->bw * (size_t)c->bh * 64);
        if (!c->coef || !c->px) goto done;
      }
    } else if (m > 0xC2 && m < 0xD0 && m != 0xC8 && m != 0xCC) goto done; /* sem perdas, hierárquico ou aritmético */
    else if (m == 0xDA) { if (!j->nc || ++scans > 200 || !jscan(j, p, k)) goto done; }
  }
  if (!scans || !(out = malloc((size_t)j->w * (size_t)j->h * 4))) goto done;
  for (int i = 0; i < j->nc; i++) jidct(&j->c[i], j->q[j->c[i].tq]);
  bool rgb = j->nc == 3 && (adobe == 0 || (adobe < 0 && j->c[0].id == 'R' && j->c[1].id == 'G' && j->c[2].id == 'B'));
  for (int y = 0; y < j->h; y++) for (int x = 0; x < j->w; x++) {
    float v[4] = {0, 128, 128, 255};
    for (int i = 0; i < j->nc; i++) { JComp *c = &j->c[i]; v[i] = c->px[(size_t)(y * c->vs / j->vm) * (size_t)(c->bw * 8) + (size_t)(x * c->hs / j->hm)]; }
    float r = v[0], g = v[1], b = v[2];
    if (j->nc == 1) g = b = r;
    else if (!rgb && !(j->nc == 4 && adobe != 2)) { r = v[0] + 1.402f * (v[2] - 128); g = v[0] - 0.344136f * (v[1] - 128) - 0.714136f * (v[2] - 128); b = v[0] + 1.772f * (v[1] - 128); }
    if (j->nc == 4) { r = clamp(r) * v[3] / 255; g = clamp(g) * v[3] / 255; b = clamp(b) * v[3] / 255; } /* CMYK do Adobe: guardado invertido */
    out[(size_t)y * (size_t)j->w + (size_t)x] = clamp(r) | (uint32_t)clamp(g) << 8 | (uint32_t)clamp(b) << 16 | 0xFF000000u;
  }
  *w = j->w; *h = j->h;
done:
  for (int i = 0; i < 4; i++) { free(j->c[i].coef); free(j->c[i].px); }
  free(j);
  return out;
}

uint32_t *picture_dib(const uint8_t *d, size_t len, int *w, int *h) { return dib(d, len, 0, w, h); }
uint32_t *picture_decode(const uint8_t *d, size_t len, int *w, int *h) {
  if (len >= 8 && !memcmp(d, "\x89PNG\r\n\x1A\n", 8)) return png(d, len, w, h);
  if (len >= 4 && d[0] == 0xFF && d[1] == 0xD8) return jpeg(d, len, w, h);
  if (len >= 54 && d[0] == 'B' && d[1] == 'M') return le32(d + 10) < 54 ? NULL : dib(d + 14, len - 14, le32(d + 10) - 14, w, h);
  return NULL;
}
uint32_t *picture_load(const char *path, int *w, int *h) {
  FILE *f = fopen(path, "rb");
  uint32_t *out = NULL;
  if (!f) return NULL;
  long n = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
  uint8_t *d = n > 0 && n <= FILE_MAX ? malloc((size_t)n) : NULL;
  if (d && !fseek(f, 0, SEEK_SET) && fread(d, 1, (size_t)n, f) == (size_t)n) out = picture_decode(d, (size_t)n, w, h);
  free(d); fclose(f);
  return out;
}

#ifdef _WIN32
uint32_t *picture_clipboard(int *w, int *h) {
  uint32_t *out = NULL;
  if (!OpenClipboard(NULL)) return NULL;
  HANDLE m = GetClipboardData(CF_DIB); /* o Windows converte para este formato o que o outro programa copiou como bitmap */
  const uint8_t *d = m ? GlobalLock(m) : NULL;
  if (d) { out = picture_dib(d, GlobalSize(m), w, h); GlobalUnlock(m); }
  if (!out && (m = GetClipboardData(CF_HDROP))) {
    wchar_t name[1024];
    char path[4096];
    if (DragQueryFileW(m, 0, name, 1024) && WideCharToMultiByte(CP_UTF8, 0, name, -1, path, sizeof path, NULL, NULL)) out = picture_load(path, w, h);
  }
  CloseClipboard();
  return out;
}
#else
uint32_t *picture_clipboard(int *w, int *h) { (void)w; (void)h; return NULL; }
#endif

/* ---------- achar um QR Code ----------
 * Os três cantos marcados do código têm, em qualquer linha que passe pelo meio deles, faixas escura, clara, escura, clara e escura nas proporções 1:1:3:1:1. Cada marca achada numa linha é conferida na
 * vertical; as que batem se juntam, e três delas têm de formar os cantos de um quadrado. */
enum { MARKS_MAX = 64 };
typedef struct { float x, y, u; int hits; } Mark;
typedef struct { const uint8_t *lum; int w, h, cut; } Gray;
static bool dark(const Gray *g, int x, int y) { return g->lum[(size_t)y * (size_t)g->w + (size_t)x] < g->cut; }
static bool ratio(const int r[5], float *unit) {
  int sum = r[0] + r[1] + r[2] + r[3] + r[4];
  float u = (float)sum / 7, slack = u * 0.55f + 0.5f;
  if (sum < 7) return false;
  for (int i = 0; i < 5; i++) { float want = i == 2 ? 3 * u : u; if (fabsf((float)r[i] - want) > (i == 2 ? 1.6f * slack : slack)) return false; }
  *unit = u;
  return true;
}
static bool across(const Gray *g, int x, int y, int dx, int dy, float *mid, float *unit) { /* a partir de um ponto do miolo escuro, mede as cinco faixas nos dois sentidos */
  int r[5] = {0}, px = x, py = y, back;
  if (!dark(g, x, y)) return false;
#define RUN(k, isdark, sx, sy) while (px >= 0 && py >= 0 && px < g->w && py < g->h && dark(g, px, py) == (isdark)) { r[k]++; px += (sx); py += (sy); }
  RUN(2, true, -dx, -dy) back = r[2];
  RUN(1, false, -dx, -dy) RUN(0, true, -dx, -dy)
  px = x + dx; py = y + dy;
  RUN(2, true, dx, dy) RUN(3, false, dx, dy) RUN(4, true, dx, dy)
#undef RUN
  *mid = (float)(dx ? x : y) - (float)back + 1 + (float)r[2] / 2;
  return ratio(r, unit);
}
static void add_mark(Mark *m, int *n, float x, float y, float u) {
  for (int i = 0; i < *n; i++)
    if (fabsf(m[i].x - x) < 2 * u && fabsf(m[i].y - y) < 2 * u && fabsf(m[i].u - u) < 0.5f * u) {
      float k = (float)m[i].hits;
      m[i].x = (m[i].x * k + x) / (k + 1); m[i].y = (m[i].y * k + y) / (k + 1); m[i].u = (m[i].u * k + u) / (k + 1); m[i].hits++;
      return;
    }
  if (*n < MARKS_MAX) m[(*n)++] = (Mark){x, y, u, 1};
}
static bool solid(const Mark *m) { return m->hits >= 2 && (float)m->hits >= 0.8f * m->u; } /* o miolo de uma marca tem três unidades de altura: muitas linhas passam por ele */
static bool square_of(const Mark *m, int n, float box[4], int *modules) {
  float best = 0.30f;
  for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) for (int c = b + 1; c < n; c++) { /* a é o canto entre os outros dois */
    if (a == b || a == c || !solid(&m[a]) || !solid(&m[b]) || !solid(&m[c])) continue;
    float ux = m[b].x - m[a].x, uy = m[b].y - m[a].y, vx = m[c].x - m[a].x, vy = m[c].y - m[a].y, lu = hypotf(ux, uy), lv = hypotf(vx, vy), u = (m[a].u + m[b].u + m[c].u) / 3;
    if (lu < 12 * u || lv < 12 * u) continue;
    float off = fabsf(lu - lv) / (lu > lv ? lu : lv) + fabsf(ux * vx + uy * vy) / (lu * lv) + (fabsf(m[a].u - u) + fabsf(m[b].u - u) + fabsf(m[c].u - u)) / (3 * u);
    off += 24 * u / (lu + lv) / 10; /* entre dois quadrados igualmente bons, o maior: dentro do código, um desenho pode imitar uma marca */
    if (off >= best) continue;
    float turn = (fabsf(ux) + fabsf(uy)) / lu; /* 1 com o código reto; a marca vista de lado ocupa mais da linha, e a unidade medida nela cresce igual */
    int k = (int)lroundf((lu + lv) / 2 / (u / turn)) + 7;
    k = 17 + 4 * (int)lroundf((float)(k - 17) / 4);
    if (k < 21 || k > 177) continue;
    float side = (lu + lv) / 2 / (float)(k - 7), pad = 3.5f * side * turn, dx = m[b].x + m[c].x - m[a].x, dy = m[b].y + m[c].y - m[a].y;
    best = off; *modules = k;
    box[0] = fminf(fminf(m[a].x, m[b].x), fminf(m[c].x, dx)) - pad; box[2] = fmaxf(fmaxf(m[a].x, m[b].x), fmaxf(m[c].x, dx)) + pad;
    box[1] = fminf(fminf(m[a].y, m[b].y), fminf(m[c].y, dy)) - pad; box[3] = fmaxf(fmaxf(m[a].y, m[b].y), fmaxf(m[c].y, dy)) + pad;
  }
  return best < 0.30f;
}
static int otsu(const uint8_t *l, size_t n) { /* o corte que melhor separa o claro do escuro */
  double hist[256] = {0}, all = 0, below = 0, count = 0, top = -1;
  int at = 128;
  for (size_t i = 0; i < n; i++) hist[l[i]]++;
  for (int i = 0; i < 256; i++) all += i * hist[i];
  for (int i = 0; i < 255; i++) {
    count += hist[i]; below += i * hist[i];
    if (count < 1 || count >= (double)n) continue;
    double d = below / count - (all - below) / ((double)n - count), v = count * ((double)n - count) * d * d;
    if (v > top) { top = v; at = i + 1; }
  }
  return at;
}
bool picture_code(const uint32_t *rgba, int w, int h, float *x0, float *y0, float *x1, float *y1, int *modules) {
  size_t n = (size_t)w * (size_t)h;
  uint8_t *lum = w > 0 && h > 0 ? malloc(n) : NULL;
  if (!lum) return false;
  for (size_t i = 0; i < n; i++) { uint32_t c = rgba[i]; lum[i] = (uint8_t)((77 * (c & 255) + 150 * (c >> 8 & 255) + 29 * (c >> 16 & 255)) >> 8); }
  int cuts[2] = {128, otsu(lum, n)};
  float box[4] = {0};
  bool found = false;
  for (int t = 0; t < 2 && !found; t++) {
    Gray g = {lum, w, h, cuts[t]};
    Mark m[MARKS_MAX];
    int count = 0;
    for (int y = 0; y < h; y++) {
      int r[5] = {0}; /* as cinco últimas faixas, a última é a que está crescendo; as de índice par são escuras quando r[4] é escura */
      bool was = false;
      for (int x = 0; x <= w; x++) {
        bool now = x < w && dark(&g, x, y);
        if (x < w && now == was) { r[4]++; continue; }
        float u, mx, my, uy, ux;
        if (was && r[0] && ratio(r, &u)) {
          int cx = x - r[4] - r[3] - (r[2] + 1) / 2;
          if (across(&g, cx, y, 0, 1, &my, &uy) && across(&g, cx, (int)my, 1, 0, &mx, &ux) && fabsf(ux - uy) < 0.5f * ux) add_mark(m, &count, mx, my, (ux + uy) / 2);
        }
        memmove(r, r + 1, 4 * sizeof *r); r[4] = 1; was = now;
      }
    }
    found = square_of(m, count, box, modules);
  }
  free(lum);
  if (found) { *x0 = box[0]; *y0 = box[1]; *x1 = box[2]; *y1 = box[3]; }
  return found;
}
