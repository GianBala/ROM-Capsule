/* Captura do estado de vídeo de um quadro do DS, só para a validação contra a referência (docs/validacao-de-jogo/README.md, estratégia E3: injeção de estado).
 * NÃO faz parte do produto: sem -DPOKE_STATECAP os ganchos viram nada. Com a opção, POKE_STATECAP=PASTA|F1,F2,... grava, para cada quadro F da lista (contado em linhas 0),
 * PASTA/cap_F.state: o estado no começo do quadro (registradores dos dois motores 2D, VRAM, paleta, OAM, VRAMCNT, POWCNT1, DISPCAPCNT), quantos bytes de cada região
 * mudaram durante o quadro (quadro "limpo" = nada mudou: dá para refazê-lo só com o estado do começo) e a imagem que o nosso motor desenhou (as duas telas, RGB, na ordem
 * em que aparecem). O replay_ds_mel.cpp põe o mesmo estado no melonDS, roda um quadro e compara. */
#ifndef STATECAP_H
#define STATECAP_H

#include "nds.h"

#ifdef POKE_STATECAP
void statecap_init(void);
void statecap_frame_start(NDS *n);
void statecap_frame_end(NDS *n);
#define STATECAP_INIT() statecap_init()
#define STATECAP_START(n) statecap_frame_start(n)
#define STATECAP_END(n) statecap_frame_end(n)
#else
#define STATECAP_INIT() ((void)0)
#define STATECAP_START(n) ((void)0)
#define STATECAP_END(n) ((void)0)
#endif

#endif
