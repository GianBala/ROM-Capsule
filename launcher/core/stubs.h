#pragma once
/* O bloco de motores que o launcher leva dentro (launcher/tools/pack-stubs.py gera; formato descrito lá). Um motor por jogo, sem ROM, comprimidos juntos em um bloco zstd
 * (o formato aceita vários). O leitor não confia em nada do que lê: confere o formato, os limites e o SHA-256 de cada motor antes de entregá-lo. Sem SDL, sem C++. */
#include <stddef.h>
#include <stdint.h>

typedef struct {
  const uint8_t *blob;
  size_t size;
  uint32_t nblocks, nentries;
} PknStubs;

/* Valida o bloco inteiro (selo, contagens, índice e limites dos dados). 0 ok, -1 com a mensagem em err. `blob` precisa continuar valendo enquanto se usa `s`. */
int pkn_stubs_open(PknStubs *s, const void *blob, size_t size, char *err, size_t errn);

int pkn_stubs_count(const PknStubs *s);
int pkn_stubs_find(const PknStubs *s, const char *key);        /* índice do jogo ou -1 */
const char *pkn_stubs_key(const PknStubs *s, int i);           /* a chave ("Red"), terminada em NUL */
uint64_t pkn_stubs_size(const PknStubs *s, int i);             /* tamanho do motor descomprimido */
const uint8_t *pkn_stubs_sha256(const PknStubs *s, int i);     /* o SHA-256 do motor (32 bytes, dentro do índice): é como o launcher sabe que uma build ficou desatualizada */

/* Descomprime o motor i (o bloco inteiro: ~44 MB com os 20 jogos, uns 0,1 s), confere o SHA-256 e o entrega num malloc que o chamador libera. 0 ok, -1 com err. */
int pkn_stub_extract(const PknStubs *s, int i, uint8_t **out, size_t *n, char *err, size_t errn);

/* O mesmo, gravando o motor em `out_path` (arquivo temporário e troca atômica; no Linux ganha permissão de execução). */
int pkn_stub_write(const PknStubs *s, int i, const char *out_path, char *err, size_t errn);
