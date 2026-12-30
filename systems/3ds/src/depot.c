/* Os armários entre computadores (depot.h). Cada um manda a lista do que tem (número e conferência de cada registro); quem não tem algum, ou tem outro, pede; o dono manda. Tudo vai em pedaços pequenos,
 * uns poucos por quadro, para não disputar a rede com a batalha ou a troca que estiver acontecendo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "air.h"
#include "depot.h"
#include "nex.h"
#include "uds.h"
#include "video.h"

enum { M_CHUNK = DEP_MSG_FIRST };
enum { PIECE = 1400, PER_FRAME = 3, BLOB_MAX = 1 << 17, DEAL_FRAMES = 60 * 15 };
enum { OP_LIST = 1, OP_WANT, OP_REC, OP_PUT, OP_DONE };

typedef struct { uint8_t op, which, pad[2]; uint32_t len, at; } Chunk;
typedef struct Blob { struct Blob *next; uint8_t op, which; uint32_t len, at; uint8_t d[]; } Blob;
typedef struct { uint64_t id, hash; } Entry;
typedef struct { uint32_t home, size; } ListHead;
typedef struct { uint32_t home, pad; Entry e; } RecHead;
typedef struct { uint32_t req, pad; uint64_t id, was; } PutHead;
typedef struct { uint32_t req, ok; } Done;

typedef struct Copy { struct Copy *next; uint32_t home; uint64_t id, alias, hash; uint8_t rec[]; } Copy; /* id: o do dono; alias: o que vale aqui, quando o número já é de outro */
typedef struct { uint32_t session, home[DEPOTS]; bool list[DEPOTS]; Blob *out, *out_end; Blob *in; Entry *want[DEPOTS]; uint32_t wants[DEPOTS]; uint32_t asked; } Side;
typedef struct { int state; uint32_t req, session, home; int seat; int64_t until; uint64_t id, far_id; GtsRec was, now; } Deal;
enum { D_NONE, D_ASKED, D_YES, D_NO, D_LOST };
struct Depot { uint32_t home[DEPOTS]; bool ready[DEPOTS]; Copy *copy[DEPOTS]; Side side[AIR_SEATS]; Deal deal, last; Deal stray[4]; uint32_t strays, req; uint64_t frame; };

bool depot_test_mute;

static const ShelfKind *kind_of(int which) { return which == DEPOT_GTS ? &GTS_KIND : &VIDEO_KIND; }
static struct Depot *get(N3DS *n) { if (!n->depot) n->depot = calloc(1, sizeof *n->depot); return n->depot; }
static uint64_t hash(const uint8_t *d, uint32_t n) { uint64_t h = 0xCBF29CE484222325ull; for (uint32_t i = 0; i < n; i++) h = (h ^ d[i]) * 0x100000001B3ull; return h ? h : 1; }
static uint64_t id_of(const ShelfKind *k, const uint8_t *r) { uint64_t v; memcpy(&v, r + k->id_at, 8); return v; }
static uint32_t trim(const uint8_t *r, uint32_t n) { while (n && !r[n - 1]) n--; return n; }
static bool ready(int which, const uint8_t *r) { return which != DEPOT_VIDEO || video_ready(r); } /* um vídeo ainda sendo enviado não é de ninguém */

/* ---------- o arquivo daqui ---------- */
static bool open_mine(N3DS *n, int which, Shelf *s) {
  char path[640] = "";
  void **mem = which == DEPOT_GTS ? &n->gts_store : &n->videos;
  const ShelfKind *k = kind_of(which);
  if (n->gts_path[0]) {
    size_t len = strlen(n->gts_path);
    if (which == DEPOT_VIDEO && len > 4 && !strcmp(n->gts_path + len - 4, ".dat")) len -= 4;
    if (len + 12 >= sizeof s->path) return false;
    snprintf(path, sizeof path, "%.*s%s", (int)len, n->gts_path, which == DEPOT_VIDEO ? "-videos.dat" : "");
  } else if (!*mem && !(*mem = calloc(1, sizeof(ShelfHead) + (size_t)k->max * k->size))) return false;
  if (!shelf_begin(s, k, path, *mem)) return false;
  if (which == DEPOT_VIDEO && s->d->next < VIDEO_FIRST) s->d->next = VIDEO_FIRST;
  if (!air_is_lan(n3ds_air(n))) return true;
  struct Depot *p = get(n);
  if (!p) { shelf_end(s); return false; }
  if (!s->d->pad) { /* a marca deste arquivo, e um começo sorteado para os números: os de dois computadores não se repetem */
    s->d->pad = shelf_dice() | 1;
    s->d->next += shelf_dice() % (which == DEPOT_VIDEO ? 1u << 30 : 1u << 26);
    if (!shelf_commit(s)) { shelf_end(s); return false; }
  }
  p->home[which] = s->d->pad;
  return true;
}
static bool taken(Shelf *s, uint64_t id) { for (uint32_t i = 0; i < s->d->count; i++) if (id_of(s->kind, shelf_at(s, i)) == id) return true; return false; }
static bool ours(const Shelf *s, uint64_t id) { return id + 1024 > s->d->next && id < s->d->next + 1024; } /* perto dos números que este arquivo está dando: um deles pode já estar reservado, sem registro ainda */
bool depot_open(N3DS *n, int which, Shelf *s) {
  if (!open_mine(n, which, s)) return false;
  struct Depot *p = n->depot;
  uint32_t extra = 0;
  if (!p || !air_is_lan(n3ds_air(n))) return true;
  for (const Copy *c = p->copy[which]; c; c = c->next) extra++;
  if (!shelf_guests(s, extra)) { shelf_end(s); return false; }
  for (Copy *c = p->copy[which]; c; c = c->next) {
    if (!c->alias) c->alias = c->id;
    while (taken(s, c->alias) || ours(s, c->alias)) c->alias = c->alias * 2 % (1u << 27) + (which == DEPOT_VIDEO ? 1u << 28 : 1u << 27) + shelf_dice() % 4096;
    uint8_t *r = shelf_guest(s, c);
    memcpy(r, c->rec, s->kind->size);
    memcpy(r + s->kind->id_at, &c->alias, 8);
  }
  return true;
}
static void tell_all(struct Depot *p, int which) { for (int s = 0; s < AIR_SEATS; s++) p->side[s].list[which] = true; }

/* ---------- mandar ---------- */
static void queue(Side *q, int op, int which, const void *a, uint32_t an, const void *b, uint32_t bn) {
  Blob *x = malloc(sizeof *x + an + bn);
  if (!x) return;
  *x = (Blob){NULL, (uint8_t)op, (uint8_t)which, an + bn, 0};
  memcpy(x->d, a, an);
  if (bn) memcpy(x->d + an, b, bn);
  if (q->out) q->out_end->next = x; else q->out = x;
  q->out_end = x;
}
static int seat_of(const struct Depot *p, int which, uint32_t home) { for (int s = 0; s < AIR_SEATS; s++) if (p->side[s].session && p->side[s].home[which] == home) return s; return -1; }
static bool put(struct Depot *p, int which, const Copy *c, const uint8_t *now, uint32_t req, uint64_t was) {
  int s = seat_of(p, which, c->home);
  const ShelfKind *k = kind_of(which);
  uint8_t *r = s < 0 ? NULL : malloc(k->size);
  if (!r) return false;
  memcpy(r, now, k->size);
  memcpy(r + k->id_at, &c->id, 8);
  queue(&p->side[s], OP_PUT, which, &(PutHead){req, 0, c->id, was}, sizeof(PutHead), r, trim(r, k->size));
  free(r);
  return true;
}
bool depot_commit(N3DS *n, int which, Shelf *s) {
  if (!shelf_commit(s)) return false;
  struct Depot *p = n->depot;
  if (!p || !air_is_lan(n3ds_air(n))) return true;
  if (which == DEPOT_VIDEO) for (uint32_t i = 0; i < s->d->count; i++) { /* a nota dada a um vídeo de outro */
    Copy *c = (Copy *)(uintptr_t)shelf_guest_of(s, i);
    uint8_t *r = shelf_at(s, i);
    if (!c) continue;
    memcpy(r + s->kind->id_at, &c->id, 8);
    if (memcmp(r, c->rec, s->kind->size) && video_only_rates(c->rec, r)) { put(p, which, c, r, 0, c->hash); memcpy(c->rec, r, s->kind->size); c->hash = hash(r, s->kind->size); }
    memcpy(r + s->kind->id_at, &c->alias, 8);
  }
  tell_all(p, which);
  return true;
}

/* ---------- a troca com o depósito de outro ---------- */
const GtsRec *depot_held(N3DS *n, uint64_t id) { return n->depot && n->depot->deal.state != D_NONE && n->depot->deal.id == id ? &n->depot->deal.was : NULL; }
bool depot_waiting(const N3DS *n) { return n->depot && n->depot->deal.state == D_ASKED; }
int depot_deal(N3DS *n, const Shelf *s, const GtsRec *was, const GtsRec *now) {
  struct Depot *p = get(n);
  if (!p) return DEAL_LOST;
  Deal *d = &p->deal;
  if (d->state != D_NONE && d->id == was->id) {
    int st = d->state;
    if (st == D_ASKED) return DEAL_WAIT;
    p->last = *d;
    d->state = D_NONE;
    return st == D_YES ? DEAL_OK : st == D_NO ? DEAL_NO : DEAL_LOST;
  }
  const Copy *c = NULL;
  for (uint32_t i = 0; i < s->d->count && !c; i++) if (((GtsRec *)shelf_at((Shelf *)(uintptr_t)s, i))->id == was->id) c = shelf_guest_of(s, i);
  if (!c) return DEAL_LOST;
  int seat = seat_of(p, DEPOT_GTS, c->home);
  *d = (Deal){.state = D_ASKED, .req = ++p->req, .seat = seat, .home = c->home, .session = seat < 0 ? 0 : p->side[seat].session, .until = (int64_t)n->frames + DEAL_FRAMES, .id = was->id, .far_id = c->id, .was = *was, .now = *now};
  if (put(p, DEPOT_GTS, c, (const uint8_t *)now, d->req, c->hash)) return DEAL_WAIT;
  d->state = D_NONE;
  return DEAL_LOST;
}
static uint64_t done_hash(const Deal *d) { GtsRec now = d->now; now.id = d->far_id; return hash((uint8_t *)&now, sizeof now); } /* como o depósito fica no arquivo do dono depois da troca */
static void undo(struct Depot *p, const Deal *d, int seat) {
  Side *q = &p->side[seat];
  GtsRec was = d->was;
  if (!q->session || q->home[DEPOT_GTS] != d->home) return;
  was.id = d->far_id;
  queue(q, OP_PUT, DEPOT_GTS, &(PutHead){0, 0, was.id, done_hash(d)}, sizeof(PutHead), &was, trim((uint8_t *)&was, sizeof was));
}
void depot_undo(N3DS *n) { if (n->depot && n->depot->last.state == D_YES) { undo(n->depot, &n->depot->last, n->depot->last.seat); n->depot->last.state = D_NONE; } }

/* ---------- receber ---------- */
static void copy_drop(struct Depot *p, int which, uint32_t home, const Entry *keep, uint32_t keeps) {
  for (Copy **c = &p->copy[which]; *c;) {
    bool out = (*c)->home == home;
    for (uint32_t i = 0; out && i < keeps; i++) if (keep[i].id == (*c)->id) out = false;
    if (!out) { c = &(*c)->next; continue; }
    Copy *x = *c; *c = x->next; free(x);
  }
}
static Copy *copy_of(struct Depot *p, int which, uint32_t home, uint64_t id) { for (Copy *c = p->copy[which]; c; c = c->next) if (c->home == home && c->id == id) return c; return NULL; }
/* o que um pedido de fora pode mudar: num depósito, só a troca (fazer ou desfazer); num vídeo, só as notas e as vezes em que foi baixado */
static bool fair(int which, const uint8_t *was, const uint8_t *now) {
  if (which == DEPOT_VIDEO) return video_only_rates(was, now);
  GtsRec a, b;
  memcpy(&a, was, sizeof a); memcpy(&b, now, sizeof b);
  if (a.kind != GTS_DEPOSIT || !a.traded == !b.traded) return false;
  b.traded = a.traded; b.version = a.version; b.traded_when = a.traded_when;
  b.other_index_len = a.other_index_len; b.other_len = a.other_len;
  memcpy(b.other_index, a.other_index, sizeof a.other_index); memcpy(b.other, a.other, sizeof a.other);
  return !memcmp(&a, &b, sizeof a);
}
static bool apply(N3DS *n, int which, const PutHead *h, const uint8_t *now) {
  const ShelfKind *k = kind_of(which);
  Shelf s;
  if (!k->sane(now) || id_of(k, now) != h->id || !open_mine(n, which, &s)) return false;
  bool ok = false;
  for (uint32_t i = 0; i < s.d->count && !ok; i++) {
    uint8_t *r = shelf_at(&s, i);
    if (id_of(k, r) != h->id) continue;
    if (hash(r, k->size) != h->was || !fair(which, r, now)) break;
    memcpy(r, now, k->size);
    ok = shelf_commit(&s);
    break;
  }
  shelf_end(&s);
  if (ok) tell_all(n->depot, which);
  return ok;
}
static void on_blob(N3DS *n, int from, int op, int which, const uint8_t *d, uint32_t len) {
  struct Depot *p = n->depot;
  Side *q = &p->side[from];
  const ShelfKind *k = kind_of(which);
  if (op == OP_LIST) {
    ListHead h;
    if (len < sizeof h || (len - sizeof h) % sizeof(Entry)) return;
    memcpy(&h, d, sizeof h);
    uint32_t c = (len - (uint32_t)sizeof h) / (uint32_t)sizeof(Entry), w = 0;
    if (h.size != k->size || !h.home || h.home == p->home[which] || c > k->max) { q->home[which] = h.size == k->size ? h.home : 0; return; }
    Entry *e = malloc((c + 1) * sizeof *e), *want = malloc((c + 1) * sizeof *want);
    if (e && want) {
      memcpy(e, d + sizeof h, c * sizeof *e);
      if (q->home[which] && q->home[which] != h.home) { uint32_t was = q->home[which]; q->home[which] = 0; if (seat_of(p, which, was) < 0) copy_drop(p, which, was, NULL, 0); }
      q->home[which] = h.home;
      copy_drop(p, which, h.home, e, c);
      for (uint32_t i = 0; which == DEPOT_GTS && i < c; i++) { /* a troca que ele gravou, mas cuja resposta se perdeu */
        Deal *a = &p->deal;
        if (a->state == D_ASKED && a->home == h.home && a->far_id == e[i].id && e[i].hash == done_hash(a)) a->state = D_YES;
        for (int j = 0; j < 4; j++) { Deal *y = &p->stray[j]; if (y->state && y->home == h.home && y->far_id == e[i].id && e[i].hash == done_hash(y)) { undo(p, y, from); y->state = D_NONE; } } /* o jogo já desistiu dela */
      }
      for (uint32_t i = 0; i < c; i++) { const Copy *x = copy_of(p, which, h.home, e[i].id); if (!x || x->hash != e[i].hash) want[w++] = e[i]; }
      if (w) queue(q, OP_WANT, which, want, w * (uint32_t)sizeof *want, NULL, 0);
      q->asked = w;
    }
    free(e); free(want);
  } else if (op == OP_WANT) {
    uint32_t c = len / (uint32_t)sizeof(Entry);
    if (len % sizeof(Entry) || c > k->max) return;
    free(q->want[which]);
    q->want[which] = malloc(len + 1);
    q->wants[which] = q->want[which] ? c : 0;
    if (q->want[which]) memcpy(q->want[which], d, len);
  } else if (op == OP_REC) {
    RecHead h;
    if (len < sizeof h || len - sizeof h > k->size) return;
    memcpy(&h, d, sizeof h);
    if (q->asked) q->asked--;
    if (!h.home || h.home != q->home[which] || h.home == p->home[which]) return;
    Copy *c = calloc(1, sizeof *c + k->size);
    if (!c) return;
    memcpy(c->rec, d + sizeof h, len - sizeof h);
    c->home = h.home; c->id = h.e.id; c->hash = h.e.hash;
    uint32_t count = 0;
    for (const Copy *x = p->copy[which]; x; x = x->next) count += x->home == h.home;
    Copy *old = copy_of(p, which, h.home, c->id);
    if (!k->sane(c->rec) || !ready(which, c->rec) || !c->id || id_of(k, c->rec) != c->id || hash(c->rec, k->size) != c->hash || (!old && count >= k->max)) { free(c); return; }
    Copy **at = &p->copy[which];
    if (old) { c->alias = old->alias; while (*at != old) at = &(*at)->next; c->next = old->next; *at = c; free(old); }
    else { while (*at) at = &(*at)->next; *at = c; } /* os mais novos no fim, como no arquivo */
  } else if (op == OP_PUT) {
    PutHead h;
    uint8_t *now = len >= sizeof h && len - sizeof h <= k->size ? calloc(1, k->size) : NULL;
    if (!now) return;
    memcpy(&h, d, sizeof h);
    memcpy(now, d + sizeof h, len - sizeof h);
    Done r = {h.req, apply(n, which, &h, now)};
    free(now);
    if (depot_test_mute) { for (int s = 0; s < AIR_SEATS; s++) p->side[s].list[0] = p->side[s].list[1] = false; return; }
    if (!r.ok) q->list[which] = true; /* a cópia dele não vale mais: que veja o que há aqui */
    if (h.req) queue(q, OP_DONE, which, &r, sizeof r, NULL, 0);
  } else if (op == OP_DONE && len == sizeof(Done)) {
    Done r;
    memcpy(&r, d, sizeof r);
    if (p->deal.state == D_ASKED && p->deal.req == r.req && p->deal.seat == from) { p->deal.state = r.ok ? D_YES : D_NO; return; }
    for (uint32_t i = 0; i < 4; i++) if (p->stray[i].state && p->stray[i].req == r.req && p->stray[i].seat == from && p->stray[i].session == q->session) { if (r.ok) undo(p, &p->stray[i], from); p->stray[i].state = D_NONE; } /* a resposta chegou tarde: o jogo já desistiu */
  }
}
static void side_reset(Side *q) {
  while (q->out) { Blob *b = q->out; q->out = b->next; free(b); }
  free(q->in);
  for (int k = 0; k < DEPOTS; k++) free(q->want[k]);
  memset(q, 0, sizeof *q);
}
static void sides(N3DS *n, struct Depot *p) { /* quem chegou, quem saiu e quem voltou como outro */
  Air *a = n3ds_air(n);
  for (int s = 0; s < AIR_SEATS; s++) {
    Side *q = &p->side[s];
    uint32_t now = s == air_seat(a) ? 0 : air_session(a, s);
    if (now == q->session) continue;
    uint32_t home[DEPOTS] = {q->home[0], q->home[1]};
    side_reset(q);
    for (int k = 0; k < DEPOTS; k++) if (home[k] && seat_of(p, k, home[k]) < 0) copy_drop(p, k, home[k], NULL, 0);
    q->session = now;
    q->list[0] = q->list[1] = now != 0;
  }
}
void depot_message(N3DS *n, int from, uint32_t type, const uint8_t *d, uint32_t len) {
  struct Depot *p = get(n);
  Chunk c;
  if (!p || type != M_CHUNK || len < sizeof c) return;
  sides(n, p); /* o primeiro pedaço pode chegar antes do quadro em que ele seria notado */
  memcpy(&c, d, sizeof c);
  d += sizeof c; len -= (uint32_t)sizeof c;
  Side *q = &p->side[from];
  if (c.which >= DEPOTS || c.len > BLOB_MAX || !q->session) return;
  if (!c.at) { free(q->in); q->in = malloc(sizeof *q->in + c.len + 1); if (q->in) *q->in = (Blob){NULL, c.op, c.which, c.len, 0}; }
  Blob *b = q->in;
  if (!b || b->op != c.op || b->which != c.which || b->len != c.len || b->at != c.at || len > b->len - b->at) { free(b); q->in = NULL; return; }
  if (len) memcpy(b->d + b->at, d, len);
  b->at += len;
  if (b->at < b->len) return;
  q->in = NULL;
  on_blob(n, from, b->op, b->which, b->d, b->len);
  free(b);
}

/* ---------- cada quadro ---------- */
static void send_list(N3DS *n, Side *q, int which) {
  Shelf s;
  q->list[which] = false;
  if (!open_mine(n, which, &s)) return;
  Entry *e = malloc((s.d->count + 1) * sizeof *e);
  uint32_t c = 0;
  for (uint32_t i = 0; e && i < s.d->count; i++) { const uint8_t *r = shelf_at(&s, i); if (ready(which, r)) e[c++] = (Entry){id_of(s.kind, r), hash(r, s.kind->size)}; }
  if (e) queue(q, OP_LIST, which, &(ListHead){s.d->pad, s.kind->size}, sizeof(ListHead), e, c * (uint32_t)sizeof *e);
  free(e);
  shelf_end(&s);
}
static void send_next(N3DS *n, Side *q) { /* o próximo registro pedido */
  for (int which = 0; which < DEPOTS; which++) {
    if (!q->wants[which]) continue;
    Shelf s;
    if (!open_mine(n, which, &s)) { q->wants[which] = 0; return; }
    Entry *w = q->want[which];
    uint32_t sent = 0, bytes = 0;
    while (sent < q->wants[which] && bytes < PIECE * PER_FRAME) { /* de um em um para os vídeos, vários dos depósitos de cada vez */
      Entry e = w[sent++];
      for (uint32_t i = 0; i < s.d->count; i++) {
        const uint8_t *r = shelf_at(&s, i);
        if (id_of(s.kind, r) != e.id) continue;
        uint32_t len = trim(r, s.kind->size);
        queue(q, OP_REC, which, &(RecHead){s.d->pad, 0, {e.id, hash(r, s.kind->size)}}, sizeof(RecHead), r, len);
        bytes += len;
        break;
      }
    }
    q->wants[which] -= sent;
    memmove(w, w + sent, q->wants[which] * sizeof *w);
    shelf_end(&s);
    return;
  }
}
void depot_tick(N3DS *n) {
  Air *a = n3ds_air(n);
  if (!air_is_lan(a) || air_seat(a) < 0) return;
  struct Depot *p = get(n);
  if (!p) return;
  sides(n, p);
  Deal *d = &p->deal;
  if (d->state == D_ASKED && (p->side[d->seat].session != d->session || (int64_t)n->frames >= d->until)) {
    d->state = D_LOST;
    Deal *x = &p->stray[p->strays++ % 4]; /* ele pode ter gravado: se a resposta ainda vier, ou se ele voltar com a troca feita, ela se desfaz */
    *x = *d; x->state = D_ASKED;
  }
  if (p->frame == n->frames + 1) return; /* uma vez por quadro: nas esperas a rede é lida muitas vezes */
  p->frame = n->frames + 1;
  for (int s = 0; s < AIR_SEATS; s++) {
    Side *q = &p->side[s];
    if (!q->session) continue;
    for (int k = 0; k < DEPOTS; k++) if (q->list[k]) send_list(n, q, k);
    for (int i = 0; i < PER_FRAME; i++) {
      if (!q->out) send_next(n, q);
      Blob *b = q->out;
      uint8_t buf[sizeof(Chunk) + PIECE];
      if (!b || !air_idle_to(a, s)) break; /* a fila do jogo vem antes */
      uint32_t k = b->len - b->at > PIECE ? PIECE : b->len - b->at;
      Chunk c = {b->op, b->which, {0}, b->len, b->at};
      memcpy(buf, &c, sizeof c);
      if (k) memcpy(buf + sizeof c, b->d + b->at, k);
      if (!air_send(a, s, M_CHUNK, buf, (uint32_t)sizeof c + k)) break;
      b->at += k;
      if (b->at == b->len) { q->out = b->next; free(b); }
    }
  }
}
bool depot_even(const N3DS *n) {
  const struct Depot *p = n->depot;
  if (!p) return !air_is_lan(n3ds_air((N3DS *)(uintptr_t)n));
  for (int s = 0; s < AIR_SEATS; s++) { const Side *q = &p->side[s]; if (q->session && (q->list[0] || q->list[1] || q->out || q->in || q->asked || q->wants[0] || q->wants[1] || !q->home[0] || !q->home[1])) return false; }
  return true;
}
void depot_debug(const N3DS *n) {
  const struct Depot *p = n->depot;
  if (!p) { fprintf(stderr, "[armario] nenhum\n"); return; }
  uint32_t c[DEPOTS] = {0};
  for (int k = 0; k < DEPOTS; k++) for (const Copy *x = p->copy[k]; x; x = x->next) c[k]++;
  fprintf(stderr, "[armario] %08X e %08X, copias %u e %u, troca %d\n", p->home[0], p->home[1], c[0], c[1], p->deal.state);
  for (int s = 0; s < AIR_SEATS; s++) { const Side *q = &p->side[s]; if (q->session) fprintf(stderr, "[armario]   lugar %d: %08X e %08X, lista %d%d, saindo %d, chegando %d, pedidos %u, a mandar %u e %u\n", s, q->home[0], q->home[1], q->list[0], q->list[1], q->out ? q->out->op : 0, q->in ? q->in->op : 0, q->asked, q->wants[0], q->wants[1]); }
}
void depot_free(N3DS *n) {
  struct Depot *p = n->depot;
  if (p) {
    for (int s = 0; s < AIR_SEATS; s++) side_reset(&p->side[s]);
    for (int k = 0; k < DEPOTS; k++) while (p->copy[k]) { Copy *c = p->copy[k]; p->copy[k] = c->next; free(c); }
    free(p);
  }
  n->depot = NULL;
  free(n->gts_store); free(n->videos);
  n->gts_store = n->videos = NULL;
}
