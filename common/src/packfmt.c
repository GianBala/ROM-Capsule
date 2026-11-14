#define _FILE_OFFSET_BITS 64
#include "packfmt.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

static void seterr(char *err, size_t n, const char *fmt, ...) {
  if (!err || !n) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, n, fmt, ap);
  va_end(ap);
}

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t rd64(const uint8_t *p) { return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32); }

static int seek64(FILE *f, uint64_t pos) {
#ifdef _WIN32
  return _fseeki64(f, (long long)pos, SEEK_SET);
#else
  return fseeko(f, (off_t)pos, SEEK_SET);
#endif
}

int pkn_trailer_read(FILE *f, uint64_t size, PknPackInfo *info, char *err, size_t errn) {
  memset(info, 0, sizeof *info);
  info->file_size = size;
  uint8_t t[PKN_TRAILER_V2_SIZE];
  /* tenta o v2 (48 bytes no fim) e depois o v1 (40 bytes): os últimos 40 bytes de um v2 nunca começam com o selo do v1 */
  for (int pass = 0; pass < 2; pass++) {
    size_t tl = pass == 0 ? PKN_TRAILER_V2_SIZE : PKN_TRAILER_V1_SIZE;
    if (size < tl || seek64(f, size - tl) != 0 || fread(t, 1, tl, f) != tl) continue;
    if (memcmp(t, pass == 0 ? PKN_MAGIC_V2 : PKN_MAGIC_V1, 8) != 0) continue;
    info->version = pass == 0 ? 2 : 1;
    info->rom_size = rd64(t + 8);
    memcpy(info->ext, t + 16, 8);
    info->ext[7] = 0;
    memcpy(info->id, t + 24, 16);
    info->id[15] = 0;
    uint64_t conf_len = 0;
    if (pass == 0) { conf_len = rd32(t + 40); info->flags = rd32(t + 44); }
    if (conf_len > PKN_CONF_MAX || size < tl + conf_len || size - tl - conf_len < info->rom_size) {
      seterr(err, errn, "trailer da ROM embutida inconsistente (o executável está corrompido)");
      return PKN_TRAILER_BAD;
    }
    info->rom_offset = size - tl - conf_len - info->rom_size;
    if (conf_len) {
      char conf[PKN_CONF_MAX + 1];
      if (seek64(f, size - tl - conf_len) != 0 || fread(conf, 1, (size_t)conf_len, f) != conf_len) {
        seterr(err, errn, "não foi possível ler a configuração da ROM embutida");
        return PKN_TRAILER_BAD;
      }
      conf[conf_len] = 0;
      for (char *line = strtok(conf, "\n"); line; line = strtok(NULL, "\n"))
        if (strncmp(line, "data_dir=", 9) == 0) snprintf(info->data_dir, sizeof info->data_dir, "%s", line + 9);
    }
    return PKN_TRAILER_OK;
  }
  return PKN_TRAILER_NONE;
}
