#pragma once
/* Um Pokémon: abrir e fechar a cifra dos formatos das gerações 5 (136 bytes) e 6/7 (232 bytes) e converter da 5 para a 6 ou 7, com as regras do Poké Transporter. Fontes e o que foi
 * conferido nos jogos: docs/levantamento-conexao-3ds-2026-12-24.md, seções 3.1 e 3.4. */
#include <stddef.h>
#include <stdint.h>

#include "pkmrom.h"
#include "pkmsave.h"

#define PKN_MON5 136
#define PKN_MON67 232

int pkn_mon5_open(const uint8_t enc[PKN_MON5], uint8_t out[PKN_MON5]);     /* 1 = tem um Pokémon e a soma bate; 0 = vazio; -1 = dados estragados */
void pkn_mon5_empty(uint8_t enc[PKN_MON5]);                                /* a vaga vazia como o jogo a grava */
int pkn_mon67_open(const uint8_t enc[PKN_MON67], uint8_t out[PKN_MON67]);  /* o mesmo, no 3DS */
void pkn_mon67_seal(const uint8_t mon[PKN_MON67], uint8_t enc[PKN_MON67]); /* calcula a soma, embaralha e cifra */

/* O que a tela mostra de um Pokémon, dos dois formatos */
typedef struct {
  int species, form, gender; /* 0 macho, 1 fêmea, 2 sem gênero */
  int level, item, lang, egg, shiny, nicknamed, ability, nature;
  char name[40], ot[40];
} PknMonInfo;
void pkn_mon_info(const uint8_t *mon, int size, const PknTables *t, PknMonInfo *o); /* mon em claro; t = as tabelas do jogo em que ele está */

/* Converte (mon e out em claro). `src` são as tabelas do jogo de DS, `dst` as do de 3DS e `to` o treinador que recebe. 0 ok, -1 se algum dado não existe no destino. */
int pkn_convert_5_to_67(const uint8_t mon[PKN_MON5], const PknTables *src, const PknTables *dst, const PknTrainer *to, uint8_t out[PKN_MON67]);
