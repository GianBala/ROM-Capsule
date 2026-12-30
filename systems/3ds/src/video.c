/* Os vídeos do Vs. Recorder e as notícias do BuzzNav (video.h). O jogo manda a ficha (PreparePostObject), recebe um endereço, envia o arquivo para lá e confirma (CompletePostObject). Cada jogador tem lugares numerados
 * ("persistence slots") que dizem quais vídeos dele estão públicos. O número do vídeo é o que o jogo transforma no código que se dá a um amigo.
 * Métodos e estruturas: a documentação pública do protocolo Data Store (NintendoClients e Pretendo), sem código deles. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "depot.h"
#include "video.h"

#define OK 0u
#define DONE 0x00690001u /* o "deu certo" de cada item de uma lista */
#define ERR_ARGUMENT 0x8001000Au
#define ERR_STORE 0x80690001u
#define ERR_DENIED 0x80690003u
#define ERR_GONE 0x80690004u
#define ERR_FULL 0x8069000Au
#define ERR_PASSWORD 0x8069000Cu
enum { NEWS = 400 }; /* o tipo das notícias do Omega Ruby e do Alpha Sapphire: cada jogador manda uma toda vez que entra, e avisa o número dela aos outros na sua ficha */
enum { VIDEOS = 48, NEWS_KEPT = 16, ROOM = VIDEOS + NEWS_KEPT, EACH = 12, NO_SLOT = 0xFFFF, META = 1024, NAME = 128, TAGS = 512, RATES = 8, LIST = 100 };

typedef struct { int32_t slot; uint32_t count; int64_t total, initial; } Rate;
typedef struct {
  uint64_t id, access, update, created, changed;
  uint32_t owner, ready, size, type, period, flag, refer, slot, status, referred, name_len, meta_len, tags, tags_len, rates;
  Rate rate[RATES];
  uint8_t name[NAME], meta[META], tag[TAGS], body[VIDEO_BODY]; /* tag: as etiquetas como vieram, cada uma com o tamanho na frente */
} Video;

static bool sane(const void *p) {
  const Video *v = p;
  uint32_t tags = 0;
  for (uint32_t at = 0; v->tags_len <= TAGS && at < v->tags_len; tags++) { /* tantas quantas diz, e cada uma inteira */
    if (at + 2 > v->tags_len) return false;
    at += 2 + (v->tag[at] | (uint32_t)v->tag[at + 1] << 8);
    if (at > v->tags_len) return false;
  }
  return tags == v->tags && v->size <= VIDEO_BODY && v->name_len <= NAME && v->meta_len <= META && v->tags_len <= TAGS && v->rates <= RATES && v->id >= VIDEO_FIRST;
}
const ShelfKind VIDEO_KIND = {0x56445652u /* "RVDV" */, sizeof(Video), ROOM, sane, "o arquivo dos videos de batalha", offsetof(Video, id)};

static bool open_shelf(N3DS *n, Shelf *s) { return depot_open(n, DEPOT_VIDEO, s); }
bool video_ready(const void *rec) { return ((const Video *)rec)->ready != 0; }
bool video_only_rates(const void *a, const void *b) {
  const Video *x = a, *y = b;
  if (x->rates != y->rates) return false;
  for (uint32_t i = 0; i < x->rates; i++) if (x->rate[i].slot != y->rate[i].slot || x->rate[i].initial != y->rate[i].initial) return false;
  size_t to = offsetof(Video, referred), from = to + sizeof x->referred; /* quantas vezes foi baixado também muda */
  return !memcmp(x, y, to) && !memcmp((const char *)x + from, (const char *)y + from, offsetof(Video, rate) - from) && !memcmp(x->name, y->name, sizeof *x - offsetof(Video, name));
}

static Video *by_id(Shelf *s, uint64_t id) { for (uint32_t i = 0; i < s->d->count; i++) { Video *v = shelf_at(s, i); if (v->id == id) return v; } return NULL; }
static Video *by_slot(Shelf *s, uint32_t owner, uint32_t slot) {
  for (uint32_t i = 0; slot != NO_SLOT && i < s->d->count; i++) { Video *v = shelf_at(s, i); if (v->owner == owner && v->slot == slot && v->ready) return v; }
  return NULL;
}
static void drop(Shelf *s, const Video *v) { for (uint32_t i = 0; i < s->d->count; i++) if (shelf_at(s, i) == v) { shelf_remove(s, i); return; } }
/* Um lugar para mais um: saem primeiro os que o próprio jogador começou a enviar e não acabou, depois os dele que não estão num lugar numerado. */
static Video *add(Shelf *s, uint32_t owner, uint32_t type) { /* os vídeos e as notícias não disputam lugar entre si; a notícia nova sempre entra, no lugar da mais velha */
  bool news = type == NEWS;
  for (;;) {
    uint32_t mine = 0, all = 0;
    Video *old = NULL, *oldest = NULL;
    for (uint32_t i = 0; i < s->d->count; i++) {
      Video *v = shelf_at(s, i);
      if ((v->type == NEWS) != news || shelf_guest_of(s, i)) continue; /* os de outros computadores não ocupam lugar aqui */
      all++;
      if (!oldest) oldest = v; /* estão na ordem em que chegaram */
      if (v->owner != owner) continue;
      mine++;
      if ((!v->ready || v->slot == NO_SLOT) && (!old || (old->ready && !v->ready))) old = v;
    }
    if (mine < EACH && all < (news ? NEWS_KEPT : VIDEOS)) break;
    if (!old && news) old = oldest;
    if (!old) return NULL;
    drop(s, old);
  }
  Video *v = shelf_add(s);
  v->id = s->d->next++;
  v->owner = owner;
  return v;
}

/* ---------- as estruturas ---------- */
typedef struct { const uint8_t *d; uint32_t n; } Span;
static Span rd_span(Rd *r, uint32_t cap) { Span s; s.d = rd_qbuf(r, &s.n); if (r->bad || s.n > cap) { r->bad = true; s.n = 0; } return s; }
static void keep(uint8_t *to, uint32_t *len, Span s) { if (s.n) memcpy(to, s.d, s.n); *len = s.n; }
static void rd_permission(N3DS *n, Rd *r) { uint32_t e = rd_begin(n, r); (void)rd8(r); uint32_t k = rd32(r); for (uint32_t i = 0; i < k && !r->bad; i++) (void)rd32(r); rd_end(r, e); }
static void wr_permission(N3DS *n, Wr *w) { uint32_t e = wr_begin(n, w, 0); wr8(w, 0); wr32(w, 0); wr_end(w, e); }
static uint32_t rd_tags(Rd *r, uint8_t *to, uint32_t *len) {
  uint32_t k = rd32(r);
  *len = 0;
  for (uint32_t i = 0; i < k && !r->bad; i++) {
    Span s = rd_span(r, TAGS);
    if (r->bad || *len + 2 + s.n > TAGS) { r->bad = true; break; }
    to[*len] = (uint8_t)s.n; to[*len + 1] = (uint8_t)(s.n >> 8);
    if (s.n) memcpy(to + *len + 2, s.d, s.n);
    *len += 2 + s.n;
  }
  return r->bad ? 0 : k;
}
static bool has_tag(const Video *v, const uint8_t *t, uint32_t n) {
  for (uint32_t at = 0; at + 2 <= v->tags_len;) {
    uint32_t k = v->tag[at] | (uint32_t)v->tag[at + 1] << 8;
    if (k == n && at + 2 + k <= v->tags_len && !memcmp(v->tag + at + 2, t, n)) return true;
    at += 2 + k;
  }
  return false;
}
typedef struct { uint32_t owner, slot; } Place;
static Place rd_place(N3DS *n, Rd *r) { uint32_t e = rd_begin(n, r); Place p = {rd32(r), 0}; p.slot = rd16(r); rd_end(r, e); return p; }
static void wr_rate(N3DS *n, Wr *w, const Rate *t) { uint32_t e = wr_begin(n, w, 0); wr64(w, (uint64_t)t->total); wr32(w, t->count); wr64(w, (uint64_t)t->initial); wr_end(w, e); }
static void wr_rates(N3DS *n, Wr *w, const Video *v) {
  wr32(w, v->rates);
  for (uint32_t i = 0; i < v->rates; i++) { uint32_t e = wr_begin(n, w, 0); wr8(w, (uint32_t)v->rate[i].slot); wr_rate(n, w, &v->rate[i]); wr_end(w, e); }
}
/* what: 1 = as etiquetas, 2 = as notas, 4 = os dados do jogo; o que não foi pedido vai vazio */
static void wr_info(N3DS *n, Wr *w, const Video *v, uint32_t what) {
  uint32_t e = wr_begin(n, w, 0);
  wr64(w, v->id); wr32(w, v->owner); wr32(w, v->size); wr_qbuf(w, v->name, v->name_len); wr16(w, v->type); wr_qbuf(w, v->meta, what & 4 ? v->meta_len : 0);
  wr_permission(n, w); wr_permission(n, w);
  wr64(w, v->created); wr64(w, v->changed); wr16(w, v->period); wr8(w, v->status); wr32(w, v->referred); wr32(w, v->refer); wr32(w, v->flag);
  wr64(w, v->changed); wr64(w, v->changed + (1ull << 26)); /* o vencimento: um ano depois */
  if (what & 1) { wr32(w, v->tags); wr_bytes(w, v->tag, v->tags_len); } else wr32(w, 0);
  if (what & 2) wr_rates(n, w, v); else wr32(w, 0);
  wr_end(w, e);
}
static void wr_slot(N3DS *n, Wr *w, uint32_t owner, uint32_t slot, const Video *v) { uint32_t e = wr_begin(n, w, 0); wr32(w, owner); wr16(w, slot); wr64(w, v ? v->id : 0); wr_end(w, e); }

/* Um vídeo público para quem pergunta: pelo número ou pelo lugar numerado do dono. A senha só é conferida se veio uma. */
static uint32_t look(Shelf *s, uint64_t id, Place p, uint64_t access, Video **out) {
  Video *v = id ? by_id(s, id) : by_slot(s, p.owner, p.slot);
  if (!v || !v->ready || v->status) return ERR_GONE;
  if (access && access != v->access) return ERR_PASSWORD;
  *out = v;
  return OK;
}
typedef struct { uint64_t id, access; Place place; uint32_t what; } Ask;
static Ask rd_ask(N3DS *n, Rd *r) { uint32_t e = rd_begin(n, r); Ask a = {.id = rd64(r)}; a.place = rd_place(n, r); a.what = rd8(r); a.access = rd64(r); rd_end(r, e); return a; }

static uint32_t post(N3DS *n, Shelf *s, Rd *r, Wr *o, bool only_meta) {
  uint8_t tag[TAGS];
  uint32_t e = rd_begin(n, r), len;
  Video t = {.slot = NO_SLOT}, *v;
  t.size = rd32(r);
  Span name = rd_span(r, NAME);
  t.type = rd16(r);
  Span meta = rd_span(r, META);
  rd_permission(n, r); rd_permission(n, r);
  t.flag = rd32(r); t.period = rd16(r); t.refer = rd32(r);
  t.tags = rd_tags(r, tag, &len);
  t.rates = rd32(r);
  if (r->bad || t.rates > RATES || t.size > VIDEO_BODY) return ERR_ARGUMENT;
  for (uint32_t i = 0; i < t.rates; i++) {
    uint32_t a = rd_begin(n, r);
    t.rate[i].slot = (int8_t)rd8(r);
    uint32_t b = rd_begin(n, r);
    (void)rd8(r); (void)rd8(r); (void)rd8(r);
    t.rate[i].initial = t.rate[i].total = (int64_t)rd64(r);
    (void)rd32(r); (void)rd32(r); (void)rd8(r); (void)rd16(r);
    rd_end(r, b); rd_end(r, a);
  }
  uint32_t p = rd_begin(n, r);
  t.slot = rd16(r);
  bool erase = rd8(r);
  rd_end(r, p); rd_end(r, e);
  if (r->bad) return ERR_ARGUMENT;
  if (!(v = add(s, n->ident.principal, t.type))) return ERR_FULL;
  t.id = v->id; t.owner = v->owner;
  t.access = (uint64_t)nex_random(n) << 32 | nex_random(n); t.update = (uint64_t)nex_random(n) << 32 | nex_random(n);
  t.created = t.changed = nex_time(n);
  t.referred = erase; /* até o envio acabar: apagar ou só soltar o que estava no lugar */
  *v = t;
  keep(v->name, &v->name_len, name); keep(v->meta, &v->meta_len, meta);
  memcpy(v->tag, tag, len); v->tags_len = len;
  uint64_t id = v->id;
  if (only_meta) { v->ready = 1; v->size = 0; v->referred = 0; }
  if (!depot_commit(n, DEPOT_VIDEO, s)) return ERR_STORE;
  if (only_meta) { wr64(o, id); return OK; }
  char url[96];
  snprintf(url, sizeof url, "http://" NEX_AUTH_HOST VIDEO_PAGE "%llu", (unsigned long long)id);
  e = wr_begin(n, o, 0);
  wr64(o, id); wr_str(o, url); wr32(o, 0); wr32(o, 0); wr_buf(o, NULL, 0);
  wr_end(o, e);
  return OK;
}
static void settle(Shelf *s, Video **v, uint32_t slot, bool erase) { /* põe o vídeo no lugar numerado; o que estava lá sai */
  uint64_t id = (*v)->id;
  Video *old = by_slot(s, (*v)->owner, slot);
  if (old && old != *v) { old->slot = NO_SLOT; if (erase || old->type == NEWS) drop(s, old); } /* a notícia velha não serve a mais ninguém */
  *v = by_id(s, id); /* apagar mudou os outros de lugar */
  (*v)->slot = slot;
}
static void wr_file(N3DS *n, Wr *w, const Video *v) { /* de onde baixar */
  char url[96];
  snprintf(url, sizeof url, "http://" NEX_AUTH_HOST VIDEO_PAGE "%llu", (unsigned long long)v->id);
  uint32_t e = wr_begin(n, w, 0);
  wr_str(w, v->size ? url : ""); wr32(w, 0); wr32(w, v->size); wr_buf(w, NULL, 0);
  if (nex_headers(n)) wr64(w, v->id);
  wr_end(w, e);
}
static uint32_t get(N3DS *n, Shelf *s, Rd *r, Wr *o, bool meta) {
  uint32_t e = rd_begin(n, r);
  uint64_t id = rd64(r);
  (void)rd32(r);
  Place p = rd_place(n, r);
  uint64_t access = rd64(r);
  rd_end(r, e);
  if (r->bad) return ERR_ARGUMENT;
  Video *v;
  uint32_t err = look(s, id, p, access, &v);
  if (err) return err;
  wr_file(n, o, v);
  if (meta) { e = wr_begin(n, o, 0); wr32(o, v->owner); wr16(o, v->type); wr16(o, 1); wr_qbuf(o, v->meta, v->meta_len); wr_end(o, e); }
  v->referred++;
  depot_commit(n, DEPOT_VIDEO, s);
  return OK;
}
static uint32_t search(N3DS *n, Shelf *s, Rd *r, Wr *o) {
  uint32_t e = rd_begin(n, r), owner[LIST], owners, found[ROOM], k = 0, len;
  uint8_t tag[TAGS];
  (void)rd8(r);
  owners = rd32(r);
  if (owners > LIST) return ERR_ARGUMENT;
  for (uint32_t i = 0; i < owners; i++) owner[i] = rd32(r);
  (void)rd8(r);
  uint32_t to = rd32(r);
  for (uint32_t i = 0; i < to && !r->bad; i++) (void)rd32(r);
  uint32_t type = rd16(r);
  for (int i = 0; i < 4; i++) (void)rd64(r); /* os limites de data */
  (void)rd32(r);
  uint32_t tags = rd_tags(r, tag, &len);
  (void)rd8(r); (void)rd8(r);
  uint32_t range = rd_begin(n, r), first = rd32(r), most = rd32(r);
  rd_end(r, range);
  uint32_t what = rd8(r);
  rd_end(r, e);
  if (r->bad) return ERR_ARGUMENT;
  for (uint32_t i = s->d->count; i-- > 0;) { /* do mais novo ao mais velho */
    const Video *v = shelf_at(s, i);
    bool in = !owners, all = true;
    if (!v->ready || v->status || (type != 0xFFFF && v->type != type)) continue;
    for (uint32_t j = 0; j < owners; j++) in |= v->owner == owner[j];
    for (uint32_t at = 0, j = 0; j < tags; j++) { uint32_t q = tag[at] | (uint32_t)tag[at + 1] << 8; all &= has_tag(v, tag + at + 2, q); at += 2 + q; }
    if (in && all) found[k++] = i;
  }
  if (first > k) first = k;
  uint32_t give = k - first < most ? k - first : most;
  if (give > LIST) give = LIST;
  e = wr_begin(n, o, 0);
  wr32(o, k); wr32(o, give);
  for (uint32_t i = 0; i < give; i++) wr_info(n, o, shelf_at(s, found[first + i]), what);
  wr8(o, 0);
  wr_end(o, e);
  return OK;
}
static uint32_t change(N3DS *n, Shelf *s, Rd *r) {
  uint32_t e = rd_begin(n, r), len;
  uint8_t tag[TAGS];
  uint64_t id = rd64(r);
  uint32_t flags = rd32(r);
  Span name = rd_span(r, NAME);
  rd_permission(n, r); rd_permission(n, r);
  uint32_t period = rd16(r);
  Span meta = rd_span(r, META);
  uint32_t tags = rd_tags(r, tag, &len);
  (void)rd64(r);
  uint32_t referred = rd32(r), type = rd16(r), status = rd8(r);
  if (r->bad) return ERR_ARGUMENT;
  rd_end(r, e);
  Video *v = by_id(s, id);
  if (!v) return ERR_GONE;
  if (v->owner != n->ident.principal) return ERR_DENIED;
  if (flags & 0x001) keep(v->name, &v->name_len, name);
  if (flags & 0x008) v->period = period;
  if (flags & 0x010) keep(v->meta, &v->meta_len, meta);
  if (flags & 0x020) { v->tags = tags; v->tags_len = len; memcpy(v->tag, tag, len); }
  if (flags & 0x080) v->type = type; /* deduzido: a documentação repete "nome" neste bit */
  if (flags & 0x100) v->referred = referred;
  if (flags & 0x200) v->status = status;
  v->changed = nex_time(n);
  return depot_commit(n, DEPOT_VIDEO, s) ? OK : ERR_STORE;
}

/* As notas que os outros dão; os jogos as usam para contar quantas vezes um vídeo foi visto. */
typedef struct { uint64_t id; int32_t slot; } Target;
static Target rd_target(N3DS *n, Rd *r) { uint32_t e = rd_begin(n, r); Target t = {rd64(r), 0}; t.slot = (int8_t)rd8(r); rd_end(r, e); return t; }
static int32_t rd_score(N3DS *n, Rd *r) { uint32_t e = rd_begin(n, r); int32_t v = (int32_t)rd32(r); (void)rd64(r); rd_end(r, e); return v; }
static Rate *rate_of(Shelf *s, Target t) {
  Video *v = by_id(s, t.id);
  if (!v || !v->ready) return NULL;
  for (uint32_t i = 0; i < v->rates; i++) if (v->rate[i].slot == t.slot) return &v->rate[i];
  return NULL;
}
static uint32_t rate_many(N3DS *n, Shelf *s, Rd *r, Wr *o) {
  Target t[LIST];
  static const Rate none;
  uint32_t k = rd32(r), res[LIST];
  if (k > LIST) return ERR_ARGUMENT;
  for (uint32_t i = 0; i < k; i++) t[i] = rd_target(n, r);
  if (rd32(r) != k || r->bad) return ERR_ARGUMENT;
  for (uint32_t i = 0; i < k; i++) {
    int32_t v = rd_score(n, r);
    Rate *q = r->bad ? NULL : rate_of(s, t[i]);
    if (q) { q->total += v; q->count++; }
    res[i] = q ? DONE : ERR_GONE;
  }
  (void)rd8(r);
  bool fetch = r->at < r->n ? rd8(r) : true;
  if (r->bad) return ERR_ARGUMENT;
  if (!depot_commit(n, DEPOT_VIDEO, s)) return ERR_STORE;
  wr32(o, fetch ? k : 0);
  for (uint32_t i = 0; fetch && i < k; i++) { const Rate *q = rate_of(s, t[i]); wr_rate(n, o, q ? q : &none); }
  wr32(o, k);
  for (uint32_t i = 0; i < k; i++) wr32(o, res[i]);
  return OK;
}

static uint32_t run(N3DS *n, Shelf *s, uint32_t method, Rd *r, Wr *o) {
  static const Video none;
  uint32_t me = n->ident.principal, k;
  Video *v;
  switch (method) {
  case 4: { /* DeleteObject */
    uint32_t e = rd_begin(n, r);
    v = by_id(s, rd64(r));
    rd_end(r, e);
    if (!v) return ERR_GONE;
    if (v->owner != me) return ERR_DENIED;
    drop(s, v);
    return depot_commit(n, DEPOT_VIDEO, s) ? OK : ERR_STORE;
  }
  case 8: { /* GetMeta */
    Ask a = rd_ask(n, r);
    uint32_t err = r->bad ? ERR_ARGUMENT : look(s, a.id, a.place, a.access, &v);
    if (!err) wr_info(n, o, v, a.what);
    return err;
  }
  case 9: case 36: { /* GetMetas (uma pergunta para vários números) e GetMetasMultipleParam (uma para cada) */
    Ask a[LIST];
    k = rd32(r);
    if (k > LIST) return ERR_ARGUMENT;
    if (method == 9) {
      for (uint32_t i = 0; i < k; i++) a[i].id = rd64(r);
      Ask all = rd_ask(n, r);
      for (uint32_t i = 0; i < k; i++) { all.id = a[i].id; a[i] = all; }
    } else for (uint32_t i = 0; i < k; i++) a[i] = rd_ask(n, r);
    if (r->bad) return ERR_ARGUMENT;
    wr32(o, k);
    for (uint32_t i = 0; i < k; i++) wr_info(n, o, look(s, a[i].id, a[i].place, a[i].access, &v) ? &none : v, a[i].what);
    wr32(o, k);
    for (uint32_t i = 0; i < k; i++) { uint32_t err = look(s, a[i].id, a[i].place, a[i].access, &v); wr32(o, err ? err : DONE); }
    return OK;
  }
  case 12: return search(n, s, r, o);
  case 15: { /* RateObject */
    Target t = rd_target(n, r);
    int32_t score = rd_score(n, r);
    if (r->at < r->n) (void)rd8(r); /* "devolver a nota": a geração 6 não tem este campo, e recebe sempre */
    Rate *q = r->bad ? NULL : rate_of(s, t);
    if (!q) return r->bad ? ERR_ARGUMENT : ERR_GONE;
    q->total += score; q->count++;
    if (!depot_commit(n, DEPOT_VIDEO, s)) return ERR_STORE;
    wr_rate(n, o, q);
    return OK;
  }
  case 16: { const Rate *q = rate_of(s, rd_target(n, r)); if (!q) return ERR_GONE; wr_rate(n, o, q); return OK; } /* GetRating */
  case 17: { /* GetRatings */
    uint64_t id[LIST];
    k = rd32(r);
    if (k > LIST) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < k; i++) id[i] = rd64(r);
    if (r->bad) return ERR_ARGUMENT;
    wr32(o, k);
    for (uint32_t i = 0; i < k; i++) { v = by_id(s, id[i]); wr_rates(n, o, v ? v : &none); }
    wr32(o, k);
    for (uint32_t i = 0; i < k; i++) wr32(o, by_id(s, id[i]) ? DONE : ERR_GONE);
    return OK;
  }
  case 22: return OK; /* TouchObject */
  case 24: return post(n, s, r, o, false); /* PreparePostObject */
  case 25: return get(n, s, r, o, false); /* PrepareGetObject */
  case 33: return get(n, s, r, o, true);  /* PrepareGetObjectOrMetaBinary */
  case 26: { /* CompletePostObject */
    uint32_t e = rd_begin(n, r);
    uint64_t id = rd64(r);
    bool good = rd8(r);
    rd_end(r, e);
    if (r->bad) return ERR_ARGUMENT;
    if (!(v = by_id(s, id)) || v->owner != me || v->ready) return ERR_GONE;
    if (!good || v->status) drop(s, v); /* não chegou inteiro */
    else { uint32_t slot = v->slot; bool erase = v->referred; v->slot = NO_SLOT; v->referred = 0; v->ready = 1; settle(s, &v, slot, erase); }
    return depot_commit(n, DEPOT_VIDEO, s) ? OK : ERR_STORE;
  }
  case 29: { /* GetPersistenceInfo */
    uint32_t who = rd32(r), slot = rd16(r);
    if (r->bad) return ERR_ARGUMENT;
    if (!(v = by_slot(s, who, slot))) return ERR_GONE;
    wr_slot(n, o, who, slot, v);
    return OK;
  }
  case 30: { /* GetPersistenceInfos */
    uint32_t who = rd32(r), slot[LIST];
    k = rd32(r);
    if (k > LIST) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < k; i++) slot[i] = rd16(r);
    if (r->bad) return ERR_ARGUMENT;
    wr32(o, k);
    for (uint32_t i = 0; i < k; i++) wr_slot(n, o, who, slot[i], by_slot(s, who, slot[i]));
    wr32(o, k);
    for (uint32_t i = 0; i < k; i++) wr32(o, by_slot(s, who, slot[i]) ? DONE : ERR_GONE);
    return OK;
  }
  case 31: { /* PerpetuateObject */
    uint32_t slot = rd16(r);
    uint64_t id = rd64(r);
    bool erase = rd8(r);
    if (r->bad) return ERR_ARGUMENT;
    if (!(v = by_id(s, id)) || !v->ready) return ERR_GONE;
    if (v->owner != me) return ERR_DENIED;
    settle(s, &v, slot, erase);
    return depot_commit(n, DEPOT_VIDEO, s) ? OK : ERR_STORE;
  }
  case 32: { /* UnperpetuateObject */
    uint32_t slot = rd16(r);
    bool erase = rd8(r);
    if (r->bad) return ERR_ARGUMENT;
    if (!(v = by_slot(s, me, slot))) return ERR_GONE;
    v->slot = NO_SLOT;
    if (erase) drop(s, v);
    return depot_commit(n, DEPOT_VIDEO, s) ? OK : ERR_STORE;
  }
  case 34: case 35: { /* GetPasswordInfo e GetPasswordInfos: só o dono as recebe */
    uint64_t id[LIST];
    k = method == 34 ? 1 : rd32(r);
    if (k > LIST) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < k; i++) id[i] = rd64(r);
    if (r->bad) return ERR_ARGUMENT;
    if (method == 34 && (!(v = by_id(s, id[0])) || v->owner != me)) return v ? ERR_DENIED : ERR_GONE;
    if (method == 35) wr32(o, k);
    for (uint32_t i = 0; i < k; i++) {
      v = by_id(s, id[i]);
      bool mine = v && v->owner == me;
      uint32_t e = wr_begin(n, o, 0);
      wr64(o, id[i]); wr64(o, mine ? v->access : 0); wr64(o, mine ? v->update : 0);
      wr_end(o, e);
    }
    if (method == 35) { wr32(o, k); for (uint32_t i = 0; i < k; i++) { v = by_id(s, id[i]); wr32(o, !v ? ERR_GONE : v->owner == me ? DONE : ERR_DENIED); } }
    return OK;
  }
  case 38: return change(n, s, r); /* ChangeMeta */
  case 40: return rate_many(n, s, r, o); /* RateObjects */
  case 48: { /* GetObjectInfos, só da 6ª geração: os endereços de vários arquivos de uma vez; o que não existe mais fica de fora */
    uint64_t id[LIST];
    uint32_t have = 0;
    k = rd32(r);
    if (k > LIST) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < k; i++) { id[have] = rd64(r); have += !look(s, id[have], (Place){0, NO_SLOT}, 0, &v); }
    wr32(o, have);
    for (uint32_t i = 0; i < have; i++) { v = by_id(s, id[i]); wr64(o, v->id); wr_file(n, o, v); }
    return OK;
  }
  default: return ERR_ARGUMENT;
  }
}

/* As fichas do GTS (nexgame.c) usam os mesmos métodos 4, 8 e 9: o número diz de quem é o pedido. */
bool video_method(uint32_t method, const Rd *r, bool headers) {
  static const uint8_t only[] = {12, 15, 16, 17, 24, 25, 26, 29, 30, 31, 32, 33, 34, 35, 36, 38};
  for (size_t i = 0; i < sizeof only; i++) if (method == only[i]) return true;
  if (method == 48) return !headers;
  if (method == 40) return headers; /* na 6ª geração, o 40 é o primeiro método do GTS */
  if (method != 4 && method != 8 && method != 9) return false;
  Rd q = *r;
  if (method == 9) { if (!rd32(&q)) return false; } else if (headers) (void)rd_bytes(&q, 5);
  uint64_t id = rd64(&q);
  return !q.bad && (id >= VIDEO_FIRST || (method == 8 && !id)) && !(id >> 40);
}
uint32_t video_call(N3DS *n, uint32_t method, Rd *r, Wr *o) {
  Shelf s;
  if (!open_shelf(n, &s)) return ERR_STORE;
  uint32_t err = run(n, &s, method, r, o);
  shelf_end(&s);
  return err;
}

bool video_put(N3DS *n, uint64_t id, const uint8_t *d, uint32_t len) {
  Shelf s;
  if (!open_shelf(n, &s)) return false;
  Video *v = by_id(&s, id);
  bool ok = v && !v->ready && v->owner == n->ident.principal && len == v->size;
  if (ok) { memcpy(v->body, d, len); ok = depot_commit(n, DEPOT_VIDEO, &s); }
  shelf_end(&s);
  return ok;
}
uint8_t *video_get(N3DS *n, uint64_t id, uint32_t *len) {
  Shelf s;
  if (!open_shelf(n, &s)) return NULL;
  const Video *v = by_id(&s, id);
  uint8_t *b = v && v->ready && !v->status ? malloc(v->size + 1) : NULL;
  if (b) { memcpy(b, v->body, v->size); *len = v->size; }
  shelf_end(&s);
  return b;
}
