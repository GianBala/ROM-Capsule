#include "hash.h"

#include <string.h>

static uint32_t rol(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
static uint32_t ror(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static void put_be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void put_be64(uint8_t *p, uint64_t v) { put_be32(p, (uint32_t)(v >> 32)); put_be32(p + 4, (uint32_t)v); }

/* ---------------- SHA-1 ---------------- */
static void sha1_block(uint32_t h[5], const uint8_t *b) {
  uint32_t w[80];
  for (int i = 0; i < 16; i++) w[i] = be32(b + 4 * i);
  for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
  uint32_t a = h[0], bb = h[1], c = h[2], d = h[3], e = h[4];
  for (int i = 0; i < 80; i++) {
    uint32_t f, k;
    if (i < 20) { f = (bb & c) | (~bb & d); k = 0x5A827999u; }
    else if (i < 40) { f = bb ^ c ^ d; k = 0x6ED9EBA1u; }
    else if (i < 60) { f = (bb & c) | (bb & d) | (c & d); k = 0x8F1BBCDCu; }
    else { f = bb ^ c ^ d; k = 0xCA62C1D6u; }
    uint32_t t = rol(a, 5) + f + e + k + w[i];
    e = d; d = c; c = rol(bb, 30); bb = a; a = t;
  }
  h[0] += a; h[1] += bb; h[2] += c; h[3] += d; h[4] += e;
}

void pkn_sha1_init(PknSha1 *c) {
  c->h[0] = 0x67452301u; c->h[1] = 0xEFCDAB89u; c->h[2] = 0x98BADCFEu; c->h[3] = 0x10325476u; c->h[4] = 0xC3D2E1F0u;
  c->len = 0;
}

void pkn_sha1_update(PknSha1 *c, const void *data, size_t n) {
  const uint8_t *p = data;
  size_t used = (size_t)(c->len & 63);
  c->len += n;
  if (used) {
    size_t take = 64 - used < n ? 64 - used : n;
    memcpy(c->buf + used, p, take);
    p += take; n -= take;
    if (used + take < 64) return;
    sha1_block(c->h, c->buf);
  }
  for (; n >= 64; p += 64, n -= 64) sha1_block(c->h, p);
  memcpy(c->buf, p, n);
}

void pkn_sha1_final(PknSha1 *c, uint8_t out[20]) {
  uint64_t bits = c->len * 8;
  static const uint8_t um = 0x80, zero[64] = {0};
  pkn_sha1_update(c, &um, 1);
  size_t used = (size_t)(c->len & 63);
  pkn_sha1_update(c, zero, used <= 56 ? 56 - used : 120 - used);
  uint8_t l[8];
  put_be64(l, bits);
  pkn_sha1_update(c, l, 8);
  for (int i = 0; i < 5; i++) put_be32(out + 4 * i, c->h[i]);
}

/* ---------------- SHA-256 ---------------- */
static const uint32_t K256[64] = {
  0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
  0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
  0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
  0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

static void sha256_block(uint32_t h[8], const uint8_t *b) {
  uint32_t w[64];
  for (int i = 0; i < 16; i++) w[i] = be32(b + 4 * i);
  for (int i = 16; i < 64; i++) {
    uint32_t s0 = ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
    uint32_t s1 = ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  uint32_t a = h[0], bb = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
  for (int i = 0; i < 64; i++) {
    uint32_t S1 = ror(e, 6) ^ ror(e, 11) ^ ror(e, 25), ch = (e & f) ^ (~e & g);
    uint32_t t1 = hh + S1 + ch + K256[i] + w[i];
    uint32_t S0 = ror(a, 2) ^ ror(a, 13) ^ ror(a, 22), maj = (a & bb) ^ (a & c) ^ (bb & c);
    uint32_t t2 = S0 + maj;
    hh = g; g = f; f = e; e = d + t1; d = c; c = bb; bb = a; a = t1 + t2;
  }
  h[0] += a; h[1] += bb; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

void pkn_sha256_init(PknSha256 *c) {
  static const uint32_t iv[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  memcpy(c->h, iv, sizeof iv);
  c->len = 0;
}

void pkn_sha256_update(PknSha256 *c, const void *data, size_t n) {
  const uint8_t *p = data;
  size_t used = (size_t)(c->len & 63);
  c->len += n;
  if (used) {
    size_t take = 64 - used < n ? 64 - used : n;
    memcpy(c->buf + used, p, take);
    p += take; n -= take;
    if (used + take < 64) return;
    sha256_block(c->h, c->buf);
  }
  for (; n >= 64; p += 64, n -= 64) sha256_block(c->h, p);
  memcpy(c->buf, p, n);
}

void pkn_sha256_final(PknSha256 *c, uint8_t out[32]) {
  uint64_t bits = c->len * 8;
  static const uint8_t um = 0x80, zero[64] = {0};
  pkn_sha256_update(c, &um, 1);
  size_t used = (size_t)(c->len & 63);
  pkn_sha256_update(c, zero, used <= 56 ? 56 - used : 120 - used);
  uint8_t l[8];
  put_be64(l, bits);
  pkn_sha256_update(c, l, 8);
  for (int i = 0; i < 8; i++) put_be32(out + 4 * i, c->h[i]);
}

void pkn_hex(const uint8_t *d, size_t n, char *out) {
  static const char dig[] = "0123456789abcdef";
  for (size_t i = 0; i < n; i++) { out[2 * i] = dig[d[i] >> 4]; out[2 * i + 1] = dig[d[i] & 15]; }
  out[2 * n] = 0;
}
