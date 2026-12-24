#include "transfer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hash.h"
#include "lang.h"
#include "plat.h"
#include "saves.h"

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static void sha(const uint8_t *d, size_t n, uint8_t out[32]) { PknSha256 c; pkn_sha256_init(&c); pkn_sha256_update(&c, d, n); pkn_sha256_final(&c, out); }

PknSaveStatus pkn_side_open(PknSide *s, const char *path, const PknTables *tab) {
  memset(s, 0, sizeof *s);
  s->tab = tab;
  if (snprintf(s->path, sizeof s->path, "%s", path) >= (int)sizeof s->path) return s->status = PKN_SV_IO;
  s->status = pkn_save_load(path, tab->group, &s->save);
  if (s->status == PKN_SV_OK) sha(s->save.file, s->save.file_n, s->hash);
  return s->status;
}
void pkn_side_close(PknSide *s) { pkn_save_free(&s->save); memset(s, 0, sizeof *s); s->status = PKN_SV_NONE; }

/* ---- DS (geração 5) para 3DS (6 e 7): as regras do Poké Transporter. HMs e lendários podem ir; ovo e Kyurem fundido não; o item volta para a mochila (lá ele também não passava). */
static PknWhy ready_dex(const PknSide *to) { return pkn_save_has_dex(&to->save) ? PKN_WHY_OK : PKN_WHY_NO_DEX; }
static PknWhy allowed_5(const PknSide *from, const PknSide *to, const uint8_t *u) {
  int sp = r16(u + 8);
  if (u[0x3B] >> 6 & 1) return PKN_WHY_EGG;
  if (sp == 646 && u[0x40] >> 3) return PKN_WHY_FUSED;
  if (sp > 649 || !pkn_personal(from->tab, sp, 0) || !pkn_personal(to->tab, sp, 0)) return PKN_WHY_UNKNOWN;
  for (int i = 0; i < 4; i++) if (r16(u + 0x28 + 2 * i) > 559 || r16(u + 0x28 + 2 * i) >= to->tab->nmoves) return PKN_WHY_UNKNOWN;
  return PKN_WHY_OK;
}
static int convert_5(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out) {
  PknTrainer t;
  pkn_save_trainer_info(&to->save, &t);
  return pkn_convert_5_to_67(mon, from->tab, to->tab, &t, out);
}
static const PknRoute ROUTES[] = {{5, 1u << 6 | 1u << 7, ready_dex, allowed_5, convert_5}};
const PknRoute *pkn_route(PknGroup from, PknGroup to) {
  for (size_t i = 0; i < sizeof ROUTES / sizeof *ROUTES; i++)
    if (ROUTES[i].from_gen == pkn_group_gen(from) && ROUTES[i].to_gens >> pkn_group_gen(to) & 1) return &ROUTES[i];
  return NULL;
}

static int abre_vaga(const PknSide *s, int box, int slot, uint8_t *mon) { /* 1, 0 (vazia) ou -1 */
  const uint8_t *e = pkn_save_slot(&s->save, box, slot);
  if (!e) return -1;
  return s->save.slot_size == PKN_MON5 ? pkn_mon5_open(e, mon) : pkn_mon67_open(e, mon);
}
static PknWhy confere(const PknSide *from, const PknSide *to, int box, int slot, uint8_t *mon) {
  const PknRoute *rt = from->status == PKN_SV_OK && to->status == PKN_SV_OK ? pkn_route(from->tab->group, to->tab->group) : NULL;
  if (!rt) return PKN_WHY_BAD;
  int v = abre_vaga(from, box, slot, mon);
  if (v <= 0) return v ? PKN_WHY_BAD : PKN_WHY_EMPTY;
  PknWhy w = rt->allowed(from, to, mon);
  return w ? w : rt->ready(to);
}
PknWhy pkn_transfer_check(const PknSide *from, const PknSide *to, int box, int slot) {
  uint8_t mon[PKN_MON67];
  return confere(from, to, box, slot, mon);
}

/* Faz a lista inteira nas cópias em memória `from` e `to`. Tudo é conferido aqui: a mesma função serve para responder à tela e para gravar. */
static PknWhy aplica(PknSide *from, PknSide *to, const PknMove *mv, int n, int *bad) {
  const PknRoute *rt = pkn_route(from->tab->group, to->tab->group);
  for (int i = 0; i < n; i++) {
    uint8_t mon[PKN_MON67], out[PKN_MON67], tmp[PKN_MON67];
    *bad = i;
    PknWhy w = confere(from, to, mv[i].from_box, mv[i].from_slot, mon);
    if (w) return w;
    uint8_t *dst = pkn_save_slot(&to->save, mv[i].to_box, mv[i].to_slot);
    if (!dst || abre_vaga(to, mv[i].to_box, mv[i].to_slot, tmp) != 0) return PKN_WHY_BOX_TAKEN;
    if (rt->convert(from, to, mon, out)) return PKN_WHY_UNKNOWN;
    if (!pkn_save_bag_add(&from->save, from->tab, r16(mon + 0xA), 1)) return PKN_WHY_BAG_FULL;
    pkn_mon67_seal(out, dst);
    pkn_save_dex_register(&to->save, to->tab, out);
    pkn_mon5_empty(pkn_save_slot(&from->save, mv[i].from_box, mv[i].from_slot));
  }
  *bad = -1;
  return PKN_WHY_OK;
}
static int copia(const PknSide *s, PknSide *c) { /* o mesmo save em outro buffer; o status já é OK */
  uint8_t *b = malloc(s->save.file_n);
  if (!b) return -1;
  memcpy(b, s->save.file, s->save.file_n);
  *c = *s;
  c->save.m = b + (s->save.m - s->save.file);
  c->save.file = b;
  return 0;
}
PknWhy pkn_transfer_check_all(const PknSide *from, const PknSide *to, const PknMove *mv, int n, int *bad) {
  PknSide a, b; int x = 0; PknWhy w = PKN_WHY_BAD;
  if (from->status == PKN_SV_OK && to->status == PKN_SV_OK && pkn_route(from->tab->group, to->tab->group) && !copia(from, &a)) {
    if (!copia(to, &b)) { w = aplica(&a, &b, mv, n, &x); pkn_save_free(&b.save); }
    pkn_save_free(&a.save);
  }
  if (bad) *bad = x;
  return w;
}

const char *pkn_why_text(PknWhy w) {
  switch (w) {
    case PKN_WHY_OK: return "";
    case PKN_WHY_EMPTY: return PKN_T("Não há Pokémon nesta vaga.", "There is no Pokémon in this slot.");
    case PKN_WHY_BAD: return PKN_T("Os dados deste Pokémon estão danificados.", "This Pokémon's data is damaged.");
    case PKN_WHY_EGG: return PKN_T("Ovos não podem ser transferidos. Choque o ovo no jogo primeiro.", "Eggs can't be transferred. Hatch it in the game first.");
    case PKN_WHY_FUSED: return PKN_T("O Kyurem precisa estar na forma normal. Desfaça a fusão no jogo primeiro.", "Kyurem must be in its normal form. Undo the fusion in the game first.");
    case PKN_WHY_UNKNOWN: return PKN_T("O jogo de destino não conhece este Pokémon ou um dos golpes dele.", "The destination game doesn't know this Pokémon or one of its moves.");
    case PKN_WHY_BAG_FULL: return PKN_T("O item que ele segura não cabe na mochila. Abra espaço no jogo ou tire o item.", "The item it holds doesn't fit in the Bag. Make room in the game or take the item.");
    case PKN_WHY_BOX_TAKEN: return PKN_T("Esta vaga já está ocupada.", "This slot is already taken.");
    case PKN_WHY_NO_DEX: return PKN_T("O jogo de destino ainda não tem a Pokédex. Avance na história até recebê-la.", "The destination game doesn't have the Pokédex yet. Play until you receive it.");
  }
  return "";
}
const char *pkn_transfer_text(PknTransferStatus s) {
  switch (s) {
    case PKN_TR_OK: return PKN_T("Transferência concluída.", "Transfer complete.");
    case PKN_TR_REFUSED: return PKN_T("Um dos Pokémon não pode ser transferido. Nada foi alterado.", "One of the Pokémon can't be transferred. Nothing was changed.");
    case PKN_TR_OPEN: return PKN_T("Um dos jogos está aberto neste perfil. Feche-o e tente de novo. Nada foi alterado.", "One of the games is open with this profile. Close it and try again. Nothing was changed.");
    case PKN_TR_CHANGED: return PKN_T("Um dos saves mudou desde que esta tela o leu. Confira as caixas de novo. Nada foi alterado.", "One of the saves changed since this screen read it. Check the boxes again. Nothing was changed.");
    case PKN_TR_IO: return PKN_T("Não consegui gravar os saves. Nada foi alterado.", "Could not write the saves. Nothing was changed.");
    case PKN_TR_DUPLICATED: return PKN_T("Os Pokémon chegaram ao destino, mas não consegui tirá-los da origem: eles estão nos dois jogos.", "The Pokémon reached the destination, but I couldn't remove them from the source: they are in both games.");
  }
  return "";
}

/* ---- gravação */
static int no_disco(const char *path, const uint8_t *d, size_t n) { /* 1 = o arquivo tem exatamente estes bytes */
  uint64_t z; uint8_t h[32], c[32];
  if (pkn_file_size(path, &z) || z != n) return 0;
  uint8_t *b = malloc(n);
  FILE *f = b ? pkn_fopen(path, "rb") : NULL;
  int ok = f && fread(b, 1, n, f) == n;
  if (f) fclose(f);
  if (ok) { sha(b, n, h); sha(d, n, c); ok = !memcmp(h, c, 32); }
  free(b);
  return ok;
}
static int copia_de_seguranca(const char *path, const char *hora, char *out, size_t n) {
  int r = snprintf(out, n, "%s.%s.bak", path, hora);
  return r > 0 && r < (int)n && pkn_copy_file(path, out) == 0 ? 0 : -1;
}
/* o destino relido do disco tem cada Pokémon da lista, bem-formado e igual ao que se quis gravar */
static int destino_certo(const PknSide *novo, const PknMove *mv, int n) {
  PknSave s; uint8_t u[PKN_MON67];
  if (!no_disco(novo->path, novo->save.file, novo->save.file_n) || pkn_save_load(novo->path, novo->tab->group, &s) != PKN_SV_OK) return 0;
  int ok = 1;
  for (int i = 0; i < n && ok; i++) {
    const uint8_t *a = pkn_save_slot(&s, mv[i].to_box, mv[i].to_slot), *b = pkn_save_slot(&novo->save, mv[i].to_box, mv[i].to_slot);
    ok = a && b && !memcmp(a, b, PKN_MON67) && pkn_mon67_open(a, u) == 1;
  }
  pkn_save_free(&s);
  return ok;
}

PknTransferStatus pkn_transfer_commit(PknSide *from, PknSide *to, const PknMove *mv, int n, PknTransferResult *r, PknStep step, void *user) {
#define PASSO(p) do { if (step && step(user, (p))) { st = PKN_TR_IO; goto fim; } } while (0)
  PknTransferResult lixo;
  PknSide a, b;
  PknTransferStatus st = PKN_TR_IO;
  char lock[1100], hora[32];
  int tem_a = 0, tem_b = 0;
  void *la = NULL, *lb = NULL;
  if (!r) r = &lixo;
  memset(r, 0, sizeof *r);
  r->bad = -1;
  if (from->status != PKN_SV_OK || to->status != PKN_SV_OK || !pkn_route(from->tab->group, to->tab->group) || n < 1 || n > PKN_MOVES_MAX) { r->why = PKN_WHY_BAD; return PKN_TR_REFUSED; }
  /* a trava é a mesma do motor: enquanto está conosco, nenhum dos dois jogos abre este perfil */
  snprintf(lock, sizeof lock, "%s.lock", from->path);
  if (!(la = pkn_save_lock_take(lock))) return PKN_TR_OPEN;
  snprintf(lock, sizeof lock, "%s.lock", to->path);
  if (!(lb = pkn_save_lock_take(lock))) { pkn_save_lock_release(la); return PKN_TR_OPEN; }
  if (!no_disco(from->path, from->save.file, from->save.file_n) || !no_disco(to->path, to->save.file, to->save.file_n)) { st = PKN_TR_CHANGED; goto fim; }
  if (copia(from, &a)) goto fim;
  tem_a = 1;
  if (copia(to, &b)) goto fim;
  tem_b = 1;
  if ((r->why = aplica(&a, &b, mv, n, &r->bad))) { st = PKN_TR_REFUSED; goto fim; }
  if (pkn_save_seal(&a.save, a.tab) || pkn_save_seal(&b.save, b.tab)) goto fim;

  time_t agora = time(NULL);
  strftime(hora, sizeof hora, "%Y%m%d-%H%M%S", localtime(&agora));
  PASSO(PKN_STEP_BACKUP);
  if (copia_de_seguranca(from->path, hora, r->backup_from, sizeof r->backup_from) || copia_de_seguranca(to->path, hora, r->backup_to, sizeof r->backup_to)) goto fim;
  PASSO(PKN_STEP_WRITE_TO);
  if (pkn_write_file_sync(b.path, b.save.file, b.save.file_n)) goto fim;
  PASSO(PKN_STEP_VERIFY_TO);
  if (!destino_certo(&b, mv, n)) { /* não ficou como devia: volta o que estava; se nem isso der, a origem continua inteira e há a cópia */
    pkn_write_file_sync(to->path, to->save.file, to->save.file_n);
    goto fim;
  }
  PASSO(PKN_STEP_WRITE_FROM);
  int foi = !pkn_write_file_sync(a.path, a.save.file, a.save.file_n);
  if (foi) PASSO(PKN_STEP_VERIFY_FROM);
  if (!foi || !no_disco(a.path, a.save.file, a.save.file_n)) { /* os Pokémon estão nos dois: desfaz a partir da origem, para nunca ficarem em nenhum */
    int inteira = no_disco(from->path, from->save.file, from->save.file_n);
    if (!inteira) inteira = !pkn_write_file_sync(from->path, from->save.file, from->save.file_n) && no_disco(from->path, from->save.file, from->save.file_n);
    st = inteira && !pkn_write_file_sync(to->path, to->save.file, to->save.file_n) ? PKN_TR_IO : PKN_TR_DUPLICATED;
    goto fim;
  }
  PASSO(PKN_STEP_DONE);
  st = PKN_TR_OK;
  sha(a.save.file, a.save.file_n, a.hash); sha(b.save.file, b.save.file_n, b.hash);
  pkn_save_free(&from->save); pkn_save_free(&to->save);
  *from = a; *to = b;
  tem_a = tem_b = 0;
fim:
  if (tem_a) pkn_save_free(&a.save);
  if (tem_b) pkn_save_free(&b.save);
  pkn_save_lock_release(lb);
  pkn_save_lock_release(la);
  return st;
#undef PASSO
}
