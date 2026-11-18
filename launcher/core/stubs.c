#include "lang.h"
#include "stubs.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hash.h"
#include "plat.h"

/* o decodificador zstd de arquivo único (launcher/third_party/zstd/zstddeclib.c, compilado à parte): só estas três funções */
size_t ZSTD_decompress(void *dst, size_t dstCapacity, const void *src, size_t compressedSize);
unsigned ZSTD_isError(size_t code);
const char *ZSTD_getErrorName(size_t code);

#define HDR_SIZE 16
#define ENT_SIZE 88
#define BLK_SIZE 24
#define MAX_ENTRIES 4096
#define MAX_BLOCKS 64
#define MAX_RAW ((uint64_t)256 << 20) /* nenhum bloco de motores chega perto disto */

static void seterr(char *err, size_t n, const char *fmt, ...) {
  if (!err || !n) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, n, fmt, ap);
  va_end(ap);
}

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t rd64(const uint8_t *p) { return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32); }

static const uint8_t *entry(const PknStubs *s, uint32_t i) { return s->blob + HDR_SIZE + (size_t)ENT_SIZE * i; }
static const uint8_t *block(const PknStubs *s, uint32_t b) { return s->blob + HDR_SIZE + (size_t)ENT_SIZE * s->nentries + (size_t)BLK_SIZE * b; }

int pkn_stubs_open(PknStubs *s, const void *blob, size_t size, char *err, size_t errn) {
  memset(s, 0, sizeof *s);
  const uint8_t *p = blob;
  if (!p || size < HDR_SIZE || memcmp(p, "PKNSTUB1", 8) != 0) { seterr(err, errn, PKN_T("o bloco de motores do launcher está corrompido (selo inválido)", "the launcher's engine block is corrupted (invalid seal)")); return -1; }
  uint32_t nb = rd32(p + 8), ne = rd32(p + 12);
  if (nb == 0 || nb > MAX_BLOCKS || ne == 0 || ne > MAX_ENTRIES) { seterr(err, errn, PKN_T("o bloco de motores do launcher está corrompido (contagens inválidas)", "the launcher's engine block is corrupted (invalid counts)")); return -1; }
  uint64_t index_end = HDR_SIZE + (uint64_t)ENT_SIZE * ne + (uint64_t)BLK_SIZE * nb;
  if (index_end > size) { seterr(err, errn, PKN_T("o bloco de motores do launcher está truncado (índice)", "the launcher's engine block is truncated (index)")); return -1; }
  s->blob = p; s->size = size; s->nblocks = nb; s->nentries = ne;
  for (uint32_t b = 0; b < nb; b++) {
    const uint8_t *k = block(s, b);
    uint64_t off = rd64(k), comp = rd64(k + 8), raw = rd64(k + 16);
    if (off < index_end || off > size || comp > size - off || raw == 0 || raw > MAX_RAW) { seterr(err, errn, PKN_T("o bloco de motores do launcher está corrompido (bloco %u)", "the launcher's engine block is corrupted (block %u)"), b); memset(s, 0, sizeof *s); return -1; }
  }
  for (uint32_t i = 0; i < ne; i++) {
    const uint8_t *e = entry(s, i);
    uint32_t b = rd32(e + 32);
    uint64_t off = rd64(e + 40), sz = rd64(e + 48);
    if (e[31] != 0 || e[0] == 0 || b >= nb || sz == 0 || off > rd64(block(s, b) + 16) || sz > rd64(block(s, b) + 16) - off) {
      seterr(err, errn, PKN_T("o bloco de motores do launcher está corrompido (entrada %u)", "the launcher's engine block is corrupted (entry %u)"), i);
      memset(s, 0, sizeof *s);
      return -1;
    }
    for (uint32_t j = 0; j < i; j++) if (!strcmp((const char *)entry(s, j), (const char *)e)) { seterr(err, errn, PKN_T("o bloco de motores do launcher está corrompido (chave repetida)", "the launcher's engine block is corrupted (repeated key)")); memset(s, 0, sizeof *s); return -1; }
  }
  return 0;
}

int pkn_stubs_count(const PknStubs *s) { return (int)s->nentries; }
const char *pkn_stubs_key(const PknStubs *s, int i) { return (i >= 0 && (uint32_t)i < s->nentries) ? (const char *)entry(s, (uint32_t)i) : ""; }
uint64_t pkn_stubs_size(const PknStubs *s, int i) { return (i >= 0 && (uint32_t)i < s->nentries) ? rd64(entry(s, (uint32_t)i) + 48) : 0; }

const uint8_t *pkn_stubs_sha256(const PknStubs *s, int i) { return (i >= 0 && (uint32_t)i < s->nentries) ? entry(s, (uint32_t)i) + 56 : NULL; }

int pkn_stubs_find(const PknStubs *s, const char *key) {
  for (uint32_t i = 0; i < s->nentries; i++) if (!strcmp((const char *)entry(s, i), key)) return (int)i;
  return -1;
}

int pkn_stub_extract(const PknStubs *s, int idx, uint8_t **out, size_t *n, char *err, size_t errn) {
  *out = NULL;
  *n = 0;
  if (idx < 0 || (uint32_t)idx >= s->nentries) { seterr(err, errn, PKN_T("motor inexistente", "engine not found")); return -1; }
  const uint8_t *e = entry(s, (uint32_t)idx);
  const uint8_t *k = block(s, rd32(e + 32));
  uint64_t off = rd64(e + 40), sz = rd64(e + 48), raw = rd64(k + 16), coff = rd64(k), clen = rd64(k + 8);
  uint8_t *buf = malloc((size_t)raw);
  if (!buf) { seterr(err, errn, PKN_T("sem memória para descomprimir o motor", "out of memory to decompress the engine")); return -1; }
  size_t got = ZSTD_decompress(buf, (size_t)raw, s->blob + coff, (size_t)clen);
  if (ZSTD_isError(got) || got != raw) {
    seterr(err, errn, PKN_T("falha ao descomprimir o motor de %s: %s", "failed to decompress the engine for %s: %s"), (const char *)e, ZSTD_isError(got) ? ZSTD_getErrorName(got) : PKN_T("tamanho inesperado", "unexpected size"));
    free(buf);
    return -1;
  }
  PknSha256 h;
  uint8_t d[32];
  pkn_sha256_init(&h);
  pkn_sha256_update(&h, buf + off, (size_t)sz);
  pkn_sha256_final(&h, d);
  if (memcmp(d, e + 56, 32) != 0) { seterr(err, errn, PKN_T("o motor de %s não confere com o SHA-256 do índice (bloco corrompido)", "the engine for %s does not match the index SHA-256 (corrupted block)"), (const char *)e); free(buf); return -1; }
  /* entrega só o motor: move para o começo e encolhe */
  memmove(buf, buf + off, (size_t)sz);
  uint8_t *small = realloc(buf, (size_t)sz);
  *out = small ? small : buf;
  *n = (size_t)sz;
  return 0;
}

int pkn_stub_write(const PknStubs *s, int idx, const char *out_path, char *err, size_t errn) {
  uint8_t *data;
  size_t n;
  if (pkn_stub_extract(s, idx, &data, &n, err, errn) != 0) return -1;
  char tmp[2048];
  if (snprintf(tmp, sizeof tmp, "%s.tmp", out_path) >= (int)sizeof tmp) { free(data); seterr(err, errn, PKN_T("caminho longo demais", "path too long")); return -1; }
  FILE *f = pkn_fopen(tmp, "wb");
  int ok = f && fwrite(data, 1, n, f) == n;
  if (f && fclose(f) != 0) ok = 0;
  free(data);
  if (ok) ok = pkn_make_executable(tmp) == 0 && pkn_replace(tmp, out_path) == 0;
  if (!ok) { pkn_remove(tmp); seterr(err, errn, PKN_T("não foi possível gravar %s", "could not write %s"), out_path); return -1; }
  return 0;
}
