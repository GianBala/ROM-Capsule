#pragma once
/* O infravermelho do 3DS (serviço ir:USER) entre as janelas do mesmo PC, sobre o meio de air.h. */
#include "air.h"
#include "n3ds.h"

enum { IR_MSG_FIRST = 64 }; /* os tipos de mensagem a partir daqui são deste arquivo */

void ir_request(Cpu *c, KObj *s, uint32_t *cmd);
void ir_tick(N3DS *n);                                                    /* chamado por uds_tick, depois de receber as mensagens */
void ir_message(N3DS *n, int from, uint32_t type, const uint8_t *d, uint32_t len);
bool ir_with(const N3DS *n, int seat);                                    /* a janela desse lugar está do outro lado do infravermelho */
void ir_close(N3DS *n);                                                   /* a conexão entre janelas foi desligada */
void ir_free(N3DS *n);
