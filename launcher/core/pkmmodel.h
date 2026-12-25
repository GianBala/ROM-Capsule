#pragma once
/* O X e o Y não guardam o desenho de frente de cada Pokémon: a ficha do jogo mostra o modelo 3D. Aqui o launcher lê esse modelo da ROM do usuário (malha, esqueleto, texturas, as
 * tabelas de luz e a animação de espera) e o desenha sozinho, na pose da ficha, sobre fundo transparente e com as bordas suavizadas. O formato foi medido nos arquivos da ROM e
 * conferido com o que o jogo manda para a GPU na ficha: docs/levantamento-conexao-3ds-2026-12-24.md, seção 3.9. Todo endereço lido do arquivo tem o limite conferido.
 * O Omega Ruby, o Alpha Sapphire e a geração 7 têm desenhos prontos, mas uns 90 por jogo cortados na borda do quadro: esses e os ovos também vêm daqui. */
#include "pkmrom.h"

typedef struct { uint8_t *px; int w, h, frame; } PknImg; /* RGBA, sem espaço entre as linhas; frame = o lado do quadro de onde o desenho foi recortado (0: veio de um modelo 3D, no tamanho pedido) */
void pkn_img_free(PknImg *g);

/* `model`, `tex` e `anim` são os arquivos do pacote já descomprimidos; `anim` pode estar vazio (o modelo sai na pose de repouso). O maior lado do desenho fica com `size` pontos, e a
 * imagem é justa: o modelo inteiro cabe, com o contorno. 0 ok, -1 se os dados não prestam. */
int pkn_model_draw(const PknBuf *model, const PknBuf *tex, const PknBuf *anim, int size, PknImg *out);
int pkn_model_moves(const PknBuf *anim); /* o pacote de animação tem a de espera? (as outras cores do Flabébé não têm: usam a da primeira) */
