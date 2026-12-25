/* Sistema de arquivos gravável do 3DS (os archives de save): SaveData (4), ExtSaveData (6, 7, 0x1234567B, 0x567890B4), SDMC (9, 0xA) e SystemSaveData (8).
 * Tudo vive numa árvore em memória (caminho completo -> nó) e, quando há `save_path`, é gravada inteira num único arquivo a cada alteração (por um
 * arquivo temporário e uma troca atômica). O formato do arquivo é próprio deste projeto e não tem relação com o de nenhum console ou emulador.
 * IDs de comando, formatos de argumento e códigos de erro da documentação pública (3dbrew) e do que os jogos fazem. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compat.h"
#include "n3ds.h"
#include "savefile.h"

/* códigos de resultado: macros e não enum, porque passam do intervalo de int */
#define FS_E_NOT_FOUND 0xC8804464u
#define FS_E_EXISTS 0xC82044BEu
#define FS_E_NOT_FORMATTED 0xC8A04554u
#define FS_E_EXT_MISSING 0xC8804478u
#define FS_E_NOT_EMPTY 0xC82044B1u
#define FS_E_INVALID 0xE0E046BEu
#define FS_E_NOMEM 0xD86007F3u
enum { MAX_NODES = 4096, MAX_FILE = 16 << 20 };

typedef struct { char *path; bool dir; uint8_t photo; uint8_t *data; uint64_t size, cap; } FsNode; /* photo: uma foto que o jogo gravou no cartão SD (1), já fechou (2) e a janela ainda não copiou para o PC */
struct FsStore { FsNode node[MAX_NODES]; int count; bool dirty; };

static FsStore *store(N3DS *n) {
  if (!n->fs) n->fs = calloc(1, sizeof(FsStore));
  return n->fs;
}

static FsNode *find(FsStore *s, const char *path) {
  for (int i = 0; i < s->count; i++) if (s->node[i].path && !strcmp(s->node[i].path, path)) return &s->node[i];
  return NULL;
}

static FsNode *add(FsStore *s, const char *path, bool dir) {
  FsNode *f = find(s, path);
  if (f) return f;
  int slot = -1;
  for (int i = 0; i < s->count; i++) if (!s->node[i].path) { slot = i; break; }
  if (slot < 0) { if (s->count >= MAX_NODES) return NULL; slot = s->count++; }
  FsNode *nd = &s->node[slot];
  memset(nd, 0, sizeof *nd);
  nd->path = strdup(path);
  nd->dir = dir;
  s->dirty = true;
  return nd;
}

static void drop(FsStore *s, FsNode *nd) {
  free(nd->path); free(nd->data);
  memset(nd, 0, sizeof *nd);
  s->dirty = true;
}

/* ---- persistência */
#define MAGIC 0x33534650u /* "PFS3" */

static void put32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static bool get32(FILE *f, uint32_t *v) { return fread(v, 4, 1, f) == 1; }

void fsstore_save(N3DS *n) {
  FsStore *s = n->fs;
  if (!s || !s->dirty || !n->save_path[0]) return;
  char tmp[600];
  snprintf(tmp, sizeof tmp, "%s.tmp", n->save_path);
  FILE *f = fopen(tmp, "wb");
  if (!f) return;
  int live = 0;
  for (int i = 0; i < s->count; i++) if (s->node[i].path) live++;
  put32(f, MAGIC); put32(f, (uint32_t)live);
  for (int i = 0; i < s->count; i++) {
    FsNode *nd = &s->node[i];
    if (!nd->path) continue;
    uint32_t pl = (uint32_t)strlen(nd->path);
    put32(f, pl); fwrite(nd->path, 1, pl, f);
    put32(f, nd->dir ? 1u : 0u); put32(f, (uint32_t)nd->size);
    if (nd->size) fwrite(nd->data, 1, (size_t)nd->size, f);
  }
  bool ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && !ferror(f); /* no disco antes da troca: uma queda de energia deixa o save antigo ou o novo, nunca um pedaço */
  ok = fclose(f) == 0 && ok;
  if (ok && n->save_pause_ms && n->delay_ms && n->save_count++ >= n->save_pause_after) n->delay_ms(n->save_pause_ms);
  if (ok && rename(tmp, n->save_path) == 0) s->dirty = false;
  else remove(tmp);
}

/* lê o arquivo inteiro; false se ele não é um save deste motor ou está truncado ou danificado (o que deu para ler fica na árvore) */
static bool load_file(FsStore *s, FILE *f) {
  uint32_t magic, count;
  if (!get32(f, &magic) || magic != MAGIC || !get32(f, &count) || count > MAX_NODES) return false;
  for (uint32_t i = 0; i < count; i++) {
    uint32_t pl, dir, size;
    if (!get32(f, &pl) || pl > 500) return false;
    char path[512];
    if (fread(path, 1, pl, f) != pl) return false;
    path[pl] = 0;
    if (!get32(f, &dir) || !get32(f, &size) || size > MAX_FILE) return false;
    FsNode *nd = add(s, path, dir != 0);
    if (!nd) return false;
    if (size) {
      nd->data = malloc(size);
      if (!nd->data || fread(nd->data, 1, size, f) != size) return false;
      nd->size = nd->cap = size;
    }
  }
  return true;
}

void fsstore_load(N3DS *n) {
  FsStore *s = store(n);
  if (!s || !n->save_path[0]) return;
  FILE *f = fopen(n->save_path, "rb");
  if (!f) return;
  long len = savefile_size(f);
  bool ok = load_file(s, f);
  fclose(f);
  s->dirty = false;
  if (ok || len == 0) return; /* um arquivo vazio não tem o que perder */
  /* o arquivo vai ser regravado por cima na próxima alteração do jogo: antes disso o original é copiado para <save>.orig */
  char copy[1100];
  if (savefile_keep_copy(n->save_path, copy, sizeof copy))
    fprintf(stderr, "%s: o arquivo não é um save deste motor ou está danificado; uma cópia do original foi guardada em %s e o jogo usa o que deu para ler\n", n->save_path, copy);
  else
    fprintf(stderr, "%s: o arquivo não é um save deste motor ou está danificado, e não foi possível guardar uma cópia dele\n", n->save_path);
}

void fsstore_free(N3DS *n) {
  FsStore *s = n->fs;
  if (!s) return;
  for (int i = 0; i < s->count; i++) { free(s->node[i].path); free(s->node[i].data); }
  free(s);
  n->fs = NULL;
}

/* ---- archives: o prefixo identifica o archive dentro da árvore ("4:", "6:00000000000A1234:", "9:") */
static int kind_of(uint32_t id) {
  switch (id) {
  case 4: return FSK_SAVE;
  case 6: case 7: case 0x1234567B: case 0x567890B4: case 0x567890B2: return FSK_EXT;
  case 8: return FSK_SYSSAVE;
  case 9: case 0xA: return FSK_SDMC;
  default: return 0;
  }
}

static void make_prefix(uint32_t id, const uint8_t *path, uint32_t len, char *out, size_t cap) {
  int k = kind_of(id);
  if (k == FSK_SAVE) snprintf(out, cap, "4:");
  else if (k == FSK_SDMC) snprintf(out, cap, "9:");
  else {
    uint32_t lo = 0, hi = 0;
    if (len >= 12) { memcpy(&lo, path + 4, 4); memcpy(&hi, path + 8, 4); }
    snprintf(out, cap, "%u:%08X%08X:", k == FSK_SYSSAVE ? 8u : 6u, hi, lo);
  }
}

bool fsstore_is_archive(uint32_t id) { return kind_of(id) != 0; }

/* OpenArchive: devolve 0 e o prefixo, ou o código de erro (um save que não foi formatado ou um ExtSaveData que não existe) */
uint32_t fsstore_open_archive(N3DS *n, uint32_t id, const uint8_t *path, uint32_t len, char *prefix, size_t cap) {
  FsStore *s = store(n);
  if (!s) return FS_E_NOMEM;
  int k = kind_of(id);
  if (!k) return FS_E_NOT_FOUND;
  make_prefix(id, path, len, prefix, cap);
  if (k == FSK_SDMC) { add(s, prefix, true); return 0; }
  if (!find(s, prefix)) return k == FSK_SAVE ? FS_E_NOT_FORMATTED : FS_E_EXT_MISSING;
  return 0;
}

uint32_t fsstore_format(N3DS *n, uint32_t id, const uint8_t *path, uint32_t len, uint32_t dirs, uint32_t files) {
  FsStore *s = store(n);
  char prefix[64];
  if (!s || !kind_of(id)) return FS_E_NOT_FOUND;
  make_prefix(id, path, len, prefix, sizeof prefix);
  /* formatar apaga o conteúdo anterior do archive */
  size_t pl = strlen(prefix);
  for (int i = 0; i < s->count; i++) if (s->node[i].path && !strncmp(s->node[i].path, prefix, pl)) drop(s, &s->node[i]);
  FsNode *mk = add(s, prefix, true);
  if (!mk) return FS_E_NOMEM;
  free(mk->data);
  mk->data = malloc(12);
  if (mk->data) { uint32_t info[3] = {0x80000, dirs, files}; memcpy(mk->data, info, 12); mk->size = mk->cap = 12; }
  fsstore_save(n);
  return 0;
}

uint32_t fsstore_delete_archive(N3DS *n, uint32_t id, const uint8_t *path, uint32_t len) {
  FsStore *s = store(n);
  char prefix[64];
  if (!s || !kind_of(id)) return FS_E_NOT_FOUND;
  make_prefix(id, path, len, prefix, sizeof prefix);
  size_t pl = strlen(prefix);
  bool any = false;
  for (int i = 0; i < s->count; i++) if (s->node[i].path && !strncmp(s->node[i].path, prefix, pl)) { drop(s, &s->node[i]); any = true; }
  fsstore_save(n);
  return any ? 0 : FS_E_NOT_FOUND;
}

/* GetFormatInfo: tamanho total, número de pastas e de arquivos com que o archive foi formatado */
bool fsstore_format_info(N3DS *n, const char *prefix, uint32_t out[3]) {
  FsNode *mk = n->fs ? find(n->fs, prefix) : NULL;
  if (!mk || mk->size < 12) return false;
  memcpy(out, mk->data, 12);
  return true;
}

/* ---- arquivos e pastas: `path` é o caminho dentro do archive ("/main"), o nó completo é prefixo + caminho */
static void full(char *out, size_t cap, const char *prefix, const char *path) { snprintf(out, cap, "%s%s", prefix, path[0] == '/' ? path + 1 : path); }

static bool parent_ok(FsStore *s, const char *prefix, const char *fullpath) {
  const char *slash = strrchr(fullpath, '/');
  if (!slash) return true;
  char par[512];
  size_t l = (size_t)(slash - fullpath);
  if (l >= sizeof par) return false;
  memcpy(par, fullpath, l); par[l] = 0;
  if (l <= strlen(prefix)) return true;
  FsNode *p = find(s, par);
  return p && p->dir;
}

uint32_t fsstore_create_file(N3DS *n, const char *prefix, const char *path, uint64_t size) {
  FsStore *s = store(n);
  char fp[512];
  if (!s || size > MAX_FILE) return FS_E_INVALID;
  full(fp, sizeof fp, prefix, path);
  if (find(s, fp)) return FS_E_EXISTS;
  if (!parent_ok(s, prefix, fp)) return FS_E_NOT_FOUND;
  FsNode *nd = add(s, fp, false);
  if (!nd) return FS_E_NOMEM;
  if (size) { nd->data = calloc(1, (size_t)size); if (!nd->data) return FS_E_NOMEM; nd->size = nd->cap = size; }
  fsstore_save(n);
  return 0;
}

uint32_t fsstore_create_dir(N3DS *n, const char *prefix, const char *path) {
  FsStore *s = store(n);
  char fp[512];
  if (!s) return FS_E_NOMEM;
  full(fp, sizeof fp, prefix, path);
  if (find(s, fp)) return FS_E_EXISTS;
  if (!parent_ok(s, prefix, fp)) return FS_E_NOT_FOUND;
  if (!add(s, fp, true)) return FS_E_NOMEM;
  fsstore_save(n);
  return 0;
}

bool fsstore_has_dir(N3DS *n, const char *prefix, const char *path) {
  char fp[512];
  full(fp, sizeof fp, prefix, path);
  FsNode *nd = n->fs ? find(n->fs, fp) : NULL;
  return nd && nd->dir;
}

uint32_t fsstore_delete(N3DS *n, const char *prefix, const char *path, bool want_dir, bool recursive) {
  FsStore *s = store(n);
  char fp[512];
  if (!s) return FS_E_NOMEM;
  full(fp, sizeof fp, prefix, path);
  FsNode *nd = find(s, fp);
  if (!nd || nd->dir != want_dir) return FS_E_NOT_FOUND;
  if (want_dir) {
    size_t l = strlen(fp);
    for (int i = 0; i < s->count; i++) {
      FsNode *c = &s->node[i];
      if (c->path && c != nd && !strncmp(c->path, fp, l) && c->path[l] == '/') { if (!recursive) return FS_E_NOT_EMPTY; drop(s, c); }
    }
  }
  drop(s, nd);
  fsstore_save(n);
  return 0;
}

/* devolve o índice do nó (>= 0) ou -1 */
int fsstore_open_file(N3DS *n, const char *prefix, const char *path, uint32_t flags, uint32_t *err) {
  FsStore *s = store(n);
  char fp[512];
  *err = 0;
  if (!s) { *err = FS_E_NOMEM; return -1; }
  full(fp, sizeof fp, prefix, path);
  FsNode *nd = find(s, fp);
  if (!nd && (flags & 4)) { /* criar */
    if (!parent_ok(s, prefix, fp)) { *err = FS_E_NOT_FOUND; return -1; }
    nd = add(s, fp, false);
    if (!nd) { *err = FS_E_NOMEM; return -1; }
    fsstore_save(n);
  }
  if (!nd || nd->dir) { *err = FS_E_NOT_FOUND; return -1; }
  return (int)(nd - s->node);
}

uint64_t fsstore_size(N3DS *n, int idx) { return n->fs && idx >= 0 && idx < n->fs->count ? n->fs->node[idx].size : 0; }

uint32_t fsstore_read(N3DS *n, int idx, uint64_t off, uint8_t *dst, uint32_t len, uint32_t *got) {
  FsStore *s = n->fs;
  *got = 0;
  if (!s || idx < 0 || idx >= s->count || !s->node[idx].path) return FS_E_INVALID;
  FsNode *nd = &s->node[idx];
  if (off >= nd->size) return 0;
  uint64_t k = nd->size - off;
  if (k > len) k = len;
  memcpy(dst, nd->data + off, (size_t)k);
  *got = (uint32_t)k;
  return 0;
}

static bool grow(FsNode *nd, uint64_t need) {
  if (need > MAX_FILE) return false;
  if (need > nd->cap) {
    uint64_t cap = nd->cap ? nd->cap : 4096;
    while (cap < need) cap *= 2;
    if (cap > MAX_FILE) cap = MAX_FILE;
    uint8_t *p = realloc(nd->data, (size_t)cap);
    if (!p) return false;
    memset(p + nd->cap, 0, (size_t)(cap - nd->cap));
    nd->data = p; nd->cap = cap;
  }
  return true;
}

uint32_t fsstore_write(N3DS *n, int idx, uint64_t off, const uint8_t *src, uint32_t len, uint32_t *wrote) {
  FsStore *s = n->fs;
  *wrote = 0;
  if (!s || idx < 0 || idx >= s->count || !s->node[idx].path) return FS_E_INVALID;
  FsNode *nd = &s->node[idx];
  if (!grow(nd, off + len)) return FS_E_NOMEM;
  memcpy(nd->data + off, src, len);
  if (off + len > nd->size) nd->size = off + len;
  s->dirty = true;
  nd->photo = !strncmp(nd->path, "9:DCIM/", 7);
  *wrote = len;
  return 0;
}

const uint8_t *fsstore_photo(N3DS *n, const char **name, size_t *size) {
  FsStore *s = n->fs;
  if (!s) return NULL;
  for (int i = 0; i < s->count; i++) {
    FsNode *nd = &s->node[i];
    if (!nd->path || nd->photo != 2 || !nd->data) continue;
    nd->photo = 0;
    *name = strrchr(nd->path, '/') + 1; *size = (size_t)nd->size;
    return nd->data;
  }
  return NULL;
}

uint32_t fsstore_set_size(N3DS *n, int idx, uint64_t size) {
  FsStore *s = n->fs;
  if (!s || idx < 0 || idx >= s->count || !s->node[idx].path) return FS_E_INVALID;
  FsNode *nd = &s->node[idx];
  if (!grow(nd, size)) return FS_E_NOMEM;
  if (size < nd->size) memset(nd->data + size, 0, (size_t)(nd->size - size));
  nd->size = size;
  s->dirty = true;
  return 0;
}

uint32_t fsstore_rename(N3DS *n, const char *prefix, const char *from, const char *to, bool dir) {
  FsStore *s = store(n);
  char a[512], b[512];
  if (!s) return FS_E_NOMEM;
  full(a, sizeof a, prefix, from); full(b, sizeof b, prefix, to);
  FsNode *nd = find(s, a);
  if (!nd || nd->dir != dir) return FS_E_NOT_FOUND;
  if (find(s, b)) return FS_E_EXISTS;
  size_t la = strlen(a);
  for (int i = 0; i < s->count; i++) {
    FsNode *c = &s->node[i];
    if (!c->path) continue;
    if (c == nd || (dir && !strncmp(c->path, a, la) && c->path[la] == '/')) {
      char np[1100];
      snprintf(np, sizeof np, "%s%s", b, c->path + la);
      free(c->path);
      c->path = strdup(np);
    }
  }
  s->dirty = true;
  fsstore_save(n);
  return 0;
}

void fsstore_flush(N3DS *n) {
  for (int i = 0; n->fs && i < n->fs->count; i++) if (n->fs->node[i].photo) n->fs->node[i].photo = 2;
  fsstore_save(n);
}

/* quantidade de entradas diretas de uma pasta e o i-ésimo nome/tipo (para OpenDirectory/Read) */
int fsstore_list(N3DS *n, const char *prefix, const char *path, int which, char *name, size_t cap, bool *is_dir, uint64_t *size) {
  FsStore *s = store(n);
  char fp[512];
  if (!s) return -1;
  full(fp, sizeof fp, prefix, path);
  size_t l = strlen(fp);
  if (l && fp[l - 1] != '/' && l > strlen(prefix)) { fp[l++] = '/'; fp[l] = 0; }
  int seen = 0;
  for (int i = 0; i < s->count; i++) {
    FsNode *c = &s->node[i];
    if (!c->path || strncmp(c->path, fp, l) || !c->path[l] || strchr(c->path + l, '/')) continue;
    if (!strcmp(c->path, prefix)) continue;
    if (seen == which) { snprintf(name, cap, "%s", c->path + l); *is_dir = c->dir; *size = c->size; return 1; }
    seen++;
  }
  return 0;
}

/* Dois processos com o mesmo save se atropelam: o que gravar por último apaga o progresso do outro. Uma trava (flock) num arquivo ao lado do save deixa só um
 * por vez (como no Game Boy, no GBA e no DS); se a trava não puder ser criada ou o sistema de arquivos não suportar, segue sem ela. false = outra janela já usa o save. */
static bool save_lock(N3DS *n) {
  if (n->lock_fd > 0) close(n->lock_fd);
  n->lock_fd = -1;
  n->lock_busy = false;
  if (!n->save_path[0]) return true;
  char lp[sizeof n->save_path + 8];
  snprintf(lp, sizeof lp, "%s.lock", n->save_path);
  int fd = open(lp, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
  if (fd < 0) return true;
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
    bool busy = errno == EWOULDBLOCK;
    close(fd);
    if (busy) {
      n->lock_busy = true;
      fprintf(stderr, "%s: outra janela deste jogo já está usando este save; feche-a ou abra esta com --perfil 2\n", n->save_path);
    }
    return !busy;
  }
  n->lock_fd = fd;
  return true;
}

/* define o arquivo do save: se ele existe, o conteúdo dele substitui o da memória; senão a memória atual passa a ser gravada nele. false se outra janela já usa esse save
 * (o caminho fica vazio e nada é lido nem gravado) */
bool n3ds_set_save_path(N3DS *n, const char *path) {
  snprintf(n->save_path, sizeof n->save_path, "%s", path ? path : "");
  if (!save_lock(n)) { n->save_path[0] = 0; return false; }
  FILE *f = n->save_path[0] ? fopen(n->save_path, "rb") : NULL;
  if (f) {
    fclose(f);
    fsstore_free(n);
    fsstore_load(n);
  } else if (n->fs) n->fs->dirty = true;
  return true;
}
