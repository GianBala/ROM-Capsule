/* Leitor da ROM do 3DS: contêiner NCSD (.3ds/.cci) ou NCCH (.cxi), ExHeader, ExeFS (".code", com a compressão LZ de trás para frente) e RomFS (IVFC).
 * Só imagens descriptografadas (flag NoCrypto do NCCH ou, sem ela, o conteúdo legível: ncch_plain): o motor não tem nem usa chaves. O formato segue a documentação pública (3dbrew);
 * o que não é documentado foi conferido nas ROMs reais pelo teste (systems/3ds/tests/engine_test.c). */
#include <stdlib.h>
#include <string.h>

#include "n3ds.h"

#ifdef _WIN32
#define seek64(f, p) _fseeki64((f), (long long)(p), SEEK_SET)
#define seekend64(f) _fseeki64((f), 0, SEEK_END)
#define tell64(f) ((uint64_t)_ftelli64(f))
#else
#define seek64(f, p) fseeko((f), (off_t)(p), SEEK_SET)
#define seekend64(f) fseeko((f), 0, SEEK_END)
#define tell64(f) ((uint64_t)ftello(f))
#endif

bool rom_open(RomSource *r, const char *path, uint64_t offset, uint64_t size) {
  memset(r, 0, sizeof *r);
  r->f = fopen(path, "rb");
  if (!r->f) return false;
  seekend64(r->f);
  uint64_t total = tell64(r->f);
  if (offset > total) { fclose(r->f); r->f = NULL; return false; }
  r->base = offset;
  r->size = size ? size : total - offset;
  if (r->base + r->size > total) r->size = total - r->base;
  return true;
}

bool rom_read(const RomSource *r, uint64_t pos, void *dst, size_t n) {
  if (!r->f || pos > r->size || n > r->size - pos) return false;
  if (seek64(r->f, r->base + pos) != 0) return false;
  return fread(dst, 1, n, r->f) == n;
}

void rom_close(RomSource *r) {
  if (r->f) fclose(r->f);
  r->f = NULL;
}

static uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t le64(const uint8_t *p) { return le32(p) | ((uint64_t)le32(p + 4) << 32); }
static void fail(char *err, size_t errn, const char *msg) { if (err && errn) snprintf(err, errn, "%s", msg); }

/* ---- compressão do .code: LZ "de trás para frente". Rodapé de 8 bytes: [tamanho do cabeçalho (1 byte) | tamanho da parte comprimida (3 bytes)]
 * e quanto a saída cresce em relação à entrada. O que vem antes da parte comprimida é guardado sem compressão. ---- */
bool lz_backward_decompress(const uint8_t *in, uint32_t n, uint8_t **out, uint32_t *outn) {
  if (n < 8) return false;
  uint32_t tb = le32(in + n - 8), extra = le32(in + n - 4);
  uint32_t hdr = tb >> 24, clen = tb & 0xFFFFFF;
  uint64_t total = (uint64_t)n + extra;
  if (hdr < 8 || hdr > n || clen > n || clen < hdr || total > (256u << 20)) return false;
  uint8_t *buf = malloc((size_t)total);
  if (!buf) return false;
  memcpy(buf, in, n);
  int64_t idx = (int64_t)n - hdr, stop = (int64_t)n - clen, o = (int64_t)total;
  while (idx > stop) {
    uint8_t control = in[--idx];
    for (int i = 0; i < 8; i++) {
      if (idx <= stop || o <= 0) break;
      if (control & 0x80) { /* referência ao que já foi escrito: 12 bits de distância e 4 de tamanho */
        idx -= 2;
        uint32_t seg = in[idx] | (in[idx + 1] << 8), off = (seg & 0xFFF) + 2, len = ((seg >> 12) & 0xF) + 3;
        if ((int64_t)len > o) { free(buf); return false; }
        for (uint32_t j = 0; j < len; j++) {
          if ((uint64_t)o + off >= total) { free(buf); return false; }
          buf[o - 1] = buf[o + off];
          o--;
        }
      } else {
        if (o < 1) { free(buf); return false; }
        buf[--o] = in[--idx];
      }
      control <<= 1;
    }
  }
  *out = buf;
  *outn = (uint32_t)total;
  return true;
}

static const uint32_t SYS_MODE_MB[8] = {64, 64, 72, 80, 96, 124, 64, 64};

/* tamanho da unidade de mídia: 0x200 << flags[6]. O 3DS usa 0; o byte vem da imagem, e deslocar por 32 ou mais é indefinido em C, então só se aceita até 12 */
static bool media_unit(uint8_t shift, uint32_t *mu) {
  if (shift > 12) return false;
  *mu = 0x200u << shift;
  return true;
}

/* Há ferramentas que descriptografam a imagem e deixam a flag NoCrypto desligada. Sem ela, vale o conteúdo: cifrados, estes três seriam bytes sem sentido.
 * O ExHeader repete o ID do programa do NCCH (que nunca é cifrado), o ExeFS lista o ".code" e o RomFS começa por "IVFC". */
static bool ncch_plain(const N3DS *n, const uint8_t *ncch, const uint8_t *exheader) {
  const Ncch *x = &n->ncch;
  uint8_t h[0xA0];
  if (memcmp(exheader + 0x200, ncch + 0x118, 8) != 0) return false;
  if (!x->exefs_size || !rom_read(&n->rom, x->ncch_off + x->exefs_off, h, sizeof h)) return false;
  bool code = false;
  for (int i = 0; i < 10; i++) if (!memcmp(h + 16 * i, ".code\0\0\0", 8)) code = true;
  if (!code) return false;
  return !x->romfs_size || (rom_read(&n->rom, x->ncch_off + x->romfs_off, h, 4) && !memcmp(h, "IVFC", 4));
}

bool ncch_parse(N3DS *n, const char *path, uint64_t offset, uint64_t size, char *err, size_t errn) {
  memset(&n->ncch, 0, sizeof n->ncch);
  if (!rom_open(&n->rom, path, offset, size)) { fail(err, errn, "não foi possível abrir a ROM"); return false; }
  uint8_t h[0x200];
  if (!rom_read(&n->rom, 0, h, sizeof h)) { fail(err, errn, "ROM menor que um cabeçalho"); return false; }
  uint64_t ncch_off = 0;
  if (!memcmp(h + 0x100, "NCSD", 4)) {
    uint32_t mu;
    if (!media_unit(h[0x188 + 6], &mu)) { fail(err, errn, "NCSD com unidade de mídia inválida"); return false; }
    uint32_t p0 = le32(h + 0x120), s0 = le32(h + 0x124);
    if (!s0) { fail(err, errn, "o NCSD não tem a partição executável"); return false; }
    ncch_off = (uint64_t)p0 * mu;
  } else if (memcmp(h + 0x100, "NCCH", 4) != 0) {
    fail(err, errn, "formato não reconhecido (esperado .3ds/.cci ou .cxi)");
    return false;
  }
  uint8_t c[0x200];
  if (!rom_read(&n->rom, ncch_off, c, sizeof c) || memcmp(c + 0x100, "NCCH", 4) != 0) { fail(err, errn, "cabeçalho NCCH inválido"); return false; }
  const uint8_t *fl = c + 0x188;
  Ncch *x = &n->ncch;
  uint32_t mu;
  if (!media_unit(fl[6], &mu)) { fail(err, errn, "NCCH com unidade de mídia inválida"); return false; }
  x->ncch_off = ncch_off;
  x->title_id = le64(c + 0x118);
  memcpy(x->product, c + 0x150, 16);
  x->product[16] = 0;
  x->exefs_off = (uint64_t)le32(c + 0x1A0) * mu; x->exefs_size = (uint64_t)le32(c + 0x1A4) * mu;
  x->romfs_off = (uint64_t)le32(c + 0x1B0) * mu; x->romfs_size = (uint64_t)le32(c + 0x1B4) * mu;

  if (le32(c + 0x180) < 0x400) { fail(err, errn, "ROM sem ExHeader"); return false; }
  uint8_t e[0x400];
  if (!rom_read(&n->rom, ncch_off + 0x200, e, sizeof e)) { fail(err, errn, "ExHeader truncado"); return false; }
  if (!(fl[7] & 4) && !ncch_plain(n, c, e)) {
    fail(err, errn, "ROM criptografada: este motor só abre imagens descriptografadas (o motor não usa chaves)");
    return false;
  }
  memcpy(x->app_name, e, 8);
  x->app_name[8] = 0;
  x->code_compressed = e[0x0D] & 1;
  x->text = (CodeSet){le32(e + 0x10), le32(e + 0x14), le32(e + 0x18)};
  x->stack_size = le32(e + 0x1C);
  x->ro = (CodeSet){le32(e + 0x20), le32(e + 0x24), le32(e + 0x28)};
  x->data = (CodeSet){le32(e + 0x30), le32(e + 0x34), le32(e + 0x38)};
  x->bss_size = le32(e + 0x3C);
  x->save_size = (uint32_t)le64(e + 0x1C0);
  x->ideal_core = e[0x20E] & 3;
  x->sys_mode = e[0x20E] >> 4;
  x->main_prio = e[0x20F];
  x->app_region_size = SYS_MODE_MB[x->sys_mode & 7] << 20;
  x->kernel_version = 0;
  for (int i = 0; i < 28; i++) { uint32_t cap = le32(e + 0x370 + 4 * i); if (cap >> 25 == 0x7E) x->kernel_version = (uint16_t)cap; } /* descritores do kernel: 1111110 nos bits altos = a versão mínima */
  for (int i = 0; i < 34; i++) {
    memcpy(x->services[i], e + 0x250 + 8 * i, 8);
    x->services[i][8] = 0;
    if (x->services[i][0]) x->nservices = i + 1;
  }

  if (x->romfs_size) { /* IVFC: o nível 3 (arquivos) fica depois do cabeçalho e do hash mestre, alinhado ao tamanho de bloco do nível */
    uint8_t iv[0x60];
    if (!rom_read(&n->rom, ncch_off + x->romfs_off, iv, sizeof iv) || memcmp(iv, "IVFC", 4) != 0 || le32(iv + 4) != 0x10000) {
      fail(err, errn, "RomFS (IVFC) inválido");
      return false;
    }
    uint32_t mh = le32(iv + 8), bs3 = le32(iv + 0x4C);
    uint64_t align = 1ull << (bs3 < 8 || bs3 > 24 ? 12 : bs3), l3 = (0x60 + mh + align - 1) & ~(align - 1);
    uint8_t rh[0x28];
    if (!rom_read(&n->rom, ncch_off + x->romfs_off + l3, rh, sizeof rh) || le32(rh) != 0x28) { fail(err, errn, "RomFS: cabeçalho do nível 3 não encontrado"); return false; }
    x->romfs_l3_off = ncch_off + x->romfs_off + l3;
    x->romfs_l3_size = le64(iv + 0x44);
    x->romfs_dirmeta_off = le32(rh + 0x0C); x->romfs_dirmeta_size = le32(rh + 0x10);
    x->romfs_filemeta_off = le32(rh + 0x1C); x->romfs_filemeta_size = le32(rh + 0x20);
    x->romfs_data_off = le32(rh + 0x24);
  }
  n->app_region_size = x->app_region_size;
  n->linear_base = x->kernel_version >= 0x22C ? VA_LINEAR_NEW : VA_LINEAR;
  return true;
}

/* ".code" do ExeFS (descomprimido se o ExHeader pedir); o chamador libera com free() */
uint8_t *ncch_read_code(N3DS *n, uint32_t *size_out, char *err, size_t errn) {
  Ncch *x = &n->ncch;
  uint8_t h[0x200];
  if (!x->exefs_size || !rom_read(&n->rom, x->ncch_off + x->exefs_off, h, sizeof h)) { fail(err, errn, "ROM sem ExeFS"); return NULL; }
  for (int i = 0; i < 10; i++) {
    const uint8_t *en = h + 16 * i;
    if (memcmp(en, ".code\0\0\0", 8) != 0) continue;
    uint32_t off = le32(en + 8), sz = le32(en + 12);
    if (!sz || sz > (256u << 20) || (uint64_t)off + sz > x->exefs_size) { fail(err, errn, "ExeFS: .code com tamanho inválido"); return NULL; }
    uint8_t *raw = malloc(sz);
    if (!raw || !rom_read(&n->rom, x->ncch_off + x->exefs_off + 0x200 + off, raw, sz)) { free(raw); fail(err, errn, "ExeFS: leitura do .code falhou"); return NULL; }
    if (!x->code_compressed) { *size_out = sz; return raw; }
    uint8_t *out = NULL;
    uint32_t outn = 0;
    bool ok = lz_backward_decompress(raw, sz, &out, &outn);
    free(raw);
    if (!ok) { fail(err, errn, "ExeFS: .code comprimido está corrompido"); return NULL; }
    *size_out = outn;
    return out;
  }
  fail(err, errn, "ExeFS sem .code");
  return NULL;
}

/* ---- RomFS (nível 3) ---- */
static bool romfs_ensure(N3DS *n) {
  Ncch *x = &n->ncch;
  if (n->romfs_dm) return true;
  if (!x->romfs_l3_off || !x->romfs_dirmeta_size || !x->romfs_filemeta_size) return false;
  if (x->romfs_dirmeta_size > (64u << 20) || x->romfs_filemeta_size > (64u << 20)) return false;
  n->romfs_dm = malloc(x->romfs_dirmeta_size);
  n->romfs_fm = malloc(x->romfs_filemeta_size);
  if (!n->romfs_dm || !n->romfs_fm ||
      !rom_read(&n->rom, x->romfs_l3_off + x->romfs_dirmeta_off, n->romfs_dm, x->romfs_dirmeta_size) ||
      !rom_read(&n->rom, x->romfs_l3_off + x->romfs_filemeta_off, n->romfs_fm, x->romfs_filemeta_size)) {
    free(n->romfs_dm); free(n->romfs_fm);
    n->romfs_dm = n->romfs_fm = NULL;
    return false;
  }
  return true;
}

static bool name_eq(const uint8_t *utf16, uint32_t bytes, const char *s, size_t len) {
  if (bytes != len * 2) return false;
  for (size_t i = 0; i < len; i++) if (utf16[2 * i] != (uint8_t)s[i] || utf16[2 * i + 1]) return false;
  return true;
}

bool romfs_lookup(N3DS *n, const char *path, RomfsEntry *e) {
  Ncch *x = &n->ncch;
  if (!romfs_ensure(n)) return false;
  uint32_t dir = 0;
  const char *p = path;
  while (*p == '/') p++;
  if (!*p) { *e = (RomfsEntry){0, 0, true}; return true; }
  for (;;) {
    const char *end = strchr(p, '/');
    size_t len = end ? (size_t)(end - p) : strlen(p);
    bool last = !end || !end[1];
    if (!len) return false;
    if ((uint64_t)dir + 0x18 > x->romfs_dirmeta_size) return false;
    uint32_t child = le32(n->romfs_dm + dir + 8), file = le32(n->romfs_dm + dir + 12);
    bool found = false;
    for (int guard = 0; child != 0xFFFFFFFFu && guard < 100000; guard++) { /* subpastas */
      if ((uint64_t)child + 0x18 > x->romfs_dirmeta_size) return false;
      const uint8_t *d = n->romfs_dm + child;
      uint32_t nl = le32(d + 20);
      if ((uint64_t)child + 0x18 + nl > x->romfs_dirmeta_size) return false;
      if (name_eq(d + 24, nl, p, len)) { dir = child; found = true; break; }
      child = le32(d + 4);
    }
    if (found) {
      if (last) { *e = (RomfsEntry){0, 0, true}; return true; }
      p = end + 1;
      while (*p == '/') p++;
      continue;
    }
    if (!last) return false;
    for (int guard = 0; file != 0xFFFFFFFFu && guard < 1000000; guard++) { /* arquivos */
      if ((uint64_t)file + 0x20 > x->romfs_filemeta_size) return false;
      const uint8_t *f = n->romfs_fm + file;
      uint32_t nl = le32(f + 28);
      if ((uint64_t)file + 0x20 + nl > x->romfs_filemeta_size) return false;
      if (name_eq(f + 32, nl, p, len)) {
        *e = (RomfsEntry){x->romfs_l3_off + x->romfs_data_off + le64(f + 8), le64(f + 16), false};
        return true;
      }
      file = le32(f + 4);
    }
    return false;
  }
}

bool romfs_read(N3DS *n, const RomfsEntry *e, uint64_t pos, void *dst, size_t len) {
  if (e->is_dir || pos > e->size || len > e->size - pos) return false;
  return rom_read(&n->rom, e->off + pos, dst, len);
}

/* percorre toda a árvore: número de arquivos (negativo se a árvore estiver corrompida) e total de bytes */
static int walk(N3DS *n, uint32_t dir, int depth, uint32_t *bytes, int *budget) {
  Ncch *x = &n->ncch;
  if (depth > 64 || --*budget < 0) return -1;
  int count = 0;
  uint32_t file = le32(n->romfs_dm + dir + 12), child = le32(n->romfs_dm + dir + 8);
  while (file != 0xFFFFFFFFu) {
    if ((uint64_t)file + 0x20 > x->romfs_filemeta_size || --*budget < 0) return -1;
    const uint8_t *f = n->romfs_fm + file;
    uint64_t sz = le64(f + 16);
    *bytes += (uint32_t)sz;
    count++;
    file = le32(f + 4);
  }
  while (child != 0xFFFFFFFFu) {
    if ((uint64_t)child + 0x18 > x->romfs_dirmeta_size) return -1;
    int c = walk(n, child, depth + 1, bytes, budget);
    if (c < 0) return -1;
    count += c;
    child = le32(n->romfs_dm + child + 4);
  }
  return count;
}

int romfs_count(N3DS *n, uint32_t *total_bytes) {
  uint32_t b = 0;
  int budget = 5000000;
  if (!romfs_ensure(n)) return -1;
  int c = walk(n, 0, 0, &b, &budget);
  if (total_bytes) *total_bytes = b;
  return c;
}
