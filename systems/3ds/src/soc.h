#pragma once
/* Os sockets do 3DS (serviço soc:U), sem rede nenhuma por trás: um datagrama vai para o servidor que mora dentro do programa (nex.h) ou para outra janela (air.h). */
#include "n3ds.h"

enum { SOC_DGRAM_MAX = 1500, SOC_MSG_FIRST = 128, SOC_MSG_UDP = SOC_MSG_FIRST, SOC_MSG_NEX }; /* os tipos de mensagem do meio a partir daqui são deste arquivo */
#define SOC_IP(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
#define SOC_SERVER_IP SOC_IP(10, 0, 0, 1) /* o servidor; as janelas são 10.0.1.1 a 10.0.1.4 */

void soc_request(Cpu *c, KObj *s, uint32_t *cmd);
void soc_tick(N3DS *n);                                      /* chamado por uds_tick */
void soc_message(N3DS *n, int from, uint32_t type, const uint8_t *d, uint32_t len); /* veio de outra janela */
void soc_free(N3DS *n);
uint32_t soc_my_ip(const N3DS *n);
bool soc_deliver(N3DS *n, uint16_t port, uint32_t from_ip, uint16_t from_port, const void *d, uint32_t len); /* chega um datagrama; false = ninguém escuta ali */
