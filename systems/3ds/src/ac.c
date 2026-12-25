/* ac:u, a ligação do console com a internet. O projeto não usa rede (NF-08): a "internet" é a sala das janelas abertas neste computador, com os servidores de nex.c e http.c. Sem ponto
 * de encontro (n->ident vazia) a resposta é a de um console com a rede sem fio desligada. O jogo não consulta o estado antes: pede a ligação, espera o evento e só então lê o resultado.
 * Sem o evento, X, Y, Omega Ruby e Alpha Sapphire ficavam para sempre em "Connecting to the Internet".
 * Números e formato dos comandos: lidos no código do Pokémon X e conferidos com o Azahar, usado só como referência de comportamento. */
#include <string.h>

#include "ac.h"
#include "svcutil.h"

#define RES_OK 0u
#define ERR_OFFLINE 0xE0A09D2Eu /* módulo AC, 302, estado inválido: não há ligação */
enum { CONFIG_SIZE = 0x200, STATUS_ONLINE = 3, WIFI_ON = 1 };

/* O evento chega como handle copiado: descritor em cmd[3], handle em cmd[4]. O jogo pode fechá-lo depois, e aqui ele não é guardado. */
static void done(N3DS *n, const uint32_t *cmd) {
  KObj *e = kobj_get(n, cmd[4], KT_EVENT);
  if (e) kobj_signal(n, e);
}

void ac_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16, out = cmd[65];
  (void)s;
  bool on = n->ident.set;
  switch (id) {
  case 0x0001: { /* CreateDefaultConfig */
    static const uint8_t none[CONFIG_SIZE];
    if (out) sys_write(n, out, none, sizeof none);
    reply(cmd, id, 1, 2, RES_OK); cmd[2] = (uint32_t)sizeof none << 14 | 2; cmd[3] = out;
    return;
  }
  case 0x0004: case 0x0008: done(n, cmd); reply(cmd, id, 1, 0, RES_OK); return; /* ConnectAsync, CloseAsync */
  case 0x0005: case 0x0007: reply(cmd, id, 1, 0, on ? RES_OK : ERR_OFFLINE); return; /* GetConnectResult, CancelConnectAsync */
  case 0x000C: reply(cmd, id, 2, 0, RES_OK); cmd[2] = on ? STATUS_ONLINE : 0; return;               /* GetStatus */
  case 0x000D: case 0x003E: reply(cmd, id, 2, 0, RES_OK); cmd[2] = on ? WIFI_ON : 0; return;        /* GetWifiStatus, IsConnected */
  case 0x0027: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;                                    /* GetInfraPriority */
  default: reply(cmd, id, 1, 0, RES_OK); return; /* o resto só ajusta o pedido de ligação */
  }
}
