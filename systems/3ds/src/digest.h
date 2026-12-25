#pragma once
/* As contas de resumo e cifra que o protocolo dos servidores usa (nex.c). */
#include <stddef.h>
#include <stdint.h>

void md5(const void *d, uint32_t n, uint8_t out[16]);
typedef struct { const void *d; uint32_t n; } Piece;
void hmac_md5(const uint8_t key[16], const Piece *p, int pieces, uint8_t out[16]);
typedef struct { uint8_t s[256], i, j; } Rc4;
void rc4_init(Rc4 *r, const void *key, uint32_t n);
void rc4_run(Rc4 *r, uint8_t *d, uint32_t n);
void sha256(const void *d, size_t n, uint8_t out[32]);
/* assinatura RSA-2048 com SHA-256 (PKCS #1 v1.5); n e d em palavras, da menos para a mais significativa */
void rsa_sign(const uint32_t n[64], const uint32_t d[64], const uint8_t hash[32], uint8_t out[256]);
