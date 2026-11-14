#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "plat.h"

typedef struct { char *sec, *key, *val; } Item;
struct PknState { Item *v; size_t n, cap; };

static char *dup(const char *s) {
  size_t n = strlen(s) + 1;
  char *d = malloc(n);
  if (d) memcpy(d, s, n);
  return d;
}

static Item *find(const PknState *s, const char *sec, const char *key) {
  for (size_t i = 0; i < s->n; i++) if (!strcmp(s->v[i].sec, sec) && !strcmp(s->v[i].key, key)) return &s->v[i];
  return NULL;
}

int pkn_state_set(PknState *s, const char *sec, const char *key, const char *val) {
  Item *it = find(s, sec, key);
  if (!val) { /* apaga */
    if (it) { free(it->sec); free(it->key); free(it->val); *it = s->v[--s->n]; }
    return 0;
  }
  char *v = dup(val);
  if (!v) return -1;
  for (char *p = v; *p; p++) if (*p == '\n' || *p == '\r') *p = ' ';
  if (it) { free(it->val); it->val = v; return 0; }
  if (s->n == s->cap) {
    size_t nc = s->cap ? s->cap * 2 : 32;
    Item *nv = realloc(s->v, nc * sizeof *nv);
    if (!nv) { free(v); return -1; }
    s->v = nv; s->cap = nc;
  }
  Item n = {dup(sec), dup(key), v};
  if (!n.sec || !n.key) { free(n.sec); free(n.key); free(v); return -1; }
  s->v[s->n++] = n;
  return 0;
}

const char *pkn_state_get(const PknState *s, const char *sec, const char *key, const char *def) {
  Item *it = find(s, sec, key);
  return it ? it->val : def;
}

void pkn_state_del_section(PknState *s, const char *sec) {
  for (size_t i = 0; i < s->n;) {
    if (strcmp(s->v[i].sec, sec) != 0) { i++; continue; }
    free(s->v[i].sec); free(s->v[i].key); free(s->v[i].val);
    s->v[i] = s->v[--s->n];
  }
}

PknState *pkn_state_load(const char *path) {
  PknState *s = calloc(1, sizeof *s);
  if (!s) return NULL;
  FILE *f = pkn_fopen(path, "rb");
  if (!f) return s;
  char line[8192], sec[256] = "";
  while (fgets(line, sizeof line, f)) {
    size_t n = strlen(line);
    while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
    char *p = line;
    if (n >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3; /* BOM de quem editou no Bloco de Notas */
    if (!*p || *p == '#' || *p == ';') continue;
    if (*p == '[') {
      char *e = strchr(p, ']');
      if (e && e - p - 1 < (long)sizeof sec && e - p > 1) { *e = 0; snprintf(sec, sizeof sec, "%s", p + 1); }
      else sec[0] = 0; /* seção inválida: as chaves seguintes são ignoradas */
      continue;
    }
    char *eq = strchr(p, '=');
    if (!sec[0] || !eq || eq == p) continue;
    *eq = 0;
    pkn_state_set(s, sec, p, eq + 1);
  }
  fclose(f);
  return s;
}

int pkn_state_save(const PknState *s, const char *path) {
  char dir[2048], tmp[2100];
  snprintf(dir, sizeof dir, "%s", path);
  char *cut = NULL;
  for (char *p = dir; *p; p++) if (*p == '/' || *p == '\\') cut = p;
  if (cut) { *cut = 0; if (dir[0] && pkn_mkdir_p(dir) != 0) return -1; }
  if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return -1;
  FILE *f = pkn_fopen(tmp, "wb");
  if (!f) return -1;
  int ok = fputs("# Estado do launcher do Pokemon-Native. Pode editar à mão com o launcher fechado.\n", f) >= 0;
  for (size_t i = 0; ok && i < s->n; i++) {
    int visto = 0; /* a seção é escrita uma vez, na posição da primeira chave dela */
    for (size_t j = 0; j < i; j++) if (!strcmp(s->v[j].sec, s->v[i].sec)) { visto = 1; break; }
    if (visto) continue;
    ok = fprintf(f, "\n[%s]\n", s->v[i].sec) >= 0;
    for (size_t j = i; ok && j < s->n; j++) if (!strcmp(s->v[j].sec, s->v[i].sec)) ok = fprintf(f, "%s=%s\n", s->v[j].key, s->v[j].val) >= 0;
  }
  if (fclose(f) != 0) ok = 0;
  if (ok) ok = pkn_replace(tmp, path) == 0;
  if (!ok) pkn_remove(tmp);
  return ok ? 0 : -1;
}

void pkn_state_free(PknState *s) {
  if (!s) return;
  for (size_t i = 0; i < s->n; i++) { free(s->v[i].sec); free(s->v[i].key); free(s->v[i].val); }
  free(s->v);
  free(s);
}
