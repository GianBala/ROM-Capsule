#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Um armário em arquivo: registros do mesmo tamanho com um cabeçalho. shelf_begin abre com uma trava e traz tudo para a memória; só shelf_commit muda o arquivo, de uma vez. */
typedef struct { uint32_t magic, size, count, pad; uint64_t next; } ShelfHead; /* os registros vêm logo depois */
typedef struct { uint32_t magic, size, max; bool (*sane)(const void *rec); const char *what; size_t id_at; } ShelfKind; /* id_at: onde fica o número (64 bits) no registro */
typedef struct { ShelfHead *d; void *memory; char path[600]; int lock; const ShelfKind *kind; const void **from; uint32_t cap; } Shelf; /* from: de quem é a cópia, NULL = daqui (só com registros de outros computadores, depot.h) */
bool shelf_begin(Shelf *s, const ShelfKind *kind, const char *path, void *memory); /* path vazio: usa memory (nada vai para o disco) */
bool shelf_commit(Shelf *s);                               /* false = não gravou, e nada mudou no disco */
void shelf_end(Shelf *s);
void *shelf_at(Shelf *s, uint32_t i);
void *shelf_add(Shelf *s);                                 /* zerado, no fim; NULL = cheio */
void shelf_remove(Shelf *s, uint32_t i);
bool shelf_guests(Shelf *s, uint32_t n);                   /* abre lugar para n registros de outros: aparecem com os daqui, mas shelf_commit não os grava */
void *shelf_guest(Shelf *s, const void *from);
const void *shelf_guest_of(const Shelf *s, uint32_t i);    /* NULL = é daqui */
uint32_t shelf_own(const Shelf *s);                        /* quantos são daqui */
uint32_t shelf_dice(void);                                 /* o sorteio do sistema */

/* O depósito do GTS: um arquivo por geração, comum a todos os jogos e perfis deste usuário, para um Pokémon deixado por um jogo ser achado por outro depois, mesmo com uma janela só.
 * Cada operação abre o arquivo com uma trava, mexe na cópia em memória e a troca de uma vez (gts_commit): uma queda no meio deixa o estado anterior inteiro. */
enum { GTS_RECORDS = 512, GTS_INDEX = 256, GTS_POKE = 512, GTS_CARDS_EACH = 8 };
enum { GTS_DEPOSIT = 1, GTS_CARD }; /* um Pokémon; a ficha de um treinador */

typedef struct {
  uint32_t kind, owner, version, traded, period, type;
  uint64_t id, password, when, traded_when; /* a senha é do dono: com ela o jogo retira o que deixou */
  uint32_t index_len, poke_len, other_index_len, other_len;
  uint8_t index[GTS_INDEX], poke[GTS_POKE];             /* o que o dono deixou (numa ficha, ela está em poke) */
  uint8_t other_index[GTS_INDEX], other[GTS_POKE];      /* o que veio na troca, enquanto o dono não busca */
} GtsRec;
typedef struct { uint32_t magic, size, count, pad; uint64_t next; GtsRec rec[]; } GtsData;
typedef struct { GtsData *d; Shelf shelf; } Gts;

extern const ShelfKind GTS_KIND;
bool gts_begin(Gts *g, const char *path, GtsData *memory); /* path vazio: usa memory (nada vai para o disco) */
bool gts_commit(Gts *g);                                   /* grava; false = não gravou, e nada mudou no disco */
void gts_end(Gts *g);
GtsRec *gts_add(Gts *g);                                   /* NULL = cheio; já vem com id novo */
void gts_remove(Gts *g, GtsRec *r);
GtsRec *gts_by_id(Gts *g, uint64_t id);
bool gts_default_path(char *out, size_t n, const char *gen); /* na pasta de dados do usuário, que é criada */
bool gts_computer(char *out, size_t n);                    /* o número deste computador (32 letras e o zero), sorteado uma vez e guardado na mesma pasta */
