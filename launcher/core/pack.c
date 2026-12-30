#include "lang.h"
#include "pack.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hash.h"
#include "plat.h"
#include "romid.h"

#define CHUNK (1u << 20)
#define HDR_3DS 0x4000

static void seterr(char *err, size_t n, const char *fmt, ...) {
  if (!err || !n) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, n, fmt, ap);
  va_end(ap);
}

static void le32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static void le64(uint8_t *p, uint64_t v) { for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

typedef struct { FILE *f; uint64_t done, total; PknProgress cb; void *user; int canceled, failed; PknSha256 *h; } Sink;

/* grava n bytes e, se houver hash, os inclui; devolve 0 ou -1 */
static int sink_write(Sink *s, const void *d, size_t n) {
  if (fwrite(d, 1, n, s->f) != n) { s->failed = 1; return -1; }
  if (s->h) pkn_sha256_update(s->h, d, n);
  s->done += n;
  return 0;
}

/* copia `count` bytes de `in` para a saída, em blocos; PKN_OK, PKN_CANCELED ou PKN_ERR */
static int sink_copy(Sink *s, FILE *in, uint64_t count) {
  uint8_t *buf = malloc(CHUNK);
  if (!buf) return PKN_ERR;
  int rc = PKN_OK;
  while (count) {
    size_t want = count < CHUNK ? (size_t)count : CHUNK;
    if (fread(buf, 1, want, in) != want || sink_write(s, buf, want) != 0) { rc = PKN_ERR; break; }
    count -= want;
    if (s->cb && s->cb(s->user, s->done, s->total)) { s->canceled = 1; rc = PKN_CANCELED; break; }
  }
  free(buf);
  return rc;
}

static int valid_ext(const char *e) {
  size_t n = e ? strlen(e) : 0;
  if (n == 0 || n >= 8) return 0;
  for (size_t i = 0; i < n; i++) if (!((e[i] >= 'a' && e[i] <= 'z') || (e[i] >= '0' && e[i] <= '9'))) return 0;
  return 1;
}

int pkn_build(const PknBuildOpts *o, PknBuildResult *r, char *err, size_t errn) {
  int rc = PKN_ERR;
  FILE *stub = NULL, *rom = NULL, *out = NULL;
  char tmp[2048] = "";
  uint64_t stub_size = 0, rom_file_size = 0, rom_size = 0;

  if (!valid_ext(o->ext)) { seterr(err, errn, PKN_T("extensão de ROM inesperada: \"%s\"", "unexpected ROM extension: \"%s\""), o->ext ? o->ext : ""); return PKN_ERR; }
  if (o->format != 1 && o->format != 2) { seterr(err, errn, PKN_T("formato de trailer desconhecido: %d", "unknown trailer format: %d"), o->format); return PKN_ERR; }
  if (pkn_file_size(o->stub_path, &stub_size) != 0) { seterr(err, errn, PKN_T("motor do jogo não encontrado: %s", "game engine not found: %s"), o->stub_path); return PKN_ERR; }
  if (pkn_file_size(o->rom_path, &rom_file_size) != 0) { seterr(err, errn, PKN_T("ROM não encontrada: %s", "ROM not found: %s"), o->rom_path); return PKN_ERR; }
  if (strlen(o->out_path) + 5 >= sizeof tmp) { seterr(err, errn, PKN_T("caminho de saída longo demais", "output path too long")); return PKN_ERR; }
  snprintf(tmp, sizeof tmp, "%s.tmp", o->out_path);

  PknSha256 sha;
  pkn_sha256_init(&sha);
  const int is3ds = strcmp(o->ext, "3ds") == 0;
  rom_size = rom_file_size;
  uint8_t id_digest[32];

  rom = pkn_fopen(o->rom_path, "rb");
  if (!rom) { seterr(err, errn, PKN_T("não foi possível abrir a ROM: %s", "could not open the ROM: %s"), o->rom_path); goto done; }
  if (is3ds) {
    /* imagem de cartucho (2 a 4 GiB): o preenchimento depois da última partição não entra, e o id não lê os gigabytes (mesma regra do windows.sh) */
    uint8_t hdr[HDR_3DS];
    size_t got = fread(hdr, 1, sizeof hdr, rom);
    if (got < 0x120 + 8 * 8 || memcmp(hdr + 0x100, "NCSD", 4) != 0) { seterr(err, errn, PKN_T("imagem de 3DS inesperada (falta o NCSD)", "unexpected 3DS image (NCSD missing)")); goto done; }
    uint64_t fim = 0;
    for (int i = 0; i < 8; i++) {
      uint64_t e = ((uint64_t)rd32(hdr + 0x120 + 8 * i) + rd32(hdr + 0x124 + 8 * i)) * 0x200;
      if (e > fim) fim = e;
    }
    if (fim == 0 || fim > rom_file_size) { seterr(err, errn, PKN_T("tabela de partições do NCSD inesperada", "unexpected NCSD partition table")); goto done; }
    rom_size = fim;
    uint8_t sz[8];
    le64(sz, rom_size);
    PknSha256 h3;
    pkn_sha256_init(&h3);
    pkn_sha256_update(&h3, hdr, got);
    pkn_sha256_update(&h3, sz, 8);
    pkn_sha256_final(&h3, id_digest);
    rewind(rom);
  }
  /* Game Boy aparada: o motor espera o cartucho inteiro, então o espaço vazio do fim volta aqui */
  uint8_t fill = 0;
  uint64_t miss = 0;
  if (!strcmp(o->ext, "gb") || !strcmp(o->ext, "gbc")) { miss = pkn_gb_trimmed(rom, rom_file_size, &fill); rom_size += miss; rewind(rom); }

  stub = pkn_fopen(o->stub_path, "rb");
  if (!stub) { seterr(err, errn, PKN_T("não foi possível abrir o motor: %s", "could not open the engine: %s"), o->stub_path); goto done; }
  out = pkn_fopen(tmp, "wb");
  if (!out) { seterr(err, errn, PKN_T("não foi possível criar %s", "could not create %s"), tmp); goto done; }

  Sink s = {out, 0, stub_size + rom_size, o->progress, o->user, 0, 0, NULL};
  int c = sink_copy(&s, stub, stub_size);
  if (c == PKN_OK) { s.h = is3ds ? NULL : &sha; c = sink_copy(&s, rom, rom_size - miss); }
  if (c == PKN_OK && miss) {
    uint8_t vazio[4096];
    memset(vazio, fill, sizeof vazio);
    for (uint64_t m = miss; m && c == PKN_OK;) { size_t n = m < sizeof vazio ? (size_t)m : sizeof vazio; if (sink_write(&s, vazio, n)) c = PKN_ERR; m -= n; }
  }
  s.h = NULL;
  if (c == PKN_CANCELED) { rc = PKN_CANCELED; goto done; }
  if (c != PKN_OK) { seterr(err, errn, PKN_T("falha ao copiar o motor e a ROM (disco cheio ou arquivo mudou durante a cópia)", "failed to copy the engine and the ROM (disk full or the file changed during the copy)")); goto done; }
  if (!is3ds) pkn_sha256_final(&sha, id_digest);

  char hex[65];
  pkn_hex(id_digest, 32, hex);
  uint8_t trailer[PKN_TRAILER_V2_SIZE] = {0};
  size_t tlen;
  uint64_t conf_len = 0;
  if (o->format == 2 && o->data_dir && *o->data_dir) {
    char conf[PKN_CONF_MAX];
    int n = snprintf(conf, sizeof conf, "data_dir=%s\n", o->data_dir);
    if (n < 0 || (size_t)n >= sizeof conf) { seterr(err, errn, PKN_T("caminho dos dados longo demais", "data path too long")); goto done; }
    if (sink_write(&s, conf, (size_t)n) != 0) { seterr(err, errn, PKN_T("falha ao gravar a configuração", "failed to write the configuration")); goto done; }
    conf_len = (uint64_t)n;
  }
  memcpy(trailer, o->format == 1 ? PKN_MAGIC_V1 : PKN_MAGIC_V2, 8);
  le64(trailer + 8, rom_size);
  memcpy(trailer + 16, o->ext, strlen(o->ext)); /* o resto de ext[8] fica em zero */
  memcpy(trailer + 24, hex, 15);                /* id[16] = 15 dígitos + NUL */
  if (o->format == 2) { le32(trailer + 40, (uint32_t)conf_len); le32(trailer + 44, o->flags); tlen = PKN_TRAILER_V2_SIZE; }
  else tlen = PKN_TRAILER_V1_SIZE;
  if (sink_write(&s, trailer, tlen) != 0) { seterr(err, errn, PKN_T("falha ao gravar o trailer", "failed to write the trailer")); goto done; }

  if (fclose(out) != 0) { out = NULL; seterr(err, errn, PKN_T("falha ao fechar %s (disco cheio?)", "failed to close %s (disk full?)"), tmp); goto done; }
  out = NULL;
  if (pkn_make_executable(tmp) != 0) { seterr(err, errn, PKN_T("não foi possível tornar %s executável", "could not make %s executable"), tmp); goto done; }
  if (pkn_replace(tmp, o->out_path) != 0) {
    seterr(err, errn, PKN_T("não foi possível gravar %s (o jogo está aberto? sem permissão?)", "could not write %s (is the game open? no permission?)"), o->out_path);
    goto done;
  }
  if (r) {
    r->rom_size = rom_size;
    memset(r->ext, 0, sizeof r->ext);
    memcpy(r->ext, o->ext, strlen(o->ext));
    memset(r->id, 0, sizeof r->id);
    memcpy(r->id, hex, 15);
    r->exe_size = s.done;
  }
  rc = PKN_OK;

done:
  if (stub) fclose(stub);
  if (rom) fclose(rom);
  if (out) fclose(out);
  if (rc != PKN_OK && tmp[0]) pkn_remove(tmp);
  return rc;
}

int pkn_read_trailer(const char *path, PknPackInfo *info, char *err, size_t errn) {
  memset(info, 0, sizeof *info);
  uint64_t size;
  if (pkn_file_size(path, &size) != 0) { seterr(err, errn, PKN_T("arquivo não encontrado: %s", "file not found: %s"), path); return PKN_ERR; }
  FILE *f = pkn_fopen(path, "rb");
  if (!f) { seterr(err, errn, PKN_T("não foi possível abrir %s", "could not open %s"), path); return PKN_ERR; }
  int rc = pkn_trailer_read(f, size, info, err, errn); /* o mesmo leitor que os motores dos jogos usam */
  fclose(f);
  return rc == PKN_TRAILER_OK ? PKN_OK : rc == PKN_TRAILER_NONE ? 1 : PKN_ERR;
}

int pkn_hash_file(const char *path, char sha1_hex[41], char sha256_hex[65], PknProgress progress, void *user, char *err, size_t errn) {
  uint64_t size;
  if (pkn_file_size(path, &size) != 0) { seterr(err, errn, PKN_T("arquivo não encontrado: %s", "file not found: %s"), path); return PKN_ERR; }
  FILE *f = pkn_fopen(path, "rb");
  if (!f) { seterr(err, errn, PKN_T("não foi possível abrir %s", "could not open %s"), path); return PKN_ERR; }
  uint8_t *buf = malloc(CHUNK);
  if (!buf) { fclose(f); seterr(err, errn, PKN_T("sem memória", "out of memory")); return PKN_ERR; }
  PknSha1 a;
  PknSha256 b;
  pkn_sha1_init(&a);
  pkn_sha256_init(&b);
  uint64_t done = 0;
  size_t n;
  while ((n = fread(buf, 1, CHUNK, f)) > 0) {
    pkn_sha1_update(&a, buf, n);
    pkn_sha256_update(&b, buf, n);
    done += n;
    if (progress && progress(user, done, size)) { free(buf); fclose(f); return PKN_CANCELED; }
  }
  free(buf);
  int bad = ferror(f);
  fclose(f);
  if (bad) { seterr(err, errn, PKN_T("erro ao ler %s", "error reading %s"), path); return PKN_ERR; }
  uint8_t d1[20], d2[32];
  pkn_sha1_final(&a, d1);
  pkn_sha256_final(&b, d2);
  pkn_hex(d1, 20, sha1_hex);
  pkn_hex(d2, 32, sha256_hex);
  return PKN_OK;
}
