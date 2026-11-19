/* Captura do estado de vídeo de um quadro do GBA, só para a validação contra a referência (docs/validacao-de-jogo/README.md, estratégia E3: injeção de estado).
 * NÃO faz parte do produto: sem -DPOKE_STATECAP os ganchos viram nada. Com a opção, POKE_STATECAP=PASTA|F1,F2,... grava, para cada quadro F da lista (contado nas
 * linhas 0), PASTA/cap_F.state: os registradores de vídeo (0x04000000 a 0x04000057), a paleta, a VRAM e a OAM no começo do quadro, quantos bytes de cada um mudaram durante
 * ele (quadro "limpo" = nada mudou: dá para refazê-lo só com o estado do começo) e a imagem que o nosso motor desenhou. O replay_gba_mgba.c põe o mesmo estado no mGBA e compara. */
#ifndef STATECAP_H
#define STATECAP_H

#include "gba.h"

#ifdef POKE_STATECAP
void statecap_frame_start(GBA *g);
void statecap_frame_end(GBA *g);
#define STATECAP_START(g) statecap_frame_start(g)
#define STATECAP_END(g) statecap_frame_end(g)
#else
#define STATECAP_START(g) ((void)0)
#define STATECAP_END(g) ((void)0)
#endif

#endif
