#pragma once
/* Desenho da imagem na janela: filtro da ampliação. Comum a todos os motores (a conta de onde a imagem fica está em layout.h). */
#include <SDL.h>
#include <stdbool.h>

#include "settings.h"

typedef struct {
  SDL_Renderer *ren;
  SDL_Texture *pre[2];   /* ampliação inteira intermediária do "nítido suave", uma por tela */
  int pre_w[2], pre_h[2];
  bool targets;          /* o renderizador aceita texturas como alvo */
  int max_tex;           /* maior lado de textura que o renderizador aceita */
} View;

void view_init(View *v, SDL_Renderer *ren);
void view_free(View *v);
/* Copia src de tex para dst com o filtro escolhido. slot (0 ou 1) distingue as telas de um aparelho de duas: cada uma guarda a sua ampliação.
 * "Nítido suave": amplia com vizinho mais próximo até a escala inteira acima de dst/src e dali desce com filtro linear, para os pixels
 * não ficarem desiguais nem borrados; em escala inteira exata é igual ao nítido, e abaixo de 1x vira linear. */
void view_draw(View *v, int slot, SDL_Texture *tex, const SDL_Rect *src, const SDL_Rect *dst, FilterMode filter);
/* Renderizador sem vsync (o ritmo é o do som, pace.h), sem exigir aceleração: o SDL prefere o acelerado e cai para o de software se o driver recusar. */
SDL_Renderer *view_create_renderer(SDL_Window *win);
/* Entrega cada imagem na atualização seguinte do monitor (on), ou na hora. É o que deixa o G-Sync e o FreeSync agirem em tela cheia: o monitor espera o quadro do jogo, em vez de seguir um ritmo fixo.
 * Só com o Direct3D 11 (o que view_create_renderer pede no Windows); com outro, nada muda. Devolve se ficou ligado. */
bool view_vsync(SDL_Window *win, bool on);
/* As atualizações do monitor onde a janela está agora. */
typedef struct {
  double hz;             /* quantas por segundo (60 se ninguém souber); no monitor que o Windows usa para compor a tela, com a fração (59,94 e não 59) */
  double start;          /* o instante em que uma delas começou, no relógio de SDL_GetPerformanceCounter; 0 = não se sabe */
} Refresh;
Refresh view_refresh(SDL_Window *win);
/* Escala da ampliação de src para dst (a maior das duas razões). */
double view_ratio(const SDL_Rect *src, const SDL_Rect *dst);
/* k usado pela ampliação intermediária do "nítido suave" para essa razão: 0 se não precisa (razão inteira ou abaixo de 1). */
int view_prescale(double ratio);
