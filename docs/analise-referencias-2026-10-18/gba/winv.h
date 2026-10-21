/* Cenários da janela vertical (WIN0V), compartilhados pelo executor do mGBA e pelo do nosso motor. O fundo 0 é todo vermelho e o pano de fundo azul; a janela 0 cobre a
 * tela toda na horizontal e esconde o fundo 0 por dentro (WININ = 0), então uma linha DENTRO da janela é azul e uma FORA é vermelha. Cada cenário diz o WIN0V inicial, quantos
 * quadros rodar antes de escrever e, se houver, o WIN0V novo e a linha em que ele é escrito (durante o desenho da linha, antes do HBlank). Saída: uma letra por linha, I ou O. */
#ifndef WINV_H
#define WINV_H
#include <stdint.h>
typedef void (*wv_emit)(void *c, uint32_t a, int sz, uint32_t v);
typedef struct { const char *nome; uint16_t v0; int frames_antes; int linha; uint16_t v1; } WvCase;
static const WvCase WV[] = {
  {"estática (10,20)", 0x0A14, 3, -1, 0},
  {"estática (10,20), 1º quadro depois de ligar", 0x0A14, 0, -1, 0},
  {"troca na linha 15 para (30,40)", 0x0A14, 3, 15, 0x1E28},
  {"troca na linha 15 para (5,12), a janela já ligada", 0x0A14, 3, 15, 0x050C},
  {"troca na linha 50 para (60,70)", 0x0A14, 3, 50, 0x3C46},
  {"y1 > y2 (100,50), 1º quadro", 0x6432, 0, -1, 0},
  {"y1 > y2 (100,50), estado de regime", 0x6432, 3, -1, 0},
  {"y2 além da tela (140,200)", 0x8CC8, 3, -1, 0},
  {"y1 no VBlank (170,20)", 0xAA14, 3, -1, 0},
  {"y1 = y2 (30,30)", 0x1E1E, 3, -1, 0},
  {"troca na linha 15 para (0,0)", 0x0A14, 3, 15, 0x0000},
  {"troca na linha 15 para (0,160)", 0x0A14, 3, 15, 0x00A0},
};
#define WV_N ((int)(sizeof WV / sizeof *WV))
static void wv_setup(wv_emit E, void *c, uint16_t v0) {
  E(c, 0x05000000, 2, 0x7C00); E(c, 0x05000002, 2, 0x001F);      /* cor 0 azul (pano de fundo), cor 1 vermelha */
  for (int i = 0; i < 8; i++) E(c, 0x06000000 + 4 * i, 4, 0x11111111); /* tile 0: tudo cor 1 */
  for (int i = 0; i < 0x400; i++) E(c, 0x06004000 + 4 * i, 4, 0);       /* mapa do bloco 8: tile 0 */
  E(c, 0x04000008, 2, 0x0800);                                    /* BG0CNT: tiles em 0, mapa no bloco 8 */
  E(c, 0x04000040, 2, 0x00F0); E(c, 0x04000044, 2, v0);           /* WIN0H = 0..240, WIN0V */
  E(c, 0x04000048, 2, 0x0000); E(c, 0x0400004A, 2, 0x003F);       /* WININ = nada, WINOUT = tudo */
  E(c, 0x04000000, 2, 0x2100);                                    /* modo 0, BG0, janela 0 */
}
#endif
