/* Constrói um RomFS de nível 3 na memória (cabeçalho, tabelas de hash, metadados de pastas e de arquivos e dados) a partir de uma lista de arquivos.
 * Serve para os títulos do sistema que as ROMs não trazem (lista de países, lista de palavras proibidas...): o jogo os abre pelo archive de NCCH e os
 * lê com o mesmo código de RomFS que usa nos arquivos dele. O formato e a função de hash são os da documentação pública (3dbrew: RomFS). */
#include <stdlib.h>
#include <string.h>

#include "n3ds.h"

static uint32_t le32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

static uint32_t hash_name(uint32_t parent, const uint16_t *name, uint32_t len) {
  uint32_t h = parent ^ 123456789u;
  for (uint32_t i = 0; i < len; i++) { h = (h >> 5) | (h << 27); h ^= name[i]; }
  return h;
}

/* número de buckets: o mesmo cálculo que as ferramentas de criação usam (primos/ímpares crescentes) */
static uint32_t bucket_count(uint32_t n) {
  if (n < 3) return 3;
  if (n < 19) return n | 1;
  uint32_t c = n;
  for (;;) {
    bool prime = c > 2;
    for (uint32_t d = 2; d * d <= c && prime; d++) if (c % d == 0) prime = false;
    if (prime) return c;
    c++;
  }
}

static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void put64(uint8_t *p, uint64_t v) { memcpy(p, &v, 8); }

static uint32_t to_utf16(const char *s, size_t len, uint16_t *out) {
  for (size_t i = 0; i < len; i++) out[i] = (uint8_t)s[i];
  return (uint32_t)len;
}

/* `files`: caminhos ASCII ("/JP/country_LZ.bin"); as pastas intermediárias nascem sozinhas. Devolve o buffer (para free) e o tamanho. */
uint8_t *romfs_build(const RomfsSrc *files, int count, uint32_t *size_out) {
  enum { MAXD = 64 };
  struct { char path[300]; int parent; uint32_t off; uint32_t child_dir, child_file, sibling; } dirs[MAXD];
  int nd = 1;
  memset(dirs, 0, sizeof dirs);
  strcpy(dirs[0].path, "");
  dirs[0].parent = 0;
  int fdir[64];
  const char *fname[64];
  size_t fnlen[64];
  /* pastas: cada prefixo de caminho vira uma */
  for (int f = 0; f < count && f < 64; f++) {
    const char *p = files[f].path;
    int cur = 0;
    while (*p == '/') p++;
    for (;;) {
      const char *slash = strchr(p, '/');
      if (!slash) { fname[f] = p; fnlen[f] = strlen(p); break; }
      char comp[128];
      size_t l = (size_t)(slash - p);
      if (l >= sizeof comp) return NULL;
      memcpy(comp, p, l); comp[l] = 0;
      char full[300];
      snprintf(full, sizeof full, "%s/%s", dirs[cur].path, comp);
      int found = -1;
      for (int d = 1; d < nd; d++) if (!strcmp(dirs[d].path, full)) { found = d; break; }
      if (found < 0) {
        if (nd >= MAXD) return NULL;
        found = nd++;
        snprintf(dirs[found].path, sizeof dirs[found].path, "%s", full);
        dirs[found].parent = cur;
      }
      cur = found;
      p = slash + 1;
    }
    fdir[f] = cur;
  }
  /* tamanhos das tabelas */
  uint32_t dbuckets = bucket_count((uint32_t)nd), fbuckets = bucket_count((uint32_t)count);
  uint32_t dmeta_size = 0, fmeta_size = 0;
  for (int d = 0; d < nd; d++) {
    const char *base = strrchr(dirs[d].path, '/');
    size_t l = d ? strlen(base + 1) : 0;
    dirs[d].off = dmeta_size;
    dmeta_size += 0x18 + (uint32_t)((l * 2 + 3) & ~3u);
  }
  uint32_t foff[64];
  uint64_t data_total = 0, doff[64];
  for (int f = 0; f < count; f++) {
    foff[f] = fmeta_size;
    fmeta_size += 0x20 + (uint32_t)((fnlen[f] * 2 + 3) & ~3u);
    doff[f] = data_total;
    data_total += (files[f].size + 15) & ~15ull;
  }
  uint32_t hdr = 0x28, dh_off = hdr, dm_off = dh_off + dbuckets * 4, fh_off = dm_off + dmeta_size, fm_off = fh_off + fbuckets * 4;
  uint32_t data_off = (fm_off + fmeta_size + 15) & ~15u;
  uint32_t total = (uint32_t)(data_off + data_total);
  uint8_t *img = calloc(1, total ? total : 1);
  if (!img) return NULL;
  put32(img + 0, 0x28);
  put32(img + 4, dh_off); put32(img + 8, dbuckets * 4);
  put32(img + 12, dm_off); put32(img + 16, dmeta_size);
  put32(img + 20, fh_off); put32(img + 24, fbuckets * 4);
  put32(img + 28, fm_off); put32(img + 32, fmeta_size);
  put32(img + 36, data_off);
  for (uint32_t i = 0; i < dbuckets; i++) put32(img + dh_off + 4 * i, 0xFFFFFFFFu);
  for (uint32_t i = 0; i < fbuckets; i++) put32(img + fh_off + 4 * i, 0xFFFFFFFFu);
  /* pastas */
  for (int d = 0; d < nd; d++) { dirs[d].child_dir = dirs[d].child_file = dirs[d].sibling = 0xFFFFFFFFu; }
  for (int d = nd - 1; d >= 1; d--) { dirs[d].sibling = dirs[dirs[d].parent].child_dir; dirs[dirs[d].parent].child_dir = dirs[d].off; }
  uint32_t fsib[64], fchild[MAXD];
  for (int d = 0; d < nd; d++) fchild[d] = 0xFFFFFFFFu;
  for (int f = count - 1; f >= 0; f--) { fsib[f] = fchild[fdir[f]]; fchild[fdir[f]] = foff[f]; }
  for (int d = 0; d < nd; d++) {
    const char *base = strrchr(dirs[d].path, '/');
    uint16_t nm[128];
    uint32_t l = d ? to_utf16(base + 1, strlen(base + 1), nm) : 0;
    uint8_t *e = img + dm_off + dirs[d].off;
    uint32_t parent_off = dirs[dirs[d].parent].off;
    uint32_t h = hash_name(parent_off, nm, l) % dbuckets;
    uint32_t prev = le32(img + dh_off + 4 * h);
    put32(e + 0, parent_off); put32(e + 4, dirs[d].sibling); put32(e + 8, dirs[d].child_dir); put32(e + 12, fchild[d]);
    put32(e + 16, prev); put32(e + 20, l * 2);
    memcpy(e + 24, nm, l * 2);
    put32(img + dh_off + 4 * h, dirs[d].off);
  }
  /* arquivos */
  for (int f = 0; f < count; f++) {
    uint16_t nm[128];
    uint32_t l = to_utf16(fname[f], fnlen[f], nm);
    uint8_t *e = img + fm_off + foff[f];
    uint32_t parent_off = dirs[fdir[f]].off;
    uint32_t h = hash_name(parent_off, nm, l) % fbuckets;
    uint32_t prev = le32(img + fh_off + 4 * h);
    put32(e + 0, parent_off); put32(e + 4, fsib[f]); put64(e + 8, doff[f]); put64(e + 16, files[f].size);
    put32(e + 24, prev); put32(e + 28, l * 2);
    memcpy(e + 32, nm, l * 2);
    put32(img + fh_off + 4 * h, foff[f]);
    if (files[f].size) memcpy(img + data_off + doff[f], files[f].data, (size_t)files[f].size);
  }
  *size_out = total;
  return img;
}
