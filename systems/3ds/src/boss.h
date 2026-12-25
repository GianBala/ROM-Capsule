#pragma once
/* O SpotPass (serviço boss:U): tarefas que baixam arquivos da internet para o jogo. Aqui nada sai para a rede. */
#include "n3ds.h"

void boss_request(Cpu *c, KObj *s, uint32_t *cmd);
void boss_free(N3DS *n);
