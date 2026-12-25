/* MD5 (RFC 1321), HMAC (RFC 2104) e RC4. Servem só para conversar com os jogos, que exigem estas contas; não protegem nada aqui. */
#include <string.h>

#include "digest.h"

static uint32_t rol(uint32_t v, int s) { return v << s | v >> (32 - s); }
typedef struct { uint32_t h[4]; uint64_t len; uint8_t b[64]; } Md5;

static void block(Md5 *m, const uint8_t *p) {
  static const uint8_t S[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
  static const uint32_t K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
  uint32_t w[16], a = m->h[0], b = m->h[1], c = m->h[2], d = m->h[3];
  for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] | (uint32_t)p[4 * i + 1] << 8 | (uint32_t)p[4 * i + 2] << 16 | (uint32_t)p[4 * i + 3] << 24;
  for (int i = 0; i < 64; i++) {
    uint32_t f; int g;
    switch (i / 16) {
    case 0: f = (b & c) | (~b & d); g = i; break;
    case 1: f = (d & b) | (~d & c); g = (5 * i + 1) & 15; break;
    case 2: f = b ^ c ^ d; g = (3 * i + 5) & 15; break;
    default: f = c ^ (b | ~d); g = (7 * i) & 15; break;
    }
    uint32_t t = d;
    d = c; c = b; b += rol(a + f + K[i] + w[g], S[i / 16][i & 3]); a = t;
  }
  m->h[0] += a; m->h[1] += b; m->h[2] += c; m->h[3] += d;
}
static void start(Md5 *m) { m->h[0] = 0x67452301; m->h[1] = 0xefcdab89; m->h[2] = 0x98badcfe; m->h[3] = 0x10325476; m->len = 0; }
static void add(Md5 *m, const void *d, uint32_t n) {
  const uint8_t *p = d;
  while (n) {
    uint32_t at = (uint32_t)(m->len & 63), k = 64 - at < n ? 64 - at : n;
    memcpy(m->b + at, p, k);
    m->len += k; p += k; n -= k;
    if (at + k == 64) block(m, m->b);
  }
}
static void end(Md5 *m, uint8_t out[16]) {
  static const uint8_t PAD[64] = {0x80};
  uint64_t bits = m->len * 8;
  uint8_t l[8];
  for (int i = 0; i < 8; i++) l[i] = (uint8_t)(bits >> (8 * i));
  add(m, PAD, 1 + (uint32_t)((119 - (m->len & 63)) & 63));
  add(m, l, 8);
  for (int i = 0; i < 16; i++) out[i] = (uint8_t)(m->h[i / 4] >> (8 * (i & 3)));
}

void md5(const void *d, uint32_t n, uint8_t out[16]) { Md5 m; start(&m); add(&m, d, n); end(&m, out); }

void hmac_md5(const uint8_t key[16], const Piece *p, int pieces, uint8_t out[16]) {
  uint8_t in[64], ou[64], h[16];
  memset(in, 0x36, 64); memset(ou, 0x5C, 64);
  for (int i = 0; i < 16; i++) { in[i] ^= key[i]; ou[i] ^= key[i]; }
  Md5 m;
  start(&m); add(&m, in, 64);
  for (int i = 0; i < pieces; i++) add(&m, p[i].d, p[i].n);
  end(&m, h);
  start(&m); add(&m, ou, 64); add(&m, h, 16); end(&m, out);
}

void rc4_init(Rc4 *r, const void *key, uint32_t n) {
  const uint8_t *k = key;
  for (int i = 0; i < 256; i++) r->s[i] = (uint8_t)i;
  uint8_t j = 0;
  for (int i = 0; i < 256; i++) { uint8_t t = r->s[i]; j = (uint8_t)(j + t + k[(uint32_t)i % n]); r->s[i] = r->s[j]; r->s[j] = t; }
  r->i = r->j = 0;
}
void rc4_run(Rc4 *r, uint8_t *d, uint32_t n) {
  while (n--) {
    uint8_t a = r->s[++r->i];
    r->j = (uint8_t)(r->j + a);
    uint8_t b = r->s[r->j];
    r->s[r->i] = b; r->s[r->j] = a;
    *d++ ^= r->s[(uint8_t)(a + b)];
  }
}

static uint32_t ror(uint32_t x, int k) { return x >> k | x << (32 - k); }
static void sha_block(uint32_t h[8], const uint8_t *p) {
  static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
  uint32_t w[64], v[8];
  for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
  for (int i = 16; i < 64; i++) w[i] = w[i - 16] + w[i - 7] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3) + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10);
  memcpy(v, h, sizeof v);
  for (int i = 0; i < 64; i++) {
    uint32_t a = v[7] + (ror(v[4], 6) ^ ror(v[4], 11) ^ ror(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
    uint32_t b = (ror(v[0], 2) ^ ror(v[0], 13) ^ ror(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
    memmove(v + 1, v, 28);
    v[4] += a; v[0] = a + b;
  }
  for (int i = 0; i < 8; i++) h[i] += v[i];
}
void sha256(const void *d, size_t n, uint8_t out[32]) {
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  const uint8_t *p = d;
  uint8_t tail[128] = {0};
  size_t left = n;
  for (; left >= 64; left -= 64, p += 64) sha_block(h, p);
  if (left) memcpy(tail, p, left);
  tail[left] = 0x80;
  size_t end = left < 56 ? 64 : 128;
  for (int i = 0; i < 8; i++) tail[end - 1 - (size_t)i] = (uint8_t)((uint64_t)n * 8 >> (8 * i));
  for (size_t i = 0; i < end; i += 64) sha_block(h, tail + i);
  for (int i = 0; i < 32; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
}

/* a multiplicação de Montgomery: o = a·b·2^-2048 mod n */
static void mont(uint32_t o[64], const uint32_t a[64], const uint32_t b[64], const uint32_t n[64], uint32_t inv) {
  uint32_t t[66] = {0};
  for (int i = 0; i < 64; i++) {
    uint64_t c = 0;
    for (int j = 0; j < 64; j++) { c += (uint64_t)a[j] * b[i] + t[j]; t[j] = (uint32_t)c; c >>= 32; }
    c += t[64]; t[64] = (uint32_t)c; t[65] = (uint32_t)(c >> 32);
    uint32_t m = t[0] * inv;
    c = ((uint64_t)m * n[0] + t[0]) >> 32;
    for (int j = 1; j < 64; j++) { c += (uint64_t)m * n[j] + t[j]; t[j - 1] = (uint32_t)c; c >>= 32; }
    c += t[64]; t[63] = (uint32_t)c; t[64] = t[65] + (uint32_t)(c >> 32);
  }
  uint32_t s[64];
  int64_t k = 0;
  for (int i = 0; i < 64; i++) { k += (int64_t)t[i] - n[i]; s[i] = (uint32_t)k; k >>= 32; }
  memcpy(o, (int64_t)t[64] + k >= 0 ? s : t, 256);
}
void rsa_sign(const uint32_t n[64], const uint32_t d[64], const uint8_t hash[32], uint8_t out[256]) {
  static const uint8_t head[19] = {0x30, 0x31, 0x30, 0x0D, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20};
  uint8_t m[256];
  memset(m, 0xFF, sizeof m);
  m[0] = 0; m[1] = 1; m[204] = 0;
  memcpy(m + 205, head, 19); memcpy(m + 224, hash, 32);
  uint32_t inv = 1, r[64] = {1}, x[64], one[64] = {1};
  for (int i = 0; i < 5; i++) inv *= 2 - n[0] * inv;
  inv = 0 - inv;
  for (int i = 0; i < 4096; i++) { /* r = 2^4096 mod n, dobrando */
    uint32_t top = r[63] >> 31;
    for (int j = 63; j > 0; j--) r[j] = r[j] << 1 | r[j - 1] >> 31;
    r[0] <<= 1;
    uint32_t s[64];
    int64_t k = 0;
    for (int j = 0; j < 64; j++) { k += (int64_t)r[j] - n[j]; s[j] = (uint32_t)k; k >>= 32; }
    if (top || k >= 0) memcpy(r, s, sizeof r);
  }
  for (int i = 0; i < 64; i++) { const uint8_t *q = m + 252 - i * 4; x[i] = (uint32_t)q[0] << 24 | (uint32_t)q[1] << 16 | (uint32_t)q[2] << 8 | q[3]; }
  uint32_t base[64], acc[64];
  mont(base, x, r, n, inv);
  mont(acc, one, r, n, inv);
  for (int i = 2047; i >= 0; i--) {
    mont(acc, acc, acc, n, inv);
    if (d[i / 32] >> (i % 32) & 1) mont(acc, acc, base, n, inv);
  }
  mont(acc, acc, one, n, inv);
  for (int i = 0; i < 64; i++) { uint8_t *q = out + 252 - i * 4; q[0] = (uint8_t)(acc[i] >> 24); q[1] = (uint8_t)(acc[i] >> 16); q[2] = (uint8_t)(acc[i] >> 8); q[3] = (uint8_t)acc[i]; }
}
