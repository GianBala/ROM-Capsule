/* StreetPass. No aparelho, cada jogo que ativa o recurso ganha uma caixa no sistema: a de saída, com o que ele quer entregar, e a de entrada, com o que chegou de quem passou perto, mesmo com o jogo
 * fechado. Aqui a caixa vive na mesma árvore do save (prefixo "cec:", fs_save.c) e a entrega acontece entre janelas abertas: uma vez por encontro, e de novo se o jogo trocar o que tem na saída.
 * Os comandos e o formato dos arquivos (lista 'hh', informações 'cc' e 'bb', índice 'gg', mensagem '``') são os da referência (Azahar, cecd.cpp), que guarda as caixas mas não entrega nada; o que se
 * sabe da entrega veio de observar o que os jogos gravam na saída e esperam na entrada. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "cecd.h"
#include "svcutil.h"
#include "uds.h"

#define RES_OK 0u
#define ERR_NO_DATA 0xC8810BEFu   /* não existe */
#define ERR_IS_DIR 0xC8810BEAu    /* ler ou gravar uma pasta */
#define ERR_NOMEM 0xD86007F3u
#define PREFIX "cec:"
enum { P_LIST = 1, P_BOX, P_IN_INFO, P_OUT_INFO, P_OUT_INDEX, P_IN_MSG, P_OUT_MSG, P_ROOT = 10, P_BOX_DIR, P_IN_DIR, P_OUT_DIR, P_DATA = 100, P_PROGRAM = 150 };
enum { OPEN_CREATE = 8, OPEN_CHECK = 16 };
enum { LIST_SIZE = 0x18C, BOXES_MAX = 24, INFO_SIZE = 0x20, MSG_HEAD = 0x70, FILE_MAX = 0x100000, MSG_MAX = 0x19000 + 0x90, AGAIN_S = 300, BATCH_MAX = 99 };
enum { M_NEWS = CEC_MSG_FIRST, M_PIECE }; /* "tenho uma mensagem de n bytes para o jogo tal" e os pedaços dela */

typedef struct { uint32_t prog, size; uint8_t id[8]; } News;
typedef struct { uint8_t *buf; uint32_t prog, size, got; uint8_t id[8]; uint32_t sess; } Incoming;
struct Cec {
  KObj *info_ev, *state_ev;
  uint32_t met[AIR_SEATS]; uint32_t met_gen[AIR_SEATS]; /* a janela de cada lugar que já recebeu a saída, e qual versão da saída */
  uint32_t made;                                        /* mensagens escritas nesta sessão */
  uint64_t look_at, again[AIR_SEATS];
  uint32_t seen_gen, prog;                              /* a caixa anunciada (0 = nenhuma) */
  uint32_t gen;                                         /* muda quando o jogo troca a saída */
  uint32_t next[AIR_SEATS], at[AIR_SEATS];              /* a entrega em andamento: qual mensagem e quanto já foi (next = ~0: nenhuma) */
  Incoming in[AIR_SEATS];
};
typedef struct Cec Cec;

static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }

/* ---------- HMAC-SHA256: o jogo pede que o sistema assine e confira as mensagens ---------- */
static uint32_t ror(uint32_t x, int k) { return x >> k | x << (32 - k); }
static void sha_block(uint32_t h[8], const uint8_t *p) {
  static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
  uint32_t w[64], s[8];
  for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
  for (int i = 16; i < 64; i++) w[i] = w[i - 16] + w[i - 7] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3) + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10);
  memcpy(s, h, 32);
  for (int i = 0; i < 64; i++) {
    uint32_t a = s[7] + (ror(s[4], 6) ^ ror(s[4], 11) ^ ror(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
    uint32_t b = (ror(s[0], 2) ^ ror(s[0], 13) ^ ror(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
    memmove(s + 1, s, 28);
    s[4] += a; s[0] = a + b;
  }
  for (int i = 0; i < 8; i++) h[i] += s[i];
}
static void sha256_two(const uint8_t head[64], const uint8_t *d, uint32_t n, uint8_t out[32]) { /* o resumo de um bloco de 64 bytes seguido de d */
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19}, k = 0;
  uint64_t bits = ((uint64_t)n + 64) * 8;
  uint8_t t[128] = {0};
  sha_block(h, head);
  for (; n - k >= 64; k += 64) sha_block(h, d + k);
  uint32_t rest = n - k, end = rest < 56 ? 64 : 128;
  memcpy(t, d + k, rest); t[rest] = 0x80;
  for (int i = 0; i < 8; i++) t[end - 1 - (uint32_t)i] = (uint8_t)(bits >> (8 * i));
  for (uint32_t i = 0; i < end; i += 64) sha_block(h, t + i);
  for (int i = 0; i < 32; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
}
static void hmac(const uint8_t key[32], const uint8_t *d, uint32_t n, uint8_t out[32]) {
  uint8_t in[64], ou[64], mid[32];
  for (int i = 0; i < 64; i++) { uint8_t k = i < 32 ? key[i] : 0; in[i] = k ^ 0x36; ou[i] = k ^ 0x5C; }
  sha256_two(in, d, n, mid);
  sha256_two(ou, mid, 32, out);
}

/* ---------- os arquivos ---------- */
static void path_of(char *o, size_t cap, uint32_t type, uint32_t prog, const uint8_t *id) {
  static const char *const IN = "InBox___", *const OUT = "OutBox__";
  char msg[17] = "";
  if (id) for (int i = 0; i < 8; i++) snprintf(msg + 2 * i, 3, "%02x", id[i]);
  switch (type) {
  case P_LIST: snprintf(o, cap, "CEC/MBoxList____"); break;
  case P_BOX: snprintf(o, cap, "CEC/%08x/MBoxInfo____", prog); break;
  case P_IN_INFO: case P_OUT_INFO: snprintf(o, cap, "CEC/%08x/%s/BoxInfo_____", prog, type == P_IN_INFO ? IN : OUT); break;
  case P_OUT_INDEX: snprintf(o, cap, "CEC/%08x/%s/OBIndex_____", prog, OUT); break;
  case P_IN_MSG: case P_OUT_MSG: snprintf(o, cap, "CEC/%08x/%s/_%s", prog, type == P_IN_MSG ? IN : OUT, msg); break;
  case P_ROOT: snprintf(o, cap, "CEC"); break;
  case P_BOX_DIR: snprintf(o, cap, "CEC/%08x", prog); break;
  case P_IN_DIR: case P_OUT_DIR: snprintf(o, cap, "CEC/%08x/%s", prog, type == P_IN_DIR ? IN : OUT); break;
  default: snprintf(o, cap, "CEC/%08x/MBoxData.%03u", prog, (unsigned)(type - P_DATA)); break;
  }
}
static bool is_dir(uint32_t type) { return type >= P_ROOT && type <= P_OUT_DIR; }
static int node_of(N3DS *n, const char *path, bool create) { uint32_t err; return fsstore_open_file(n, PREFIX, path, create ? 4 : 0, &err); }
static bool put_file(N3DS *n, const char *path, const uint8_t *d, uint32_t len) {
  int at = node_of(n, path, true);
  uint32_t w;
  return at >= 0 && !fsstore_set_size(n, at, len) && (!len || !fsstore_write(n, at, 0, d, len, &w));
}
static uint8_t *get_file(N3DS *n, const char *path, uint32_t *len) { /* cópia; NULL se não existe */
  int at = node_of(n, path, false);
  if (at < 0) return NULL;
  uint64_t size = fsstore_size(n, at);
  uint8_t *b = calloc(1, (size_t)size + MSG_HEAD); /* a folga evita ler o cabeçalho além de um arquivo curto */
  if (b) fsstore_read(n, at, 0, b, (uint32_t)size, len);
  return b;
}
static int count_dir(N3DS *n, const char *path) { /* -1: não existe */
  char nm[64]; bool d; uint64_t s;
  if (!fsstore_has_dir(n, PREFIX, path)) return -1;
  int k = 0;
  while (fsstore_list(n, PREFIX, path, k, nm, sizeof nm, &d, &s) > 0) k++;
  return k;
}
/* as mensagens de uma caixa: chama f com cada uma, na ordem da árvore, e devolve quantas */
static int messages(N3DS *n, uint32_t prog, bool out, int which, uint8_t **msg, uint32_t *len) {
  char dir[64], nm[64], full[140]; bool d; uint64_t s;
  int k = 0;
  path_of(dir, sizeof dir, out ? P_OUT_DIR : P_IN_DIR, prog, NULL);
  for (int i = 0; fsstore_list(n, PREFIX, dir, i, nm, sizeof nm, &d, &s) > 0; i++) {
    if (d || nm[0] != '_') continue;
    if (k++ == which && msg) { snprintf(full, sizeof full, "%s/%s", dir, nm); *msg = get_file(n, full, len); return k; }
  }
  return k;
}

/* O sistema confere e completa o que o jogo grava com a marca CHECK: o número mágico, a lista de caixas ativas e, na saída, o resumo e o índice das mensagens que estão lá */
static uint8_t *checked(N3DS *n, uint32_t type, uint32_t prog, uint8_t *b, uint32_t *len) {
  static const struct { uint32_t type, min; uint8_t magic; } HEAD[] = {{P_LIST, LIST_SIZE, 0x68}, {P_BOX, 0x60, 0x63}, {P_IN_INFO, INFO_SIZE, 0x62}, {P_OUT_INFO, INFO_SIZE, 0x62}, {P_OUT_INDEX, 8, 0x67}};
  for (size_t i = 0; i < sizeof HEAD / sizeof HEAD[0]; i++) {
    if (HEAD[i].type != type) continue;
    uint32_t old = *len, want = HEAD[i].min;
    bool out = type == P_OUT_INFO || type == P_OUT_INDEX;
    int k = out ? messages(n, prog, true, -1, NULL, NULL) : 0;
    if (k > BATCH_MAX) k = BATCH_MAX;
    uint32_t each = type == P_OUT_INFO ? MSG_HEAD : 8;
    if (out) want += (uint32_t)k * each;
    if (!out && old > want) want = old;
    uint8_t *r = calloc(1, want);
    if (!r) return b;
    memcpy(r, b, old < want ? old : want);
    free(b);
    *len = want;
    r[0] = r[1] = HEAD[i].magic;
    if (type == P_LIST) {
      r[4] = 1; r[5] = 0;
      uint32_t boxes = get16(r + 8);
      char nm[9]; snprintf(nm, sizeof nm, "%08x", prog);
      if (boxes > BOXES_MAX) boxes = 0;
      bool there = false;
      for (uint32_t j = 0; j < boxes; j++) there |= !memcmp(r + 12 + 16 * j, nm, 8);
      if (prog && !there && boxes < BOXES_MAX) { memset(r + 12 + 16 * boxes, 0, 16); memcpy(r + 12 + 16 * boxes, nm, 8); boxes++; }
      r[8] = (uint8_t)boxes; r[9] = 0;
    } else if (type == P_IN_INFO) {
      if (!get32(r + 4)) put32(r + 4, INFO_SIZE);
      if (!get32(r + 0x18)) put32(r + 0x18, get32(r + 0x10));
    } else if (out) {
      uint32_t base = type == P_OUT_INFO ? INFO_SIZE : 8, total = 0;
      memset(r + base, 0, want - base);
      for (int j = 0; j < k; j++) {
        uint8_t *m = NULL; uint32_t ml = 0;
        messages(n, prog, true, j, &m, &ml);
        if (m) memcpy(r + base + (uint32_t)j * each, m + (type == P_OUT_INFO ? 0 : 0x20), each);
        total += ml;
        free(m);
      }
      if (type == P_OUT_INFO) { put32(r + 4, want); put32(r + 0x0C, total); put32(r + 0x14, (uint32_t)k); if (!get32(r + 0x18)) put32(r + 0x18, get32(r + 0x10)); }
      else { r[2] = r[3] = 0; put32(r + 4, (uint32_t)k); }
    }
    return r;
  }
  return b;
}

/* ---------- a entrega ---------- */
static Cec *cec_get(N3DS *n);
static void stamp(const N3DS *n, uint8_t t[12]) { /* ano, mês, dia, hora, minuto, segundo */
  time_t now = time(NULL);
  struct tm *g = localtime(&now);
  (void)n;
  if (!g) return;
  put32(t, (uint32_t)g->tm_year + 1900);
  t[4] = (uint8_t)(g->tm_mon + 1); t[5] = (uint8_t)g->tm_mday; t[6] = (uint8_t)g->tm_hour; t[7] = (uint8_t)g->tm_min; t[8] = (uint8_t)g->tm_sec;
  t[9] = t[10] = t[11] = 0;
}
static bool active(N3DS *n, uint32_t prog) { char p[64]; path_of(p, sizeof p, P_IN_INFO, prog, NULL); return node_of(n, p, false) >= 0; }
static bool first_box(N3DS *n, uint32_t *prog) { /* a caixa deste jogo: num console de verdade haveria uma por jogo, aqui cada save tem a sua */
  uint32_t len = 0;
  uint8_t *l = get_file(n, "CEC/MBoxList____", &len);
  bool ok = l && len >= LIST_SIZE && get16(l + 8) > 0;
  char nm[9] = "";
  if (ok) { memcpy(nm, l + 12, 8); *prog = (uint32_t)strtoul(nm, NULL, 16); ok = active(n, *prog); }
  free(l);
  return ok;
}
static void deliver(N3DS *n, uint32_t prog, uint8_t *m, uint32_t len) { /* a mensagem chegou inteira: vai para a entrada, se couber */
  Cec *c = n->cec;
  char p[64], ip[64];
  uint32_t il = 0;
  path_of(ip, sizeof ip, P_IN_INFO, prog, NULL);
  uint8_t *info = get_file(n, ip, &il);
  if (!info) return;
  uint32_t used = get32(info + 0x0C), count = get32(info + 0x14), cap = get32(info + 0x08), many = get32(info + 0x10), one = get32(info + 0x1C);
  path_of(p, sizeof p, P_IN_MSG, prog, m + 0x20);
  if (il < INFO_SIZE || node_of(n, p, false) >= 0 || (many && count >= many) || (cap && (uint64_t)used + len > cap) || (one && len > one)) { free(info); return; }
  m[0x36] = 1; m[0x37] = 1; /* fechada e nova */
  stamp(n, m + 0x54);
  if (put_file(n, p, m, len)) {
    uint8_t *g = calloc(1, il + MSG_HEAD);
    if (g) { /* o resumo da entrada leva o cabeçalho de cada mensagem, como o da saída */
      uint32_t at = INFO_SIZE + count * MSG_HEAD, want = at + MSG_HEAD;
      memcpy(g, info, il);
      if (at <= il) memcpy(g + at, m, MSG_HEAD);
      put32(g + 4, want); put32(g + 0x0C, used + len); put32(g + 0x14, count + 1);
      put_file(n, ip, g, at <= il ? want : il);
      free(g);
    }
    uint32_t bl = 0;
    path_of(p, sizeof p, P_BOX, prog, NULL);
    uint8_t *box = get_file(n, p, &bl);
    if (box && bl >= 0x60) { stamp(n, box + 0x44); put_file(n, p, box, bl); }
    free(box);
    fsstore_save(n);
    if (c->info_ev) kobj_signal(n, c->info_ev);
    if (n->trace_services || n->trace_net) fprintf(stderr, "[cec] %u chegou uma mensagem de %u bytes para %08X\n", (unsigned)n->frames, (unsigned)len, (unsigned)prog);
  }
  free(info);
}
void cecd_message(N3DS *n, int from, uint32_t type, const uint8_t *d, uint32_t len) {
  Cec *c = n->cec;
  if (!c || from < 0 || from >= AIR_SEATS) return;
  Incoming *in = &c->in[from];
  if (type == M_NEWS && len == sizeof(News)) {
    News w;
    memcpy(&w, d, sizeof w);
    free(in->buf); memset(in, 0, sizeof *in);
    if (w.size < MSG_HEAD || w.size > MSG_MAX || !active(n, w.prog) || !(in->buf = calloc(1, w.size))) return;
    in->prog = w.prog; in->size = w.size; in->sess = air_session(n3ds_air(n), from);
    memcpy(in->id, w.id, 8);
  } else if (type == M_PIECE && in->buf) {
    if (len > in->size - in->got || in->sess != air_session(n3ds_air(n), from)) { free(in->buf); memset(in, 0, sizeof *in); return; }
    memcpy(in->buf + in->got, d, len);
    in->got += len;
    if (in->got < in->size) return;
    if (get16(in->buf) == 0x6060 && !memcmp(in->buf + 0x20, in->id, 8)) deliver(n, in->prog, in->buf, in->size);
    free(in->buf); memset(in, 0, sizeof *in);
  }
}
/* Quem passa perto recebe a saída inteira, um pedaço por tique, sem encher a fila de mensagens que os jogos usam para o resto */
void cecd_tick(N3DS *n) {
  Air *a = n3ds_air(n);
  Cec *c = a ? cec_get(n) : NULL; /* com o jogo aberto a entrega não espera ele abrir o serviço, como no aparelho */
  if (!c) return;
  uint32_t prog = 0;
  if (n->now >= c->look_at || c->seen_gen != c->gen) { /* anuncia a caixa deste jogo: só se entrega a quem já ativou o recurso, senão a mensagem se perderia */
    c->look_at = n->now + ARM11_HZ; c->seen_gen = c->gen;
    c->prog = first_box(n, &prog) ? prog : 0;
    air_publish(a, AIR_CEC, &c->prog, c->prog ? 4 : 0);
  }
  if (!(prog = c->prog)) return;
  for (int s = 0; s < AIR_SEATS; s++) {
    uint8_t theirs[AIR_BOARD_MAX];
    uint32_t sess = air_present(a, s) ? air_session(a, s) : 0;
    if (!sess) { c->met[s] = 0; c->next[s] = ~0u; continue; }
    if (c->next[s] == ~0u) {
      if (c->met[s] == sess && (c->met_gen[s] == c->gen || n->now < c->again[s])) continue; /* os jogos refazem a saída a cada vez que salvam: a mesma pessoa não conta de novo na hora */
      if (air_read(a, s, AIR_CEC, theirs) != 4 || get32(theirs) != prog) continue; /* outro jogo, ou ainda sem a caixa */
      c->next[s] = 0; c->at[s] = 0; c->met[s] = sess; c->met_gen[s] = c->gen; c->again[s] = n->now + (uint64_t)AGAIN_S * ARM11_HZ;
    }
    if (c->met[s] != sess || (c->at[s] && c->met_gen[s] != c->gen)) { /* outra janela no lugar, ou a saída mudou no meio: recomeça */
      c->met[s] = 0;
      c->next[s] = ~0u; continue;
    }
    uint8_t *m = NULL; uint32_t len = 0;
    messages(n, prog, true, (int)c->next[s], &m, &len);
    if (!m || len < MSG_HEAD || len > MSG_MAX) { if (m) c->next[s]++; else c->next[s] = ~0u; c->at[s] = 0; free(m); continue; }
    if (air_room(a, s, AIR_MSG_MAX)) {
      if (!c->at[s]) { News w = {prog, len, {0}}; memcpy(w.id, m + 0x20, 8); air_send(a, s, M_NEWS, &w, sizeof w); }
      uint32_t k = len - c->at[s] > 1024 ? 1024 : len - c->at[s];
      air_send(a, s, M_PIECE, m + c->at[s], k);
      c->at[s] += k;
      if (c->at[s] >= len) { c->next[s]++; c->at[s] = 0; }
    }
    free(m);
  }
}

/* ---------- o serviço ---------- */
static Cec *cec_get(N3DS *n) {
  if (n->cec) return n->cec;
  Cec *c = calloc(1, sizeof *c);
  if (!c) return NULL;
  for (int i = 0; i < AIR_SEATS; i++) c->next[i] = ~0u;
  KObj **ev[] = {&c->info_ev, &c->state_ev};
  for (int i = 0; i < 2; i++) { KObj *e = new_event(n, RESET_ONESHOT); if (e) { kobj_keep(ev[i], e); e->refs--; } }
  return n->cec = c;
}
void cecd_free(N3DS *n) {
  Cec *c = n->cec;
  if (!c) return;
  kobj_keep(&c->info_ev, NULL); kobj_keep(&c->state_ev, NULL);
  for (int i = 0; i < AIR_SEATS; i++) free(c->in[i].buf);
  free(c);
  n->cec = NULL;
}
static uint8_t *from_game(N3DS *n, uint32_t va, uint32_t len) { /* cópia do que o jogo mandou; NULL se não dá para ler */
  if (len > FILE_MAX) return NULL;
  uint8_t *b = calloc(1, (size_t)len + MSG_HEAD);
  if (b && len && !sys_read(n, va, b, len)) { free(b); return NULL; }
  return b;
}
static bool get_id(N3DS *n, uint32_t va, uint8_t id[8]) { return sys_read(n, va, id, 8); }
static uint32_t file_to_game(N3DS *n, const char *path, uint32_t va, uint32_t cap, uint32_t *got) {
  uint32_t len = 0;
  *got = 0;
  uint8_t *b = get_file(n, path, &len);
  if (!b) return ERR_NO_DATA;
  if (len > cap) len = cap;
  bool ok = !len || sys_write(n, va, b, len);
  free(b);
  if (!ok) return ERR_NO_DATA;
  *got = len;
  return RES_OK;
}
static uint32_t file_from_game(N3DS *n, uint32_t type, uint32_t prog, uint32_t flags, const char *path, uint32_t va, uint32_t len) {
  uint8_t *b = from_game(n, va, len);
  if (!b) return ERR_NO_DATA;
  if (flags & OPEN_CHECK) b = checked(n, type, prog, b, &len);
  bool ok = put_file(n, path, b, len);
  free(b);
  if (ok && (type == P_OUT_INDEX || type == P_OUT_INFO)) n->cec->gen++;
  fsstore_save(n);
  return ok ? RES_OK : ERR_NO_DATA;
}
/* pares de buffer mapeado voltam iguais na resposta */
static void maps_back(uint32_t *cmd, uint32_t id, int normal, uint32_t res, uint32_t val, const uint32_t *m, int k) {
  reply(cmd, id, normal, 2 * k, res);
  if (normal > 1) cmd[2] = val;
  memcpy(&cmd[1 + normal], m, (size_t)k * 8);
}

void cecd_request(Cpu *cpu, KObj *s, uint32_t *cmd) {
  N3DS *n = cpu->sys;
  uint32_t id = cmd[0] >> 16, m[6], got = 0, res;
  char path[140];
  uint8_t mid[8], key[32];
  Cec *c = cec_get(n);
  if (!fsstore_has_dir(n, PREFIX, "CEC")) { /* a primeira vez: a pasta e a lista de caixas, vazia */
    uint8_t list[LIST_SIZE] = {0x68, 0x68, 0, 0, 1};
    fsstore_create_dir(n, PREFIX, "CEC");
    put_file(n, "CEC/MBoxList____", list, sizeof list);
  }
  if (!c) { reply(cmd, id, 1, 0, ERR_NOMEM); return; }
  switch (id) {
  case 0x01: { /* Open(programa, tipo, marcas) -> tamanho, ou quantas entradas a pasta tem */
    uint32_t prog = cmd[1], type = cmd[2], flags = cmd[3];
    path_of(path, sizeof path, type, prog, NULL);
    snprintf(s->hpath, sizeof s->hpath, "%s", path);
    s->hnode = (int)type; s->f_off = prog; s->f_size = flags;
    if (is_dir(type)) {
      int k = count_dir(n, path);
      if (k < 0 && flags & OPEN_CREATE && !fsstore_create_dir(n, PREFIX, path)) k = 0;
      res = k < 0 ? ERR_NO_DATA : RES_OK; got = k < 0 ? 0 : (uint32_t)k;
    } else {
      int at = node_of(n, path, (flags & OPEN_CREATE) != 0);
      if (at >= 0 && type == P_PROGRAM && !fsstore_size(n, at)) { uint8_t t[8]; put32(t, (uint32_t)n->ncch.title_id); put32(t + 4, (uint32_t)(n->ncch.title_id >> 32)); put_file(n, path, t, 8); }
      res = at < 0 ? ERR_NO_DATA : RES_OK; got = at < 0 ? 0 : (uint32_t)fsstore_size(n, at);
    }
    reply(cmd, id, 2, 0, res); cmd[2] = got;
    break;
  }
  case 0x02: /* Read(tamanho, buffer) do que foi aberto */
    memcpy(m, &cmd[2], 8);
    res = !s->hpath[0] ? ERR_NO_DATA : is_dir((uint32_t)s->hnode) ? ERR_IS_DIR : file_to_game(n, s->hpath, cmd[3], cmd[1], &got);
    maps_back(cmd, id, 2, res, got, m, 1);
    break;
  case 0x05: /* Write(tamanho, buffer) no que foi aberto */
    memcpy(m, &cmd[2], 8);
    res = !s->hpath[0] ? ERR_NO_DATA : is_dir((uint32_t)s->hnode) ? ERR_IS_DIR : file_from_game(n, (uint32_t)s->hnode, (uint32_t)s->f_off, (uint32_t)s->f_size, s->hpath, cmd[3], cmd[1]);
    maps_back(cmd, id, 1, res, 0, m, 1);
    break;
  case 0x03: case 0x04: { /* ReadMessage(programa, saída, tamanho do número, tamanho) e a forma que confere a assinatura */
    bool sign = id == 0x04;
    uint32_t size = cmd[4], buf = cmd[sign ? 10 : 8], key_va = cmd[8];
    memcpy(m, &cmd[5], sign ? 24 : 16);
    res = ERR_NO_DATA;
    if (get_id(n, cmd[6], mid)) {
      path_of(path, sizeof path, cmd[2] & 0xFF ? P_OUT_MSG : P_IN_MSG, cmd[1], mid);
      res = file_to_game(n, path, buf, size, &got);
      if (!res && sign && n->trace_services) { /* o jogo recebe a mensagem de qualquer jeito; o registro diz se a assinatura confere */
        uint32_t len = 0;
        uint8_t *b = get_file(n, path, &len), sum[32];
        if (b && sys_read(n, key_va, key, 32) && (uint64_t)get32(b + 8) + get32(b + 12) + 32 <= len) {
          hmac(key, b + get32(b + 8), get32(b + 12), sum);
          fprintf(stderr, "[cec] assinatura %s\n", memcmp(sum, b + get32(b + 8) + get32(b + 12), 32) ? "NÃO confere" : "confere");
        }
        free(b);
      }
    }
    maps_back(cmd, id, 2, res, got, m, sign ? 3 : 2);
    break;
  }
  case 0x06: case 0x07: { /* WriteMessage(programa, saída, tamanho do número, tamanho) e a forma que assina o corpo */
    bool sign = id == 0x07;
    uint32_t prog = cmd[1], size = cmd[4];
    bool out = (cmd[2] & 0xFF) != 0;
    memcpy(m, &cmd[5], sign ? 24 : 16);
    res = ERR_NO_DATA;
    uint8_t *b = size >= MSG_HEAD && size <= MSG_MAX && get_id(n, cmd[sign ? 10 : 8], mid) ? from_game(n, cmd[6], size) : NULL;
    if (b) {
      uint32_t hl = get32(b + 8), bl = get32(b + 12);
      bool ok = !sign || ((uint64_t)hl + bl + 32 <= size && sys_read(n, cmd[8], key, 32));
      if (ok && sign) hmac(key, b + hl, bl, b + hl + bl);
      if (out && !get32(mid) && !get32(mid + 4)) { /* mensagem nova: quem dá o número é o sistema, e o jogo o recebe de volta no mesmo buffer */
        put32(mid, n->ident.console_id[0] ^ (uint32_t)n->ident.seed); put32(mid + 4, (uint32_t)time(NULL) ^ (++c->made << 24));
        memcpy(b + 0x20, mid, 8); memcpy(b + 0x2C, mid, 8);
        sys_write(n, cmd[sign ? 10 : 8], mid, 8);
      }
      path_of(path, sizeof path, out ? P_OUT_MSG : P_IN_MSG, prog, mid);
      if (ok && put_file(n, path, b, size)) { res = RES_OK; if (out) c->gen++; }
      free(b);
      fsstore_save(n);
    }
    maps_back(cmd, id, 1, res, 0, m, sign ? 3 : 2);
    break;
  }
  case 0x08: { /* Delete(programa, tipo, saída, tamanho do número, número) */
    uint32_t prog = cmd[1], type = cmd[2];
    memcpy(m, &cmd[5], 8);
    bool one = cmd[4] != 0 && !is_dir(type), good = !one || get_id(n, cmd[6], mid);
    if (one) type = cmd[3] & 0xFF ? P_OUT_MSG : P_IN_MSG;
    path_of(path, sizeof path, type, prog, one ? mid : NULL);
    res = good && !fsstore_delete(n, PREFIX, path, is_dir(type), true) ? RES_OK : ERR_NO_DATA;
    if (type == P_OUT_MSG || type == P_OUT_DIR) c->gen++;
    maps_back(cmd, id, 1, res, 0, m, 1);
    break;
  }
  case 0x09: /* SetData(programa, tamanho, opção, dados): a opção 2 refaz o índice da saída */
    memcpy(m, &cmd[4], 8);
    if (cmd[3] == 2 && cmd[2]) { path_of(path, sizeof path, P_OUT_INDEX, cmd[1], NULL); file_from_game(n, P_OUT_INDEX, cmd[1], OPEN_CHECK, path, cmd[5], cmd[2]); }
    maps_back(cmd, id, 1, RES_OK, 0, m, 1);
    break;
  case 0x0A: { /* ReadData(tamanho, o quê, tamanho do parâmetro): 1 a versão do contrato, 2 se ele foi aceito, 3 se há controle dos pais */
    uint8_t v[2] = {0, 0};
    uint32_t k = 1;
    memcpy(m, &cmd[4], 16);
    if (cmd[2] == 1) { v[0] = v[1] = 0x7F; k = 2; } else v[0] = cmd[2] == 2;
    if (cmd[2] >= 1 && cmd[2] <= 3) sys_write(n, cmd[7], v, cmd[1] < k ? cmd[1] : k);
    maps_back(cmd, id, 1, RES_OK, 0, m, 2);
    break;
  }
  case 0x0B: case 0x0C: reply(cmd, id, 1, 0, RES_OK); break;                      /* Start / Stop: o rádio do sistema */
  case 0x0D: memcpy(m, &cmd[3], 8); maps_back(cmd, id, 1, RES_OK, 0, m, 1); break; /* GetCecInfoBuffer */
  case 0x0E: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 1; break;                      /* GetCecdState: parado, esperando */
  case 0x0F: case 0x10: {
    KObj *e = id == 0x0F ? c->info_ev : c->state_ev;
    if (!e) { reply(cmd, id, 1, 0, ERR_NOMEM); break; }
    reply(cmd, id, 1, 2, RES_OK); cmd[2] = 0; cmd[3] = kobj_handle(n, e);
    break;
  }
  case 0x11: { /* OpenAndWrite(tamanho, programa, tipo, marcas, dados) */
    uint32_t type = cmd[3];
    memcpy(m, &cmd[7], 8);
    path_of(path, sizeof path, type, cmd[2], NULL);
    res = is_dir(type) ? ERR_IS_DIR : file_from_game(n, type, cmd[2], cmd[4], path, cmd[8], cmd[1]);
    maps_back(cmd, id, 1, res, 0, m, 1);
    break;
  }
  case 0x12: { /* OpenAndRead(tamanho, programa, tipo, marcas, destino) */
    uint32_t type = cmd[3];
    memcpy(m, &cmd[7], 8);
    path_of(path, sizeof path, type, cmd[2], NULL);
    res = is_dir(type) ? ERR_IS_DIR : file_to_game(n, path, cmd[8], cmd[1], &got);
    maps_back(cmd, id, 2, res, got, m, 1);
    break;
  }
  default: svc_miss(n, s->name, id); reply(cmd, id, 1, 0, RES_OK); break;
  }
}
