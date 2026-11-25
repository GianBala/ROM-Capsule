#pragma once
#include "nds.h"

/* O "ar" do Wi-Fi do DS sobre o dslink (docs/plano-conexao-ds-2026-11-17.md, seções 4.3 e 4.4; ficha do chip, seção 4). O chip (wifi.c, wifi_mac.c) só conhece o callback de saída
 * e a função de entrada do ar; este arquivo liga os dois ao link entre as janelas e põe o lockstep no laço do motor.
 *
 * Mensagens do aparelho (a partir de DSLINK_DATA): WIFI_TX leva um quadro transmitido (t = t0 em tempo do link, a = canal | taxa << 8 | tipo << 16 | preâmbulo << 24, b = duração no ar em µs,
 * c = comprimento do quadro, carga = os bytes do quadro sem o cabeçalho de hardware); WIFI_MAC leva o endereço MAC do aparelho, uma vez, logo depois da conexão (a = bytes 0 a 3, b = bytes 4 e 5).
 * Duas janelas com o mesmo MAC (o mesmo perfil) se recusam: o jogo não distinguiria os aparelhos. */

enum { DSLINK_WIFI_TX = DSLINK_DATA, DSLINK_WIFI_MAC = DSLINK_DATA + 1 };

void nds_link_init(NDS *n, const char *gen, const char *game_name, uint64_t window, const char *sock, bool enable);   /* depois de cada carga do motor: liga o ar ao link; window = W em ciclos do ARM9; enable = ligar a conexão */
void nds_link_close(NDS *n);                                                                         /* antes de liberar o motor: solta a conexão */
int64_t nds_link_limit(NDS *n, int64_t target);   /* chamada por run_slice com a conexão ligada: o alvo da fatia limitado ao tempo do par + W (<= now = bloqueado: n->link_waiting) */
void nds_link_wait(NDS *n);                       /* o laço, com n->link_waiting: avisa o tempo na hora e espera um instante o par */
bool nds_link_wait_peer(NDS *n, unsigned max_ms); /* sem janela, antes do primeiro quadro: espera o par conectar (relógio real) */
void nds_link_poll(NDS *n);                       /* o laço da janela: lê o socket e entrega o que chegou */
