#pragma once
/* As partes da transferência que são só das gerações 1 e 2 (Game Boy e Game Boy Color). Uso interno de pkmrom, pkmsave, pkmconv, pkmview e transfer: quem chama de fora usa as
 * funções gerais, que escolhem pela geração. Formatos medidos nas ROMs, nos saves e na Time Capsule dos próprios jogos (docs/levantamento-conexao-3ds-2026-12-24.md, seção 3.7).
 *
 * Nestes jogos a caixa é uma lista de até 20, sem buracos. Ao abrir o save cada Pokémon ganha uma vaga de PKN_MONGB bytes, sem cifra: o byte da lista (a espécie; no ovo, 0xFD; 0 = vaga
 * vazia), os dados dele (33 bytes na geração 1, 32 na 2), o nome do treinador e o dele (11 cada). Ao fechar, a lista é refeita, e os de baixo sobem. */
#include <stddef.h>
#include <stdint.h>

#include "pkmconv.h"
#include "pkmrom.h"
#include "pkmsave.h"
#include "pkmview.h"

#define PKN_MONGB 56
#define PKN_BOXGB 20

int pkn_tables_gb(PknRom *r, PknTables *t);

PknSaveStatus pkn_parse_gb(PknSave *s);
void pkn_seal_gb(PknSave *s);
void pkn_gb_box_name(const PknSave *s, int box, char *out, size_t n);
void pkn_gb_trainer(const PknSave *s, char *out, size_t n);
int pkn_gb_has_dex(const PknSave *s);
void pkn_gb_dex(PknSave *s, int species);
int pkn_bag_gen2(PknSave *s, const PknTables *t, int item, int add); /* como pkn_save_bag_add */

int pkn_gb_open(int gen, const uint8_t *vaga, uint8_t *out); /* 1, 0 (vazia) ou -1 */
void pkn_gb_info(const uint8_t *mon, const PknTables *t, PknMonInfo *o);
int pkn_gb_is_mail(int item);
int pkn_gb_is_gift_mew(const uint8_t *mon, int gen); /* o Mew de distribuição: treinador GF, número 22796 */

int pkn_gb_view_load(PknRom *r, const PknTables *t, PknView *v);
int pkn_gb_view_icon(const PknView *v, const PknMonInfo *m, uint8_t *rgba, int *w, int *h);
