/* frd:u, a lista de amigos do console. No aparelho, dois consoles viram amigos trocando códigos de amigo ou ficando um perto do outro; aqui, janelas do mesmo ponto de encontro são amigas assim que se
 * veem, e a amizade fica guardada com o save (prefixo "frd:", fs_save.c), então vale também com a outra janela fechada: é da lista que saem os Friend Safaris e quem aparece como amigo no PSS.
 * Números e formato dos comandos: libctru (frd.h, frd.c). Por perto, um jogo reconhece um amigo pelo número que cada console põe no anúncio da rede local (o bloco 0x00090000 da configuração),
 * embaralhado com uma chave de 16 bits: a conta foi lida no código do próprio jogo, e UnscrambleLocalFriendCode a desfaz e só devolve o número se ele estiver na lista. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "frd.h"
#include "http.h"
#include "nex.h"
#include "svcutil.h"
#include "uds.h"

#define RES_OK 0u
#define PREFIX "frd:"
enum { FRIENDS_MAX = 100, KEY_SIZE = 16, MII_SIZE = 0x60, INFO_SIZE = 0xE0, PRESENCE_SIZE = 0x30, PLAYING_SIZE = 0x110, REL_COMPLETE = 1, REL_NOT_FOUND = 2, ATTR_FRIEND = 3, CARD_SIZE = 0x1C0, CARD_AT = 0x10 };

/* o que cada janela anuncia, e o que fica guardado */
typedef struct { uint32_t magic, principal, local[2], title[2], code[2]; uint16_t name[FRD_NAME], pad; uint32_t when[2]; } Friend;
_Static_assert(sizeof(Friend) == 64, "o formato vai para o arquivo do save");
#define FRD_MAGIC 0x31445246u /* "FRD1" */

struct Frd { Friend f[FRIENDS_MAX]; int count; bool loaded; uint32_t met[AIR_SEATS]; uint64_t look_at; KObj *news; uint32_t mask; };

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }

void frd_my_name(const N3DS *n, uint16_t out[FRD_NAME]) {
  static const struct { uint32_t id; const char *one, *more; } G[] = {
    {0x00055D00, "X", "X"}, {0x00055E00, "Y", "Y"}, {0x0011C400, "Omega Ruby", "O. Ruby"}, {0x0011C500, "A.Sapphire", "A. Saph."},
    {0x00164800, "Sun", "Sun"}, {0x00175E00, "Moon", "Moon"}, {0x001B5000, "Ultra Sun", "U. Sun"}, {0x001B5100, "Ultra Moon", "U. Moon"}};
  char s[32] = "PLAYER";
  int k = n->ident.profile;
  for (size_t i = 0; n->ident.set && i < sizeof G / sizeof G[0]; i++) {
    if (G[i].id != (uint32_t)n->ncch.title_id) continue;
    if (k > 1 && k < 100) snprintf(s, sizeof s, "%s %d", G[i].more, k);
    else snprintf(s, sizeof s, "%s", G[i].one);
  }
  memset(out, 0, FRD_NAME * sizeof *out);
  for (int i = 0; i < FRD_NAME - 1 && s[i]; i++) out[i] = (uint8_t)s[i];
}

static uint64_t nex_now(void) { /* a data no formato dos servidores: campos de bits, do segundo ao ano */
  time_t t = time(NULL);
  struct tm *g = gmtime(&t);
  return g ? (uint64_t)(g->tm_year + 1900) << 26 | (uint64_t)(g->tm_mon + 1) << 22 | (uint64_t)g->tm_mday << 17 | (uint64_t)g->tm_hour << 12 | (uint64_t)g->tm_min << 6 | (uint64_t)g->tm_sec : 0;
}

/* ---------- a lista ---------- */
static bool usable(const Friend *f) { return f->magic == FRD_MAGIC && f->principal && (f->local[0] | f->local[1]); }
static struct Frd *get(N3DS *n) {
  if (!n->frd && !(n->frd = calloc(1, sizeof *n->frd))) return NULL;
  struct Frd *d = n->frd;
  if (!d->loaded && n->ident.set) {
    d->loaded = true;
    uint32_t err, got = 0;
    int at = fsstore_open_file(n, PREFIX, "list", 0, &err);
    if (at >= 0) fsstore_read(n, at, 0, (uint8_t *)d->f, sizeof d->f, &got);
    while (d->count < (int)(got / sizeof(Friend)) && usable(&d->f[d->count])) d->f[d->count++].name[FRD_NAME - 1] = 0;
  }
  return d;
}
static void store(N3DS *n, struct Frd *d) {
  uint32_t err, w, size = (uint32_t)d->count * sizeof(Friend);
  int at = fsstore_open_file(n, PREFIX, "list", 4, &err);
  if (at < 0 || fsstore_set_size(n, at, size) || fsstore_write(n, at, 0, (const uint8_t *)d->f, size, &w)) return;
  fsstore_save(n);
}
static int by_key(const struct Frd *d, const uint8_t *key) { /* a chave que o jogo passa: conta, 4 bytes sem uso, número local */
  uint32_t k[4];
  memcpy(k, key, sizeof k);
  for (int i = 0; i < d->count; i++) if (d->f[i].principal == k[0] && d->f[i].local[0] == k[2] && d->f[i].local[1] == k[3]) return i;
  return -1;
}
static void put_key(uint8_t *o, const Friend *f) { put32(o, f->principal); put32(o + 4, 0); put32(o + 8, f->local[0]); put32(o + 12, f->local[1]); }
static Friend myself(const N3DS *n) {
  Friend me = {.magic = FRD_MAGIC, .principal = n->ident.principal, .local = {n->ident.console_id[0], n->ident.console_id[1]},
               .title = {(uint32_t)n->ncch.title_id, (uint32_t)(n->ncch.title_id >> 32)}, .code = {(uint32_t)n->ident.friend_code, (uint32_t)(n->ident.friend_code >> 32)}};
  frd_my_name(n, me.name);
  return me;
}
int frd_count(const N3DS *n) { return n->frd ? n->frd->count : 0; }
bool frd_is_friend(const N3DS *n, uint32_t principal) { for (int i = 0; i < frd_count(n); i++) if (n->frd->f[i].principal == principal) return true; return false; }

static void meet(N3DS *n, struct Frd *d, Friend f) {
  if (!usable(&f) || f.principal == n->ident.principal) return;
  f.name[FRD_NAME - 1] = 0; f.pad = 0;
  int at = 0;
  while (at < d->count && d->f[at].principal != f.principal) at++;
  bool fresh = at == d->count;
  if (fresh && at == FRIENDS_MAX) return;
  uint64_t when = nex_now();
  if (fresh) { f.when[0] = (uint32_t)when; f.when[1] = (uint32_t)(when >> 32); } else memcpy(f.when, d->f[at].when, sizeof f.when);
  if (!fresh && !memcmp(&f, &d->f[at], sizeof f)) return;
  d->f[at] = f;
  if (fresh) d->count++;
  store(n, d);
}
void frd_tick(N3DS *n) {
  Air *a = n3ds_air(n);
  struct Frd *d = a && n->ident.set ? get(n) : NULL;
  if (!d || n->now < d->look_at) return;
  d->look_at = n->now + ARM11_HZ;
  Friend me = myself(n);
  air_publish(a, AIR_FRD, &me, sizeof me);
  for (int s = 0; s < AIR_SEATS; s++) {
    uint8_t b[AIR_BOARD_MAX];
    uint32_t sess = air_present(a, s) ? air_session(a, s) : 0;
    if (sess == d->met[s]) continue;
    if (sess && air_read(a, s, AIR_FRD, b) != sizeof(Friend)) continue; /* acabou de abrir: ainda não se apresentou */
    d->met[s] = sess;
    if (sess) { Friend f; memcpy(&f, b, sizeof f); meet(n, d, f); }
  }
}
void frd_free(N3DS *n) {
  if (!n->frd) return;
  kobj_keep(&n->frd->news, NULL);
  free(n->frd);
  n->frd = NULL;
}

/* O cartão de apresentação: depois de uma troca ou batalha com alguém de "Passersby", a geração 6 oferece pôr a pessoa entre os amigos do console. Cada jogo pede o seu cartão (0x33), manda-o ao outro
 * pela rede e entrega o que recebeu (0x34), e só segue quando o evento avisa que acabou. No aparelho o miolo vai cifrado e só o console o lê; aqui leva a mesma ficha que as janelas anunciam. */
static void put_card(uint8_t o[CARD_SIZE], const Friend *f) {
  memset(o, 0, CARD_SIZE);
  put32(o + 4, f->principal); put32(o + 8, f->code[0]); put32(o + 12, f->code[1]);
  memcpy(o + CARD_AT, f, sizeof *f);
}
static bool read_card(N3DS *n, uint32_t at, Friend *f) {
  uint8_t b[CARD_SIZE] = {0};
  sys_read(n, at, b, sizeof b);
  memcpy(f, b + CARD_AT, sizeof *f);
  f->name[FRD_NAME - 1] = 0;
  return usable(f);
}

/* ---------- o serviço ---------- */
static void profile(uint8_t *o) { static const uint8_t P[8] = {1, 49, 2, 1, 2}; memcpy(o, P, 8); } /* região, país (Estados Unidos), estado e idioma, como em cfg:u; plataforma */
static void put_name(uint8_t *o, const uint16_t *s) { for (int i = 0; i < FRD_NAME; i++) { o[2 * i] = (uint8_t)s[i]; o[2 * i + 1] = (uint8_t)(s[i] >> 8); } }

enum { ONE_MAX = PLAYING_SIZE };
/* o que cada comando diz de um amigo (f = NULL: não está na lista); devolve o tamanho */
static uint32_t about(uint32_t id, const Friend *f, uint8_t o[ONE_MAX]) {
  memset(o, 0, ONE_MAX);
  switch (id) {
  case 0x12: return PRESENCE_SIZE;                                                     /* GetFriendPresence: ninguém está na internet */
  case 0x13: if (f) put_name(o, f->name); return 2 * FRD_NAME;                         /* GetMiiScreenName */
  case 0x14: return MII_SIZE;                                                          /* GetFriendMii: em branco */
  case 0x15: if (f) profile(o); return 8;                                              /* GetFriendProfile */
  case 0x16: o[0] = f ? REL_COMPLETE : REL_NOT_FOUND; return 1;                        /* GetFriendRelationship */
  case 0x17: o[0] = f ? ATTR_FRIEND : 0; return 4;                                     /* GetFriendAttributeFlags */
  case 0x18: return PLAYING_SIZE;                                                      /* GetFriendPlayingGame: nenhum */
  case 0x19: if (f) { put32(o, f->title[0]); put32(o + 4, f->title[1]); } return 16;   /* GetFriendFavoriteGame */
  default:                                                                             /* GetFriendInfo */
    if (!f) return INFO_SIZE;
    put_key(o, f); put32(o + 16, f->when[0]); put32(o + 20, f->when[1]); o[24] = REL_COMPLETE;
    profile(o + 32); put32(o + 40, f->title[0]); put32(o + 44, f->title[1]);
    put_name(o + 104, f->name);
    return INFO_SIZE;
  }
}
/* os comandos que recebem uma lista de chaves e devolvem uma lista do mesmo tamanho; keys e out são endereços do jogo */
static void ask_each(N3DS *n, struct Frd *d, uint32_t id, uint32_t count, uint32_t keys, uint32_t out) {
  for (uint32_t i = 0; i < count; i++) {
    uint8_t k[KEY_SIZE] = {0}, o[ONE_MAX];
    sys_read(n, keys + i * KEY_SIZE, k, sizeof k);
    int at = by_key(d, k);
    uint32_t size = about(id, at < 0 ? NULL : &d->f[at], o);
    sys_write(n, out + i * size, o, size);
  }
}

/* A conta no "serviço de jogos na internet": o jogo pede um bilhete e recebe o endereço do servidor de autenticação (que é o nosso, nex.c), e pede o dos outros serviços (http.c).
 * O bilhete e o endereço em si não significam nada: quem confere é o nosso próprio servidor. Os números de resultado, 1 e 7, são os que o jogo exige (lidos no código do Pokémon X). */
enum { GAME_AUTH = 0x138, SERVICE_AUTH = 0x198, RESULT_GAME = 1, RESULT_SERVICE = 7, HTTP_OK = 200 };
static void send_buf(N3DS *n, uint32_t *cmd, uint32_t id, uint32_t out, const void *d, uint32_t size) {
  sys_write(n, out, d, size);
  reply(cmd, id, 1, 2, RES_OK); cmd[2] = size << 14 | 2; cmd[3] = out;
}
static void online(N3DS *n, uint32_t *cmd, uint32_t id, uint32_t out) {
  uint8_t o[SERVICE_AUTH] = {0};
  uint64_t now = nex_time(n);
  KObj *e;
  switch (id) {
  case 0x0003: case 0x0028: case 0x002A: /* Login, RequestGameAuthenticationData, RequestServiceLocatorData: o evento diz que terminou */
    e = kobj_get(n, cmd[id == 0x0003 ? 2 : id == 0x0028 ? 13 : 12], KT_EVENT);
    if (e) kobj_signal(n, e);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x0010: { /* GetMyPassword */
    char pass[0x100] = {0};
    nex_password(n, pass);
    send_buf(n, cmd, id, out, pass, cmd[1] < sizeof pass ? cmd[1] : sizeof pass);
    return;
  }
  case 0x0029: /* GetGameAuthenticationData */
    put32(o, RESULT_GAME); put32(o + 4, HTTP_OK);
    snprintf((char *)o + 8, 0x20, "%s", NEX_AUTH_HOST);
    put32(o + 0x28, NEX_AUTH_PORT);
    snprintf((char *)o + 0x30, 0x100, "rom-capsule");
    memcpy(o + 0x130, &now, sizeof now);
    send_buf(n, cmd, id, out, o, GAME_AUTH);
    return;
  default: /* GetServiceLocatorData */
    put32(o, RESULT_SERVICE); put32(o + 4, HTTP_OK);
    snprintf((char *)o + 8, 0x80, "%s", HTTP_HOST);
    snprintf((char *)o + 0x88, 0x100, "rom-capsule");
    o[0x188] = 'Y';
    memcpy(o + 0x190, &now, sizeof now);
    send_buf(n, cmd, id, out, o, SERVICE_AUTH);
  }
}

void frd_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  struct Frd *d = get(n);
  uint32_t id = cmd[0] >> 16, out = cmd[65];
  if (!d) { reply(cmd, id, 1, 0, 0xD86007F3u); return; }
  Friend me = myself(n);
  uint8_t o[ONE_MAX + 32] = {0};
  if (n->ident.set && (id == 0x0003 || id == 0x0010 || (id >= 0x0028 && id <= 0x002B))) { online(n, cmd, id, out); return; }
  switch (id) {
  case 0x0001: case 0x0002: reply(cmd, id, 2, 0, RES_OK); cmd[2] = n->ident.set; return; /* HasLoggedIn, IsOnline */
  case 0x0005: /* GetMyFriendKey */
    reply(cmd, id, 5, 0, RES_OK);
    if (n->ident.set) put_key(o, &me);
    memcpy(&cmd[2], o, KEY_SIZE);
    return;
  case 0x0006: reply(cmd, id, 4, 0, RES_OK); cmd[2] = 1; cmd[3] = 1; cmd[4] = 0; return; /* GetMyPreference */
  case 0x0007: reply(cmd, id, 3, 0, RES_OK); profile(o); memcpy(&cmd[2], o, 8); return;  /* GetMyProfile */
  case 0x0008: { /* GetMyPresence */
    static const uint8_t none[0x12C];
    if (out) sys_write(n, out, none, sizeof none);
    reply(cmd, id, 1, 2, RES_OK); cmd[2] = (uint32_t)sizeof none << 14 | 2; cmd[3] = out;
    return;
  }
  case 0x0009: reply(cmd, id, 7, 0, RES_OK); put_name(o, me.name); memcpy(&cmd[2], o, 24); return; /* GetMyScreenName */
  case 0x000A: reply(cmd, id, 0x19, 0, RES_OK); memset(&cmd[2], 0, MII_SIZE); return;              /* GetMyMii */
  case 0x000B: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 1; return;                                   /* GetMyLocalAccountId */
  case 0x000C: case 0x000D: reply(cmd, id, 5, 0, RES_OK); cmd[2] = me.title[0]; cmd[3] = me.title[1]; cmd[4] = cmd[5] = 0; return; /* GetMyPlayingGame, GetMyFavoriteGame */
  case 0x000E: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;                                   /* GetMyNcPrincipalId */
  case 0x000F: reply(cmd, id, 10, 0, RES_OK); memset(&cmd[2], 0, 36); return;                      /* GetMyComment */
  case 0x0011: { /* GetFriendKeyList(a partir de, quantos) */
    uint32_t from = cmd[1], want = cmd[2], k = 0;
    for (; k < want && from < (uint32_t)d->count && k < (uint32_t)d->count - from; k++) { put_key(o, &d->f[from + k]); sys_write(n, out + k * KEY_SIZE, o, KEY_SIZE); }
    reply(cmd, id, 2, 2, RES_OK); cmd[2] = k; cmd[3] = (k * KEY_SIZE) << 14 | 2; cmd[4] = out;
    return;
  }
  case 0x0012: case 0x0015: case 0x0016: case 0x0017: case 0x0019: { /* os que respondem no buffer estático */
    uint32_t count = cmd[1];
    if (count > FRIENDS_MAX) break;
    ask_each(n, d, id, count, cmd[3], out);
    reply(cmd, id, 1, 2, RES_OK); cmd[2] = (count * about(id, NULL, o)) << 14 | 2; cmd[3] = out;
    return;
  }
  case 0x0013: { /* GetMiiScreenName: os nomes num buffer, o alfabeto de cada um (0: latino e japonês) no outro */
    uint32_t count = cmd[3], sets = cmd[67];
    if (count > FRIENDS_MAX) break;
    ask_each(n, d, id, count, cmd[7], out);
    for (uint32_t i = 0; sets && i < count; i++) sys_write(n, sets + i, o, 1);
    reply(cmd, id, 1, 4, RES_OK); cmd[2] = (count * 2 * FRD_NAME) << 14 | 2; cmd[3] = out; cmd[4] = count << 14 | 1 << 10 | 2; cmd[5] = sets;
    return;
  }
  case 0x0014: case 0x0018: case 0x001A: { /* os que respondem num buffer mapeado */
    int at = id == 0x1A ? 4 : 2;
    uint32_t count = cmd[1], desc = cmd[at + 2], dst = cmd[at + 3];
    if (count > FRIENDS_MAX || desc >> 4 < count * about(id, NULL, o)) break;
    ask_each(n, d, id, count, cmd[at + 1], dst);
    reply(cmd, id, 1, 2, RES_OK); cmd[2] = desc; cmd[3] = dst;
    return;
  }
  case 0x001B: { /* IsInFriendList(código de amigo) */
    uint32_t lo = cmd[1], hi = cmd[2], in = 0;
    for (int i = 0; i < d->count; i++) in |= d->f[i].code[0] == lo && d->f[i].code[1] == hi;
    reply(cmd, id, 2, 0, RES_OK); cmd[2] = in;
    return;
  }
  case 0x001C: { /* UnscrambleLocalFriendCode: cada código embaralhado tem 6 palavras de 16 bits: o número do console, o do nó na rede e a chave que mistura todas */
    uint32_t count = cmd[1], src = cmd[3];
    if (count > FRIENDS_MAX) break;
    for (uint32_t i = 0; i < count; i++) {
      uint8_t b[12] = {0};
      uint32_t id2[2];
      sys_read(n, src + 12 * i, b, sizeof b);
      for (int k = 0; k < 8; k++) b[k] ^= b[10 + (k & 1)];
      memcpy(id2, b, 8);
      bool known = false;
      for (int k = 0; k < d->count; k++) known |= d->f[k].local[0] == id2[0] && d->f[k].local[1] == id2[1];
      if (!known) memset(b, 0, 8);
      if (out) sys_write(n, out + 8 * i, b, 8);
    }
    reply(cmd, id, 1, 2, RES_OK); cmd[2] = (8 * count) << 14 | 2; cmd[3] = out;
    return;
  }
  case 0x0020: { /* AttachToEventNotification: nada do que acontece aqui avisa o jogo, porque tudo o que ele pode pedir para saber é da internet */
    KObj *e = kobj_get(n, cmd[2], KT_EVENT);
    kobj_keep(&d->news, e);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  case 0x0021: d->mask = cmd[1]; reply(cmd, id, 1, 0, RES_OK); return; /* SetNotificationMask */
  case 0x0022: reply(cmd, id, 3, 2, RES_OK); cmd[2] = 0; cmd[3] = 0; cmd[4] = 2; cmd[5] = out; return; /* GetEventNotification: nenhum aviso */
  case 0x0023: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return; /* GetLastResponseResult */
  case 0x0024: { /* PrincipalIdToFriendCode: o código de 12 dígitos que os jogos mostram */
    uint64_t code = friend_code_of(cmd[1]);
    reply(cmd, id, 3, 0, RES_OK); cmd[2] = (uint32_t)code; cmd[3] = (uint32_t)(code >> 32);
    return;
  }
  case 0x0025: case 0x0026: { /* FriendCodeToPrincipalId, IsValidFriendCode */
    uint64_t code = cmd[1] | (uint64_t)cmd[2] << 32;
    bool good = code && friend_code_of((uint32_t)code) == code;
    reply(cmd, id, 2, 0, RES_OK); cmd[2] = id == 0x26 ? good : good ? (uint32_t)code : 0;
    return;
  }
  case 0x0033: { /* GetMyApproachContext */
    uint8_t card[CARD_SIZE];
    put_card(card, &me);
    send_buf(n, cmd, id, out, card, sizeof card);
    return;
  }
  case 0x0034: { /* AddFriendWithApproach(evento, cartão do outro): o evento vem mesmo com um cartão ilegível, porque o jogo não sai da tela sem ele */
    KObj *e = kobj_get(n, cmd[3], KT_EVENT);
    Friend f;
    if (read_card(n, cmd[5], &f)) meet(n, d, f);
    if (e) kobj_signal(n, e);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  case 0x0035: { /* DecryptApproachContext: o cartão aberto, com a chave, o perfil e o nome */
    uint8_t card[CARD_SIZE] = {0};
    Friend f;
    if (read_card(n, cmd[4], &f)) { put_key(card + 8, &f); profile(card + 24); put_name(card + 128, f.name); }
    send_buf(n, cmd, id, out, card, sizeof card);
    return;
  }
  case 0x001D: case 0x0032: reply(cmd, id, 1, 0, RES_OK); return; /* UpdateGameModeDescription, SetClientSdkVersion */
  default: svc_miss(n, s->name, id); reply(cmd, id, 1, 0, RES_OK); return;
  }
  reply(cmd, id, 1, 0, 0xE0E0C7E9u); /* mais do que cabe na lista: o mesmo código que o jogo usa quando ele próprio recusa */
}
