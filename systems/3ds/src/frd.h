#pragma once
/* A lista de amigos do console (serviço frd:u). */
#include "n3ds.h"

enum { FRD_NAME = 11 }; /* o nome de um console: até 10 letras e o zero */

void frd_request(Cpu *c, KObj *s, uint32_t *cmd);
void frd_tick(N3DS *n);                                /* chamado por uds_tick */
void frd_free(N3DS *n);
void frd_my_name(const N3DS *n, uint16_t out[FRD_NAME]); /* o nome deste console, que sai do jogo e do perfil */
int frd_count(const N3DS *n);
bool frd_is_friend(const N3DS *n, uint32_t principal);
