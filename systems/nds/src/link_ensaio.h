#pragma once
/* F0.7 do plano da conexão do DS (docs/plano-conexao-ds-2026-11-17.md): medida do custo do lockstep entre dois processos do DS.
 *
 * Só existe nos executáveis compilados com -DDS_LINK_ENSAIO (o build de produção não a vê e não muda em nada). Só troca mensagens de tempo (HELLO, TIME): nenhum quadro de
 * Wi-Fi. Cada processo publica o seu tempo a cada W/2 e nunca passa de "tempo do par + W", a mesma regra do GBA (systems/gba/src/serial.c). O tempo é o do motor: ciclos do ARM9.
 *
 * Duas camadas de transporte: sem mais nada, o common/src/link.c (sem alterá-lo); com -DENSAIO_DSLINK, o dslink.c (systems/nds/src), o link próprio do DS.
 * Duas estratégias de leitura do socket: a de sempre (a cada W/4, como o GBA) e a PREGUIÇOSA (POKE_ENSAIO_LAZY=1): só lê quando o alvo da fatia passaria do limite do par que já
 * se conhece. É segura no lockstep: toda mensagem ainda não lida foi mandada depois da última que se leu, então o instante em que ela vale é pelo menos 2W depois do último tempo
 * conhecido do par, e o limite (tempo do par + W) impede de chegar lá sem ler antes. */
#ifdef DS_LINK_ENSAIO
#include <stdbool.h>
#include <stdint.h>

#ifdef ENSAIO_DSLINK
#include "dslink.h"
typedef DsLink EnsLink;
#else
#include "link.h"
typedef Link EnsLink;
#endif
#include "nds.h"

typedef struct {
  EnsLink l;
  bool lazy;
  uint64_t polled;                              /* tempo do link da última leitura do socket (estratégia de sempre) */
  uint64_t nsent, npoll, nwait, nblocked;       /* mensagens de tempo enviadas, leituras do socket, esperas do laço, fatias recusadas por estar no limite do par */
} Ensaio;

bool ensaio_init(NDS *n, Ensaio *e, uint64_t window, const char *sock, int profile);
int64_t ensaio_limit(NDS *n, int64_t target);   /* chamada por run_slice: o alvo da fatia limitado ao tempo do par + W (<= now = bloqueado: n->link_waiting) */
void ensaio_wait(NDS *n);                       /* o laço sem janela, com n->link_waiting: avisa o tempo e espera um instante o par */
bool ensaio_wait_peer(NDS *n, unsigned max_ms); /* antes do primeiro quadro: espera o par conectar (relógio real) */
double ensaio_now_ms(void);
void ensaio_report(NDS *n, int frames, double wall_ms);
#endif
