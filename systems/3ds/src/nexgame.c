/* Os métodos do servidor de jogos que os oito Pokémon usam: presença, mensagens (o "Nice!"), salas (Wonder Trade, Battle Spot) e GTS. O que é de todas as janelas mora na área comum do meio (air.h), que só
 * uma mexe por vez; sem outra janela, ela é local. O formato dos métodos veio da documentação pública do protocolo e do que os jogos enviam. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "frd.h"
#include "depot.h"
#include "nex.h"
#include "soc.h"
#include "svcutil.h"
#include "uds.h"
#include "video.h"

#define TRACE(n) ((n)->trace_net || (n)->trace_services)
#define OK 0u
#define ERR_NOT_IMPLEMENTED 0x80010002u
#define ERR_ARGUMENT 0x8001000Au
#define ERR_DENIED 0x80010006u
#define ERR_NO_ROOM 0x80030073u
#define ERR_ROOM_FULL 0x800300C8u
#define ERR_ROOM_CLOSED 0x800300DBu
enum { P_NAT = 3, P_NOTICE = 14, P_MATCH = 21, P_LETTER = 27, P_MATCH_EXT = 50, P_MATCHMAKE = 109, P_UTILITY = 110, P_RANKING = 112, P_DATASTORE = 115, P_SUBSCRIPTION = 117, P_RATING = 118 };
enum { SUB_MAX = 512, CARD_MAX = 1024, URL_MAX = 192, ROOMS = 8, ATTRS = 6, APP_MAX = 512, DESC_MAX = 64, KEY = 32, TAIL = 128, EVENTS = 32, LETTER_MAX = 1024 };
/* os avisos do servidor (NotificationEvent): o tipo é categoria × 1000 + subtipo */
enum { EV_JOINED = 3001, EV_CANCELLED = 3002, EV_LOST = 3007, EV_LEFT = 3008, EV_OWNER = 4000, EV_CLOSED = 109000, EV_HOST = 110000, EV_GONE = 112000, EV_CHANGED, EV_ARRIVED };
enum { ROOM_OWNER_MOVES = 0x10, ROOM_VERBOSE = 0x200 }; /* a sala sobrevive ao dono; todos são avisados de quem entra */

typedef struct {
  uint32_t session, pid;       /* a janela (air_my_session) e a conta; session 0 = lugar vazio */
  bool open_talk;              /* fala aberto com os outros jogos (X e Y; ver nexp2p.c) */
  bool shown;                  /* já se apresentou (CreateMySubscriptionData) */
  uint32_t sub_len;
  uint8_t sub[SUB_MAX];        /* a ficha que os outros veem */
  uint32_t card_len;
  uint8_t card[CARD_MAX];      /* a ficha do Battle Spot */
  char url[URL_MAX];           /* onde o jogo dele escuta */
  uint32_t waiting;            /* o encontro rápido da Festival Plaza (W_*): espera alguém deste grupo, com esta chave */
  uint32_t group, wait_len;
  int64_t since;
  uint8_t wait_key[64];
} Who;
enum { W_NO = 0, W_SOON, W_TAKEN, W_HERE, SOON = 20 }; /* não espera; vai esperar (vale por SOON segundos); já lhe deram alguém antes de avisar; espera */
typedef struct { /* uma sala (MatchmakeSession); id 0 = livre */
  uint32_t id, owner, host, policy, arg, flags, state, mode, system, attrs, attr[ATTRS], app_len, rev, tail_len;
  uint16_t min, max;
  uint8_t open, progress, in[AIR_SEATS]; /* quem está dentro, pelo lugar */
  char desc[DESC_MAX];
  uint8_t app[APP_MAX], key[KEY], tail[TAIL];
} Room;
typedef struct { Who who[AIR_SEATS]; Room room[ROOMS]; uint32_t rooms; } World;
_Static_assert(sizeof(World) <= AIR_COMMON, "o que é de todos tem de caber na área comum");

/* o que o servidor manda ao jogo sem ele pedir; espera a vez para não se misturar com a resposta em curso */
typedef struct { uint32_t kind, source, type, p1, p2; union { char url[URL_MAX]; uint8_t letter[LETTER_MAX]; } u; } Event; /* K_LETTER: p1 = o tamanho */
enum { K_NOTICE = 1, K_PROBE, K_LETTER };
static uint32_t event_size(const Event *e) { return (uint32_t)offsetof(Event, u) + (e->kind != K_LETTER ? URL_MAX : e->p1 < LETTER_MAX ? e->p1 : LETTER_MAX); }
_Static_assert(sizeof(Event) <= AIR_MSG_MAX, "um aviso tem de caber numa mensagem do meio");
struct NexGame { Who me; World *alone; uint32_t target[100]; int targets; Event ev[EVENTS]; int evs; int shape; char url[URL_MAX]; };

static struct NexGame *get(N3DS *n) { if (!n->nexgame) n->nexgame = calloc(1, sizeof *n->nexgame); return n->nexgame; }

static void event_add(N3DS *n, const Event *e) { struct NexGame *g = get(n); if (g && g->evs < EVENTS) g->ev[g->evs++] = *e; }
void nexgame_message(N3DS *n, int from, const uint8_t *d, uint32_t len) {
  Event e = {0};
  (void)from;
  if (len < offsetof(Event, u) || len > sizeof e) return;
  memcpy(&e, d, len);
  if (len != event_size(&e)) return;
  if (e.kind == K_PROBE) e.u.url[URL_MAX - 1] = 0;
  event_add(n, &e);
}
static int seat(N3DS *n);
static World *enter(N3DS *n);
static void leave(N3DS *n);
void nexgame_tick(N3DS *n) {
  struct NexGame *g = n->nexgame;
  const World *far_ = g && g->me.shown ? air_look(n3ds_air(n)) : NULL;
  if (far_ && far_->who[seat(n)].session != air_my_session(n3ds_air(n)) && nexgame_ready(n) && enter(n)) leave(n); /* sumi da área (dois grupos se encontraram): volto sem esperar o jogo pedir algo */
  if (!g || !g->evs) return;
  int k = g->evs;
  g->evs = 0;
  for (int i = 0; i < k; i++) {
    const Event *e = &g->ev[i];
    uint8_t b[LETTER_MAX];
    Wr w = {b, 0, sizeof b, false};
    if (e->kind == K_LETTER) { wr_bytes(&w, e->u.letter, e->p1); nex_push(n, P_LETTER, 1, &w); continue; }
    if (e->kind == K_PROBE) { wr_str(&w, e->u.url); nex_push(n, P_NAT, 2, &w); continue; }
    uint32_t at = wr_begin(n, &w, 0);
    wr32(&w, e->source); wr32(&w, e->type); wr32(&w, e->p1); wr32(&w, e->p2); wr_str(&w, "");
    if (nex_headers(n)) wr32(&w, 0);
    wr_end(&w, at);
    nex_push(n, P_NOTICE, 1, &w);
  }
}

/* ---------- a área comum ---------- */
static int seat(N3DS *n) { Air *a = n3ds_air(n); int s = a ? air_seat(a) : 0; return s < 0 ? 0 : s; }
static void tell(N3DS *n, int s, const Event *e) { if (s == seat(n)) event_add(n, e); else air_send(n3ds_air(n), s, SOC_MSG_NEX, e, event_size(e)); }
static void notice(N3DS *n, int s, uint32_t type, uint32_t room, uint32_t pid) { tell(n, s, &(Event){.kind = K_NOTICE, .source = pid, .type = type, .p1 = room, .p2 = pid}); }
static int people(const Room *m) { int k = 0; for (int s = 0; s < AIR_SEATS; s++) k += m->in[s]; return k; }
static void room_leave(N3DS *n, World *w, Room *m, int s, uint32_t type) {
  uint32_t pid = w->who[s].pid;
  if (!m->id || !m->in[s]) return;
  m->in[s] = 0;
  bool owner = m->owner == pid;
  int next = 0;
  while (next < AIR_SEATS && !m->in[next]) next++;
  if (next == AIR_SEATS) { memset(m, 0, sizeof *m); return; }
  for (int k = 0; k < AIR_SEATS; k++) if (m->in[k]) notice(n, k, owner && !(m->flags & ROOM_OWNER_MOVES) ? EV_CLOSED : type, m->id, pid);
  if (!owner) return;
  if (!(m->flags & ROOM_OWNER_MOVES)) { memset(m, 0, sizeof *m); return; }
  m->owner = w->who[next].pid;
  if (m->host == pid) m->host = m->owner;
  for (int k = 0; k < AIR_SEATS; k++) if (m->in[k]) notice(n, k, EV_OWNER, m->id, m->owner);
}
/* O jogo só pergunta pelas fichas ao entrar; depois é o servidor que avisa: alguém saiu, mudou a ficha (o jogo pede a dela) ou chegou (pede as listas de novo; na 6ª geração, só a de quem
 * não é amigo, então quem chega também "muda"). Nenhuma documentação descreve estes três; foram lidos do tratamento deles no Pokémon X, no Omega Ruby e no Sun. */
static void news(N3DS *n, const World *w, uint32_t type, uint32_t pid) {
  for (int s = 0; s < AIR_SEATS; s++) if (w->who[s].session && w->who[s].shown && w->who[s].pid != pid) notice(n, s, type, 0, pid);
}
static bool open_talk(const N3DS *n) { return n->ncch.title_id == 0x0004000000055D00 || n->ncch.title_id == 0x0004000000055E00; }
/* o que veio de outro computador não é de confiança: tamanhos, textos e sim/não voltam ao que podem ser */
static void yes_no(bool *b) { uint8_t v; memcpy(&v, b, 1); v = v != 0; memcpy(b, &v, 1); }
static void tidy(World *w) {
  for (int s = 0; s < AIR_SEATS; s++) {
    Who *p = &w->who[s];
    yes_no(&p->open_talk); yes_no(&p->shown);
    if (p->sub_len > SUB_MAX) p->sub_len = 0;
    if (p->card_len > CARD_MAX) p->card_len = 0;
    if (p->wait_len > sizeof p->wait_key) p->wait_len = 0;
    p->url[URL_MAX - 1] = 0;
  }
  for (int i = 0; i < ROOMS; i++) {
    Room *m = &w->room[i];
    if (m->attrs > ATTRS) m->attrs = 0;
    if (m->app_len > APP_MAX) m->app_len = 0;
    if (m->tail_len > TAIL) m->tail_len = 0;
    for (int s = 0; s < AIR_SEATS; s++) m->in[s] = m->in[s] != 0;
    m->desc[DESC_MAX - 1] = 0;
  }
}
static World *enter(N3DS *n) {
  Air *a = n3ds_air(n);
  struct NexGame *g = get(n);
  if (!g) return NULL;
  World *w;
  if (a && air_seat(a) >= 0) w = air_lock(a);
  else { if (!g->alone) g->alone = calloc(1, sizeof *g->alone); w = g->alone; }
  if (!w) return NULL;
  if (air_is_lan(a)) tidy(w);
  uint32_t mine = a ? air_my_session(a) : 1;
  for (int s = 0; s < AIR_SEATS; s++) { /* quem fechou não deixa nada para trás */
    Who *p = &w->who[s];
    bool alive = s == seat(n) ? p->session == mine : p->session && a && air_session(a, s) == p->session;
    if (alive) continue;
    for (int i = 0; i < ROOMS; i++) room_leave(n, w, &w->room[i], s, EV_LOST);
    uint32_t pid = p->shown ? p->pid : 0;
    memset(p, 0, sizeof *p);
    if (pid) news(n, w, EV_GONE, pid);
  }
  Who *me = &w->who[seat(n)];
  if (air_is_lan(a) && me->session != mine && g->me.shown) { /* a área é a de outro grupo, ou mudei de lugar: apresento-me de novo */
    *me = g->me;
    me->waiting = W_NO;
    me->pid = n->ident.principal;
    news(n, w, EV_ARRIVED, me->pid);
  }
  me->session = mine; me->pid = n->ident.principal; me->open_talk = open_talk(n);
  memcpy(me->url, g->url, sizeof me->url);
  return w;
}
static void leave(N3DS *n) {
  Air *a = n3ds_air(n);
  if (air_is_lan(a)) { const World *w = air_look(a); if (w) n->nexgame->me = w->who[seat(n)]; }
  if (a && air_seat(a) >= 0) air_unlock(a);
}
bool nexgame_ready(N3DS *n) { Air *a = n3ds_air(n); return !a || air_area(a); }

void nexgame_leave(N3DS *n) {
  World *w = enter(n);
  if (!w) return;
  for (int i = 0; i < ROOMS; i++) room_leave(n, w, &w->room[i], seat(n), EV_LEFT);
  if (w->who[seat(n)].shown) news(n, w, EV_GONE, w->who[seat(n)].pid);
  n->nexgame->evs = 0;
  memset(&w->who[seat(n)], 0, sizeof(Who));
  leave(n);
  memset(&n->nexgame->me, 0, sizeof(Who));
}
void nexgame_station(N3DS *n, const char *url) { struct NexGame *g = get(n); if (g) snprintf(g->url, sizeof g->url, "%s", url); }
void nexgame_free(N3DS *n) { if (!n->nexgame) return; free(n->nexgame->alone); free(n->nexgame); n->nexgame = NULL; }

bool nexgame_translate(N3DS *n, int seat_, uint8_t key[32], bool *known) {
  static World far_;
  const void *look = air_look(n3ds_air(n));
  if (look) { memcpy(&far_, look, sizeof far_); tidy(&far_); }
  World *w = look ? &far_ : enter(n);
  const Room *m = NULL;
  if (!w) return false;
  int me = seat(n);
  for (int i = 0; i < ROOMS; i++) if (w->room[i].id && w->room[i].in[me] && w->room[i].in[seat_] && (!m || w->room[i].id > m->id)) m = &w->room[i];
  bool differ = m && w->who[me].open_talk != w->who[seat_].open_talk;
  if (m) { memcpy(key, m->key, KEY); *known = true; }
  if (!look) leave(n);
  return differ;
}

/* ---------- presença ---------- */
/* a ficha herda de Data, que não tem campos: com cabeçalhos, o dela vem depois de um vazio */
static void put_sub(N3DS *n, Wr *w, const Who *p) {
  wr_end(w, wr_begin(n, w, 0));
  uint32_t at = wr_begin(n, w, 0);
  wr32(w, p->pid); wr_qbuf(w, p->sub, p->sub_len);
  wr_end(w, at);
}
static uint32_t keep_sub(N3DS *n, World *w, Rd *r) {
  rd_end(r, rd_begin(n, r));
  uint32_t end = rd_begin(n, r), k;
  (void)rd32(r);
  const uint8_t *d = rd_qbuf(r, &k);
  rd_end(r, end);
  if (r->bad || k > SUB_MAX) return ERR_ARGUMENT;
  Who *me = &w->who[seat(n)];
  if (k) memcpy(me->sub, d, k);
  me->sub_len = k;
  if (!me->shown) news(n, w, EV_ARRIVED, me->pid);
  news(n, w, EV_CHANGED, me->pid);
  me->shown = true;
  return OK;
}
static bool wanted(const struct NexGame *g, uint32_t pid) { for (int i = 0; i < g->targets; i++) if (g->target[i] == pid) return true; return false; }
static uint32_t read_pids(Rd *r, uint32_t *o, uint32_t max) {
  uint32_t k = rd32(r), got = 0;
  for (uint32_t i = 0; i < k && !r->bad; i++) { uint32_t v = rd32(r); if (!r->bad && got < max) o[got++] = v; }
  return got;
}

/* DeliverMessage(mensagem) e DeliverMessageMultiTarget(contas, mensagem): o servidor passa a mensagem adiante chamando no jogo do destinatário o mesmo método, já com o remetente e a hora.
 * A documentação diz que não há resposta, mas sem a confirmação (vazia) o Pokémon X se dá por ocupado e não manda a segunda. É por aqui que vão o "Nice!", o O-Power dado a um amigo e, na 7ª geração, o aviso de missão aberta na Festival Plaza. A mensagem: o nome da classe, o tamanho duas vezes, e a UserMessage: número, destinatário e o tipo dele (1 = uma
 * conta, 2 = uma sala), a mensagem a que responde, remetente, hora, validade, opções, assunto... */
static uint32_t letter(N3DS *n, World *w, uint32_t method, Rd *r) {
  uint32_t pid[AIR_SEATS], pids = 0, k;
  Event e = {.kind = K_LETTER};
  if (method != 1 && method != 2) return ERR_NOT_IMPLEMENTED;
  if (method == 2) pids = read_pids(r, pid, AIR_SEATS);
  uint32_t from = r->at;
  rd_qbuf(r, &k); rd32(r); rd32(r);
  rd_end(r, rd_begin(n, r)); rd_begin(n, r); /* na 7ª geração são dois cabeçalhos: o da classe-base, que é vazia, e o da UserMessage */
  uint32_t at = r->at, room = 0;
  rd32(r); k = rd32(r);
  if (method == 1) { if (rd32(r) == 2) room = k; else { pid[0] = k; pids = 1; } } else rd32(r);
  rd_bytes(r, 16);
  if (r->bad || r->n - from > LETTER_MAX) return ERR_ARGUMENT;
  e.p1 = r->n - from;
  memcpy(e.u.letter, r->p + from, e.p1);
  Wr p = {e.u.letter + (at - from), 0, 4, false};
  wr32(&p, nex_random(n));
  p = (Wr){e.u.letter + (at - from) + 16, 0, 12, false};
  wr32(&p, n->ident.principal); wr64(&p, nex_time(n));
  for (int s = 0; s < AIR_SEATS; s++) {
    if (s == seat(n) || !w->who[s].session) continue;
    bool to = false;
    for (uint32_t i = 0; i < pids; i++) to |= pid[i] == w->who[s].pid;
    for (int i = 0; room && i < ROOMS; i++) to |= w->room[i].id == room && w->room[i].in[s];
    if (to) tell(n, s, &e);
  }
  r->at = r->n;
  return OK;
}

static uint32_t subscription(N3DS *n, World *w, uint32_t method, Rd *r, Wr *o) {
  struct NexGame *g = n->nexgame;
  uint32_t pid[100], k = 0, count_at;
  int me = seat(n);
  switch (method) {
  case 1: (void)rd32(r); return keep_sub(n, w, r); /* CreateMySubscriptionData */
  case 2: return keep_sub(n, w, r);                /* UpdateMySubscriptionData */
  case 14: case 15: (void)rd32(r); return keep_sub(n, w, r); /* as da 7ª geração, sem nome conhecido: um número (0) e a ficha nova */
  case 3: if (w->who[me].shown) news(n, w, EV_GONE, w->who[me].pid); w->who[me].shown = false; return OK; /* ClearMySubscriptionData */
  case 4: k = read_pids(r, pid, 100); for (uint32_t i = 0; i < k; i++) if (!wanted(g, pid[i]) && g->targets < 100) g->target[g->targets++] = pid[i]; return OK; /* AddTarget */
  case 5: k = read_pids(r, pid, 100); for (uint32_t i = 0; i < k; i++) for (int j = 0; j < g->targets; j++) if (g->target[j] == pid[i]) g->target[j--] = g->target[--g->targets]; return OK;
  case 6: g->targets = 0; return OK;
  case 11: k = read_pids(r, pid, 100); g->targets = (int)k; memcpy(g->target, pid, k * 4); break; /* ReplaceTargetAndGetSubscriptionData */
  case 10: k = read_pids(r, pid, 100); break;      /* GetSubscriptionData */
  case 7: case 8: case 9: break;
  case 12: (void)rd32(r); return OK;
  case 13: wr32(o, 0); return OK;
  default: return ERR_NOT_IMPLEMENTED;
  }
  /* 7: os amigos conectados; 8: os que o jogo acompanha; 9: outros jogadores conectados; 10 e 11: os da lista */
  count_at = o->n;
  uint32_t found = 0;
  wr32(o, 0);
  for (int s = 0; s < AIR_SEATS; s++) {
    const Who *p = &w->who[s];
    if (s == me || !p->session || !p->shown) continue;
    bool friend_ = frd_is_friend(n, p->pid), listed = false;
    for (uint32_t i = 0; i < k; i++) listed |= pid[i] == p->pid;
    if (!(method == 7 ? friend_ : method == 8 ? wanted(g, p->pid) : method == 9 ? !friend_ : listed)) continue;
    put_sub(n, o, p);
    if (method == 9) { uint32_t at = wr_begin(n, o, 0); wr8(o, 1); wr_end(o, at); } /* ActivePlayerSubscriptionData: a ficha e mais um campo */
    found++;
  }
  if (!o->full) for (int i = 0; i < 4; i++) o->p[count_at + (uint32_t)i] = (uint8_t)(found >> (8 * i));
  return OK;
}

/* ---------- as salas ---------- */
/* A estrutura cresceu com as versões. Nos jogos sem cabeçalho (6ª geração) ela acaba na contagem ou leva também a chave; nos outros vêm ainda o andamento, a chave e, conforme a revisão,
 * um fim que só interessa aos próprios jogos: opção, parâmetros, hora do início, senhas. O fim é guardado como veio e devolvido igual, com a mesma revisão.
 * Os campos da 7ª geração foram lidos da definição do protocolo que o próprio Pokémon Sun traz. */
enum { SHAPE_OLD = 0, SHAPE_KEY };

static bool read_session(N3DS *n, Rd *r, Room *m, uint32_t end) {
  uint32_t k;
  memset(m, 0, sizeof *m);
  uint32_t e = rd_begin(n, r);
  m->id = rd32(r); m->owner = rd32(r); m->host = rd32(r); m->min = rd16(r); m->max = rd16(r); m->policy = rd32(r); m->arg = rd32(r); m->flags = rd32(r); m->state = rd32(r);
  const uint8_t *s = rd_qbuf(r, &k);
  if (s && k) memcpy(m->desc, s, k < DESC_MAX ? k : DESC_MAX - 1);
  m->desc[DESC_MAX - 1] = 0;
  rd_end(r, e);
  if (nex_headers(n) && r->at < r->n) m->rev = r->p[r->at];
  e = rd_begin(n, r);
  if (e) end = e;
  m->mode = rd32(r);
  m->attrs = rd32(r);
  if (m->attrs > ATTRS) { r->bad = true; return false; }
  for (uint32_t i = 0; i < m->attrs; i++) m->attr[i] = rd32(r);
  m->open = rd8(r); m->system = rd32(r);
  s = rd_buf(r, &k);
  if (r->bad || k > APP_MAX) { r->bad = true; return false; }
  if (k) memcpy(m->app, s, k);
  m->app_len = k;
  (void)rd32(r); /* quantos estão dentro: quem conta é o servidor */
  if (r->bad || r->at > end) { r->bad = true; return false; }
  if (e) {
    m->progress = rd8(r); rd_buf(r, &k);
    if (r->bad || r->at > end || end - r->at > TAIL) { r->bad = true; return false; }
    m->tail_len = end - r->at;
    if (m->tail_len) memcpy(m->tail, r->p + r->at, m->tail_len);
  } else n->nexgame->shape = end - r->at >= 4 ? SHAPE_KEY : SHAPE_OLD;
  r->at = end;
  return true;
}
static bool read_room(N3DS *n, Rd *r, Room *m) { /* a sala dentro do seu envelope: o nome do tipo e dois tamanhos */
  uint32_t k;
  rd_qbuf(r, &k);
  (void)rd32(r);
  uint32_t size = rd32(r), end = r->at + size;
  if (r->bad || size > r->n - r->at) { r->bad = true; return false; }
  return read_session(n, r, m, end);
}
static void write_session(N3DS *n, Wr *w, const Room *m) {
  bool heads = nex_headers(n);
  uint32_t e = wr_begin(n, w, 0);
  wr32(w, m->id); wr32(w, m->owner); wr32(w, m->host); wr16(w, m->min); wr16(w, m->max); wr32(w, m->policy); wr32(w, m->arg); wr32(w, m->flags); wr32(w, m->state); wr_str(w, m->desc);
  wr_end(w, e);
  e = wr_begin(n, w, m->rev);
  wr32(w, m->mode); wr32(w, m->attrs);
  for (uint32_t i = 0; i < m->attrs; i++) wr32(w, m->attr[i]);
  wr8(w, m->open); wr32(w, m->system); wr_buf(w, m->app, m->app_len); wr32(w, (uint32_t)people(m));
  if (heads) wr8(w, m->progress);
  if (heads || n->nexgame->shape == SHAPE_KEY) wr_buf(w, m->key, KEY);
  if (heads) wr_bytes(w, m->tail, m->tail_len);
  wr_end(w, e);
}
static void write_room(N3DS *n, Wr *w, const Room *m) {
  wr_str(w, "MatchmakeSession");
  uint32_t at = w->n;
  wr32(w, 0); wr32(w, 0);
  write_session(n, w, m);
  if (!w->full) for (int i = 0; i < 4; i++) { w->p[at + (uint32_t)i] = (uint8_t)((w->n - at - 4) >> (8 * i)); w->p[at + 4 + (uint32_t)i] = (uint8_t)((w->n - at - 8) >> (8 * i)); }
}

static Room *room_by(World *w, uint32_t id) { for (int i = 0; i < ROOMS; i++) if (id && w->room[i].id == id) return &w->room[i]; return NULL; }
static uint32_t room_join(N3DS *n, World *w, Room *m) {
  int me = seat(n);
  if (m->in[me]) return OK;
  if (people(m) >= m->max) return ERR_ROOM_FULL;
  if (!m->open) return ERR_ROOM_CLOSED;
  m->in[me] = 1;
  for (int k = 0; k < AIR_SEATS; k++) if (m->in[k] && (w->who[k].pid == m->owner || (m->flags & ROOM_VERBOSE))) notice(n, k, EV_JOINED, m->id, w->who[me].pid);
  if (m->flags & ROOM_VERBOSE) for (int k = 0; k < AIR_SEATS; k++) if (m->in[k] && k != me) notice(n, me, EV_JOINED, m->id, w->who[k].pid);
  return OK;
}
static void new_key(N3DS *n, uint8_t *key) { for (int i = 0; i < KEY; i += 4) { uint32_t v = nex_random(n); memcpy(key + i, &v, 4); } }
static Room *room_create(N3DS *n, World *w, const Room *from) {
  Room *m = NULL;
  for (int i = 0; i < ROOMS && !m; i++) if (!w->room[i].id) m = &w->room[i];
  if (!m) return NULL;
  *m = *from;
  memset(m->in, 0, sizeof m->in);
  m->id = ++w->rooms; m->owner = m->host = n->ident.principal; m->open = 1;
  new_key(n, m->key);
  m->in[seat(n)] = 1;
  return m;
}
static bool in_range(const char *s, uint32_t v) { /* vazio = qualquer um; "5"; ou "1,9" */
  unsigned a, b;
  int k = sscanf(s, "%u,%u", &a, &b);
  return k < 1 || (k == 1 ? v == a : v >= a && v <= b);
}
static void rd_text(Rd *r, char *o, uint32_t cap) { uint32_t k; const uint8_t *s = rd_qbuf(r, &k); if (!s) k = 0; if (k >= cap) k = cap - 1; if (k) memcpy(o, s, k); o[k] = 0; }

typedef struct { char attr[ATTRS][24], mode[24], min[24], max[24], system[24]; uint32_t attrs; } Criteria;
static bool fits(const World *w, const Room *m, const Criteria *c, int me) {
  if (!m->id || !m->open || m->in[me] || people(m) >= m->max) return false;
  if (!w->who[me].session || !in_range(c->mode, m->mode) || !in_range(c->min, m->min) || !in_range(c->max, m->max) || !in_range(c->system, m->system)) return false;
  for (uint32_t i = 0; i < c->attrs && i < m->attrs; i++) if (!in_range(c->attr[i], m->attr[i])) return false;
  return true;
}
static void read_criteria(N3DS *n, Rd *r, Criteria *c) {
  memset(c, 0, sizeof *c);
  uint32_t e = rd_begin(n, r), k = rd32(r);
  if (k > ATTRS) { r->bad = true; return; }
  c->attrs = k;
  for (uint32_t i = 0; i < k; i++) rd_text(r, c->attr[i], 24);
  rd_text(r, c->mode, 24); rd_text(r, c->min, 24); rd_text(r, c->max, 24); rd_text(r, c->system, 24);
  (void)rd8(r); (void)rd8(r); (void)rd8(r); (void)rd32(r); /* só com vaga, sem trancadas, sem dono ausente; o modo de escolha */
  rd_end(r, e);
}
static void room_change_attr(Room *m, uint32_t i, uint32_t v) { if (i < ATTRS) { m->attr[i] = v; if (i >= m->attrs) m->attrs = i + 1; } }

static uint32_t matchmake(N3DS *n, World *w, uint32_t method, Rd *r, Wr *o) {
  Room want, *m = NULL;
  Criteria c[4];
  uint32_t k = 0;
  int me = seat(n);
  switch (method) {
  case 1: case 2: if (!(m = room_by(w, rd32(r)))) return ERR_NO_ROOM; if (m->owner != w->who[me].pid) return ERR_DENIED; m->open = method == 2; return OK; /* Close, OpenParticipation */
  case 4: { /* BrowseMatchmakeSession(critério, intervalo): na praça da 7ª geração, quem convidou acha assim a sala de quem aceitou (a conta dele é o primeiro atributo) */
    read_criteria(n, r, &c[0]);
    uint32_t e = rd_begin(n, r), skip = rd32(r), most = rd32(r), at = o->n;
    rd_end(r, e);
    if (r->bad) return ERR_ARGUMENT;
    wr32(o, 0);
    for (int i = 0; i < ROOMS && k < most; i++) if (fits(w, &w->room[i], &c[0], me)) { if (skip) { skip--; continue; } write_room(n, o, &w->room[i]); k++; }
    if (!o->full) for (int i = 0; i < 4; i++) o->p[at + (uint32_t)i] = (uint8_t)(k >> (8 * i));
    return OK;
  }
  case 6: /* CreateMatchmakeSession */
    if (!read_room(n, r, &want)) return ERR_ARGUMENT;
    if (!(m = room_create(n, w, &want))) return ERR_ROOM_FULL;
    wr32(o, m->id);
    if (nex_headers(n) || n->nexgame->shape == SHAPE_KEY) wr_buf(o, m->key, KEY);
    return OK;
  case 7: case 30: { /* JoinMatchmakeSession(Ex): o número da sala; o recado, a lista de bloqueados e quantos entram não mudam nada aqui */
    if (!(m = room_by(w, rd32(r)))) return ERR_NO_ROOM;
    uint32_t e = room_join(n, w, m);
    if (!e) wr_buf(o, m->key, KEY);
    return e;
  }
  case 8: { if (!(m = room_by(w, rd32(r)))) return ERR_NO_ROOM; uint32_t i = rd32(r); room_change_attr(m, i, rd32(r)); return OK; }
  case 12: { if (!(m = room_by(w, rd32(r)))) return ERR_NO_ROOM; uint32_t q = rd32(r); if (q > ATTRS) return ERR_ARGUMENT; for (uint32_t i = 0; i < q; i++) room_change_attr(m, i, rd32(r)); return OK; }
  case 34: /* ClearMyPreviouslyMatchedUserCache; na 7ª geração este número é UpdateProgressScore, e aquele passou a 48 */
    if (!nex_headers(n)) return OK;
    if (!(m = room_by(w, rd32(r)))) return ERR_NO_ROOM;
    m->progress = rd8(r);
    return OK;
  case 48: return OK;
  case 38: /* CreateMatchmakeSessionWithParam */
    (void)rd_begin(n, r);
    if (!read_session(n, r, &want, r->n)) return ERR_ARGUMENT;
    if (!(m = room_create(n, w, &want))) return ERR_ROOM_FULL;
    write_session(n, o, m);
    return OK;
  case 39: { /* JoinMatchmakeSessionWithParam */
    (void)rd_begin(n, r);
    if (!(m = room_by(w, rd32(r)))) return ERR_NO_ROOM;
    uint32_t e = room_join(n, w, m);
    if (!e) write_session(n, o, m);
    return e;
  }
  case 40: { /* AutoMatchmakeWithParam_Postpone: a sala, e no fim os critérios ou os números das salas que servem */
    uint32_t e = rd_begin(n, r), gid[32];
    if (!read_session(n, r, &want, r->n)) return ERR_ARGUMENT;
    read_pids(r, gid, 32); (void)rd32(r); (void)rd32(r); rd_qbuf(r, &k); (void)rd16(r);
    k = rd32(r);
    if (k > 4) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < k; i++) read_criteria(n, r, &c[i]);
    uint32_t gids = read_pids(r, gid, 32);
    rd_end(r, e);
    if (r->bad) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < gids && !m; i++) { Room *q = room_by(w, gid[i]); if (q && q->open && !q->in[me] && people(q) < q->max) m = q; }
    for (uint32_t j = 0; j < k && !m; j++) for (int i = 0; i < ROOMS && !m; i++) if (fits(w, &w->room[i], &c[j], me)) m = &w->room[i];
    if (m) { uint32_t q = room_join(n, w, m); if (q) return q; }
    else if (!(m = room_create(n, w, &want))) return ERR_ROOM_FULL;
    write_session(n, o, m);
    return OK;
  }
  case 41: if (!(m = room_by(w, rd32(r)))) return ERR_NO_ROOM; write_session(n, o, m); return OK; /* FindMatchmakeSessionByGatheringIdDetail */
  case 49: case 50: { /* GetAttractionStatus(WithGroupId): as missões da Festival Plaza. Lido no Sun e no Ultra Sun: o intervalo, em segundos, é o de cada aviso de missão aberta;
                         o bit 0 deixa organizar e o bit 1 deixa entrar; cada visitante é avisado com chance de 1 em N, e com N = 1 todos são */
    uint32_t e = wr_begin(n, o, 0);
    wr16(o, 10); wr8(o, 3); wr16(o, 1); wr16(o, 1); wr32(o, 0);
    wr_end(o, e);
    wr16(o, 300); /* de quanto em quanto tempo perguntar de novo, em segundos */
    return OK;
  }
  case 51: { /* SimpleMatchmake(grupo): alguém está esperando? Quem não acha ninguém recebe a própria conta e uma chave nova: é assim que o jogo sabe que vai ser o anfitrião.
                Entre esta resposta e o aviso de que espera (52) passa meio segundo; para dois que perguntam juntos não virarem dois anfitriões, ele já vale como quem espera, por pouco tempo */
    Who *mine = &w->who[me];
    int64_t now = (int64_t)time(NULL);
    k = rd32(r);
    if (r->bad) return ERR_ARGUMENT;
    mine->waiting = W_NO;
    int s = 0;
    while (s < AIR_SEATS && (s == me || !w->who[s].session || w->who[s].group != k || !(w->who[s].waiting == W_HERE || (w->who[s].waiting == W_SOON && now - w->who[s].since < SOON)))) s++;
    bool found = s < AIR_SEATS;
    if (!found) { new_key(n, mine->wait_key); mine->wait_len = KEY; mine->group = k; mine->waiting = W_SOON; mine->since = now; }
    Who *p = found ? &w->who[s] : mine;
    wr8(o, found);
    uint32_t e = wr_begin(n, o, 0);
    wr32(o, p->pid); wr_buf(o, p->wait_key, p->wait_len); wr32(o, found && p->url[0]);
    if (found && p->url[0]) wr_str(o, p->url);
    wr_end(o, e);
    if (found) p->waiting = p->waiting == W_SOON ? W_TAKEN : W_NO;
    return OK;
  }
  case 52: { /* EntrySimpleMatchmake(grupo, chave): fico esperando; a chave é a que o 51 deu */
    Who *p = &w->who[me];
    uint32_t g = rd32(r);
    const uint8_t *d = rd_buf(r, &k);
    if (r->bad || !k || k > sizeof p->wait_key) return ERR_ARGUMENT;
    if (p->waiting == W_TAKEN && p->group == g && p->wait_len == k && !memcmp(p->wait_key, d, k)) { p->waiting = W_NO; return OK; } /* já tem par, a caminho */
    memcpy(p->wait_key, d, k);
    p->wait_len = k; p->group = g; p->waiting = W_HERE;
    return OK;
  }
  case 53: wr8(o, w->who[me].waiting != W_NO); w->who[me].waiting = W_NO; return OK; /* CancelSimpleMatchmakeEntry */
  case 3: /* AutoMatchmake_Postpone: a sala pedida é também o critério */
    if (!read_room(n, r, &want)) return ERR_ARGUMENT;
    for (int i = 0; i < ROOMS && !m; i++) {
      Room *q = &w->room[i];
      if (!q->id || !q->open || people(q) >= q->max || q->mode != want.mode || q->system != want.system || q->max != want.max || q->attrs != want.attrs || memcmp(q->attr, want.attr, q->attrs * 4)) continue;
      m = q;
    }
    break;
  case 15: /* AutoMatchmakeWithSearchCriteria_Postpone */
    k = rd32(r);
    if (k > 4) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < k; i++) read_criteria(n, r, &c[i]);
    if (r->bad || !read_room(n, r, &want)) return ERR_ARGUMENT;
    for (uint32_t j = 0; j < k && !m; j++) for (int i = 0; i < ROOMS && !m; i++) if (fits(w, &w->room[i], &c[j], me)) m = &w->room[i];
    break;
  default: return ERR_NOT_IMPLEMENTED;
  }
  if (m) { uint32_t e = room_join(n, w, m); if (e) return e; }
  else if (!(m = room_create(n, w, &want))) return ERR_ROOM_FULL;
  write_room(n, o, m);
  return OK;
}

static uint32_t match(N3DS *n, World *w, uint32_t proto, uint32_t method, Rd *r, Wr *o) {
  int me = seat(n);
  if (proto == P_MATCH && (method == 38 || method == 39)) return OK; /* RegisterLocalURL(s): o endereço já veio na entrada */
  Room *m = room_by(w, rd32(r));
  if (proto == P_MATCH_EXT && method == 1 && !m) { wr8(o, 1); return OK; } /* a sala já acabou: sair dela não é erro */
  if (!m) return ERR_NO_ROOM;
  if (proto == P_MATCH_EXT) { if (method != 1) return ERR_NOT_IMPLEMENTED; room_leave(n, w, m, me, EV_LEFT); wr8(o, 1); return OK; } /* EndParticipation */
  switch (method) {
  case 2: /* UnregisterGathering */
    if (m->owner != w->who[me].pid) return ERR_DENIED;
    for (int s = 0; s < AIR_SEATS; s++) if (m->in[s] && s != me) notice(n, s, EV_CLOSED, m->id, w->who[me].pid);
    memset(m, 0, sizeof *m); wr8(o, 1);
    return OK;
  case 11: { uint32_t e = room_join(n, w, m); if (!e) wr8(o, 1); return e; }
  case 12: room_leave(n, w, m, me, EV_CANCELLED); wr8(o, 1); return OK;
  case 21: wr8(o, 1); write_room(n, o, m); return OK; /* FindBySingleID */
  case 40: case 42: m->host = w->who[me].pid; if (method == 42 && rd8(r)) m->owner = m->host; return OK; /* UpdateSessionHost */
  case 41: { /* GetSessionURLs: os endereços de quem hospeda */
    int s = 0;
    while (s < AIR_SEATS && !(w->who[s].session && w->who[s].pid == m->host)) s++;
    wr32(o, s < AIR_SEATS && w->who[s].url[0] ? 1 : 0);
    if (s < AIR_SEATS && w->who[s].url[0]) wr_str(o, w->who[s].url);
    return OK;
  }
  default: return ERR_NOT_IMPLEMENTED;
  }
}

/* ---------- a ajuda para um jogo achar o outro ---------- */
static int url_seat(const char *u) { const char *p = strstr(u, "address=10.0.1."); int k = p ? atoi(p + 15) - 1 : -1; return k < AIR_SEATS ? k : -1; }
static uint32_t nat(N3DS *n, World *w, uint32_t method, Rd *r, Wr *o) {
  switch (method) {
  case 1: case 3: { /* RequestProbeInitiation(Ext): pede a cada um da lista que também mande um pacote para cá */
    char to[8][URL_MAX];
    uint32_t k = rd32(r);
    if (k > 8) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < k; i++) rd_text(r, to[i], URL_MAX);
    Event e = {.kind = K_PROBE};
    if (method == 3) rd_text(r, e.u.url, URL_MAX); else memcpy(e.u.url, w->who[seat(n)].url, URL_MAX);
    for (uint32_t i = 0; i < k && !r->bad; i++) { int s = url_seat(to[i]); if (s >= 0 && s != seat(n)) tell(n, s, &e); }
    return OK;
  }
  case 4: case 5: case 7: return OK; /* os relatórios de como a ligação ficou */
  case 6: { /* GetRelaySignatureKey: modo 0 = sem intermediário */
    wr32(o, 0); wr64(o, nex_time(n)); wr_str(o, ""); wr16(o, 0); wr32(o, 0);
    wr32(o, 0);
    return OK;
  }
  default: return ERR_NOT_IMPLEMENTED;
  }
}

/* ---------- o GTS ---------- */
#define ERR_STORE 0x80690001u
#define ERR_GONE 0x80690004u
typedef struct { uint64_t id, password; } Key;
static Key rd_key(N3DS *n, Rd *r) { uint32_t e = rd_begin(n, r); Key k = {rd64(r), 0}; k.password = rd64(r); rd_end(r, e); return k; }
static void wr_key(N3DS *n, Wr *w, Key k) { uint32_t e = wr_begin(n, w, 0); wr64(w, k.id); wr64(w, k.password); wr_end(w, e); }
static GtsRec *by_key(Gts *g, Key k) { GtsRec *r = gts_by_id(g, k.id); return r && r->kind == GTS_DEPOSIT && r->password == k.password ? r : NULL; }
static uint64_t new_password(N3DS *n) { uint64_t v = nex_random(n); return v << 32 | nex_random(n); }
static bool rd_part(Rd *r, uint8_t *o, uint32_t cap, uint32_t *len) { const uint8_t *d = rd_qbuf(r, len); if (r->bad || *len > cap) { r->bad = true; *len = 0; return false; } if (*len) memcpy(o, d, *len); return true; }
static void wr_download(N3DS *n, Wr *w, uint64_t id, const uint8_t *index, uint32_t in, const uint8_t *poke, uint32_t pn) {
  uint32_t e = wr_begin(n, w, 0);
  wr64(w, id); wr_qbuf(w, index, in); wr_qbuf(w, poke, pn);
  wr_end(w, e);
}
/* As condições da busca, na ordem em que os jogos as mandam, contra a ficha do depósito; zero = tanto faz. A 6 é "não incluir quem procura Pokémon especiais". */
static bool matches(const GtsRec *d, const uint32_t *c, uint32_t k) {
  static const struct { uint8_t cond, at, size; } f[] = {{0, 0, 2}, {1, 2, 1}, {2, 3, 1}, {6, 8, 1}}; /* espécie, sexo, faixa de dez níveis */
  for (size_t i = 0; i < sizeof f / sizeof *f; i++) {
    if (f[i].cond >= k || !c[f[i].cond]) continue;
    uint32_t v = d->index[f[i].at];
    if (f[i].size == 2) v |= (uint32_t)d->index[f[i].at + 1] << 8;
    if (v != c[f[i].cond]) return false;
  }
  return true;
}

static uint32_t gts_do(N3DS *n, Gts *g, uint32_t method, Rd *r, Wr *o) {
  uint32_t me = n->ident.principal, e = method == 40 ? 0 : rd_begin(n, r);
  switch (method) {
  case 40: { /* PrepareUploadPokemon: só reserva o número e a senha; o depósito nasce no 41 */
    wr_key(n, o, (Key){g->d->next++, new_password(n)});
    return depot_commit(n, DEPOT_GTS, &g->shelf) ? OK : ERR_STORE;
  }
  case 41: { /* UploadPokemon */
    Key k = rd_key(n, r);
    GtsRec *d = gts_by_id(g, k.id) || !k.id || k.id >= g->d->next ? NULL : gts_add(g);
    if (!d) return ERR_STORE;
    d->id = k.id; g->d->next--; /* o número já tinha sido reservado */
    d->password = k.password; d->kind = GTS_DEPOSIT; d->owner = me; d->when = nex_time(n);
    d->period = rd16(r);
    rd_part(r, d->index, GTS_INDEX, &d->index_len); rd_part(r, d->poke, GTS_POKE, &d->poke_len);
    uint32_t sig;
    rd_qbuf(r, &sig);
    if (r->bad) return ERR_ARGUMENT;
    return depot_commit(n, DEPOT_GTS, &g->shelf) ? OK : ERR_STORE;
  }
  case 42: { /* SearchPokemon */
    uint32_t cond[32], total = 0, given = 0;
    rd_key(n, r);
    uint32_t k = read_pids(r, cond, 32);
    (void)rd8(r); (void)rd8(r); (void)rd64(r); (void)rd64(r);
    uint32_t e2 = rd_begin(n, r), off = rd32(r), size = rd32(r);
    rd_end(r, e2); rd_end(r, e);
    if (r->bad) return ERR_ARGUMENT;
    if (off == 0xFFFFFFFFu) off = 0;
    uint32_t at = wr_begin(n, o, 0), head = o->n;
    wr32(o, 0); wr32(o, 0);
    for (uint32_t i = g->d->count; i-- > 0;) { /* os mais novos primeiro */
      const GtsRec *d = &g->d->rec[i];
      if (d->kind != GTS_DEPOSIT || d->traded || d->owner == me || !matches(d, cond, k)) continue;
      if (total++ < off || given == size) continue;
      uint32_t a = wr_begin(n, o, 0);
      wr64(o, d->id); wr32(o, d->owner); wr64(o, d->when); wr_qbuf(o, d->index, d->index_len); wr32(o, d->version);
      wr_end(o, a);
      given++;
    }
    wr8(o, 0);
    wr_end(o, at);
    if (!o->full) for (int i = 0; i < 4; i++) { o->p[head + (uint32_t)i] = (uint8_t)(total >> (8 * i)); o->p[head + 4 + (uint32_t)i] = (uint8_t)(given >> (8 * i)); }
    return OK;
  }
  case 43: { /* PrepareTradePokemon: mostra o Pokémon e dá a senha da troca */
    uint32_t e2 = rd_begin(n, r);
    uint64_t id = rd64(r);
    GtsRec *d = gts_by_id(g, id);
    if (!d || d->kind != GTS_DEPOSIT || d->traded || rd32(r) != d->version) return ERR_GONE;
    rd_end(r, e2);
    uint32_t a = wr_begin(n, o, 0);
    wr_download(n, o, d->id, d->index, d->index_len, d->poke, d->poke_len);
    wr_key(n, o, (Key){d->id, d->password ^ me});
    wr_end(o, a);
    return OK;
  }
  case 44: { /* TradePokemon: os dois lados ficam guardados até cada dono buscar e apagar o seu */
    uint32_t e2 = rd_begin(n, r);
    uint64_t id = rd64(r);
    GtsRec *d = gts_by_id(g, id), was;
    const GtsRec *held = depot_held(n, id); /* o depósito é de outro computador, e já lhe pedi a troca: vale o que ele era então, mesmo que a cópia daqui já tenha mudado */
    bool far = held || (d && shelf_guest_of(&g->shelf, (uint32_t)(d - g->d->rec)));
    if (held) { was = *held; d = &was; }
    if (!d || d->kind != GTS_DEPOSIT || d->traded || d->owner == me || rd32(r) != d->version) return ERR_GONE;
    static GtsRec trade_of; /* fora da pilha das threads do jogo */
    if (far) { trade_of = *d; was = *d; d = &trade_of; }
    rd_end(r, e2);
    Key trade = rd_key(n, r), mine = rd_key(n, r);
    if (trade.id != d->id || trade.password != (d->password ^ me)) return ERR_DENIED;
    /* quem procura e também tem um depósito manda a chave dele: o depósito continua lá, e a troca é como a de quem não tem nenhum */
    GtsRec *left = by_key(g, mine);
    bool keeps = left && left->owner == me;
    if (mine.id && !keeps && (gts_by_id(g, mine.id) || mine.id >= g->d->next)) return ERR_STORE;
    uint16_t period = rd16(r);
    uint32_t sig;
    d->other_index_len = d->other_len = 0;
    rd_part(r, d->other_index, GTS_INDEX, &d->other_index_len); rd_part(r, d->other, GTS_POKE, &d->other_len);
    rd_qbuf(r, &sig);
    bool data = rd8(r) != 0;
    if (r->bad) return ERR_ARGUMENT; /* sem gts_commit, nada do que mudou aqui fica */
    d->traded = 1; d->traded_when = nex_time(n); d->version++;
    if (far) { /* o dono grava primeiro; só então a troca vale aqui */
      int deal = depot_deal(n, &g->shelf, &was, d);
      if (deal == DEAL_WAIT) return NEX_WAIT;
      if (deal != DEAL_OK) return deal == DEAL_NO ? ERR_GONE : ERR_STORE;
    }
    uint64_t got = mine.id;
    if (!got) got = g->d->next++; /* quem não tem depósito manda a chave zerada, já recebeu o Pokémon no 43 e não pede mais nada: o lado dele não é guardado */
    else if (!keeps) {
      GtsRec *m = gts_add(g);
      if (!m) { if (far) depot_undo(n); return ERR_STORE; }
      if (!far) d = gts_by_id(g, id); /* acrescentar pode ter mudado o lugar dele */
      m->id = mine.id; g->d->next--;
      m->password = mine.password; m->kind = GTS_DEPOSIT; m->owner = me; m->when = m->traded_when = d->traded_when; m->period = period; m->traded = 1;
      m->index_len = d->other_index_len; memcpy(m->index, d->other_index, GTS_INDEX); m->poke_len = d->other_len; memcpy(m->poke, d->other, GTS_POKE);
      m->other_index_len = d->index_len; memcpy(m->other_index, d->index, GTS_INDEX); m->other_len = d->poke_len; memcpy(m->other, d->poke, GTS_POKE);
    }
    if (!depot_commit(n, DEPOT_GTS, &g->shelf)) { if (far) depot_undo(n); return ERR_STORE; }
    uint32_t a = wr_begin(n, o, 0);
    wr_download(n, o, d->id, d->index, data ? d->index_len : 0, d->poke, data ? d->poke_len : 0);
    wr64(o, got);
    wr_end(o, a);
    return OK;
  }
  case 45: { /* DownloadOtherPokemon: o que veio na troca */
    const GtsRec *d = by_key(g, rd_key(n, r));
    if (!d || !d->traded) return ERR_GONE;
    uint32_t a = wr_begin(n, o, 0);
    wr_download(n, o, d->id, d->other_index, d->other_index_len, d->other, d->other_len);
    wr64(o, d->id);
    wr_end(o, a);
    return OK;
  }
  case 46: { /* DownloadMyPokemon: o que eu deixei, e se já foi trocado */
    const GtsRec *d = by_key(g, rd_key(n, r));
    if (!d) return ERR_GONE;
    uint32_t a = wr_begin(n, o, 0);
    wr_download(n, o, d->id, d->index, d->index_len, d->poke, d->poke_len);
    wr8(o, d->traded);
    wr_end(o, a);
    return OK;
  }
  case 47: { /* DeletePokemon */
    GtsRec *d = by_key(g, rd_key(n, r));
    if (!d || (rd8(r) != 0) != (d->traded != 0) || r->bad) return ERR_GONE; /* 0 = retirar o que deixei; 1 = já recebi a troca. Quem retira o que acabou de ser trocado precisa receber antes */
    gts_remove(g, d);
    return depot_commit(n, DEPOT_GTS, &g->shelf) ? OK : ERR_STORE;
  }
  default: return ERR_NOT_IMPLEMENTED;
  }
}

/* o armazenamento comum: aqui, só as fichas dos treinadores que acompanham os depósitos */
static void rd_permission(N3DS *n, Rd *r) { uint32_t e = rd_begin(n, r), v[1]; (void)rd8(r); read_pids(r, v, 1); rd_end(r, e); }
static void wr_permission(N3DS *n, Wr *w) { uint32_t e = wr_begin(n, w, 0); wr8(w, 0); wr32(w, 0); wr_end(w, e); }
static void wr_card(N3DS *n, Wr *w, const GtsRec *d) {
  uint32_t e = wr_begin(n, w, 0);
  wr64(w, d->id); wr32(w, d->owner); wr32(w, 0); wr_str(w, ""); wr16(w, d->type); wr_qbuf(w, d->poke, d->poke_len);
  wr_permission(n, w); wr_permission(n, w);
  wr64(w, d->when); wr64(w, d->when); wr16(w, d->period); wr8(w, 0); wr32(w, 0); wr32(w, 0); wr32(w, 0); wr64(w, d->when); wr64(w, d->when + (1ull << 26));
  wr32(w, 0); wr32(w, 0);
  wr_end(w, e);
}
static uint32_t store_do(N3DS *n, Gts *g, uint32_t method, Rd *r, Wr *o) {
  uint32_t k;
  switch (method) {
  case 21: { /* PostMetaBinary */
    uint32_t e = rd_begin(n, r), me = n->ident.principal, same = 0;
    (void)rd32(r); rd_qbuf(r, &k);
    uint32_t type = rd16(r);
    const uint8_t *m = rd_qbuf(r, &k);
    if (r->bad || k > GTS_POKE) return ERR_ARGUMENT;
    rd_permission(n, r); rd_permission(n, r);
    (void)rd32(r);
    uint32_t period = rd16(r);
    rd_end(r, e);
    for (uint32_t i = g->d->count; i-- > 0;) if (g->d->rec[i].kind == GTS_CARD && g->d->rec[i].owner == me && ++same >= GTS_CARDS_EACH) gts_remove(g, &g->d->rec[i]);
    GtsRec *d = gts_add(g);
    if (!d) return ERR_STORE;
    d->kind = GTS_CARD; d->owner = me; d->type = type; d->period = period; d->when = nex_time(n); d->poke_len = k;
    if (k) memcpy(d->poke, m, k);
    if (!depot_commit(n, DEPOT_GTS, &g->shelf)) return ERR_STORE;
    wr64(o, d->id);
    return OK;
  }
  case 4: { uint32_t e = rd_begin(n, r); GtsRec *d = gts_by_id(g, rd64(r)); rd_end(r, e); if (d && d->kind == GTS_CARD && d->owner == n->ident.principal) { gts_remove(g, d); depot_commit(n, DEPOT_GTS, &g->shelf); } return OK; } /* DeleteObject */
  case 8: { uint32_t e = rd_begin(n, r); const GtsRec *d = gts_by_id(g, rd64(r)); (void)e; if (!d || d->kind != GTS_CARD) return ERR_GONE; wr_card(n, o, d); return OK; } /* GetMeta */
  case 9: { /* GetMetas */
    uint64_t id[100];
    k = rd32(r);
    if (k > 100) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < k; i++) id[i] = rd64(r);
    wr32(o, k);
    for (uint32_t i = 0; i < k; i++) { const GtsRec *d = gts_by_id(g, id[i]); static const GtsRec none; wr_card(n, o, d && d->kind == GTS_CARD ? d : &none); }
    wr32(o, k);
    for (uint32_t i = 0; i < k; i++) { const GtsRec *d = gts_by_id(g, id[i]); wr32(o, d && d->kind == GTS_CARD ? 0x00690001u : ERR_GONE); }
    return OK;
  }
  case 22: return OK; /* TouchObject */
  case 39: { /* ChangeMetas: a 7ª geração reaproveita a mesma ficha a cada depósito. Se ela já não existir, volta com o mesmo número: recusar deixaria o jogo sem GTS */
    uint32_t res[16];
    k = rd32(r);
    for (uint32_t i = 0; i < k && !r->bad; i++) (void)rd64(r); /* os números vêm também em cada item */
    uint32_t count = rd32(r), len, tags;
    if (r->bad || count > 16) return ERR_ARGUMENT;
    for (uint32_t i = 0; i < count; i++) {
      uint32_t e = rd_begin(n, r);
      uint64_t id = rd64(r);
      uint32_t flags = rd32(r);
      rd_qbuf(r, &len); rd_permission(n, r); rd_permission(n, r);
      uint32_t period = rd16(r);
      const uint8_t *m = rd_qbuf(r, &len);
      tags = rd32(r);
      for (uint32_t t = 0; t < tags && !r->bad; t++) { uint32_t q; rd_qbuf(r, &q); }
      (void)rd64(r); (void)rd32(r);
      uint32_t type = rd16(r);
      if (r->bad || len > GTS_POKE || !id || id >> 48) return ERR_ARGUMENT;
      rd_end(r, e);
      GtsRec *d = gts_by_id(g, id);
      if (d && (d->kind != GTS_CARD || d->owner != n->ident.principal)) { res[i] = ERR_DENIED; continue; }
      if (!d) {
        if (!(d = gts_add(g))) { res[i] = ERR_STORE; continue; }
        d->id = id; d->kind = GTS_CARD; d->owner = n->ident.principal; d->type = type;
        if (g->d->next <= id) g->d->next = id + 1;
      }
      if (flags & 0x10) { if (len) memcpy(d->poke, m, len); d->poke_len = len; }
      d->period = period; d->when = nex_time(n);
      res[i] = 0x00690001u;
    }
    if (r->bad) return ERR_ARGUMENT;
    if (!depot_commit(n, DEPOT_GTS, &g->shelf)) return ERR_STORE;
    wr32(o, count);
    for (uint32_t i = 0; i < count; i++) wr32(o, res[i]);
    return OK;
  }
  default: return ERR_NOT_IMPLEMENTED;
  }
}
static uint32_t datastore(N3DS *n, uint32_t method, Rd *r, Wr *o) {
  Gts g;
  if (video_method(method, r, nex_headers(n))) return video_call(n, method, r, o);
  if (!depot_open(n, DEPOT_GTS, &g.shelf)) return ERR_STORE;
  g.d = (GtsData *)g.shelf.d;
  uint32_t first = nex_headers(n) ? 47 : 40; /* os oito do GTS vêm depois dos comuns, que na versão da 7ª geração são sete a mais */
  if (nex_headers(n) && method == 55) method = first + 2; /* SearchPokemonV2, só do Ultra Sun e do Ultra Moon: mesmos parâmetros e mesma resposta da busca comum */
  uint32_t res = method >= first && method < first + 8 ? gts_do(n, &g, method - first + 40, r, o) : store_do(n, &g, method, r, o);
  gts_end(&g);
  return res;
}

/* ---------- a ficha do Battle Spot ---------- */
/* Cada conta guarda no servidor uma ficha própria ("common data"), que os jogos pedem antes de procurar adversário. Sem ficha, a resposta é uma vazia, e o jogo manda a primeira;
 * o erro de "não encontrado" faria o jogo perguntar de novo para sempre. O número é a conta, com 1 na metade de cima. A geração 6 a guarda pelo protocolo 112 (Ranking); a 7, pelo
 * 118 (Rating), que escreve o tamanho com 32 bits: wide. */
static uint32_t card(N3DS *n, World *w, uint32_t method, bool wide, Rd *r, Wr *o) { /* method: os números do 112 */
  Who *me = &w->who[seat(n)];
  if (method == 4) { /* UploadCommonData */
    uint32_t len;
    const uint8_t *d = wide ? rd_buf(r, &len) : rd_qbuf(r, &len);
    (void)rd64(r);
    if (r->bad || len > CARD_MAX) return ERR_ARGUMENT;
    memcpy(me->card, d, len); me->card_len = len;
    return OK;
  }
  if (method != 5 && method != 6) return ERR_NOT_IMPLEMENTED;
  uint32_t pid = (uint32_t)rd64(r);
  if (r->bad) return ERR_ARGUMENT;
  if (method == 5) { me->card_len = 0; return OK; } /* DeleteCommonData */
  for (int s = 0; s < AIR_SEATS; s++) if (w->who[s].session && w->who[s].pid == pid && w->who[s].card_len) { me = &w->who[s]; (wide ? wr_buf : wr_qbuf)(o, me->card, me->card_len); return OK; } /* GetCommonData */
  (wide ? wr_buf : wr_qbuf)(o, NULL, 0);
  return OK;
}

/* A classificação do Battle Spot não existe aqui (não há contra quem se classificar): a ficha da partida é um número qualquer, e os resultados são aceitos e esquecidos. */
static uint32_t rating(N3DS *n, World *w, uint32_t method, Rd *r, Wr *o) {
  if (method == 7 || method == 8) return card(n, w, method == 7 ? 4 : 6, true, r, o); /* UploadCommonData e GetCommonData */
  if (method == 1) { uint32_t at = wr_begin(n, o, 0), v = nex_random(n); wr64(o, v); wr_qbuf(o, &v, 4); wr_end(o, at); return OK; }
  return method == 2 || method == 3 || method == 5 ? OK : ERR_NOT_IMPLEMENTED;
}

uint32_t nexgame_call(N3DS *n, uint32_t proto, uint32_t method, Rd *r, Wr *o) {
  World *w = enter(n);
  if (!w) return ERR_NOT_IMPLEMENTED;
  uint32_t res = ERR_NOT_IMPLEMENTED;
  switch (proto) {
  case P_UTILITY: if (method == 1) { wr64(o, 0x100000000ull | n->ident.principal); res = OK; } break; /* AcquireNexUniqueId */
  case P_SUBSCRIPTION: res = subscription(n, w, method, r, o); break;
  case P_RATING: res = rating(n, w, method, r, o); break;
  case P_RANKING: res = card(n, w, method, false, r, o); break;
  case P_DATASTORE: res = datastore(n, method, r, o); break;
  case P_LETTER: res = letter(n, w, method, r); break;
  case P_NAT: res = nat(n, w, method, r, o); break;
  case P_MATCH: case P_MATCH_EXT: res = match(n, w, proto, method, r, o); break;
  case P_MATCHMAKE: res = matchmake(n, w, method, r, o); break;
  default: break;
  }
  leave(n);
  return res;
}
