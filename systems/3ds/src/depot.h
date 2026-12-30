#pragma once
/* Os armários (gts.h) quando os jogos estão em computadores diferentes: cada registro mora no arquivo de quem o criou, e os outros têm dele uma cópia só em memória, que some quando o dono sai.
 * Quem muda um registro alheio pede ao computador do dono, que confere, grava e responde: um Pokémon nunca fica em dois lugares nem se perde porque a conexão caiu. */
#include "gts.h"
#include "n3ds.h"

enum { DEP_MSG_FIRST = 160 }; /* os tipos de mensagem do meio (air.h) a partir daqui são deste arquivo */
enum { DEPOT_GTS, DEPOT_VIDEO, DEPOTS };
enum { DEAL_OK, DEAL_WAIT, DEAL_NO, DEAL_LOST }; /* feito; espere e tente de novo; o dono recusou; o dono não respondeu */

bool depot_open(N3DS *n, int which, Shelf *s);   /* o armário deste jogo, com as cópias dos outros no fim; termina com shelf_end */
bool depot_commit(N3DS *n, int which, Shelf *s); /* grava o que é daqui, avisa os outros e pede aos donos as mudanças nos deles (sem esperar) */
/* A troca do GTS com um depósito de outro computador. was: o depósito como estava; now: como fica. DEAL_OK vale uma vez. */
int depot_deal(N3DS *n, const Shelf *s, const GtsRec *was, const GtsRec *now);
const GtsRec *depot_held(N3DS *n, uint64_t id);  /* o depósito da troca em andamento, como estava antes dela */
void depot_undo(N3DS *n);                        /* a última troca feita não pôde ser guardada aqui: o dono a desfaz */
bool depot_waiting(const N3DS *n);               /* há uma troca à espera do dono? */
bool depot_even(const N3DS *n);                  /* nada por mandar nem por chegar (ensaios) */

extern bool depot_test_mute;                     /* ensaios: o dono grava o que lhe pedem e some sem responder */
void depot_debug(const N3DS *n);                 /* ensaios: escreve o estado */
void depot_tick(N3DS *n);
void depot_message(N3DS *n, int from, uint32_t type, const uint8_t *d, uint32_t len);
void depot_free(N3DS *n);
