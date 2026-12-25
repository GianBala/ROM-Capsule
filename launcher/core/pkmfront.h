#pragma once
/* O desenho de frente de cada Pokémon, lido da ROM do próprio jogo na hora: o da batalha no Game Boy, no GBA e no DS, o da ficha no Omega Ruby, no Alpha Sapphire e na geração 7, e o
 * modelo 3D desenhado aqui no X e no Y, que não guardam desenho nenhum. Os desenhos do 3DS que o próprio jogo corta na borda do quadro, e os ovos, também saem do modelo. A ROM só fica aberta durante cada leitura, e pkn_front_draw pode ser chamada de várias threads ao mesmo tempo.
 * Onde cada coisa fica: docs/levantamento-conexao-3ds-2026-12-24.md, seção 3.9. */
#include "pkmmodel.h"
#include "pkmview.h"

typedef struct {
  PknGroup group;
  PknIndex img;           /* os desenhos: todas as espécies; no GBA, 440 desenhos, 440 paletas e 440 paletas brilhantes */
  PknIndex other;         /* geração 4: as outras formas e os ovos */
  PknIndex model;         /* 3DS: os modelos 3D */
  uint8_t *forms; int nforms; /* 3DS: por espécie, o primeiro modelo, quantos são e as marcas (2 = a fêmea é outra, 4 = tem formas) */
  int gb;                 /* Game Boy: qual dos jogos, para os acertos do recorte */
} PknFront;

int pkn_front_load(PknRom *r, PknFront *f); /* 0 ok; -1 se a ROM não tem o que se espera (a tela fica com os ícones) */
void pkn_front_free(PknFront *f);
int pkn_front_slow(const PknFront *f); /* 3DS: parte dos desenhos (no X e no Y, todos) vem do modelo 3D e leva dezenas de milissegundos */

/* O desenho, justo (sem margem transparente). `size` é o maior lado do que sai de um modelo 3D; os outros vêm no tamanho em que estão na ROM. 0 ok, -1 se não há. */
int pkn_front_draw(const PknFront *f, const PknView *v, const PknMonInfo *m, int size, PknImg *out);
