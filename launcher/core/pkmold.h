#pragma once
/* As partes da transferência que são só das gerações 3 e 4 (GBA e primeiros jogos de DS) e do que a geração 5 precisa para receber da 4. Uso interno de pkmrom, pkmsave, pkmconv e
 * pkmview: quem chama de fora usa as funções gerais desses quatro, que escolhem pela geração. Formatos medidos nas ROMs, nos saves e no código dos jogos
 * (docs/levantamento-conexao-3ds-2026-12-24.md, seção 3.6). */
#include <stddef.h>
#include <stdint.h>

#include "pkmrom.h"
#include "pkmsave.h"

/* ROM: 0 ok, -1 se algo não foi achado ou está fora do esperado */
int pkn_tables_gen3(PknRom *r, PknTables *t);
int pkn_tables_gen4(PknRom *r, PknTables *t);
int pkn_tables_gen5(PknRom *r, PknTables *t); /* só o que falta depois de pkn_tables_load ler as espécies e os itens */
const uint8_t *pkn_find(const uint8_t *d, size_t n, const uint8_t *pat, size_t pn, size_t precisa); /* a primeira posição de `pat` (par) com `precisa` bytes à frente dela */

/* letras: o código de cada uma em UTF-16; 0 = não tem */
unsigned pkn_char3(int c, int jp);
unsigned pkn_char4(int c);
void pkn_text3(const uint8_t *p, int max, int jp, char *out, size_t n); /* um texto de GBA em UTF-8; para no 0xFF */
void pkn_text4(const uint8_t *p, int max, char *out, size_t n);         /* um da geração 4; para no 0xFFFF */

/* saves */
PknSaveStatus pkn_parse_gen3(PknSave *s);
PknSaveStatus pkn_parse_gen4(PknSave *s);
void pkn_seal_gen3(PknSave *s);
void pkn_old_box_name(const PknSave *s, int box, char *out, size_t n);
void pkn_old_trainer(const PknSave *s, char *out, size_t n);
int pkn_old_national(const PknSave *s); /* gerações 3 a 5 */
int pkn_gen3_has_dex(const PknSave *s);
int pkn_in_hoenn(int species);          /* está na Pokédex de Hoenn, a única do Ruby, do Sapphire e do Emerald antes da Nacional */
void pkn_dex_gen3(PknSave *s, const PknTables *t, const uint8_t *mon);
void pkn_seal_gen4(PknSave *s);
int pkn_bag_gen4(PknSave *s, const PknTables *t, int item, int add);
void pkn_dex_gen4(PknSave *s, const PknTables *t, const uint8_t *mon);
void pkn_dex_gen5(PknSave *s, const PknTables *t, const uint8_t *mon);
uint16_t pkn_crc_ccitt(const uint8_t *d, size_t n);
