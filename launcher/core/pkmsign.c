#include "pkmsign.h"

#include <string.h>

#include "hash.h"

/* ---- AES-128 (FIPS 197), só cifrar */
static uint8_t SB[256];
static uint8_t x2(uint8_t a) { return (uint8_t)(a << 1 ^ (a & 0x80 ? 0x1B : 0)); }
static void sbox(void) {
  if (SB[0]) return;
  uint8_t p = 1, q = 1;
  do {
    p = (uint8_t)(p ^ x2(p));
    q ^= (uint8_t)(q << 1); q ^= (uint8_t)(q << 2); q ^= (uint8_t)(q << 4);
    if (q & 0x80) q ^= 9;
#define ROL(v, n) ((uint8_t)((v) << (n) | (v) >> (8 - (n))))
    SB[p] = (uint8_t)(q ^ ROL(q, 1) ^ ROL(q, 2) ^ ROL(q, 3) ^ ROL(q, 4) ^ 0x63);
  } while (p != 1);
  SB[0] = 0x63;
}
static void expande(const uint8_t key[16], uint8_t k[176]) {
  uint8_t rc = 1;
  sbox();
  memcpy(k, key, 16);
  for (int i = 16; i < 176; i += 4) {
    uint8_t t[4];
    memcpy(t, k + i - 4, 4);
    if (i % 16 == 0) { uint8_t a = t[0]; t[0] = SB[t[1]] ^ rc; t[1] = SB[t[2]]; t[2] = SB[t[3]]; t[3] = SB[a]; rc = x2(rc); }
    for (int j = 0; j < 4; j++) k[i + j] = k[i - 16 + j] ^ t[j];
  }
}
static void cifra(const uint8_t k[176], const uint8_t in[16], uint8_t out[16]) {
  uint8_t s[16], t[16];
  for (int i = 0; i < 16; i++) s[i] = in[i] ^ k[i];
  for (int r = 1; r <= 10; r++) {
    for (int i = 0; i < 16; i++) t[i] = SB[s[(i + 4 * (i % 4)) % 16]];
    if (r < 10) for (int c = 0; c < 16; c += 4) {
      uint8_t a = t[c], b = t[c + 1], d = t[c + 2], e = t[c + 3], u = a ^ b ^ d ^ e;
      t[c] ^= u ^ x2(a ^ b); t[c + 1] ^= u ^ x2(b ^ d); t[c + 2] ^= u ^ x2(d ^ e); t[c + 3] ^= u ^ x2(e ^ a);
    }
    for (int i = 0; i < 16; i++) s[i] = t[i] ^ k[16 * r + i];
  }
  memcpy(out, s, 16);
}
void pkn_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) { uint8_t k[176]; expande(key, k); cifra(k, in, out); }

/* ---- 768 bits, em 24 palavras (a menos significativa primeiro); multiplicação de Montgomery */
#define W 24
static void lb(const uint8_t b[96], uint32_t w[W]) { for (int i = 0; i < W; i++) { const uint8_t *p = b + 92 - 4 * i; w[i] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; } }
static int ge(const uint32_t *a, const uint32_t *b) { for (int i = W; i--;) if (a[i] != b[i]) return a[i] > b[i]; return 1; }
static void sub(uint32_t *a, const uint32_t *b) { uint64_t c = 0; for (int i = 0; i < W; i++) { c = (uint64_t)a[i] - b[i] - c; a[i] = (uint32_t)c; c = c >> 32 & 1; } }
static void mont(const uint32_t *a, const uint32_t *b, const uint32_t *n, uint32_t n0, uint32_t *out) {
  uint32_t t[W + 2] = {0};
  for (int i = 0; i < W; i++) {
    uint64_t c = 0;
    for (int j = 0; j < W; j++) { c += (uint64_t)a[i] * b[j] + t[j]; t[j] = (uint32_t)c; c >>= 32; }
    c += t[W]; t[W] = (uint32_t)c; t[W + 1] = (uint32_t)(c >> 32);
    uint32_t m = t[0] * n0;
    c = ((uint64_t)m * n[0] + t[0]) >> 32;
    for (int j = 1; j < W; j++) { c += (uint64_t)m * n[j] + t[j]; t[j - 1] = (uint32_t)c; c >>= 32; }
    c += t[W]; t[W - 1] = (uint32_t)c;
    t[W] = t[W + 1] + (uint32_t)(c >> 32);
  }
  if (t[W] || ge(t, n)) sub(t, n);
  memcpy(out, t, W * 4);
}
void pkn_modexp768(const uint8_t base[96], const uint8_t exp[96], const uint8_t mod[96], uint8_t out[96]) {
  uint32_t n[W], b[W], r[W] = {0}, um[W] = {1}, n0 = 1;
  lb(mod, n); lb(base, b);
  for (int i = 0; i < 5; i++) n0 *= 2 - n[0] * n0; /* o inverso de n[0] em 2^32 */
  n0 = 0u - n0;
  r[0] = 1; /* 2^1536 mod n, dobrando 1536 vezes */
  if (ge(r, n)) sub(r, n);
  for (int i = 0; i < 2 * 32 * W; i++) {
    uint32_t c = r[W - 1] >> 31;
    for (int j = W - 1; j; j--) r[j] = r[j] << 1 | r[j - 1] >> 31;
    r[0] <<= 1;
    if (c || ge(r, n)) sub(r, n);
  }
  uint32_t x[W], y[W];
  while (ge(b, n)) sub(b, n);
  mont(b, r, n, n0, x);
  mont(um, r, n, n0, y);
  for (int i = 0; i < 768; i++) {
    mont(y, y, n, n0, y);
    if (exp[i >> 3] >> (7 - (i & 7)) & 1) mont(y, x, n, n0, y);
  }
  mont(y, um, n, n0, y);
  for (int i = 0; i < W; i++) { uint8_t *p = out + 92 - 4 * i; p[0] = (uint8_t)(y[i] >> 24); p[1] = (uint8_t)(y[i] >> 16); p[2] = (uint8_t)(y[i] >> 8); p[3] = (uint8_t)y[i]; }
}

static void dobra(uint8_t b[16]) { uint8_t c = b[0] >> 7; for (int i = 0; i < 15; i++) b[i] = (uint8_t)(b[i] << 1 | b[i + 1] >> 7); b[15] = (uint8_t)(b[15] << 1 ^ (c ? 0x87 : 0)); }

int pkn_sign_save7(const PknTables *t, const uint8_t *table, size_t n, uint8_t out[128]) {
  if (!t->has_sign) return -1;
  PknSha256 h2; PknSha1 h1;
  uint8_t m[96] = {0}, d1[20], k[176], p[16] = {0}, s[16];
  pkn_sha256_init(&h2); pkn_sha256_update(&h2, table, n); pkn_sha256_final(&h2, out);
  pkn_sha1_init(&h1); pkn_sha1_update(&h1, out, 32); pkn_sha1_update(&h1, m, 0x58); pkn_sha1_final(&h1, d1);
  memcpy(m + 0x58, d1, 8);
  pkn_sha1_init(&h1); pkn_sha1_update(&h1, t->sign_pub, sizeof t->sign_pub); pkn_sha1_update(&h1, out, 32); pkn_sha1_final(&h1, d1);
  expande(d1, k);
  /* os 6 blocos passam duas vezes pela cifra: encadeados do primeiro ao último, somados a um valor tirado do primeiro e do último, e encadeados de volta */
  for (int i = 0; i < 6; i++) { for (int j = 0; j < 16; j++) m[16 * i + j] ^= p[j]; cifra(k, m + 16 * i, m + 16 * i); memcpy(p, m + 16 * i, 16); }
  for (int j = 0; j < 16; j++) s[j] = m[j] ^ m[80 + j];
  dobra(s);
  memset(p, 0, 16);
  for (int i = 5; i >= 0; i--) {
    uint8_t o[16];
    for (int j = 0; j < 16; j++) o[j] = m[16 * i + j] ^ s[j];
    cifra(k, o, m + 16 * i);
    for (int j = 0; j < 16; j++) m[16 * i + j] ^= p[j];
    memcpy(p, o, 16);
  }
  m[0] &= 0x7F;
  pkn_modexp768(m, t->sign_d, t->sign_n, out + 32);
  return 0;
}
