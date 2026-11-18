#include "assets.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define HDR 16
#define ENT 56
#define MAX_ASSETS 4096

static void seterr(char *err, size_t n, const char *fmt, ...) {
  if (!err || !n) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, n, fmt, ap);
  va_end(ap);
}

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t rd64(const uint8_t *p) { return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32); }

int pkn_assets_open(PknAssets *a, const void *blob, size_t size, char *err, size_t errn) {
  memset(a, 0, sizeof *a);
  const uint8_t *p = blob;
  if (!p || size < HDR || memcmp(p, "PKNASST1", 8) != 0) { seterr(err, errn, "o pacote de ícones do launcher está corrompido (selo inválido)"); return -1; }
  uint32_t n = rd32(p + 8);
  if (n == 0 || n > MAX_ASSETS || HDR + (uint64_t)ENT * n > size) { seterr(err, errn, "o pacote de ícones do launcher está corrompido (índice)"); return -1; }
  for (uint32_t i = 0; i < n; i++) {
    const uint8_t *e = p + HDR + (size_t)ENT * i;
    uint64_t off = rd64(e + 40), sz = rd64(e + 48);
    if (e[39] != 0 || e[0] == 0 || off < HDR + (uint64_t)ENT * n || off > size || sz > size - off) { seterr(err, errn, "o pacote de ícones do launcher está corrompido (arquivo %u)", i); return -1; }
    for (uint32_t j = 0; j < i; j++) if (!strcmp((const char *)(p + HDR + (size_t)ENT * j), (const char *)e)) { seterr(err, errn, "o pacote de ícones do launcher está corrompido (chave repetida)"); return -1; }
  }
  a->blob = p; a->size = size; a->count = n;
  return 0;
}

int pkn_assets_get(const PknAssets *a, const char *key, const uint8_t **data, size_t *n) {
  for (uint32_t i = 0; i < a->count; i++) {
    const uint8_t *e = a->blob + HDR + (size_t)ENT * i;
    if (strcmp((const char *)e, key) != 0) continue;
    *data = a->blob + rd64(e + 40);
    *n = (size_t)rd64(e + 48);
    return 0;
  }
  *data = NULL;
  *n = 0;
  return -1;
}
