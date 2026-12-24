#pragma once
/* A assinatura dos saves de Sun, Moon, Ultra Sun e Ultra Moon. O jogo recusa o save sem ela, então quem grava precisa refazê-la. A chave vem da ROM do usuário (PknTables), nunca do
 * repositório. O formato foi medido nos saves gravados pelos próprios jogos (docs/levantamento-conexao-3ds-2026-12-24.md, seção 3.3): SHA-256 da tabela de blocos, seguido de um bloco
 * de 96 bytes cifrado com AES-128 (chave derivada da chave pública e do SHA-256) e elevado ao expoente privado. */
#include <stddef.h>
#include <stdint.h>

#include "pkmrom.h"

/* `table` é a tabela de blocos com o cabeçalho, já com as somas novas; escreve os 128 bytes da assinatura. 0 ok, -1 se as tabelas não têm a chave. */
int pkn_sign_save7(const PknTables *t, const uint8_t *table, size_t n, uint8_t out[128]);

void pkn_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]); /* para os testes (vetor do FIPS 197) */
void pkn_modexp768(const uint8_t base[96], const uint8_t exp[96], const uint8_t mod[96], uint8_t out[96]);
