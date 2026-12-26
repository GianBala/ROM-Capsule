#pragma once
/* Um Pokémon: abrir e fechar os formatos das gerações 1 e 2 (56 bytes, sem cifra: pkmgb.h), 3 (80 bytes), 4 e 5 (136) e 6/7 (232) e converter de uma para a outra, com as regras do Pal Park (3 para 4), do Poké
 * Transfer (4 para 5) e do Poké Transporter (5 para 6 ou 7). Fontes e o que foi conferido nos jogos: docs/levantamento-conexao-3ds-2026-12-24.md, seções 3.1, 3.4 e 3.6.
 *
 * Entre as gerações 1 e 2 valem as regras da Time Capsule (seção 3.7).
 *
 * "Em claro" = decifrado e com as partes na ordem. No de GBA o cabeçalho tem 32 bytes e as quatro partes de 12 vêm a seguir (crescimento, golpes, esforço, resto). */
#include <stddef.h>
#include <stdint.h>

#include "pkmrom.h"
#include "pkmsave.h"

#define PKN_MON3 80
#define PKN_MON5 136 /* o da geração 4 tem o mesmo tamanho, a mesma cifra e quase os mesmos campos */
#define PKN_MON67 232

int pkn_mon5_open(const uint8_t enc[PKN_MON5], uint8_t out[PKN_MON5]);     /* 1 = tem um Pokémon e a soma bate; 0 = vazio; -1 = dados estragados */
void pkn_mon5_empty(uint8_t enc[PKN_MON5]);                                /* a vaga vazia como o jogo a grava */
int pkn_mon67_open(const uint8_t enc[PKN_MON67], uint8_t out[PKN_MON67]);  /* o mesmo, no 3DS */
void pkn_mon67_seal(const uint8_t mon[PKN_MON67], uint8_t enc[PKN_MON67]); /* calcula a soma, embaralha e cifra */
void pkn_mon67_empty(uint8_t enc[PKN_MON67]);                              /* a vaga vazia: cifrada, senão o jogo mostra um ovo no lugar */

/* os mesmos, escolhidos pela geração do jogo */
int pkn_mon_open(PknGroup g, const uint8_t *enc, uint8_t *out);
void pkn_mon_seal(PknGroup g, const uint8_t *mon, uint8_t *enc);
void pkn_mon_empty(PknGroup g, uint8_t *enc);

/* Onde ele foi encontrado: sem registro; num lugar deste jogo; em outra região (o número é da tabela de outro jogo, ou ele chegou por transferência); presente, troca com um personagem e evento */
enum { PKN_MET_NONE = 0, PKN_MET_PLACE, PKN_MET_REGION, PKN_MET_GIFT, PKN_MET_TRADE, PKN_MET_EVENT };
enum { PKN_REGION_NONE = 0, PKN_KANTO, PKN_JOHTO, PKN_HOENN, PKN_SINNOH, PKN_UNOVA, PKN_KALOS, PKN_ALOLA };
int pkn_region(int origin); /* a região do jogo de origem */
/* O que a tela mostra de um Pokémon, de todos os formatos */
typedef struct {
  int species, form, gender; /* 0 macho, 1 fêmea, 2 sem gênero */
  int level, item, lang, egg, shiny, nicknamed, ability, nature; /* habilidade e natureza: -1 = a geração não tem */
  int stats[6];   /* PS, ataque, defesa, velocidade, ataque e defesa especiais, calculados como o jogo faz ao tirar o Pokémon da caixa; na geração 1 os dois especiais são um só */
  int iv[6], ev[6]; /* na mesma ordem; nas gerações 1 e 2, os DVs (0 a 15) e o esforço (0 a 65535) */
  int types[2];   /* PKN_TYPE_*; quem tem um só repete */
  int moves[4], pp[4], move_type[4]; /* golpe 0 = nenhum */
  int friendship; /* com quem está com ele agora; -1 na geração 1, que não guarda */
  int pokerus;    /* o byte do Pokérus: 0 = nunca teve */
  int ball;       /* a Poké Ball da captura, como número de item do jogo; 0 = o jogo não guarda (gerações 1 e 2) */
  int origin;     /* o jogo de origem, na numeração que vale da geração 3 em diante; 0 = não guarda */
  int met, place; /* PKN_MET_*, e o número do lugar na tabela do jogo (pkn_view_text não: pkn_view_place) */
  int met_level, met_date[3], hatched; /* o nível, o dia, o mês e o ano do encontro (0 = não há); nasceu de um ovo. No ovo que ainda não chocou, onde e quando ele foi recebido */
  int hatch;      /* o ovo: quantas voltas de uns 256 passos faltam para chocar */
  int memories;   /* 3DS: fitas de concurso e da Battle Tower que viraram contagem */
  uint32_t exp;
  char name[40], ot[40];
} PknMonInfo;
void pkn_mon_types(const PknTables *t, PknMonInfo *o); /* os tipos dele e os dos golpes, com a espécie, a forma e os golpes já preenchidos */
void pkn_mon_info(const uint8_t *mon, const PknTables *t, PknMonInfo *o); /* mon em claro; t = as tabelas do jogo em que ele está */

typedef struct { int year, month, day; } PknDate; /* a data da chegada, gravada nele como a do encontro */
/* A Time Capsule, nos dois sentidos: quem evolui por troca chega evoluído */
int pkn_convert_1_to_2(const uint8_t *mon, const PknTables *src, const PknTables *dst, uint8_t *out);
int pkn_convert_2_to_1(const uint8_t *mon, const PknTables *src, const PknTables *dst, uint8_t *out);
/* Da geração 2 para a 3, que nenhum jogo faz: as regras são nossas (seção 3.12). O item que existe lá vai junto; o que não existe quem chama devolve. */
int pkn_convert_2_to_3(const uint8_t *mon, const PknTables *src, const PknTables *dst, uint8_t out[PKN_MON3]);
int pkn_item_2_to_3(int item); /* 0 = não existe lá */
/* A experiência em que um nível começa, nas seis curvas, e o nível de uma experiência */
long pkn_level_exp(int curve, long level);
int pkn_level(int curve, uint32_t exp);
/* Do Virtual Console para a geração 7 (seção 3.8). O que estes jogos não têm nasce aqui: a natureza sai da experiência, e o que era sorteado sai de uma conta sobre o próprio Pokémon, então
 * refazer a transferência não dá outro resultado. */
int pkn_convert_vc_to_7(const uint8_t *mon, const PknTables *src, const PknTables *dst, const PknTrainer *to, PknDate today, uint8_t out[PKN_MON67]);
/* As duas travessias seguintes; as mesmas convenções da de baixo */
int pkn_convert_3_to_4(const uint8_t mon[PKN_MON3], const PknTables *src, const PknTables *dst, PknDate today, uint8_t out[PKN_MON5]);
int pkn_convert_4_to_5(const uint8_t mon[PKN_MON5], const PknTables *src, const PknTables *dst, PknDate today, uint8_t out[PKN_MON5]);
/* Da geração 6 para a 7, como pelo Pokémon Bank: só de ida, e sem o item */
int pkn_convert_6_to_7(const uint8_t mon[PKN_MON67], const PknTables *src, const PknTables *dst, const PknTrainer *to, uint8_t out[PKN_MON67]);
/* Para outro jogo da mesma geração: o Pokémon só muda de lugar. Nada muda nele até a geração 5; no 3DS, que guarda quem está com ele agora, isso passa a ser o treinador que recebe. */
int pkn_convert_same(PknGroup g, const uint8_t *mon, const PknTables *dst, const PknTrainer *to, uint8_t *out);
int pkn_is_z_crystal(int item); /* geração 7: o cristal que ele segura é uma cópia; o de verdade nunca sai da mochila */
/* Converte (mon e out em claro). `src` são as tabelas do jogo de DS, `dst` as do de 3DS e `to` o treinador que recebe. 0 ok, -1 se algum dado não existe no destino. */
int pkn_convert_5_to_67(const uint8_t mon[PKN_MON5], const PknTables *src, const PknTables *dst, const PknTrainer *to, uint8_t out[PKN_MON67]);
