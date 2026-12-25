/* O arquivo do depósito do GTS (gts.h). */
#include "gts.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compat.h"
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir(p, 0700)
#endif

#define MAGIC 0x53544752u /* "RGTS" */

static void empty(GtsData *d) { memset(d, 0, sizeof *d); d->magic = MAGIC; d->size = sizeof(GtsRec); d->next = 1; }
static bool sane(const GtsData *d) {
  if (d->magic != MAGIC || d->size != sizeof(GtsRec) || d->count > GTS_RECORDS) return false;
  for (uint32_t i = 0; i < d->count; i++) {
    const GtsRec *r = &d->rec[i];
    if (r->index_len > GTS_INDEX || r->poke_len > GTS_POKE || r->other_index_len > GTS_INDEX || r->other_len > GTS_POKE) return false;
  }
  return true;
}
#define HEAD offsetof(GtsData, rec)

bool gts_begin(Gts *g, const char *path, GtsData *memory) {
  memset(g, 0, sizeof *g);
  g->lock = -1;
  if (!path || !*path) { /* também numa cópia: só o gts_commit vale */
    if (!memory || !(g->d = malloc(sizeof *g->d))) return false;
    if (sane(memory)) memcpy(g->d, memory, sizeof *memory); else empty(g->d);
    g->memory = memory;
    return true;
  }
  char lock[640];
  snprintf(g->path, sizeof g->path, "%s", path);
  snprintf(lock, sizeof lock, "%s.lock", path);
  g->lock = open(lock, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
  bool held = false;
  for (int i = 0; g->lock >= 0 && i < 100 && !(held = flock(g->lock, LOCK_EX | LOCK_NB) == 0); i++) nanosleep(&(struct timespec){0, 5000000}, NULL);
  g->d = held ? malloc(sizeof *g->d) : NULL;
  if (!g->d) { gts_end(g); return false; }
  empty(g->d);
  FILE *f = fopen(path, "rb");
  if (!f) return true;
  size_t got = fread(g->d, 1, sizeof *g->d, f);
  fclose(f);
  if (got >= HEAD && sane(g->d) && got == HEAD + g->d->count * sizeof(GtsRec)) return true;
  fprintf(stderr, "o deposito do GTS esta estragado e nao foi mexido: %s\n", path); /* há Pokémon ali: melhor recusar do que recomeçar por cima */
  gts_end(g);
  return false;
}
bool gts_commit(Gts *g) {
  if (g->memory) { memcpy(g->memory, g->d, sizeof *g->d); return true; }
  char tmp[640];
  snprintf(tmp, sizeof tmp, "%s.tmp", g->path);
  FILE *f = fopen(tmp, "wb");
  if (!f) return false;
  size_t n = HEAD + g->d->count * sizeof(GtsRec);
  bool ok = fwrite(g->d, 1, n, f) == n;
  ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
  ok = fclose(f) == 0 && ok;
  if (ok) ok = rename(tmp, g->path) == 0;
  if (!ok) remove(tmp);
  return ok;
}
void gts_end(Gts *g) {
  free(g->d);
  if (g->lock >= 0) close(g->lock); /* fechar solta a trava */
  memset(g, 0, sizeof *g);
  g->lock = -1;
}

void gts_remove(Gts *g, GtsRec *r) {
  uint32_t i = (uint32_t)(r - g->d->rec);
  memmove(r, r + 1, (g->d->count - i - 1) * sizeof *r);
  g->d->count--;
}
GtsRec *gts_add(Gts *g) {
  if (g->d->count == GTS_RECORDS) {
    for (uint32_t i = 0; i < g->d->count; i++) if (g->d->rec[i].kind == GTS_CARD) { gts_remove(g, &g->d->rec[i]); break; } /* as fichas mais velhas cedem o lugar; Pokémon, nunca */
    if (g->d->count == GTS_RECORDS) return NULL;
  }
  GtsRec *r = &g->d->rec[g->d->count++];
  memset(r, 0, sizeof *r);
  r->id = g->d->next++;
  r->version = 1;
  return r;
}
GtsRec *gts_by_id(Gts *g, uint64_t id) { for (uint32_t i = 0; i < g->d->count; i++) if (g->d->rec[i].id == id) return &g->d->rec[i]; return NULL; }

bool gts_default_path(char *out, size_t n, const char *gen) {
  char dir[512];
#ifdef _WIN32
  const char *base = getenv("APPDATA");
  if (!base || !*base || strlen(base) > 400) return false;
  snprintf(dir, sizeof dir, "%s\\rom-capsule", base);
  if (make_dir(dir) != 0 && errno != EEXIST) return false;
  return snprintf(out, n, "%s\\gts-%s.dat", dir, gen) < (int)n;
#else
  const char *x = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
  if (x && *x && strlen(x) < 400) snprintf(dir, sizeof dir, "%s", x);
  else if (home && *home && strlen(home) < 380) snprintf(dir, sizeof dir, "%s/.local/share", home);
  else return false;
  size_t k = strlen(dir);
  make_dir(dir);
  snprintf(dir + k, sizeof dir - k, "/rom-capsule");
  if (make_dir(dir) != 0 && errno != EEXIST) return false;
  return snprintf(out, n, "%s/gts-%s.dat", dir, gen) < (int)n;
#endif
}
