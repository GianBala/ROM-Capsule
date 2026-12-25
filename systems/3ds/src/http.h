#pragma once
/* As páginas que os jogos buscam (serviço http:C), respondidas dentro do programa: nenhuma sai para a rede. */
#include "n3ds.h"

#define HTTP_HOST "10.0.0.2" /* o endereço dos outros serviços, que o jogo só usa para montar o nome da página */

void http_request(Cpu *c, KObj *s, uint32_t *cmd);
void http_free(N3DS *n);
