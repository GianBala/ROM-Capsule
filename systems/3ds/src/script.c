#include "script.h"

#include <stdlib.h>
#include <string.h>

typedef enum { C_MEM, C_SCREEN, C_STABLE, C_CHANGED, C_FRAMES } CondKind;
enum { OP_EQ, OP_NE, OP_GE, OP_LE, OP_AND };

typedef struct {
  CondKind kind;
  bool neg;
  int op;
  uint32_t addr, val, mask;
  int x, y, w, h;
  unsigned tol10;           /* tolerância em décimos de nível por canal */
  uint8_t *ref;             /* o recorte de referência, RGB, w*h*3 */
  int n;
  uint32_t seen;            /* o último valor lido (memória) ou a diferença média em décimos (tela), para a mensagem de falha */
  char text[96];
} Cond;

typedef struct {
  char name[48];
  Cond cond[ROT_MAX_COND];
  int ncond;
  bool needs_screen;
  int limit;
  uint32_t press;
  int press_hold;
  bool has_touch;
  int tx, ty, touch_hold;
  uint32_t spam;
  int spam_period, spam_hold;
  char shot[256];
  int action_len;           /* quadros até as ações pontuais (aperta, toca) terminarem */
} Step;

struct Script {
  Step step[ROT_MAX_STEPS];
  int nstep;
  int cur, step_frame;
  bool failed;
  int used[ROT_MAX_STEPS];
  uint32_t *rgba;           /* a tela lida neste tick */
  bool have_screen;
  uint32_t start_hash, last_hash;
  int stable;
  bool changed;
  int blocking;             /* a primeira condição que ainda não vale no passo atual */
  char fail[240];
};

/* ---------------------------------------------------------------- leitura do arquivo e do PPM de referência */
static char *read_file(const char *path, size_t *n) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (sz < 0 || sz > (64L << 20)) { fclose(f); return NULL; }
  char *b = malloc((size_t)sz + 1);
  if (!b) { fclose(f); return NULL; }
  size_t got = fread(b, 1, (size_t)sz, f);
  fclose(f);
  b[got] = 0;
  *n = got;
  return b;
}

static bool ppm_int(const uint8_t **p, const uint8_t *end, int *v) {
  while (*p < end && (**p == ' ' || **p == '\n' || **p == '\r' || **p == '\t' || **p == '#')) {
    if (**p == '#') while (*p < end && **p != '\n') (*p)++;
    else (*p)++;
  }
  if (*p >= end || **p < '0' || **p > '9') return false;
  long x = 0;
  while (*p < end && **p >= '0' && **p <= '9') { x = x * 10 + (**p - '0'); if (x > 100000) return false; (*p)++; }
  *v = (int)x;
  return true;
}

/* o recorte (x, y, w, h) de um PPM P6 de ROT_W x ROT_H, em RGB */
static uint8_t *ppm_crop(const char *path, int x, int y, int w, int h, char *err, size_t errn) {
  size_t n;
  char *d = read_file(path, &n);
  if (!d) { snprintf(err, errn, "não consegui ler a referência '%s'", path); return NULL; }
  const uint8_t *p = (const uint8_t *)d, *end = p + n;
  int pw, ph, mx;
  uint8_t *out = NULL;
  if (n < 2 || p[0] != 'P' || p[1] != '6') { snprintf(err, errn, "'%s' não é um PPM P6", path); goto done; }
  p += 2;
  if (!ppm_int(&p, end, &pw) || !ppm_int(&p, end, &ph) || !ppm_int(&p, end, &mx) || mx != 255 || p >= end) { snprintf(err, errn, "cabeçalho do PPM '%s' inválido", path); goto done; }
  p++; /* o único espaço depois do valor máximo */
  if (pw != ROT_W || ph != ROT_H) { snprintf(err, errn, "'%s' tem %dx%d; a referência tem de ser um --shot de %dx%d", path, pw, ph, ROT_W, ROT_H); goto done; }
  if ((size_t)(end - p) < (size_t)pw * (size_t)ph * 3) { snprintf(err, errn, "'%s' está truncado", path); goto done; }
  out = malloc((size_t)w * (size_t)h * 3);
  if (!out) { snprintf(err, errn, "sem memória"); goto done; }
  for (int j = 0; j < h; j++) memcpy(out + (size_t)j * w * 3, p + ((size_t)(y + j) * pw + x) * 3, (size_t)w * 3);
done:
  free(d);
  return out;
}

/* ---------------------------------------------------------------- análise do texto */
static int split(char *line, char **tok, int max) {
  int n = 0;
  char *p = line;
  for (;;) {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (!*p || *p == '#') break;
    if (n == max) return -1;
    tok[n++] = p;
    while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
    if (*p) *p++ = 0;
  }
  return n;
}

static bool num(const char *s, uint32_t *v) {
  if (!*s || *s == '-') return false;
  char *e;
  unsigned long x = strtoul(s, &e, 0);
  if (*e || x > 0xFFFFFFFFul) return false;
  *v = (uint32_t)x;
  return true;
}

static bool inum(const char *s, int lo, int hi, int *v) {
  uint32_t x;
  if (!num(s, &x) || x < (uint32_t)lo || x > (uint32_t)hi) return false;
  *v = (int)x;
  return true;
}

static void script_cleanup(Script *s) {
  if (!s) return;
  for (int i = 0; i < s->nstep; i++) for (int j = 0; j < s->step[i].ncond; j++) free(s->step[i].cond[j].ref);
  free(s->rgba);
  free(s);
}

void script_free(Script *s) { script_cleanup(s); }

#define BAD(...) do { snprintf(err, errn, "linha %d: ", lineno); snprintf(err + strlen(err), errn - strlen(err), __VA_ARGS__); goto fail; } while (0)

/* um caminho do roteiro (referência de imagem, captura) é relativo à pasta do arquivo dele, a menos que seja absoluto */
static void resolve(char *out, size_t n, const char *dir, const char *rel) {
  if (rel[0] == '/' || rel[0] == '\\' || (rel[0] && rel[1] == ':') || !dir || !*dir) snprintf(out, n, "%s", rel);
  else snprintf(out, n, "%s/%s", dir, rel);
}

/* uma condição "espera ..." a partir dos itens depois de "espera" */
static bool parse_cond(Step *st, char **t, int n, const char *dir, int lineno, char *err, size_t errn) {
  if (st->ncond == ROT_MAX_COND) { snprintf(err, errn, "linha %d: condições demais no passo (máximo %d)", lineno, ROT_MAX_COND); return false; }
  Cond *c = &st->cond[st->ncond];
  memset(c, 0, sizeof *c);
  int k = 0;
  if (n > 0 && !strcmp(t[0], "nao")) { c->neg = true; k = 1; }
  if (k >= n) { snprintf(err, errn, "linha %d: 'espera' sem condição", lineno); return false; }
  const char *kind = t[k];
  int args = n - k - 1;
  char **a = t + k + 1;
  if (!strcmp(kind, "mem")) {
    c->kind = C_MEM;
    c->mask = 0xFFFFFFFFu;
    if (args < 3 || args > 4) { snprintf(err, errn, "linha %d: use 'espera mem ENDERECO OP VALOR [MASCARA]'", lineno); return false; }
    if (!num(a[0], &c->addr)) { snprintf(err, errn, "linha %d: endereço inválido '%s'", lineno, a[0]); return false; }
    if (!strcmp(a[1], "==")) c->op = OP_EQ;
    else if (!strcmp(a[1], "!=")) c->op = OP_NE;
    else if (!strcmp(a[1], ">=")) c->op = OP_GE;
    else if (!strcmp(a[1], "<=")) c->op = OP_LE;
    else if (!strcmp(a[1], "&")) c->op = OP_AND;
    else { snprintf(err, errn, "linha %d: operador '%s' desconhecido (use == != >= <= &)", lineno, a[1]); return false; }
    if (!num(a[2], &c->val)) { snprintf(err, errn, "linha %d: valor inválido '%s'", lineno, a[2]); return false; }
    if (args == 4 && !num(a[3], &c->mask)) { snprintf(err, errn, "linha %d: máscara inválida '%s'", lineno, a[3]); return false; }
  } else if (!strcmp(kind, "tela")) {
    c->kind = C_SCREEN;
    if (args != 6) { snprintf(err, errn, "linha %d: use 'espera tela REF.ppm X Y L A TOL'", lineno); return false; }
    if (!inum(a[1], 0, ROT_W - 1, &c->x) || !inum(a[2], 0, ROT_H - 1, &c->y) || !inum(a[3], 1, ROT_W, &c->w) || !inum(a[4], 1, ROT_H, &c->h) || c->x + c->w > ROT_W || c->y + c->h > ROT_H) {
      snprintf(err, errn, "linha %d: recorte fora da tela de %dx%d", lineno, ROT_W, ROT_H); return false;
    }
    char *e;
    double tol = strtod(a[5], &e);
    if (!*a[5] || *e || !(tol >= 0 && tol <= 255)) { snprintf(err, errn, "linha %d: tolerância inválida '%s' (0 a 255)", lineno, a[5]); return false; }
    c->tol10 = (unsigned)(tol * 10 + 0.5);
    char path[600];
    resolve(path, sizeof path, dir, a[0]);
    char perr[700];
    c->ref = ppm_crop(path, c->x, c->y, c->w, c->h, perr, sizeof perr);
    if (!c->ref) { snprintf(err, errn, "linha %d: %s", lineno, perr); return false; }
    st->needs_screen = true;
  } else if (!strcmp(kind, "parada")) {
    c->kind = C_STABLE;
    if (args != 1 || !inum(a[0], 1, 1000000, &c->n)) { snprintf(err, errn, "linha %d: use 'espera parada N' (N de 1 a 1000000)", lineno); return false; }
    st->needs_screen = true;
  } else if (!strcmp(kind, "mudou")) {
    c->kind = C_CHANGED;
    if (args != 0) { snprintf(err, errn, "linha %d: 'espera mudou' não tem argumentos", lineno); return false; }
    st->needs_screen = true;
  } else if (!strcmp(kind, "quadros")) {
    c->kind = C_FRAMES;
    if (args != 1 || !inum(a[0], 1, 100000000, &c->n)) { snprintf(err, errn, "linha %d: use 'espera quadros N'", lineno); return false; }
  } else {
    snprintf(err, errn, "linha %d: condição '%s' desconhecida (mem, tela, parada, mudou, quadros)", lineno, kind);
    return false;
  }
  size_t used = 0;
  c->text[0] = 0;
  for (int i = 0; i < n && used + 2 < sizeof c->text; i++) used += (size_t)snprintf(c->text + used, sizeof c->text - used, "%s%s", i ? " " : "", t[i]);
  st->ncond++;
  return true;
}

Script *script_parse(const char *text, const char *dir, uint32_t (*button)(const char *), char *err, size_t errn) {
  Script *s = calloc(1, sizeof *s);
  if (!s) { snprintf(err, errn, "sem memória"); return NULL; }
  s->rgba = malloc((size_t)ROT_W * ROT_H * 4);
  if (!s->rgba) { snprintf(err, errn, "sem memória"); free(s); return NULL; }
  Step *st = NULL;
  const char *p = text;
  int lineno = 0;
  while (*p) {
    const char *nl = strchr(p, '\n');
    size_t len = nl ? (size_t)(nl - p) : strlen(p);
    char line[1024];
    lineno++;
    if (len >= sizeof line) BAD("linha longa demais");
    memcpy(line, p, len);
    line[len] = 0;
    p += len + (nl ? 1 : 0);
    char *t[16];
    int n = split(line, t, 16);
    if (n < 0) BAD("itens demais");
    if (n == 0) continue;
    const char *cmd = t[0];
    if (!strcmp(cmd, "passo")) {
      if (n < 2) BAD("'passo' precisa de um nome");
      if (s->nstep == ROT_MAX_STEPS) BAD("passos demais (máximo %d)", ROT_MAX_STEPS);
      st = &s->step[s->nstep++];
      size_t used = 0;
      for (int i = 1; i < n && used + 2 < sizeof st->name; i++) used += (size_t)snprintf(st->name + used, sizeof st->name - used, "%s%s", i > 1 ? " " : "", t[i]);
      st->press_hold = st->touch_hold = st->spam_hold = ROT_DEFAULT_HOLD;
      continue;
    }
    if (!st) BAD("'%s' fora de um passo (comece com 'passo NOME')", cmd);
    if (!strcmp(cmd, "espera")) {
      if (!parse_cond(st, t + 1, n - 1, dir, lineno, err, errn)) goto fail;
    } else if (!strcmp(cmd, "aperta")) {
      if (n < 2 || n > 3) BAD("use 'aperta BOTAO [QUADROS]'");
      st->press = button ? button(t[1]) : 0;
      if (!st->press) BAD("botão '%s' desconhecido", t[1]);
      if (n == 3 && !inum(t[2], 1, 100000, &st->press_hold)) BAD("quadros inválidos '%s'", t[2]);
    } else if (!strcmp(cmd, "toca")) {
      if (n < 3 || n > 4) BAD("use 'toca X Y [QUADROS]'");
      if (!inum(t[1], 0, 319, &st->tx) || !inum(t[2], 0, 239, &st->ty)) BAD("o toque vai de 0,0 a 319,239");
      if (n == 4 && !inum(t[3], 1, 100000, &st->touch_hold)) BAD("quadros inválidos '%s'", t[3]);
      st->has_touch = true;
    } else if (!strcmp(cmd, "spam")) {
      if (n < 3 || n > 4) BAD("use 'spam BOTAO PERIODO [QUADROS]'");
      st->spam = button ? button(t[1]) : 0;
      if (!st->spam) BAD("botão '%s' desconhecido", t[1]);
      if (!inum(t[2], 2, 100000, &st->spam_period)) BAD("período inválido '%s' (2 ou mais)", t[2]);
      if (n == 4 && !inum(t[3], 1, 100000, &st->spam_hold)) BAD("quadros inválidos '%s'", t[3]);
      if (st->spam_hold >= st->spam_period) BAD("o aperto do spam (%d) tem de ser menor que o período (%d)", st->spam_hold, st->spam_period);
    } else if (!strcmp(cmd, "limite")) {
      if (n != 2 || !inum(t[1], 1, 100000000, &st->limit)) BAD("use 'limite N'");
    } else if (!strcmp(cmd, "captura")) {
      if (n != 2 || strlen(t[1]) + (dir ? strlen(dir) : 0) + 2 >= sizeof st->shot) BAD("use 'captura ARQ.ppm'");
      resolve(st->shot, sizeof st->shot, dir, t[1]);
    } else {
      BAD("diretiva '%s' desconhecida", cmd);
    }
  }
  if (!s->nstep) { snprintf(err, errn, "o roteiro não tem nenhum passo"); goto fail; }
  for (int i = 0; i < s->nstep; i++) {
    Step *q = &s->step[i];
    q->action_len = q->press ? q->press_hold : 0;
    if (q->has_touch && q->touch_hold > q->action_len) q->action_len = q->touch_hold;
    if (!q->limit) q->limit = ROT_DEFAULT_LIMIT;
    if (q->limit < q->action_len) { snprintf(err, errn, "passo '%s': o limite (%d) é menor que o das ações (%d quadros)", q->name, q->limit, q->action_len); goto fail; }
  }
  return s;
fail:
  script_cleanup(s);
  return NULL;
}

Script *script_load(const char *path, uint32_t (*button)(const char *), char *err, size_t errn) {
  size_t n;
  char *text = read_file(path, &n);
  if (!text) { snprintf(err, errn, "não consegui ler o roteiro '%s'", path); return NULL; }
  char dir[512];
  snprintf(dir, sizeof dir, "%s", path);
  char *sl = strrchr(dir, '/'), *bs = strrchr(dir, '\\');
  if (bs > sl) sl = bs;
  if (sl) *sl = 0; else dir[0] = 0;
  Script *s = script_parse(text, dir, button, err, errn);
  free(text);
  return s;
}

/* ---------------------------------------------------------------- execução */
static void ensure_screen(Script *s, const RotSource *src) {
  if (s->have_screen) return;
  src->screen(src->u, s->rgba);
  s->have_screen = true;
}

static uint32_t screen_hash(const uint32_t *px) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < (size_t)ROT_W * ROT_H; i++) { h ^= px[i]; h *= 16777619u; }
  return h;
}

/* a tela parada, a mudança desde o início do passo e a contagem de quadros iguais, atualizadas uma vez por tick */
static void track_screen(Script *s, const RotSource *src) {
  ensure_screen(s, src);
  uint32_t h = screen_hash(s->rgba);
  if (s->step_frame == 0) { s->start_hash = s->last_hash = h; s->stable = 0; s->changed = false; return; }
  if (h == s->last_hash) s->stable++; else s->stable = 0;
  if (h != s->start_hash) s->changed = true;
  s->last_hash = h;
}

static bool cond_true(Script *s, Cond *c, const RotSource *src) {
  bool v = false;
  switch (c->kind) {
  case C_MEM: {
    uint32_t m = src->rd32(src->u, c->addr) & c->mask;
    c->seen = m;
    switch (c->op) {
    case OP_EQ: v = m == c->val; break;
    case OP_NE: v = m != c->val; break;
    case OP_GE: v = m >= c->val; break;
    case OP_LE: v = m <= c->val; break;
    default: v = (m & c->val) == c->val; break;
    }
    break;
  }
  case C_SCREEN: {
    ensure_screen(s, src);
    uint64_t sum = 0;
    for (int j = 0; j < c->h; j++) {
      for (int i = 0; i < c->w; i++) {
        uint32_t px = s->rgba[(size_t)(c->y + j) * ROT_W + (size_t)(c->x + i)];
        const uint8_t *r = c->ref + ((size_t)j * c->w + (size_t)i) * 3;
        int dr = (int)(px & 255) - r[0], dg = (int)((px >> 8) & 255) - r[1], db = (int)((px >> 16) & 255) - r[2];
        sum += (uint64_t)((dr < 0 ? -dr : dr) + (dg < 0 ? -dg : dg) + (db < 0 ? -db : db));
      }
    }
    uint64_t cnt = (uint64_t)c->w * (uint64_t)c->h * 3;
    c->seen = (uint32_t)((sum * 10 + cnt / 2) / cnt);
    v = sum * 10 <= (uint64_t)c->tol10 * cnt;
    break;
  }
  case C_STABLE: v = s->stable >= c->n; break;
  case C_CHANGED: v = s->changed; break;
  case C_FRAMES: v = s->step_frame >= c->n; break;
  }
  return c->neg ? !v : v;
}

static void fail_message(Script *s, const Step *st) {
  const Cond *c = s->blocking >= 0 && s->blocking < st->ncond ? &st->cond[s->blocking] : NULL;
  char atual[80] = "";
  if (c && c->kind == C_MEM) snprintf(atual, sizeof atual, " (atual 0x%X)", (unsigned)c->seen);
  else if (c && c->kind == C_SCREEN) snprintf(atual, sizeof atual, " (diferença média %u.%u)", (unsigned)(c->seen / 10), (unsigned)(c->seen % 10));
  else if (c && c->kind == C_STABLE) snprintf(atual, sizeof atual, " (parada há %d quadros)", s->stable);
  snprintf(s->fail, sizeof s->fail, "%02d %s: passou o limite de %d quadros esperando '%s'%s", s->cur + 1, st->name, st->limit, c ? c->text : "?", atual);
}

int script_tick(Script *s, const RotSource *src, RotInput *in) {
  memset(in, 0, sizeof *in);
  if (s->failed) return ROT_FAILED;
  s->have_screen = false;
  bool tracked = false;
  for (int guard = 0; guard <= s->nstep; guard++) {
    if (s->cur >= s->nstep) return ROT_DONE;
    Step *st = &s->step[s->cur];
    if (st->needs_screen && (!tracked || s->step_frame == 0)) { track_screen(s, src); tracked = true; }
    bool ok = s->step_frame >= st->action_len;
    s->blocking = -1;
    for (int i = 0; ok && i < st->ncond; i++) {
      if (!cond_true(s, &st->cond[i], src)) { ok = false; s->blocking = i; }
    }
    if (ok) {
      s->used[s->cur] = s->step_frame;
      if (st->shot[0] && src->shot) src->shot(src->u, st->shot);
      s->cur++;
      s->step_frame = 0;
      continue;
    }
    if (s->step_frame >= st->limit) {
      fail_message(s, st);
      s->failed = true;
      return ROT_FAILED;
    }
    if (st->press && s->step_frame < st->press_hold) in->keys |= st->press;
    if (st->spam && s->step_frame % st->spam_period < st->spam_hold) in->keys |= st->spam;
    if (st->has_touch && s->step_frame < st->touch_hold) { in->touch = true; in->x = st->tx; in->y = st->ty; }
    s->step_frame++;
    return ROT_RUNNING;
  }
  return ROT_DONE;
}

int script_steps_done(const Script *s) { return s->cur; }
int script_steps_total(const Script *s) { return s->nstep; }
int script_step_frames(const Script *s, int i) { return i >= 0 && i < s->cur ? s->used[i] : -1; }
const char *script_fail_message(const Script *s) { return s->failed ? s->fail : ""; }

void script_report(const Script *s, FILE *out) {
  fprintf(out, "roteiro: %d de %d passos\n", s->cur, s->nstep);
  for (int i = 0; i < s->cur; i++) fprintf(out, "  ok      %02d %-28s %6d quadros\n", i + 1, s->step[i].name, s->used[i]);
  if (s->failed) fprintf(out, "  FALHOU  %s\n", s->fail);
  else if (s->cur < s->nstep) fprintf(out, "  parou   %02d %s: acabaram os quadros antes de o passo terminar (%d quadros nele)\n", s->cur + 1, s->step[s->cur].name, s->step_frame);
}
