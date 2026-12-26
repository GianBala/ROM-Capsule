#include "transfer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hash.h"
#include "lang.h"
#include "pkmgb.h"
#include "pkmold.h"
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
/* ---- as duas travessias mais velhas: o destino precisa da Pokédex Nacional; ovo e golpe de HM não passam */
static PknWhy ready_national(const PknSide *to) { return pkn_save_has_national(&to->save) ? PKN_WHY_OK : PKN_WHY_NO_NATIONAL; }
static struct tm relogio(void) { /* a prévia e a gravação correm em threads diferentes: localtime devolveria a mesma área para as duas */
  time_t t = time(NULL); struct tm x = {0};
#ifdef _WIN32
  localtime_s(&x, &t);
#else
  localtime_r(&t, &x);
#endif
  return x;
}
static PknDate hoje(void) { struct tm x = relogio(); return (PknDate){x.tm_year + 1900, x.tm_mon + 1, x.tm_mday}; }
static int tem(const uint16_t *l, int n, int v) { for (int i = 0; i < n; i++) if (l[i] == v) return 1; return 0; }
static PknWhy allowed_3(const PknSide *from, const PknSide *to, const uint8_t *u) {
  const PknTables *d = to->tab;
  int in = r16(u + 32), it = r16(u + 34), sp = in < from->tab->nper ? from->tab->national[in] : 0;
  if ((u[0x13] >> 2 & 1) || (u[0x4B] >> 6 & 1)) return PKN_WHY_EGG;
  if ((u[0x13] & 1) || !sp || !pkn_personal(from->tab, sp, 0) || !pkn_personal(d, sp, 0)) return PKN_WHY_UNKNOWN;
  for (int i = 0; i < 4; i++) {
    int m = r16(u + 0x2C + 2 * i);
    if (m > 354) return PKN_WHY_UNKNOWN;
    if (m && tem(d->no_move, 8, m)) return PKN_WHY_MOVE;
  }
  return it && (it >= d->nfrom3 || !d->item_from3[it] || tem(d->no_item, d->nno_item, it)) ? PKN_WHY_ITEM : PKN_WHY_OK;
}
static int convert_3(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out) { return pkn_convert_3_to_4(mon, from->tab, to->tab, hoje(), out); }
static PknWhy allowed_4(const PknSide *from, const PknSide *to, const uint8_t *u) {
  static const uint16_t HM[2][8] = {{15, 19, 57, 70, 127, 249, 431, 432}, {15, 19, 57, 70, 127, 249, 250, 431}}; /* Defog no Diamond, Pearl e Platinum; Whirlpool nos outros dois */
  int sp = r16(u + 8);
  if (u[0x3B] >> 6 & 1) return PKN_WHY_EGG;
  if (!pkn_personal(from->tab, sp, 0) || !pkn_personal(to->tab, sp, 0)) return PKN_WHY_UNKNOWN;
  if (sp == 172 && u[0x40] >> 3) return PKN_WHY_PICHU;
  for (int i = 0; i < 4; i++) {
    int m = r16(u + 0x28 + 2 * i);
    if (m >= from->tab->nmoves) return PKN_WHY_UNKNOWN;
    if (tem(HM[from->tab->group == PKN_G_HGSS], 8, m)) return PKN_WHY_MOVE;
  }
  return PKN_WHY_OK;
}
static int convert_4(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out) { return pkn_convert_4_to_5(mon, from->tab, to->tab, hoje(), out); }

/* ---- a Time Capsule, nos dois sentidos: só os 151 primeiros e os golpes que os dois jogos conhecem; o item comum vai junto (na geração 1, escondido), carta não */
static PknWhy allowed_1(const PknSide *from, const PknSide *to, const uint8_t *u) {
  int sp = from->tab->national[u[1]]; const uint8_t *p = pkn_personal(from->tab, sp, 0);
  if (!p || !pkn_personal(to->tab, sp, 0)) return PKN_WHY_UNKNOWN;
  for (int i = 0; i < 4; i++) if (u[9 + i] >= from->tab->nmoves) return PKN_WHY_UNKNOWN;
  /* o jogo da geração 2 recusa como estranho o que tem gravado um tipo que não é o da espécie; só não confere o Magnemite e o Magneton, que lá ganharam o tipo Aço */
  return sp == 81 || sp == 82 || (u[6] == p[6] && u[7] == p[7]) ? PKN_WHY_OK : PKN_WHY_BAD;
}
static PknWhy allowed_2(const PknSide *from, const PknSide *to, const uint8_t *u) {
  if (u[0] != u[1]) return PKN_WHY_EGG;
  if (!pkn_personal(from->tab, u[1], 0) || !pkn_personal(to->tab, u[1], 0)) return PKN_WHY_UNKNOWN;
  for (int i = 0; i < 4; i++) if (u[3 + i] >= to->tab->nmoves) return PKN_WHY_UNKNOWN;
  return pkn_gb_is_mail(u[2]) ? PKN_WHY_MAIL : PKN_WHY_OK;
}
static int convert_1(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out) { return pkn_convert_1_to_2(mon, from->tab, to->tab, out); }
static int convert_2(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out) { return pkn_convert_2_to_1(mon, from->tab, to->tab, out); }

/* ---- do Virtual Console para a geração 7: as regras do Poké Transporter que têm fonte (seção 3.8). O que ele recusava por parecer adulterado não é refeito aqui, e quem segura um item, que
 * ele também recusava, vai: o item volta para a mochila. */
static PknWhy allowed_vc(const PknSide *from, const PknSide *to, const uint8_t *u) {
  static const uint16_t ODD[] = {25, 26, 172, 35, 36, 173, 39, 40, 174, 124, 238, 126, 240, 125, 239, 106, 107, 236, 237}; /* o que nasce do Odd Egg, e no que evolui */
  int g = pkn_group_gen(from->tab->group), sp = from->tab->national[u[1]], lv = u[g == 1 ? 4 : 32]; const uint8_t *m = u + (g == 1 ? 9 : 3);
  if (u[0] != u[1]) return PKN_WHY_EGG;
  if (!pkn_personal(from->tab, sp, 0) || !pkn_personal(to->tab, sp, 0)) return PKN_WHY_UNKNOWN;
  for (int i = 0; i < 4; i++) if (m[i] >= from->tab->nmoves) return PKN_WHY_UNKNOWN;
  if (g == 2 && pkn_gb_is_mail(u[2])) return PKN_WHY_MAIL;
  if (sp == 151 && !pkn_gb_is_gift_mew(u, g)) return PKN_WHY_MEW;
  if (sp == 251 && lv < 30) return PKN_WHY_CELEBI;
  if (g == 2 && tem(ODD, sizeof ODD / sizeof *ODD, sp)) for (int i = 0; i < 4; i++) if (m[i] == 146) return PKN_WHY_ODD_EGG;
  return PKN_WHY_OK;
}
static int convert_vc(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out) {
  PknTrainer t;
  pkn_save_trainer_info(&to->save, &t);
  return pkn_convert_vc_to_7(mon, from->tab, to->tab, &t, hoje(), out);
}

/* ---- da geração 6 para a 7: as regras do Pokémon Bank. Ovo, Pokémon fundido e a Pikachu fantasiada não entravam nele; o item voltava para a mochila. */
static int fundido(int sp, int f) { return (sp == 646 && f) || (sp == 800 && (f == 1 || f == 2)); }
static PknWhy forma_e_golpes(const PknSide *from, const PknSide *to, int sp, int f, const uint8_t *mv) { /* gerações 5 a 7 */
  const uint8_t *a = pkn_personal(from->tab, sp, 0), *b = pkn_personal(to->tab, sp, 0);
  if (!a || !b) return PKN_WHY_UNKNOWN;
  if (f && f < a[0x20] && f >= b[0x20]) return PKN_WHY_FORM; /* se nem a origem conta a forma, ela é só um número guardado, como a do Scatterbug */
  for (int i = 0; i < 4; i++) if (r16(mv + 2 * i) >= from->tab->nmoves || r16(mv + 2 * i) >= to->tab->nmoves) return PKN_WHY_UNKNOWN;
  return PKN_WHY_OK;
}
static PknWhy allowed_6(const PknSide *from, const PknSide *to, const uint8_t *u) {
  int sp = r16(u + 8), f = u[0x1D] >> 3;
  if (u[0x77] >> 6 & 1) return PKN_WHY_EGG;
  if (fundido(sp, f)) return PKN_WHY_FUSED;
  if (sp == 25 && f) return PKN_WHY_COSPLAY;
  return forma_e_golpes(from, to, sp, f, u + 0x5A);
}
static int convert_6(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out) {
  PknTrainer t;
  pkn_save_trainer_info(&to->save, &t);
  return pkn_convert_6_to_7(mon, from->tab, to->tab, &t, out);
}

/* ---- entre jogos da mesma geração, nos dois sentidos: ele só muda de lugar, com o item e até dentro do ovo, e não evolui. Fica quem o outro jogo não conhece e quem nem numa troca sairia. */
static int itens_de(PknGroup g) { /* o primeiro número de item que o jogo não tem (contados nas ROMs) */
  switch (g) {
    case PKN_G_DP: return 465; case PKN_G_PT: return 468; case PKN_G_HGSS: return 537; case PKN_G_BW: return 627; case PKN_G_B2W2: return 639;
    case PKN_G_XY: return 718; case PKN_G_ORAS: return 776; case PKN_G_SM: return 921; case PKN_G_USUM: return 960; default: return 0x10000;
  }
}
static PknWhy allowed_gb(const PknSide *from, const PknSide *to, const uint8_t *u) {
  int g1 = pkn_group_gen(from->tab->group) == 1, sp = from->tab->national[u[1]];
  if (!pkn_personal(from->tab, sp, 0) || !pkn_personal(to->tab, sp, 0)) return PKN_WHY_UNKNOWN;
  for (int i = 0; i < 4; i++) if (u[(g1 ? 9 : 3) + i] >= to->tab->nmoves) return PKN_WHY_UNKNOWN;
  return !g1 && pkn_gb_is_mail(u[2]) ? PKN_WHY_MAIL : PKN_WHY_OK;
}
/* o FireRed, o LeafGreen e o Emerald recusam quem é de fora antes da Pokédex Nacional; no Ruby e no Sapphire é essa chegada que a liga */
static PknWhy de_fora(const PknSide *to, int sp) {
  int fora = to->tab->group == PKN_G_FRLG ? sp > 151 : to->tab->group == PKN_G_E && !pkn_in_hoenn(sp);
  return fora && !pkn_save_has_national(&to->save) ? PKN_WHY_NATIONAL : PKN_WHY_OK;
}
static PknWhy allowed_33(const PknSide *from, const PknSide *to, const uint8_t *u) {
  int in = r16(u + 32), it = r16(u + 34), sp = in < from->tab->nper ? from->tab->national[in] : 0;
  if (u[0x13] & 1) return PKN_WHY_BAD;
  if (!sp || !pkn_personal(from->tab, sp, 0) || !pkn_personal(to->tab, sp, 0)) return PKN_WHY_UNKNOWN;
  for (int i = 0; i < 4; i++) if (r16(u + 0x2C + 2 * i) > 354) return PKN_WHY_UNKNOWN;
  if (it >= 121 && it <= 132) return PKN_WHY_MAIL;
  return de_fora(to, sp);
}

/* ---- da geração 2 para a 3: nenhum jogo faz, e as regras são nossas (seção 3.12). Vão todos, menos ovo e quem segura carta */
static PknWhy allowed_23(const PknSide *from, const PknSide *to, const uint8_t *u) {
  if (u[0] != u[1]) return PKN_WHY_EGG;
  if (!pkn_personal(from->tab, u[1], 0) || !pkn_personal(to->tab, u[1], 0)) return PKN_WHY_UNKNOWN;
  for (int i = 0; i < 4; i++) if (u[3 + i] >= from->tab->nmoves) return PKN_WHY_UNKNOWN;
  return pkn_gb_is_mail(u[2]) ? PKN_WHY_MAIL : de_fora(to, u[1]);
}
static int convert_23(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out) { return pkn_convert_2_to_3(mon, from->tab, to->tab, out); }

static PknWhy allowed_ds(const PknSide *from, const PknSide *to, const uint8_t *u) {
  int g4 = pkn_group_gen(from->tab->group) == 4, dp = to->tab->group == PKN_G_DP, sp = r16(u + 8), it = r16(u + 0xA), f = u[0x40] >> 3;
  if (fundido(sp, f)) return PKN_WHY_FUSED;
  if (g4 && sp == 172 && f) return PKN_WHY_PICHU;
  if (it >= 137 && it <= 148) return PKN_WHY_MAIL;
  if (it >= itens_de(to->tab->group) || (dp && it == 112)) return PKN_WHY_ITEM; /* a Griseous Orb só veio no Platinum */
  if (!g4) return forma_e_golpes(from, to, sp, f, u + 0x28);
  if (!pkn_personal(from->tab, sp, 0) || !pkn_personal(to->tab, sp, 0)) return PKN_WHY_UNKNOWN;
  for (int i = 0; i < 4; i++) if (r16(u + 0x28 + 2 * i) >= to->tab->nmoves) return PKN_WHY_UNKNOWN;
  return dp && f && (sp == 479 || sp == 487 || sp == 492) ? PKN_WHY_FORM : PKN_WHY_OK;
}
static PknWhy allowed_3ds(const PknSide *from, const PknSide *to, const uint8_t *u) {
  int sp = r16(u + 8), it = r16(u + 0xA), f = u[0x1D] >> 3, g7 = pkn_group_gen(from->tab->group) == 7;
  if (fundido(sp, f)) return PKN_WHY_FUSED;
  if (!g7 && sp == 25 && f) return PKN_WHY_COSPLAY;
  PknWhy w = forma_e_golpes(from, to, sp, f, u + 0x5A);
  return w ? w : it >= itens_de(to->tab->group) && !(g7 && pkn_is_z_crystal(it)) ? PKN_WHY_ITEM : PKN_WHY_OK;
}
static int convert_same(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out) {
  PknTrainer t = {0};
  if (pkn_group_gen(to->tab->group) > 5) pkn_save_trainer_info(&to->save, &t);
  return pkn_convert_same(from->tab->group, mon, to->tab, &t, out);
}

static const PknRoute ROUTES[] = {{1, 1u << 2, 0, ready_dex, allowed_1, convert_1}, {2, 1u << 1, 0, ready_dex, allowed_2, convert_2}, {1, 1u << 7, 0, ready_dex, allowed_vc, convert_vc}, {2, 1u << 7, 1, ready_dex, allowed_vc, convert_vc}, {2, 1u << 3, 2, ready_dex, allowed_23, convert_23}, {3, 1u << 4, 0, ready_national, allowed_3, convert_3}, {4, 1u << 5, 1, ready_national, allowed_4, convert_4},
                                  {5, 1u << 6 | 1u << 7, 1, ready_dex, allowed_5, convert_5}, {6, 1u << 7, 1, ready_dex, allowed_6, convert_6},
                                  {1, 1u << 1, 0, ready_dex, allowed_gb, convert_same}, {2, 1u << 2, 0, ready_dex, allowed_gb, convert_same}, {3, 1u << 3, 0, ready_dex, allowed_33, convert_same},
                                  {4, 1u << 4, 0, ready_dex, allowed_ds, convert_same}, {5, 1u << 5, 0, ready_dex, allowed_ds, convert_same}, {6, 1u << 6, 0, ready_dex, allowed_3ds, convert_same},
                                  {7, 1u << 7, 0, ready_dex, allowed_3ds, convert_same}};
const PknRoute *pkn_route(PknGroup from, PknGroup to) {
  for (size_t i = 0; i < sizeof ROUTES / sizeof *ROUTES; i++)
    if (ROUTES[i].from_gen == pkn_group_gen(from) && ROUTES[i].to_gens >> pkn_group_gen(to) & 1) return &ROUTES[i];
  return NULL;
}

int pkn_item_returns(const PknRoute *rt, int item) { return item && (rt->item_back == 1 || (rt->item_back == 2 && !pkn_item_2_to_3(item))); }

static int abre_vaga(const PknSide *s, int box, int slot, uint8_t *mon) { /* 1, 0 (vazia) ou -1 */
  const uint8_t *e = pkn_save_slot(&s->save, box, slot);
  if (!e) return -1;
  return pkn_mon_open(s->save.group, e, mon);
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

static const PknRoute *caminho(const PknSide *from, const PknSide *to) { return from->status == PKN_SV_OK && to->status == PKN_SV_OK ? pkn_route(from->tab->group, to->tab->group) : NULL; }
PknWhy pkn_transfer_ready(const PknSide *from, const PknSide *to) {
  const PknRoute *rt = caminho(from, to);
  return rt ? rt->ready(to) : PKN_WHY_BAD;
}
int pkn_transfer_preview(const PknSide *from, const PknSide *to, int box, int slot, PknMonInfo *a, PknMonInfo *b) {
  uint8_t mon[PKN_MON67], out[PKN_MON67];
  const PknRoute *rt = caminho(from, to);
  if (!rt || abre_vaga(from, box, slot, mon) != 1 || rt->allowed(from, to, mon) || rt->convert(from, to, mon, out)) return -1;
  pkn_mon_info(mon, from->tab, a);
  pkn_mon_info(out, to->tab, b);
  return 0;
}

static void esvazia(PknSave *s, int box, int slot) { pkn_mon_empty(s->group, pkn_save_slot(s, box, slot)); pkn_save_team_forget(s, box, slot); }
/* Até 26/12/2026 quem saía de um jogo de 3DS deixava a vaga toda em zeros, e o jogo mostra um ovo ali. Os jogos nunca gravam uma vaga assim: as que houver são esvaziadas direito. */
static void conserta_vagas(PknSave *s) {
  static const uint8_t zeros[PKN_MON67];
  if (pkn_group_gen(s->group) < 6) return;
  for (int b = 0; b < s->boxes; b++) for (int k = 0; k < s->slots; k++) if (!memcmp(pkn_save_slot(s, b, k), zeros, PKN_MON67)) esvazia(s, b, k);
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
    int it = rt->from_gen == 2 ? mon[2] : r16(mon + 0xA); /* só a geração 2, o DS e a 6 devolvem */
    if (pkn_item_returns(rt, it) && !pkn_save_bag_add(&from->save, from->tab, it, 1)) return PKN_WHY_BAG_FULL;
    pkn_mon_seal(to->save.group, out, dst);
    PknMonInfo inf;
    pkn_mon_info(out, to->tab, &inf);
    if (!inf.egg) pkn_save_dex_register(&to->save, to->tab, out); /* o ovo só entra na Pokédex quando choca */
    if (!inf.egg && pkn_group_gen(to->tab->group) < 3) pkn_gb_dex(&to->save, from->tab->national[mon[1]]); /* quem evoluiu na chegada foi visto dos dois jeitos */
    esvazia(&from->save, mv[i].from_box, mv[i].from_slot);
  }
  *bad = -1;
  return PKN_WHY_OK;
}
static int copia(const PknSide *s, PknSide *c) { /* o mesmo save em outro buffer; o status já é OK */
  PknSave b;
  if (pkn_save_copy(&s->save, &b)) return -1;
  *c = *s;
  c->save = b;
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
    case PKN_WHY_FUSED: return PKN_T("Ele está fundido com outro Pokémon. Desfaça a fusão no jogo primeiro.", "It is fused with another Pokémon. Undo the fusion in the game first.");
    case PKN_WHY_UNKNOWN: return PKN_T("O jogo de destino não conhece este Pokémon ou um dos golpes dele.", "The destination game doesn't know this Pokémon or one of its moves.");
    case PKN_WHY_BAG_FULL: return PKN_T("O item que ele segura não cabe na mochila. Abra espaço no jogo ou tire o item.", "The item it holds doesn't fit in the Bag. Make room in the game or take the item.");
    case PKN_WHY_BOX_TAKEN: return PKN_T("Esta vaga já está ocupada.", "This slot is already taken.");
    case PKN_WHY_NO_DEX: return PKN_T("O jogo de destino ainda não tem a Pokédex. Avance na história até recebê-la.", "The destination game doesn't have the Pokédex yet. Play until you receive it.");
    case PKN_WHY_NO_NATIONAL: return PKN_T("O jogo de destino ainda não tem a Pokédex Nacional. Avance na história até recebê-la.", "The destination game doesn't have the National Pokédex yet. Play until you receive it.");
    case PKN_WHY_MOVE: return PKN_T("Ele sabe um golpe de HM. Faça-o esquecer o golpe no jogo primeiro.", "It knows an HM move. Make it forget the move in the game first.");
    case PKN_WHY_ITEM: return PKN_T("O item que ele segura não existe no jogo de destino. Tire o item no jogo primeiro.", "The item it holds doesn't exist in the destination game. Take the item in the game first.");
    case PKN_WHY_MAIL: return PKN_T("Ele segura uma carta. Tire a carta no jogo primeiro.", "It is holding Mail. Take the Mail in the game first.");
    case PKN_WHY_MEW: return PKN_T("Só o Mew de distribuição (treinador GF, número 22796) podia passar para a geração 7.", "Only the distribution Mew (Trainer GF, ID No. 22796) could move on to Generation VII.");
    case PKN_WHY_CELEBI: return PKN_T("O Celebi só podia passar a partir do nível 30.", "Celebi could only move on from level 30 up.");
    case PKN_WHY_ODD_EGG: return PKN_T("Ele sabe Dizzy Punch, o golpe de quem nasce do Odd Egg, e assim não podia passar. Faça-o esquecer o golpe no jogo primeiro.", "It knows Dizzy Punch, the move of those hatched from the Odd Egg, and couldn't move on like that. Make it forget the move in the game first.");
    case PKN_WHY_PICHU: return PKN_T("O Pichu de orelha espetada não pode sair deste jogo.", "The Spiky-eared Pichu can't leave this game.");
    case PKN_WHY_COSPLAY: return PKN_T("A Pikachu fantasiada não pode sair deste jogo.", "Cosplay Pikachu can't leave this game.");
    case PKN_WHY_FORM: return PKN_T("O jogo de destino não conhece esta forma. Volte-o à forma normal no jogo, se der.", "The destination game doesn't know this form. Change it back to its normal form in the game, if you can.");
    case PKN_WHY_NATIONAL: return PKN_T("Ele não é da região do jogo de destino, que ainda não tem a Pokédex Nacional.", "It isn't from the destination game's region, and that game doesn't have the National Pokédex yet.");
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
    case PKN_TR_DAMAGED: return PKN_T("O save de destino ficou danificado e não consegui desfazer. O jogo de origem está como estava. Use a cópia de segurança, na mesma pasta do save:", "The destination save was damaged and I couldn't undo it. The source game is as it was. Use the backup, in the same folder as the save:");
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
static int destino_certo(const PknSide *novo, const PknMove *mv, int n, const uint8_t *quer) {
  PknSave s; uint8_t u[PKN_MON67];
  if (!no_disco(novo->path, novo->save.file, novo->save.file_n) || pkn_save_load(novo->path, novo->tab->group, &s) != PKN_SV_OK) return 0;
  int ok = 1;
  for (int i = 0; i < n && ok; i++) {
    int lista = s.slots < PKN_BOX_SLOTS; /* na caixa em lista ele pode ter subido */
    ok = 0;
    for (int k = lista ? 0 : mv[i].to_slot; k < (lista ? s.slots : mv[i].to_slot + 1) && !ok; k++) {
      const uint8_t *a = pkn_save_slot(&s, mv[i].to_box, k), *b = pkn_save_slot(&novo->save, mv[i].to_box, k);
      ok = a && b && !memcmp(a, b, (size_t)s.slot_size) && !memcmp(a, quer + (size_t)i * PKN_MON67, (size_t)s.slot_size) && pkn_mon_open(s.group, a, u) == 1;
    }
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
  uint8_t *quer = NULL; /* cada Pokémon como tem de aparecer no destino */
  if (!r) r = &lixo;
  memset(r, 0, sizeof *r);
  r->bad = -1;
  if (from->status != PKN_SV_OK || to->status != PKN_SV_OK || !pkn_route(from->tab->group, to->tab->group) || n < 1 || n > PKN_MOVES_MAX || !strcmp(from->path, to->path)) { r->why = PKN_WHY_BAD; return PKN_TR_REFUSED; }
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
  conserta_vagas(&a.save); conserta_vagas(&b.save);
  if ((r->why = aplica(&a, &b, mv, n, &r->bad))) { st = PKN_TR_REFUSED; goto fim; }
  if (!(quer = malloc((size_t)n * PKN_MON67))) goto fim;
  for (int i = 0; i < n; i++) memcpy(quer + (size_t)i * PKN_MON67, pkn_save_slot(&b.save, mv[i].to_box, mv[i].to_slot), (size_t)b.save.slot_size);
  if (pkn_save_seal(&a.save, a.tab) || pkn_save_seal(&b.save, b.tab)) goto fim;

  struct tm agora = relogio();
  strftime(hora, sizeof hora, "%Y%m%d-%H%M%S", &agora);
  PASSO(PKN_STEP_BACKUP);
  if (copia_de_seguranca(from->path, hora, r->backup_from, sizeof r->backup_from) || copia_de_seguranca(to->path, hora, r->backup_to, sizeof r->backup_to)) goto fim;
  PASSO(PKN_STEP_WRITE_TO);
  if (pkn_write_file_sync(b.path, b.save.file, b.save.file_n)) goto fim;
  PASSO(PKN_STEP_VERIFY_TO);
  if (!destino_certo(&b, mv, n, quer)) { /* não ficou como devia: volta o que estava; se nem isso der, a origem continua inteira e há a cópia */
    if (pkn_write_file_sync(to->path, to->save.file, to->save.file_n) || !no_disco(to->path, to->save.file, to->save.file_n)) st = PKN_TR_DAMAGED;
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
  free(quer);
  if (tem_a) pkn_save_free(&a.save);
  if (tem_b) pkn_save_free(&b.save);
  pkn_save_lock_release(lb);
  pkn_save_lock_release(la);
  return st;
#undef PASSO
}
