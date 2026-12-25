#pragma once
/* A ligação do console com a internet (serviço ac:u), que aqui nunca existe. */
#include "n3ds.h"

void ac_request(Cpu *c, KObj *s, uint32_t *cmd);
