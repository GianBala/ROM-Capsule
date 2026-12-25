#pragma once
/* O que a tela da transferência mostra e que vem da ROM do usuário, na hora: o ícone de cada Pokémon como aparece na caixa do jogo (no Game Boy, que não tem ícone por espécie, o desenho de frente) e os nomes de espécies, itens, habilidades e
 * naturezas (no idioma da ROM de GBA ou DS; em inglês no 3DS). Nada disso é gravado em disco. Onde cada coisa fica: docs/levantamento-conexao-3ds-2026-12-24.md, seções 3.4 e 3.6. */
#include "pkmconv.h"
#include "pkmrom.h"

enum { PKN_TXT_SPECIES = 0, PKN_TXT_ITEM, PKN_TXT_ABILITY, PKN_TXT_NATURE, PKN_TXT_MOVE, PKN_TXT_PLACE, PKN_TXT_PLACE2, PKN_TXT_PLACE3, PKN_TXT_PLACE4, PKN_TXTS }; /* PLACE: os lugares do jogo; os outros três, as trocas e regiões, os eventos e as pessoas (pkn_view_place escolhe) */
#define PKN_TXT_MAX 48
typedef struct {
  PknGroup group;
  PknPack icons; int first;          /* DS: o primeiro dos arquivos de imagem */
  int nspecies;
  uint8_t pal[800]; uint16_t color[48]; /* GBA e DS: a paleta de cada ícone (na geração 5, macho no meio-byte de baixo e fêmea no de cima) e as três paletas */
  uint16_t internal[387];            /* GBA: os ícones estão pelo número interno */
  uint16_t (*icon)[2];               /* 3DS: o arquivo do macho e o da fêmea */
  uint16_t *form; uint16_t form_first[1024]; uint8_t form_count[1024]; /* 3DS: o arquivo de cada forma; DS: a posição entre os ícones das formas */
  uint32_t gb[4];                    /* Game Boy: onde começam na ROM os endereços dos desenhos, as cores, os endereços do Unown e o ovo */
  PknPack items; uint16_t (*item)[2]; int nitem; /* os ícones dos itens (nada no Game Boy, no Ruby e no Sapphire, que não os têm) e, por item, o arquivo da imagem e o da paleta */
  char (*txt[PKN_TXTS])[PKN_TXT_MAX]; int ntxt[PKN_TXTS];
} PknView;

int pkn_view_load(PknRom *r, const PknTables *t, PknView *v, char *err, size_t errn); /* 0 ok; -1 com err preenchido */
void pkn_view_free(PknView *v);
const char *pkn_view_text(const PknView *v, int kind, int i); /* "" se não existe */

int pkn_view_place(const PknView *v, int place, char *out, size_t n); /* o nome do lugar de encontro; -1 se a ROM não tem */

#define PKN_ITEM_W 32
int pkn_view_item(const PknView *v, int item, uint8_t rgba[PKN_ITEM_W * PKN_ITEM_W * 4]); /* 32 x 32, com o ícone no meio; -1 se não há */
#define PKN_ICON_W 64
#define PKN_ICON_H 56
/* Desenha o ícone em RGBA de w x h (56 x 56 no Game Boy, 32 x 32 no GBA e no DS, 40 x 30 no 3DS), sem espaço entre as linhas. 0 ok, -1 se não há ícone. */
int pkn_view_icon(const PknView *v, const PknMonInfo *m, uint8_t rgba[PKN_ICON_W * PKN_ICON_H * 4], int *w, int *h);
