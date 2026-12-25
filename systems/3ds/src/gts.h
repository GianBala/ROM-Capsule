#pragma once
/* O depósito do GTS: um arquivo por geração, comum a todos os jogos e perfis deste usuário, para um Pokémon deixado por um jogo ser achado por outro depois, mesmo com uma janela só.
 * Cada operação abre o arquivo com uma trava, mexe na cópia em memória e a troca de uma vez (gts_commit): uma queda no meio deixa o estado anterior inteiro. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { GTS_RECORDS = 512, GTS_INDEX = 256, GTS_POKE = 512, GTS_CARDS_EACH = 8 };
enum { GTS_DEPOSIT = 1, GTS_CARD }; /* um Pokémon; a ficha de um treinador */

typedef struct {
  uint32_t kind, owner, version, traded, period, type;
  uint64_t id, password, when, traded_when; /* a senha é do dono: com ela o jogo retira o que deixou */
  uint32_t index_len, poke_len, other_index_len, other_len;
  uint8_t index[GTS_INDEX], poke[GTS_POKE];             /* o que o dono deixou (numa ficha, ela está em poke) */
  uint8_t other_index[GTS_INDEX], other[GTS_POKE];      /* o que veio na troca, enquanto o dono não busca */
} GtsRec;
typedef struct { uint32_t magic, size, count, pad; uint64_t next; GtsRec rec[GTS_RECORDS]; } GtsData;
typedef struct { GtsData *d, *memory; char path[600]; int lock; } Gts;

bool gts_begin(Gts *g, const char *path, GtsData *memory); /* path vazio: usa memory (nada vai para o disco) */
bool gts_commit(Gts *g);                                   /* grava; false = não gravou, e nada mudou no disco */
void gts_end(Gts *g);
GtsRec *gts_add(Gts *g);                                   /* NULL = cheio; já vem com id novo */
void gts_remove(Gts *g, GtsRec *r);
GtsRec *gts_by_id(Gts *g, uint64_t id);
bool gts_default_path(char *out, size_t n, const char *gen); /* na pasta de dados do usuário, que é criada */
