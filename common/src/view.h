#pragma once
/* Desenho da imagem na janela: filtro da ampliação e vsync. Comum a todos os motores (a conta de onde a imagem fica está em layout.h). */
#include <SDL.h>
#include <stdbool.h>

#include "settings.h"

typedef struct {
  SDL_Renderer *ren;
  SDL_Texture *pre[2];   /* ampliação inteira intermediária do "nítido suave", uma por tela */
  int pre_w[2], pre_h[2];
  bool targets;          /* o renderizador aceita texturas como alvo */
  int max_tex;           /* maior lado de textura que o renderizador aceita */
  bool vsync_on;         /* o vsync que o renderizador está usando agora */
  bool vsync_runtime;    /* dá para ligar e desligar o vsync com a janela aberta (SDL 2.0.18 ou mais novo) */
} View;

void view_init(View *v, SDL_Renderer *ren);
void view_free(View *v);
/* Copia src de tex para dst com o filtro escolhido. slot (0 ou 1) distingue as telas de um aparelho de duas: cada uma guarda a sua ampliação.
 * "Nítido suave": amplia com vizinho mais próximo até a escala inteira acima de dst/src e dali desce com filtro linear, para os pixels
 * não ficarem desiguais nem borrados; em escala inteira exata é igual ao nítido, e abaixo de 1x vira linear. */
void view_draw(View *v, int slot, SDL_Texture *tex, const SDL_Rect *src, const SDL_Rect *dst, FilterMode filter);
/* Liga ou desliga o vsync com a janela aberta. false se não der (SDL antigo ou renderizador sem vsync); nesse caso vale o que foi pedido na criação. */
bool view_set_vsync(View *v, bool on);
/* Renderizador criado já com o vsync pedido (SDL_RENDERER_PRESENTVSYNC), caindo para o sem vsync e depois para o de software se o driver recusar. */
SDL_Renderer *view_create_renderer(SDL_Window *win, bool vsync);
/* Taxa de atualização do monitor onde a janela está (60 se o SDL não souber). */
double view_refresh_hz(SDL_Window *win);
/* Escala da ampliação de src para dst (a maior das duas razões). */
double view_ratio(const SDL_Rect *src, const SDL_Rect *dst);
/* k usado pela ampliação intermediária do "nítido suave" para essa razão: 0 se não precisa (razão inteira ou abaixo de 1). */
int view_prescale(double ratio);
