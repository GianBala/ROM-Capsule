/* Cenários de habilitação de fundo (DISPCNT) no meio do quadro, compartilhados pelo executor do mGBA e pelo do nosso motor. O fundo 0 (modo 0) é todo vermelho; o fundo 2 no
 * modo 4 (página 1) também; o pano de fundo é azul. Cada cenário tem o DISPCNT inicial e até quatro escritas em DISPCNT (linha, valor); linha de 160 a 999 quer dizer "no VBlank que antecede
 * o quadro de teste" e linha >= 1000, "no HBlank da linha (linha - 1000)", depois de ela já ter sido desenhada. Saída: uma letra por linha, R (fundo visível) ou B (pano de fundo). */
#ifndef BGEN_H
#define BGEN_H
#include <stdint.h>
typedef void (*bg_emit)(void *c, uint32_t a, int sz, uint32_t v);
typedef struct { const char *nome; uint16_t d0; int n; struct { int linha; uint16_t v; } w[4]; } BgCase;
static const BgCase BG[] = {
  {"modo 0, BG0 ligado o tempo todo", 0x0100, 0, {{0}}},
  {"modo 0, liga o BG0 na linha 15", 0x0000, 1, {{15, 0x0100}}},
  {"modo 0, liga o BG0 na linha 0", 0x0000, 1, {{0, 0x0100}}},
  {"modo 0, liga o BG0 no VBlank", 0x0000, 1, {{170, 0x0100}}},
  {"modo 0, desliga o BG0 na linha 15", 0x0100, 1, {{15, 0x0000}}},
  {"modo 0, desliga na 15 e liga na 17", 0x0100, 2, {{15, 0x0000}, {17, 0x0100}}},
  {"modo 0, desliga na 15 e liga na 30", 0x0100, 2, {{15, 0x0000}, {30, 0x0100}}},
  {"modo 0, liga na 15, desliga na 16, liga na 17", 0x0000, 3, {{15, 0x0100}, {16, 0x0000}, {17, 0x0100}}},
  {"modo 0, liga na 15 e desliga na 16", 0x0000, 2, {{15, 0x0100}, {16, 0x0000}}},
  {"modo 0, liga na 15 e desliga na 18", 0x0000, 2, {{15, 0x0100}, {18, 0x0000}}},
  {"modo 0, liga na 15, desliga na 19, liga na 40", 0x0000, 3, {{15, 0x0100}, {19, 0x0000}, {40, 0x0100}}},
  {"modo 0, liga o BG0 na linha 100", 0x0000, 1, {{100, 0x0100}}},
  {"modo 0, liga o BG0 na linha 158", 0x0000, 1, {{158, 0x0100}}},
  {"modo 0, liga o BG0 na linha 159", 0x0000, 1, {{159, 0x0100}}},
  {"modo 0, desliga na VBlank", 0x0100, 1, {{170, 0x0000}}},
  {"modo 0, liga o BG0 no HBlank da linha 15", 0x0000, 1, {{1015, 0x0100}}},
  {"modo 0, desliga o BG0 no HBlank da linha 15", 0x0100, 1, {{1015, 0x0000}}},
  {"modo 0, desliga na 15 e liga no HBlank da 16", 0x0100, 2, {{15, 0x0000}, {1016, 0x0100}}},
  {"modo 0, desliga na 15 e liga na 16", 0x0100, 2, {{15, 0x0000}, {16, 0x0100}}},
  {"modo 0, desliga na 15 e liga no HBlank da 15", 0x0100, 2, {{15, 0x0000}, {1015, 0x0100}}},
  {"modo 0, liga o BG0 no HBlank da linha 0", 0x0000, 1, {{1000, 0x0100}}},
  {"modo 4, BG2 ligado o tempo todo", 0x0414, 0, {{0}}},
  {"modo 4, liga o BG2 na linha 15", 0x0014, 1, {{15, 0x0414}}},
  {"modo 4, liga o BG2 no VBlank", 0x0014, 1, {{170, 0x0414}}},
  {"modo 4, desliga o BG2 na linha 15", 0x0414, 1, {{15, 0x0014}}},
  {"modo 4, desliga na 15 e liga na 17", 0x0414, 2, {{15, 0x0014}, {17, 0x0414}}},
  {"modo 4, liga na 15, desliga na 16, liga na 17", 0x0014, 3, {{15, 0x0414}, {16, 0x0014}, {17, 0x0414}}},
};
#define BG_N ((int)(sizeof BG / sizeof *BG))
static void bg_setup(bg_emit E, void *c, uint16_t d0) {
  E(c, 0x05000000, 2, 0x7C00); E(c, 0x05000002, 2, 0x001F);        /* cor 0 azul (pano de fundo), cor 1 vermelha */
  for (int i = 0; i < 8; i++) E(c, 0x06000000 + 4 * i, 4, 0x11111111); /* tile 0: tudo cor 1 */
  for (int i = 0; i < 0x400; i++) E(c, 0x06004000 + 4 * i, 4, 0);       /* mapa do bloco 8: tile 0 */
  for (int i = 0; i < 9600; i++) E(c, 0x0600A000 + 4 * i, 4, 0x01010101); /* modo 4, página 1: tudo cor 1 (a página 0 fica com o tile e o mapa do fundo 0) */
  E(c, 0x04000008, 2, 0x0800);                                      /* BG0CNT: tiles em 0, mapa no bloco 8 */
  E(c, 0x04000020, 2, 0x100); E(c, 0x04000022, 2, 0); E(c, 0x04000024, 2, 0); E(c, 0x04000026, 2, 0x100); /* BG2: matriz identidade (o ponto de referência anda 0x100 por linha) */
  E(c, 0x04000028, 4, 0); E(c, 0x0400002C, 4, 0);
  E(c, 0x04000000, 2, d0);
}
#endif
