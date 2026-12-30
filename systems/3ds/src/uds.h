#pragma once
/* A rede local do 3DS (serviço nwm::UDS) entre as janelas do mesmo PC, sobre o meio de air.h. */
#include "air.h"
#include "n3ds.h"

typedef struct Uds Uds;
/* quem é este console para os outros: cada jogo e perfil é um aparelho diferente, sempre o mesmo de uma vez para a outra */

void n3ds_set_identity(N3DS *n, const char *who);                 /* who: o jogo e o perfil; NULL = o console padrão (o do modo sem janela) */
uint64_t friend_code_of(uint32_t principal);
void n3ds_sha1(const void *data, uint32_t n, uint8_t out[20]);

bool n3ds_net_open(N3DS *n, const char *gen, const char *tag, const char *name, int profile); /* liga a conexão com as outras janelas */
void n3ds_net_close(N3DS *n);
Air *n3ds_air(N3DS *n);                                           /* NULL = desligada */
int n3ds_net_peers(N3DS *n);                                      /* quantas janelas estão na mesma rede que esta agora (0 = fora de uma rede) */
bool n3ds_net_wait(N3DS *n, bool paused_too);                     /* esta janela está adiantada em relação a uma da mesma rede (paused_too: também conta a que está no menu): não roda o próximo quadro ainda */
bool n3ds_net_near(N3DS *n, bool restart); /* sem janela: esta está adiantada em relação a um vizinho que está andando; restart = passa a contar daqui */
void n3ds_net_paused(N3DS *n, bool paused);
void n3ds_net_idle(N3DS *n);                                      /* com o jogo parado: mantém viva a conexão da rede local */

void uds_request(Cpu *c, KObj *s, uint32_t *cmd);
void uds_tick(N3DS *n);                                           /* a cada quadro de áudio (4,9 ms do console): recebe, entrega e responde o que estava esperando */
void uds_free(N3DS *n);
