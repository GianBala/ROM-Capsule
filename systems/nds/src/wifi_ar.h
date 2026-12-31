#pragma once
#include "nds.h"

/* O "ar" do Wi-Fi do DS sobre o dslink (docs/plano-conexao-ds-2026-11-17.md, seções 4.3 e 4.4; ficha do chip, seção 4). O chip (wifi.c, wifi_mac.c) só conhece o callback de saída
 * e a função de entrada do ar; este arquivo liga os dois ao link entre as janelas e põe o lockstep no laço do motor.
 *
 * Mensagens do aparelho (a partir de DSLINK_DATA): WIFI_TX leva um quadro transmitido (t = t0 em tempo do link, a = canal | taxa << 8 | tipo << 16 | preâmbulo << 24, b = duração no ar em µs,
 * c = comprimento do quadro, carga = os bytes do quadro sem o cabeçalho de hardware); WIFI_MAC leva o endereço MAC do aparelho, uma vez, logo depois da conexão (a = bytes 0 a 3, b = bytes 4 e 5).
 * Duas janelas com o mesmo MAC (o mesmo perfil) se recusam: o jogo não distinguiria os aparelhos.
 *
 * IR_TX leva um quadro do infravermelho do cartucho (HeartGold, SoulSilver, Black, White, Black 2 e White 2; c = comprimento, t = instante em que o jogo terminou de escrevê-lo, em tempo do link,
 * carga = os bytes como o jogo os escreveu). Os dois aparelhos estão sempre "de frente um para o outro". O quadro leva `comprimento * 5.818` ciclos no ar (115.200 bit/s) e nunca menos que 2W:
 * é o mesmo invariante do ar do Wi-Fi, que garante que quem recebe ainda não passou do instante em que o quadro passa a existir. */

enum { DSLINK_WIFI_TX = DSLINK_DATA, DSLINK_WIFI_MAC = DSLINK_DATA + 1, DSLINK_IR_TX = DSLINK_DATA + 2,
       DSLINK_WIFI_MP = DSLINK_DATA + 3,    /* só na LAN: um ciclo do pai (a e b como no WIFI_TX, do CMD; c = bytes do CMD | bytes do ACK << 16; carga = 4 bytes com a distância do ACK ao CMD, em ciclos, o CMD e o ACK) */
       DSLINK_WIFI_REP = DSLINK_DATA + 4 }; /* só na LAN: a resposta que o programa do filho deixou pronta (a = AID | taxa << 8; carga = o quadro) */

void nds_group_init(NDS *n, const char *gen, const char *game_name, uint64_t window, const char *sock, bool enable); /* o modo grupo (até 4 janelas, dsgroup.h): o que a casca usa; n->link vira o espelho */
void nds_link_enable(NDS *n, bool on);            /* liga ou desliga a conexão (no modo de sempre, dslink_enable; no grupo, dsgroup_enable e o espelho) */
void nds_link_set_paused(NDS *n, bool paused);    /* menu aberto: os outros esperam e não contam o tempo limite */
bool nds_link_up(const NDS *n);                   /* tem alguém no grupo (ou o par conectado) */
bool nds_link_wait_peers(NDS *n, int count, unsigned max_ms); /* espera até `count` janelas no grupo (relógio real) */
void nds_link_init(NDS *n, const char *gen, const char *game_name, uint64_t window, const char *sock, bool enable);   /* depois de cada carga do motor: liga o ar ao link; window = W em ciclos do ARM9; enable = ligar a conexão */
void nds_link_close(NDS *n);                                                                         /* antes de liberar o motor: solta a conexão */
int64_t nds_link_limit(NDS *n, int64_t target);   /* chamada por run_slice com a conexão ligada: o alvo da fatia limitado ao tempo do par + W (<= now = bloqueado: n->link_waiting) */
bool nds_lan_idle(NDS *n);                        /* pela rede local, enquanto a casca espera a hora do quadro: lê o que chegou (a hora de chegada conta); false = não há conversa, pode dormir direto */
void nds_link_wait(NDS *n);                       /* o laço, com n->link_waiting: avisa o tempo na hora e espera um instante o par */
bool nds_link_wait_peer(NDS *n, unsigned max_ms); /* sem janela, antes do primeiro quadro: espera o par conectar (relógio real) */
void nds_dl_start(NDS *n);                      /* --receber-download: a máquina fica parada e o cliente do Download Play (dlplay.c) trabalha no ar, no lugar do firmware */
void nds_link_poll(NDS *n);                       /* o laço da janela: lê o socket e entrega o que chegou */
