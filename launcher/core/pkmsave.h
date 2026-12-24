#pragma once
/* Os saves de Pokémon que a transferência lê e altera, sempre numa cópia em memória: as caixas do PC, a mochila (DS), a Pokédex e o treinador (3DS), com todas as somas conferidas na
 * abertura e refeitas antes de gravar. Formatos medidos nos saves dos próprios jogos (docs/levantamento-conexao-3ds-2026-12-24.md, seção 3). */
#include <stddef.h>
#include <stdint.h>

#include "pkmrom.h"

typedef enum {
  PKN_SV_OK = 0,
  PKN_SV_NONE,    /* o arquivo não existe */
  PKN_SV_EMPTY,   /* o jogo ainda não foi salvo */
  PKN_SV_DAMAGED, /* não é um save deste jogo ou alguma soma não bate */
  PKN_SV_IO       /* não deu para ler ou gravar, ou faltou memória */
} PknSaveStatus;

typedef struct {
  PknGroup group;
  uint8_t *file; size_t file_n; /* o arquivo inteiro */
  uint8_t *m; size_t m_n;       /* o save do jogo dentro dele: a cópia válida mais nova (DS) ou o arquivo "main" (3DS) */
  int boxes, slot_size;         /* 24, 31 ou 32 caixas de 30 vagas; 136 bytes por Pokémon no DS, 232 no 3DS */
  uint32_t box_off, box_step;
  int nblocks;
} PknSave;

#define PKN_BOX_SLOTS 30

PknSaveStatus pkn_save_parse(uint8_t *file, size_t n, PknGroup g, PknSave *s); /* fica com `file` (malloc), que é liberado por pkn_save_free mesmo se der erro */
PknSaveStatus pkn_save_load(const char *path, PknGroup g, PknSave *s);
void pkn_save_free(PknSave *s);

uint8_t *pkn_save_slot(const PknSave *s, int box, int slot);                 /* os bytes cifrados da vaga; box e slot a partir de 0 */
void pkn_save_box_name(const PknSave *s, int box, char *out, size_t n);      /* em UTF-8; vazio se a caixa não tem nome */
int pkn_save_has_dex(const PknSave *s);                                      /* 3DS: o jogador já recebeu a Pokédex; DS: sempre 1 */
void pkn_save_trainer(const PknSave *s, char *out, size_t n);                /* o nome do treinador em UTF-8 */

/* Mochila do DS: 1 se cabe mais um; com `add`, guarda. O item 0 sempre cabe. */
int pkn_save_bag_add(PknSave *s, const PknTables *t, int item, int add);

/* Refaz as somas (e a assinatura, na geração 7) e, no DS, iguala as duas cópias do save. 0 ok, -1 sem a chave da ROM. */
int pkn_save_seal(PknSave *s, const PknTables *t);

/* O que a conversão precisa de quem recebe (3DS) */
typedef struct { uint8_t sex, region, country, console; uint8_t name[24]; } PknTrainer;
void pkn_save_trainer_info(const PknSave *s, PknTrainer *t);
/* Registra na Pokédex do 3DS um Pokémon em claro (PK6/PK7), como capturado: os jogos não registram sozinhos o que aparece na caixa. */
void pkn_save_dex_register(PknSave *s, const PknTables *t, const uint8_t *mon);

int pkn_utf16_to_utf8(const uint8_t *p, int max, char *out, size_t n); /* para em 0 ou 0xFFFF; troca os símbolos ♂ ♀ particulares dos jogos pelos de verdade; devolve quantos caracteres leu */
