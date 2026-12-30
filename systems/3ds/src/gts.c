/* Os armários em arquivo e o do GTS (gts.h). */
#ifdef _WIN32
#define _CRT_RAND_S /* rand_s */
#endif
#include "gts.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "compat.h"
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir(p, 0700)
#endif

static void empty(const ShelfKind *k, ShelfHead *d) { memset(d, 0, sizeof *d); d->magic = k->magic; d->size = k->size; d->next = 1; }
static size_t bytes(const ShelfKind *k, uint32_t count) { return sizeof(ShelfHead) + (size_t)count * k->size; }
static bool dice(uint8_t *o, size_t n) { /* o sorteio do sistema */
#ifdef _WIN32
  for (size_t i = 0; i < n; i++) { unsigned v; if (rand_s(&v)) return false; o[i] = (uint8_t)v; }
  return true;
#else
  FILE *f = fopen("/dev/urandom", "rb");
  bool ok = f && fread(o, 1, n, f) == n;
  if (f) fclose(f);
  return ok;
#endif
}
uint32_t shelf_dice(void) { uint32_t v = 0; if (!dice((uint8_t *)&v, sizeof v)) v = (uint32_t)time(NULL) * 2654435761u; return v; }
static uint8_t *rec(const ShelfKind *k, ShelfHead *d, uint32_t i) { return (uint8_t *)d + bytes(k, i); }
static bool sane(const ShelfKind *k, ShelfHead *d) {
  if (d->magic != k->magic || d->size != k->size || d->count > k->max) return false;
  for (uint32_t i = 0; i < d->count; i++) if (!k->sane(rec(k, d, i))) return false;
  return true;
}

bool shelf_begin(Shelf *s, const ShelfKind *kind, const char *path, void *memory) {
  memset(s, 0, sizeof *s);
  s->lock = -1;
  s->kind = kind;
  if (!path || !*path) { /* também numa cópia: só o shelf_commit vale */
    if (!memory || !(s->d = malloc(bytes(kind, kind->max)))) return false;
    if (sane(kind, memory)) memcpy(s->d, memory, bytes(kind, ((ShelfHead *)memory)->count)); else empty(kind, s->d);
    s->memory = memory;
    return true;
  }
  char lock[640];
  snprintf(s->path, sizeof s->path, "%s", path);
  snprintf(lock, sizeof lock, "%s.lock", path);
  s->lock = open(lock, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
  bool held = false;
  for (int i = 0; s->lock >= 0 && i < 100 && !(held = flock(s->lock, LOCK_EX | LOCK_NB) == 0); i++) nanosleep(&(struct timespec){0, 5000000}, NULL);
  s->d = held ? malloc(bytes(kind, kind->max)) : NULL;
  if (!s->d) { shelf_end(s); return false; }
  empty(kind, s->d);
  FILE *f = fopen(path, "rb");
  if (!f) return true;
  size_t got = fread(s->d, 1, bytes(kind, kind->max), f);
  fclose(f);
  if (got >= sizeof(ShelfHead) && s->d->count <= kind->max && got == bytes(kind, s->d->count) && sane(kind, s->d)) return true;
  fprintf(stderr, "%s esta estragado e nao foi mexido: %s\n", kind->what, path); /* há coisa do jogador ali: melhor recusar do que recomeçar por cima */
  shelf_end(s);
  return false;
}
bool shelf_commit(Shelf *s) {
  ShelfHead head = *s->d;
  head.count = shelf_own(s);
  if (s->memory) {
    memcpy(s->memory, &head, sizeof head);
    for (uint32_t i = 0, k = 0; i < s->d->count; i++) if (!shelf_guest_of(s, i)) memcpy(rec(s->kind, s->memory, k++), shelf_at(s, i), s->kind->size);
    return true;
  }
  char tmp[640];
  snprintf(tmp, sizeof tmp, "%s.tmp", s->path);
  FILE *f = fopen(tmp, "wb");
  if (!f) return false;
  bool ok = fwrite(&head, sizeof head, 1, f) == 1;
  for (uint32_t i = 0; ok && i < s->d->count; i++) if (!shelf_guest_of(s, i)) ok = fwrite(shelf_at(s, i), s->kind->size, 1, f) == 1;
  ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
  ok = fclose(f) == 0 && ok;
  if (ok) ok = rename(tmp, s->path) == 0;
  if (!ok) remove(tmp);
  return ok;
}
void shelf_end(Shelf *s) {
  free(s->d);
  free(s->from);
  if (s->lock >= 0) close(s->lock); /* fechar solta a trava */
  memset(s, 0, sizeof *s);
  s->lock = -1;
}
void *shelf_at(Shelf *s, uint32_t i) { return rec(s->kind, s->d, i); }
void *shelf_add(Shelf *s) {
  if (shelf_own(s) >= s->kind->max) return NULL;
  if (s->from) s->from[s->d->count] = NULL;
  return memset(rec(s->kind, s->d, s->d->count++), 0, s->kind->size);
}
bool shelf_guests(Shelf *s, uint32_t n) {
  uint32_t cap = s->kind->max + n;
  ShelfHead *d = realloc(s->d, bytes(s->kind, cap));
  if (d) s->d = d;
  s->from = d ? calloc(cap, sizeof *s->from) : NULL;
  s->cap = cap;
  return s->from != NULL;
}
void *shelf_guest(Shelf *s, const void *from) { s->from[s->d->count] = from; return rec(s->kind, s->d, s->d->count++); }
const void *shelf_guest_of(const Shelf *s, uint32_t i) { return s->from ? s->from[i] : NULL; }
uint32_t shelf_own(const Shelf *s) { uint32_t k = 0; for (uint32_t i = 0; i < s->d->count; i++) k += !shelf_guest_of(s, i); return k; }
void shelf_remove(Shelf *s, uint32_t i) {
  uint8_t *r = rec(s->kind, s->d, i);
  memmove(r, r + s->kind->size, (size_t)(s->d->count - i - 1) * s->kind->size);
  if (s->from) memmove(s->from + i, s->from + i + 1, (s->d->count - i - 1) * sizeof *s->from);
  s->d->count--;
}

static bool gts_sane(const void *p) { const GtsRec *r = p; return r->index_len <= GTS_INDEX && r->poke_len <= GTS_POKE && r->other_index_len <= GTS_INDEX && r->other_len <= GTS_POKE; }
const ShelfKind GTS_KIND = {0x53544752u /* "RGTS" */, sizeof(GtsRec), GTS_RECORDS, gts_sane, "o deposito do GTS", offsetof(GtsRec, id)};
_Static_assert(offsetof(GtsData, rec) == sizeof(ShelfHead), "o cabeçalho do depósito é o do armário");
bool gts_begin(Gts *g, const char *path, GtsData *memory) { bool ok = shelf_begin(&g->shelf, &GTS_KIND, path, memory); g->d = (GtsData *)g->shelf.d; return ok; }
bool gts_commit(Gts *g) { return shelf_commit(&g->shelf); }
void gts_end(Gts *g) { shelf_end(&g->shelf); g->d = NULL; }
void gts_remove(Gts *g, GtsRec *r) { shelf_remove(&g->shelf, (uint32_t)(r - g->d->rec)); }
GtsRec *gts_add(Gts *g) {
  if (shelf_own(&g->shelf) >= GTS_RECORDS) {
    for (uint32_t i = 0; i < g->d->count; i++) if (g->d->rec[i].kind == GTS_CARD && !shelf_guest_of(&g->shelf, i)) { gts_remove(g, &g->d->rec[i]); break; } /* as fichas mais velhas cedem o lugar; Pokémon, nunca */
    if (shelf_own(&g->shelf) >= GTS_RECORDS) return NULL;
  }
  GtsRec *r = shelf_add(&g->shelf);
  r->id = g->d->next++;
  r->version = 1;
  return r;
}
GtsRec *gts_by_id(Gts *g, uint64_t id) { for (uint32_t i = 0; i < g->d->count; i++) if (g->d->rec[i].id == id) return &g->d->rec[i]; return NULL; }

static bool data_file(char *out, size_t n, const char *name) { /* na pasta de dados do usuário, que é criada */
  char dir[512];
#ifdef _WIN32
  const char *base = getenv("APPDATA");
  if (!base || !*base || strlen(base) > 400) return false;
  snprintf(dir, sizeof dir, "%s\\rom-capsule", base);
  if (make_dir(dir) != 0 && errno != EEXIST) return false;
  return snprintf(out, n, "%s\\%s", dir, name) < (int)n;
#else
  const char *x = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
  if (x && *x && strlen(x) < 400) snprintf(dir, sizeof dir, "%s", x);
  else if (home && *home && strlen(home) < 380) snprintf(dir, sizeof dir, "%s/.local/share", home);
  else return false;
  size_t k = strlen(dir);
  make_dir(dir);
  snprintf(dir + k, sizeof dir - k, "/rom-capsule");
  if (make_dir(dir) != 0 && errno != EEXIST) return false;
  return snprintf(out, n, "%s/%s", dir, name) < (int)n;
#endif
}
bool gts_default_path(char *out, size_t n, const char *gen) {
  char name[64];
  return snprintf(name, sizeof name, "gts-%s.dat", gen) < (int)sizeof name && data_file(out, n, name);
}
bool gts_computer(char *out, size_t n) {
  char path[600], id[33] = "";
  if (n < sizeof id || !data_file(path, sizeof path, "computador.txt")) return false;
  for (int turn = 0; turn < 50; turn++) {
    FILE *f = fopen(path, "rb");
    size_t got = f ? fread(id, 1, 32, f) : 0;
    if (f) fclose(f);
    if (got == 32 && strspn(id, "0123456789abcdef") == 32) { memcpy(out, id, 33); return true; }
    if (f) { nanosleep(&(struct timespec){0, 5000000}, NULL); if (turn < 40) continue; remove(path); } /* outra janela o está criando agora; se não acabar, ficou pela metade */
    uint8_t r[16];
    if (!dice(r, sizeof r)) return false;
    int fd = open(path, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600); /* só uma janela o cria; as outras leem */
    if (fd < 0) continue;
    for (int i = 0; i < 16; i++) snprintf(id + 2 * i, 3, "%02x", r[i]);
    bool ok = write(fd, id, 32) == 32;
    close(fd);
    if (!ok) remove(path);
  }
  return false;
}
