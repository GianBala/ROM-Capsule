#include "pkmsave.h"

#include <stdlib.h>
#include <string.h>

#include "pkmgb.h"
#include "pkmold.h"
#include "pkmsign.h"
#include "plat.h"

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void w16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

#define GB(s) ((s)->slot_size == PKN_MONGB)

/* ---- somas: CRC-16 do polinômio 0x1021 (DS e geração 6) e 0x8005 refletido, com a saída invertida (geração 7) */
uint16_t pkn_crc_ccitt(const uint8_t *d, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) { c ^= (uint16_t)(*d++ << 8); for (int k = 0; k < 8; k++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1); }
  return c;
}
static uint16_t crc_arc(const uint8_t *d, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) { c ^= *d++; for (int k = 0; k < 8; k++) c = (uint16_t)(c & 1 ? c >> 1 ^ 0xA001 : c >> 1); }
  return (uint16_t)~c;
}

/* ---- DS (geração 5): duas cópias seguidas do save; cada uma tem os blocos alinhados em 0x100 e um rodapé com a soma de todos, a soma do rodapé e o contador de gravações.
 * Depois de cada bloco vêm um contador e a soma dele; só os blocos que mudamos têm a soma refeita. */
typedef struct { uint32_t off, len; int idx; } Bloco5;
typedef struct { uint32_t copy, foot; int nblocks; uint32_t foot_crc, bag_len; } Fmt5;
#define crc_ccitt pkn_crc_ccitt
static Fmt5 fmt5(PknGroup g) { return g == PKN_G_BW ? (Fmt5){0x24000, 0x23F00, 70, 0x9A, 0x9C0} : (Fmt5){0x26000, 0x25F00, 74, 0xA2, 0x9EC}; }
#define BAG5 0x18400
static Bloco5 bloco5(PknGroup g, int i) { /* 0 = nomes das caixas, 1 a 24 = caixas, 25 = mochila, 26 = Pokédex */
  if (i == 0) return (Bloco5){0, 0x3E0, 0};
  if (i <= 24) return (Bloco5){0x400u + 0x1000u * (unsigned)(i - 1), 0xFF0, i};
  if (i == 25) return (Bloco5){BAG5, fmt5(g).bag_len, 25};
  return g == PKN_G_BW ? (Bloco5){0x21600, 0x4D4, 55} : (Bloco5){0x21400, 0x4DC, 54};
}
static int copia5_ok(const uint8_t *m, PknGroup g) {
  Fmt5 f = fmt5(g);
  if (crc_ccitt(m + f.foot, (size_t)f.nblocks * 2) != r16(m + f.foot + f.foot_crc)) return 0;
  for (int i = 0; i <= 26; i++) {
    Bloco5 b = bloco5(g, i);
    uint16_t c = crc_ccitt(m + b.off, b.len);
    if (c != r16(m + b.off + b.len + 2) || c != r16(m + f.foot + 2 * b.idx)) return 0;
  }
  return 1;
}
static PknSaveStatus abre5(PknSave *s) {
  Fmt5 f = fmt5(s->group);
  if (s->file_n != 0x80000) return s->file_n == 0 ? PKN_SV_EMPTY : PKN_SV_DAMAGED;
  uint8_t *a = s->file, *b = s->file + f.copy;
  int va = copia5_ok(a, s->group), vb = copia5_ok(b, s->group);
  if (!va && !vb) { /* cartucho novo: tudo 0xFF ou tudo 0 */
    for (size_t i = 0; i < 2 * f.copy; i++) if (a[i] != 0xFF && a[i] != 0) return PKN_SV_DAMAGED;
    return PKN_SV_EMPTY;
  }
  uint32_t ca = r32(a + f.foot + 2 * (unsigned)f.nblocks), cb = r32(b + f.foot + 2 * (unsigned)f.nblocks);
  s->m = va && (!vb || ca >= cb) ? a : b;
  s->m_n = f.copy;
  s->boxes = 24; s->slot_size = 136; s->box_off = 0x400; s->box_step = 0x1000; s->nblocks = f.nblocks;
  return PKN_SV_OK;
}

/* ---- 3DS: o contêiner "PFS3" do nosso motor (systems/3ds/src/fs_save.c) guarda uma árvore de arquivos; o save é o "4:main", com a tabela de blocos ("BEEF") a 0x1F0 do fim */
typedef struct { size_t n; uint32_t box, trainer, dex, dex_step, dex_caught, dex_seen, dex_lang, menu; int boxes, blocks, langs, names, menu_bit; } Fmt3;
static const Fmt3 F3[] = {
  [PKN_G_XY] = {0x65600, 0x22600, 0x14000, 0x15000, 0x60, 0x08, 0x68, 0x3C8, 0x17A00, 31, 55, 7, 0x4400, 1},
  [PKN_G_ORAS] = {0x76000, 0x33000, 0x14000, 0x15000, 0x60, 0x08, 0x68, 0x400, 0x18400, 31, 58, 7, 0x4400, 1},
  [PKN_G_SM] = {0x6BE00, 0x04E00, 0x1200, 0x2A00, 0x8C, 0x88, 0xF0, 0x550, 0x4200, 32, 37, 9, 0x4800, 17},
  [PKN_G_USUM] = {0x6CC00, 0x05200, 0x1400, 0x2C00, 0x8C, 0x88, 0xF0, 0x550, 0x462C, 32, 39, 9, 0x4C00, 16}};
#define TAB3(s) ((s)->m_n - 0x1F0 + 4) /* a tabela de blocos: u32 tamanho, u16 número, u16 soma */
#define SIG_BLOCK 36
static uint16_t soma3(const PknSave *s, int i, uint32_t off, uint32_t len) {
  if (pkn_group_gen(s->group) == 6) return crc_ccitt(s->m + off, len);
  if (i != SIG_BLOCK || len != 0x200) return crc_arc(s->m + off, len);
  uint8_t b[0x200]; /* a assinatura mora neste bloco e entra na soma como zeros */
  memcpy(b, s->m + off, len);
  memset(b + 0x100, 0, 0x80);
  return crc_arc(b, len);
}
/* percorre os blocos: devolve quantos têm a soma certa (ou refaz as somas), -1 se a tabela não fecha */
static int blocos3(PknSave *s, int refaz, uint32_t *sig) {
  uint32_t off = 0; int ok = 0;
  for (int i = 0; i < s->nblocks; i++) {
    uint8_t *e = s->m + TAB3(s) + 8 * i;
    uint32_t len = r32(e);
    if (r16(e + 4) != i || !len || len > s->m_n - 0x200 || off > s->m_n - 0x200 - len) return -1;
    if (i == SIG_BLOCK && sig) *sig = off + 0x100;
    if (refaz) w16(e + 6, soma3(s, i, off, len));
    ok += r16(e + 6) == soma3(s, i, off, len);
    off = (off + len + 0x1FF) & ~0x1FFu;
  }
  return ok;
}
static PknSaveStatus abre3(PknSave *s) {
  const Fmt3 *f = &F3[s->group];
  if (!s->file_n) return PKN_SV_EMPTY;
  if (s->file_n < 8 || memcmp(s->file, "PFS3", 4)) return PKN_SV_DAMAGED;
  uint32_t cnt = r32(s->file + 4); size_t o = 8;
  for (uint32_t i = 0; i < cnt; i++) {
    if (s->file_n - o < 12) return PKN_SV_DAMAGED;
    uint32_t pl = r32(s->file + o);
    if (pl > 500 || s->file_n - o - 12 < pl) return PKN_SV_DAMAGED;
    const uint8_t *nome = s->file + o + 4;
    uint32_t dir = r32(nome + pl), size = r32(nome + pl + 4);
    o += 12 + pl;
    if (s->file_n - o < size) return PKN_SV_DAMAGED;
    if (!dir && pl == 6 && !memcmp(nome, "4:main", 6)) { s->m = s->file + o; s->m_n = size; }
    o += size;
  }
  if (!s->m) return PKN_SV_EMPTY; /* o motor cria o arquivo antes da primeira gravação do jogo */
  if (s->m_n != f->n) return PKN_SV_DAMAGED;
  s->boxes = f->boxes; s->slot_size = 232; s->box_off = f->box; s->box_step = 30 * 232; s->nblocks = f->blocks;
  if (memcmp(s->m + s->m_n - 0x1F0, "FEEB", 4)) { /* o jogo reserva o "main" zerado antes de salvar pela primeira vez */
    return PKN_SV_EMPTY;
  }
  return blocos3(s, 0, NULL) == s->nblocks ? PKN_SV_OK : PKN_SV_DAMAGED;
}

PknSaveStatus pkn_save_parse(uint8_t *file, size_t n, PknGroup g, PknSave *s) {
  memset(s, 0, sizeof *s);
  s->group = g; s->file = file; s->file_n = n; s->slots = PKN_BOX_SLOTS;
  PknSaveStatus r = g == PKN_G_NONE ? PKN_SV_DAMAGED : pkn_group_gen(g) < 3 ? pkn_parse_gb(s) : pkn_group_gen(g) == 3 ? pkn_parse_gen3(s) : pkn_group_gen(g) == 4 ? pkn_parse_gen4(s) : pkn_group_gen(g) == 5 ? abre5(s) : abre3(s);
  if (r != PKN_SV_OK) pkn_save_free(s);
  return r;
}
PknSaveStatus pkn_save_load(const char *path, PknGroup g, PknSave *s) {
  uint64_t n;
  memset(s, 0, sizeof *s);
  if (pkn_file_size(path, &n)) return PKN_SV_NONE;
  if (n > 64u << 20) return PKN_SV_DAMAGED;
  uint8_t *b = malloc((size_t)n + 1);
  FILE *f = pkn_fopen(path, "rb");
  size_t lido = b && f ? fread(b, 1, (size_t)n, f) : 0;
  if (f) fclose(f);
  if (!b || !f || lido != n) { free(b); return PKN_SV_IO; }
  return pkn_save_parse(b, (size_t)n, g, s);
}
void pkn_save_free(PknSave *s) { free(s->file); memset(s, 0, sizeof *s); }
int pkn_save_copy(const PknSave *s, PknSave *c) {
  uint8_t *b = malloc(s->file_n + s->extra);
  if (!b) return -1;
  memcpy(b, s->file, s->file_n + s->extra);
  *c = *s;
  c->file = b;
  c->m = b + (s->m - s->file);
  if (s->gen) c->gen = b + (s->gen - s->file);
  return 0;
}

uint8_t *pkn_save_slot(const PknSave *s, int box, int slot) {
  if (!s->m || box < 0 || box >= s->boxes || slot < 0 || slot >= s->slots) return NULL;
  return s->m + s->box_off + (size_t)box * s->box_step + (size_t)(slot * s->slot_size);
}

int pkn_utf16_to_utf8(const uint8_t *p, int max, char *out, size_t n) {
  size_t o = 0; int i;
  for (i = 0; i < max; i++) {
    unsigned c = r16(p + 2 * i);
    if (!c || c == 0xFFFF) break;
    if (c == 0x246D || c == 0xE08E) c = 0x2642;
    if (c == 0x246E || c == 0xE08F) c = 0x2640;
    if (c >= 0xD800 && c < 0xE000) c = 0xFFFD; /* os jogos não usam pares substitutos */
    if (o + 4 > n) break;
    if (c < 0x80) out[o++] = (char)c;
    else if (c < 0x800) { out[o++] = (char)(0xC0 | c >> 6); out[o++] = (char)(0x80 | (c & 63)); }
    else { out[o++] = (char)(0xE0 | c >> 12); out[o++] = (char)(0x80 | (c >> 6 & 63)); out[o++] = (char)(0x80 | (c & 63)); }
  }
  if (n) out[o] = 0;
  return i;
}
void pkn_save_box_name(const PknSave *s, int box, char *out, size_t n) {
  if (n) *out = 0;
  if (!s->m || box < 0 || box >= s->boxes) return;
  if (GB(s)) pkn_gb_box_name(s, box, out, n);
  else if (s->gen) pkn_old_box_name(s, box, out, n);
  else if (s->slot_size == 136) pkn_utf16_to_utf8(s->m + 4 + 40 * box, 20, out, n);
  else pkn_utf16_to_utf8(s->m + F3[s->group].names + 34 * box, 17, out, n);
}
void pkn_save_team_forget(PknSave *s, int box, int slot) { /* depois dos nomes das caixas: seis equipes de seis, a vaga no primeiro byte e a caixa no segundo; FFFF = ninguém */
  if (!s->m || pkn_group_gen(s->group) != 7) return;
  uint8_t *e = s->m + F3[s->group].names + 0x4C4;
  for (int i = 0; i < 36; i++, e += 2) if (e[0] == slot && e[1] == box) w16(e, 0xFFFF);
}
#define BAG6 0x400
#define PARTY5 0x18E00
void pkn_save_trainer(const PknSave *s, char *out, size_t n) {
  if (n) *out = 0;
  if (!s->m) return;
  if (GB(s)) pkn_gb_trainer(s, out, n);
  else if (s->gen) pkn_old_trainer(s, out, n);
  else if (s->slot_size == 136) pkn_utf16_to_utf8(s->m + 0x19404, 8, out, n);
  else pkn_utf16_to_utf8(s->m + F3[s->group].trainer + (pkn_group_gen(s->group) == 6 ? 0x48 : 0x38), 12, out, n);
}
int pkn_save_has_dex(const PknSave *s) { /* o botão da Pokédex no menu do jogo: é o que ele mesmo consulta */
  if (GB(s)) return pkn_gb_has_dex(s);
  if (s->slot_size == 80) return pkn_gen3_has_dex(s);
  if (s->slot_size != 232) return 1;
  return r32(s->m + F3[s->group].menu) >> F3[s->group].menu_bit & 1;
}

int pkn_save_has_national(const PknSave *s) { return s->slot_size == 136 || s->slot_size == 80 ? pkn_old_national(s) : 1; }

int pkn_save_bag_add(PknSave *s, const PknTables *t, int item, int add) {
  static const struct { uint16_t off, n; } POC[PKN_POCKETS] = {[PKN_POCKET_ITEMS] = {0, 310}, [PKN_POCKET_KEY] = {0x4D8, 83}, [PKN_POCKET_TM] = {0x624, 109}, [PKN_POCKET_MEDICINE] = {0x7D8, 48}, [PKN_POCKET_BERRIES] = {0x898, 64}};
  static const struct { uint16_t off, n; } POC6[2][PKN_POCKETS] = { /* X e Y; Omega Ruby e Alpha Sapphire, que têm dois HMs a mais */
    {[PKN_POCKET_ITEMS] = {0, 400}, [PKN_POCKET_KEY] = {0x640, 96}, [PKN_POCKET_TM] = {0x7C0, 106}, [PKN_POCKET_MEDICINE] = {0x968, 64}, [PKN_POCKET_BERRIES] = {0xA68, 72}},
    {[PKN_POCKET_ITEMS] = {0, 400}, [PKN_POCKET_KEY] = {0x640, 96}, [PKN_POCKET_TM] = {0x7C0, 108}, [PKN_POCKET_MEDICINE] = {0x970, 64}, [PKN_POCKET_BERRIES] = {0xA70, 72}}};
  if (!item) return 1;
  if (GB(s)) return pkn_bag_gen2(s, t, item, add);
  if (pkn_group_gen(s->group) == 4) return pkn_bag_gen4(s, t, item, add);
  int g6 = pkn_group_gen(s->group) == 6;
  if ((s->slot_size != 136 && !g6) || !t->pocket || item < 0 || item >= t->nitems || t->pocket[item] >= PKN_POCKETS) return 0;
  int pk = t->pocket[item], vagas = g6 ? POC6[s->group == PKN_G_ORAS][pk].n : POC[pk].n;
  uint8_t *b = s->m + (g6 ? BAG6 + POC6[s->group == PKN_G_ORAS][pk].off : BAG5 + POC[pk].off), *vaga = NULL;
  for (int i = 0; i < vagas; i++, b += 4) {
    int id = r16(b), q = r16(b + 2);
    if (id == item) {
      if (q >= 999) return 0;
      if (add) w16(b + 2, (unsigned)q + 1);
      return 1;
    }
    if (!id && !vaga) vaga = b;
  }
  if (!vaga) return 0;
  if (add) { w16(vaga, (unsigned)item); w16(vaga + 2, 1); }
  return 1;
}

int pkn_save_seal(PknSave *s, const PknTables *t) {
  if (GB(s)) { pkn_seal_gb(s); return 0; }
  if (s->gen) { (pkn_group_gen(s->group) == 3 ? pkn_seal_gen3 : pkn_seal_gen4)(s); return 0; }
  if (s->slot_size == 136) {
    Fmt5 f = fmt5(s->group);
    for (int i = 1; i <= 26; i++) {
      Bloco5 b = bloco5(s->group, i);
      uint16_t c = crc_ccitt(s->m + b.off, b.len);
      w16(s->m + b.off + b.len + 2, c);
      w16(s->m + f.foot + 2 * b.idx, c);
    }
    w16(s->m + f.foot + f.foot_crc, crc_ccitt(s->m + f.foot, (size_t)f.nblocks * 2));
    memcpy(s->m == s->file ? s->file + f.copy : s->file, s->m, f.copy);
    return 0;
  }
  uint32_t sig = 0;
  if (blocos3(s, 1, &sig) != s->nblocks) return -1;
  if (pkn_group_gen(s->group) == 7) { /* a assinatura cobre o cabeçalho de 16 bytes e a tabela inteira */
    size_t ini = s->m_n - 0x200;
    return pkn_sign_save7(t, s->m + ini, s->nblocks == 37 ? 0x140 : 0x150, s->m + sig);
  }
  return 0;
}

void pkn_save_trainer_info(const PknSave *s, PknTrainer *t) {
  const uint8_t *b = s->m + F3[s->group].trainer;
  int g7 = pkn_group_gen(s->group) == 7;
  memcpy(t->id, b, 4);
  t->sex = b[5];
  t->region = b[g7 ? 0x2E : 0x26]; t->country = b[g7 ? 0x2F : 0x27]; t->console = b[g7 ? 0x34 : 0x2C];
  memcpy(t->name, b + (g7 ? 0x38 : 0x48), 24);
}

static void liga(uint8_t *l, int bit) { l[bit >> 3] |= (uint8_t)(1 << (bit & 7)); }
static int ligado(const uint8_t *l, int bit) { return l[bit >> 3] >> (bit & 7) & 1; }
void pkn_save_dex_register(PknSave *s, const PknTables *t, const uint8_t *u) {
  static const int8_t LANG[9] = {-1, 0, 1, 2, 3, 4, -1, 5, 6}; /* a ordem dos bits de idioma */
  if (GB(s)) { pkn_gb_dex(s, t->national[u[1]]); return; }
  if (s->slot_size == 80) { pkn_dex_gen3(s, t, u); return; }
  if (s->slot_size != 232) { if (pkn_group_gen(s->group) == 4) pkn_dex_gen4(s, t, u); else if (pkn_group_gen(s->group) == 5) pkn_dex_gen5(s, t, u); return; }
  const Fmt3 *f = &F3[s->group];
  uint8_t *d = s->m + f->dex, *seen = d + f->dex_seen; /* oito listas: vistos ♂, ♀, brilhantes ♂ e ♀; exibidos nas mesmas quatro */
  int sp = r16(u + 8), form = u[0x1D] >> 3, g7 = pkn_group_gen(s->group) == 7;
  if (sp < 1 || sp > t->max_species) return;
  int shiny = (r16(u + 0xC) ^ r16(u + 0xE) ^ r16(u + 0x18) ^ r16(u + 0x1A)) < 16, k = (u[0x1D] >> 1 & 1) + 2 * shiny, bit = sp - 1, tem = 0;
  liga(d + f->dex_caught, bit);
  int cnt = form < t->form_count[sp] ? t->form_count[sp] : 0, first = t->form_first[sp];
  if (g7 && cnt && form) bit = t->max_species + first + form - 1; /* na 7 as formas são bits a mais nas mesmas listas, e o jogo liga só o da forma */
  liga(seen + f->dex_step * (unsigned)k, bit);
  for (int j = 4; j < 8; j++) {
    tem |= ligado(seen + f->dex_step * (unsigned)j, sp - 1);
    if (g7) for (int i = 1; i < t->form_count[sp]; i++) tem |= ligado(seen + f->dex_step * (unsigned)j, t->max_species + first + i - 1);
  }
  if (!tem) liga(seen + f->dex_step * (unsigned)(4 + k), bit);
  if (u[0xE3] < 9 && LANG[u[0xE3]] >= 0) liga(d + f->dex_lang, (sp - 1) * f->langs + LANG[u[0xE3]]);
  if (!g7 && cnt) { /* na 6 as formas têm quatro listas só delas: vista, vista brilhante, exibida, exibida brilhante */
    uint8_t *l = d + 0x368; unsigned w = (f->dex_lang - 0x368) / 4;
    liga(l + w * (unsigned)shiny, first + form);
    for (tem = 0, k = 0; k < cnt; k++) tem |= ligado(l + 2 * w, first + k) | ligado(l + 3 * w, first + k);
    if (!tem) liga(l + w * (unsigned)(2 + shiny), first + form);
  }
}
