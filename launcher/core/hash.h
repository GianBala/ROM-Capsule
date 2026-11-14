#pragma once
/* SHA-1 e SHA-256 incrementais, em C puro (sem dependências), com os vetores do NIST em launcher/tests/core_test.c. */
#include <stddef.h>
#include <stdint.h>

typedef struct { uint32_t h[5]; uint64_t len; uint8_t buf[64]; } PknSha1;
typedef struct { uint32_t h[8]; uint64_t len; uint8_t buf[64]; } PknSha256;

void pkn_sha1_init(PknSha1 *c);
void pkn_sha1_update(PknSha1 *c, const void *data, size_t n);
void pkn_sha1_final(PknSha1 *c, uint8_t out[20]);

void pkn_sha256_init(PknSha256 *c);
void pkn_sha256_update(PknSha256 *c, const void *data, size_t n);
void pkn_sha256_final(PknSha256 *c, uint8_t out[32]);

/* n bytes -> 2n dígitos hexadecimais minúsculos + NUL (out precisa de 2n+1 bytes) */
void pkn_hex(const uint8_t *d, size_t n, char *out);
