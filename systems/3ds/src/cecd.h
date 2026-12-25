#pragma once
/* StreetPass (serviço cecd:u): as caixas de mensagens de cada jogo, guardadas com o save, e a entrega entre as janelas do mesmo PC. */
#include "n3ds.h"

enum { CEC_MSG_FIRST = 96 }; /* os tipos de mensagem do meio (air.h) a partir daqui são deste arquivo */

void cecd_request(Cpu *c, KObj *s, uint32_t *cmd);
void cecd_tick(N3DS *n);                                                      /* chamado por uds_tick */
void cecd_message(N3DS *n, int from, uint32_t type, const uint8_t *d, uint32_t len);
void cecd_free(N3DS *n);
