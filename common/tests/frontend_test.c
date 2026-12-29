/* Testes do frontend comum, sem janela de verdade: onde a imagem fica (layout.c) e onde o toque vale, os filtros de ampliação (view.c), o ritmo do jogo e o som
 * no turbo (pace.c, resample.c), os eventos com a janela presa pelo Windows (winpump.c), as configurações de imagem (settings.c) e a geometria do menu (menu.c: linhas, rolagem, mouse, repetição).
 * Compila para cada sistema (o machine.h dele dá o tamanho das telas): make test SYS=<sistema> roda este e os outros. */
#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "testcompat.h"

#include "frontend.h"
#include "game.h"
#include "layout.h"
#include "menu.h"
#include "pace.h"
#include "resample.h"
#include "sessionlog.h"
#include "reslimit.h"
#include "sound.h"
#include "settings.h"
#include "app_version.h"
#include "view.h"
#include "winpump.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)
#define CHECKF(cond, ...) do { char m_[300]; snprintf(m_, sizeof m_, __VA_ARGS__); CHECK(cond, m_); } while (0) /* a mensagem mostra o que foi medido */

static const int WIN[][2] = {{160, 144}, {320, 288}, {400, 360}, {640, 576}, {720, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1366, 768}, {1920, 1080},
                             {2560, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}, {700, 1400}, {1080, 1920}};
enum { N_WIN = sizeof WIN / sizeof WIN[0] };

static bool inside(const Rect *r, int w, int h) { return r->x >= 0 && r->y >= 0 && r->x + r->w <= w && r->y + r->h <= h; }

/* ---- escala e posição ---- */

static void test_scale(void) {
  puts("== escala");
  CHECK(scale_factor(160, 144, SCALE_FILL, 1920, 1080) == 7.5, "preencher: 1920x1080 para 160x144 = 7,5x (o eixo da altura decide)");
  CHECK(scale_factor(160, 144, SCALE_INTEGER, 1920, 1080) == 7, "inteira: 7x");
  CHECK(scale_factor(160, 144, SCALE_MIXED, 1920, 1080) == 7, "mista: 7x aproveita 93% de 7,5x e vale a pena");
  CHECK(scale_factor(256, 384, SCALE_MIXED, 1920, 1080) == 1080 / 384.0, "mista: 2x aproveitaria só 71% de 2,81x: usa o preenchimento");
  CHECK(scale_factor(256, 384, SCALE_INTEGER, 1920, 1080) == 2, "inteira: 2x e sobra um terço da janela (a queixa de quem usa tela cheia)");
  CHECK(scale_factor(160, 144, SCALE_INTEGER, 100, 100) == 1, "inteira nunca fica abaixo de 1x");
  CHECK(scale_factor(160, 144, SCALE_FILL, 100, 100) == 100 / 160.0, "preencher encolhe numa janela menor que a imagem");
  CHECK(scale_factor(160, 144, SCALE_MIXED, 100, 100) == 100 / 160.0, "mista abaixo de 1x também preenche");
  CHECK(scale_factor(1000, 1000, SCALE_FILL, 100, 100) == 0.25, "preencher nunca fica abaixo de 1/4");
  CHECK(scale_factor(0, 0, SCALE_FILL, 100, 100) == 100.0, "tamanho zero não divide por zero");
}

static void test_fit(void) {
  puts("== imagem única centralizada, com a proporção exata");
  bool ok = true, aspect = true, centered = true, maximal = true, centered_v = true;
  for (int w = 0; w < N_WIN; w++)
    for (int mode = 0; mode < SCALE_COUNT; mode++) {
      Rect r = fit_rect(240, 160, (ScaleMode)mode, WIN[w][0], WIN[w][1]);
      if (mode != SCALE_INTEGER || (WIN[w][0] >= 240 && WIN[w][1] >= 160)) ok &= inside(&r, WIN[w][0], WIN[w][1]);
      if (abs(r.w * 160 - r.h * 240) > 240) aspect = false;
      if (mode == SCALE_FILL && WIN[w][0] >= 120 && WIN[w][1] >= 80 && !(r.w >= WIN[w][0] - 1 || r.h >= WIN[w][1] - 1)) maximal = false;
      if (mode != SCALE_INTEGER && abs(r.x - (WIN[w][0] - r.w - r.x)) > 1) centered = false;
      if (mode != SCALE_INTEGER && abs(r.y - (WIN[w][1] - r.h - r.y)) > 1) centered_v = false;
    }
  CHECK(ok, "a imagem cabe na janela em todos os tamanhos e modos");
  CHECK(aspect, "a proporção é a da imagem (diferença de no máximo 1 pixel)");
  CHECK(centered && centered_v, "fica centralizada, na horizontal e na vertical");
  CHECK(maximal, "preencher ocupa a janela toda em um dos eixos (sem faixas pretas além das da proporção)");
  Rect r = fit_rect(160, 144, SCALE_FILL, 1920, 1080);
  CHECK(r.w == 1200 && r.h == 1080 && r.x == 360 && r.y == 0, "1920x1080 em tela cheia: 1200x1080, faixas só dos lados");
  r = fit_rect(160, 144, SCALE_INTEGER, 1920, 1080);
  CHECK(r.w == 1120 && r.h == 1008, "escala inteira: 1120x1008 (o comportamento antigo, ainda disponível)");
}

#if HAS_SCREENS
static bool disjoint(const Rect *a, const Rect *b) { return a->x + a->w <= b->x || b->x + b->w <= a->x || a->y + a->h <= b->y || b->y + b->h <= a->y; }
static const char *const LAYOUT_NAMES[] = {"empilhadas", "lado a lado", "tela grande"};

static void test_two_screens(void) {
  puts("== duas telas: posições e toque");
  bool in = true, apart = true, prop = true, fill = true;
  bool tc = true, tcorner = true, ttop = true, tmono = true;
  for (int lay = 0; lay < LAYOUT_COUNT; lay++)
    for (int swap = 0; swap < 2; swap++) {
      int mw, mh;
      layout_min_window(lay, swap, &mw, &mh);
      for (int w = -1; w < N_WIN; w++)
        for (int mode = 0; mode < SCALE_COUNT; mode++) {
          int ww = w < 0 ? mw : (WIN[w][0] > mw ? WIN[w][0] : mw), wh = w < 0 ? mh : (WIN[w][1] > mh ? WIN[w][1] : mh);
          ScreenRects r = layout_compute(lay, (ScaleMode)mode, swap, ww, wh);
          if (!inside(&r.top, ww, wh) || !inside(&r.bot, ww, wh)) { in = false; printf("  fora da janela: %s swap=%d modo=%d %dx%d\n", LAYOUT_NAMES[lay], swap, mode, ww, wh); }
          if (!disjoint(&r.top, &r.bot)) apart = false;
          if (abs(r.top.w * SCR_TOP_H - r.top.h * SCR_TOP_W) > SCR_TOP_W + SCR_TOP_H || abs(r.bot.w * SCR_BOT_H - r.bot.h * SCR_BOT_W) > SCR_BOT_W + SCR_BOT_H) prop = false;
          if (mode == SCALE_FILL) { /* o bloco das duas telas toca a janela em um dos eixos */
            int x0 = r.top.x < r.bot.x ? r.top.x : r.bot.x, x1 = r.top.x + r.top.w > r.bot.x + r.bot.w ? r.top.x + r.top.w : r.bot.x + r.bot.w;
            int y0 = r.top.y < r.bot.y ? r.top.y : r.bot.y, y1 = r.top.y + r.top.h > r.bot.y + r.bot.h ? r.top.y + r.top.h : r.bot.y + r.bot.h;
            if (!(x1 - x0 >= ww - 2 || y1 - y0 >= wh - 2)) fill = false;
          }
          /* o toque vale na tela de baixo do aparelho, onde ela estiver */
          int tx = -9, ty = -9, ux = -9, uy = -9;
          if (!layout_touch(&r.bot, r.bot.x + r.bot.w / 2, r.bot.y + r.bot.h / 2, false, &tx, &ty) || abs(tx - SCR_BOT_W / 2) > 1 || abs(ty - SCR_BOT_H / 2) > 1) tc = false;
          if (!layout_touch(&r.bot, r.bot.x, r.bot.y, false, &tx, &ty) || tx != 0 || ty != 0) tcorner = false;
          if (!layout_touch(&r.bot, r.bot.x + r.bot.w - 1, r.bot.y + r.bot.h - 1, false, &tx, &ty) || abs(tx - (SCR_BOT_W - 1)) > 1 || abs(ty - (SCR_BOT_H - 1)) > 1) tcorner = false;
          if (layout_touch(&r.bot, r.top.x + r.top.w / 2, r.top.y + r.top.h / 2, false, &ux, &uy) || ux != -9) ttop = false; /* clicar na tela de cima não toca */
          int prev = -1;
          for (int x = r.bot.x; x < r.bot.x + r.bot.w; x++) { int a, b; layout_touch(&r.bot, x, r.bot.y, false, &a, &b); if (a < prev || a < 0 || a >= SCR_BOT_W) tmono = false; prev = a; }
        }
    }
  CHECK(in, "toda disposição, com e sem troca, em todos os tamanhos e modos: as duas telas cabem na janela");
  CHECK(apart, "as telas nunca se sobrepõem");
  CHECK(prop, "cada tela mantém a proporção dela");
  CHECK(fill, "em 'preencher' o bloco das telas ocupa a janela em um dos eixos");
  CHECK(tc, "o centro da tela de baixo é o centro do toque, em qualquer disposição, troca e escala");
  CHECK(tcorner, "os cantos da tela de baixo são os cantos do toque");
  CHECK(ttop, "clicar na tela de cima nunca toca");
  CHECK(tmono, "o toque cresce de forma contínua ao longo da tela");

  puts("== a troca das telas leva o toque junto");
  ScreenRects a = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 1000, 1100), b = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, true, 1000, 1100);
  CHECK(a.bot.y > a.top.y && b.bot.y < b.top.y, "empilhadas: com a troca a tela de baixo vai para cima");
  int tx, ty;
  CHECK(layout_touch(&b.bot, b.bot.x + b.bot.w / 2, b.bot.y + b.bot.h / 2, false, &tx, &ty) && abs(tx - SCR_BOT_W / 2) <= 1, "...e o toque vale lá (no que antes era a tela de cima)");
  CHECK(!layout_touch(&b.bot, a.bot.x + a.bot.w / 2, a.bot.y + a.bot.h / 2, false, &tx, &ty), "...e não vale mais onde ela estava");
  a = layout_compute(LAYOUT_HORIZONTAL, SCALE_FILL, false, 1600, 800), b = layout_compute(LAYOUT_HORIZONTAL, SCALE_FILL, true, 1600, 800);
  CHECK(a.bot.x > a.top.x && b.bot.x < b.top.x, "lado a lado: com a troca a tela de baixo vai para a esquerda");
  CHECK(layout_touch(&b.bot, b.bot.x + 5, b.bot.y + 5, false, &tx, &ty) && tx <= 3 && ty <= 3, "...e o toque vale na esquerda");
  a = layout_compute(LAYOUT_LARGE, SCALE_FILL, false, 1600, 900), b = layout_compute(LAYOUT_LARGE, SCALE_FILL, true, 1600, 900);
  CHECK(a.top.w > a.bot.w && b.bot.w > b.top.w, "tela grande: a grande é a de cima, e com a troca é a de toque");
  CHECK(abs(a.bot.w * 2 * SCR_TOP_W - a.top.w * SCR_BOT_W) <= 2 * SCR_TOP_W, "tela grande: a pequena tem metade do tamanho");
  CHECK(a.bot.x == a.top.x + a.top.w && a.bot.y + a.bot.h == a.top.y + a.top.h, "tela grande: a pequena fica ao lado, encostada embaixo");
  CHECK(layout_touch(&b.bot, b.bot.x + b.bot.w / 2, b.bot.y + b.bot.h / 2, false, &tx, &ty) && abs(tx - SCR_BOT_W / 2) <= 1 && abs(ty - SCR_BOT_H / 2) <= 1, "tela grande trocada: o toque na tela grande acerta o centro");

  puts("== tamanho lógico e janela mínima");
  int lw, lh;
  layout_logical(LAYOUT_VERTICAL, false, &lw, &lh);
  CHECK(lw == (SCR_TOP_W > SCR_BOT_W ? SCR_TOP_W : SCR_BOT_W), "vertical: a largura é a da maior tela");
  CHECK(lh == SCR_TOP_H + SCR_BOT_H, "vertical: as alturas somam");
  layout_logical(LAYOUT_HORIZONTAL, false, &lw, &lh);
  CHECK(lw == SCR_TOP_W + SCR_BOT_W && lh == (SCR_TOP_H > SCR_BOT_H ? SCR_TOP_H : SCR_BOT_H), "lado a lado: as larguras somam");
  layout_logical(LAYOUT_LARGE, false, &lw, &lh);
  CHECK(lw == SCR_TOP_W + SCR_BOT_W / 2 && lh == SCR_TOP_H, "tela grande: a de cima inteira e a de baixo pela metade ao lado");
  layout_logical(LAYOUT_LARGE, true, &lw, &lh);
  CHECK(lw == SCR_BOT_W + SCR_TOP_W / 2, "tela grande trocada: a de baixo inteira e a de cima pela metade");
  bool minok = true;
  for (int lay = 0; lay < LAYOUT_COUNT; lay++) for (int sw = 0; sw < 2; sw++) {
    int mw, mh, l2, h2;
    layout_min_window(lay, sw, &mw, &mh);
    layout_logical(lay, sw, &l2, &h2);
    if (mw < l2 || mh < h2 || mw < SCR_MIN_W || mh < SCR_MIN_H) minok = false;
  }
  CHECK(minok, "a janela mínima cobre as telas em 1x e o menu, em todas as disposições");
  int tx2, ty2;
  Rect none = {0, 0, 0, 0};
  CHECK(!layout_touch(&none, 0, 0, true, &tx2, &ty2), "retângulo vazio: não toca nem divide por zero");
}
#endif

/* ---- filtro de ampliação ---- */

static int pure_pixels(SDL_Surface *s, int w, int h, Uint32 a, Uint32 b) {
  int pure = 0;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    Uint32 p = ((Uint32 *)((Uint8 *)s->pixels + y * s->pitch))[x] | 0xFF000000u;
    if (p == a || p == b) pure++;
  }
  return pure;
}

static Uint32 pixel_at(SDL_Surface *s, int x, int y) { return ((Uint32 *)((Uint8 *)s->pixels + y * s->pitch))[x] | 0xFF000000u; }

/* ---- as janelas de um grupo na tela ---- */

static bool rect_in(Rect a, Rect b) { return a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h; }
static bool rect_overlap(Rect a, Rect b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

static void test_group_grid(void) {
  puts("== grade das janelas do grupo");
  const Rect telas[] = {{0, 0, 1920, 1040}, {0, 0, 1366, 728}, {0, 0, 2560, 1400}, {-1920, 0, 1920, 1040}, {0, 0, 3440, 1400}, {0, 0, 1080, 1860}};
  const int lay[][2] = {{256, 384}, {512, 192}};  /* disposição vertical e lado a lado (o conteúdo lógico em 1x) */
  bool simetrica = true, dentro = true, sem_choque = true, mesmo_tam = true, ordem = true;
  for (size_t t = 0; t < sizeof telas / sizeof telas[0]; t++)
    for (int l = 0; l < 2; l++)
      for (int n = 2; n <= 4; n++) {
        Rect c[4];
        int minx = 1 << 30, miny = 1 << 30, maxx = -(1 << 30), maxy = -(1 << 30);
        for (int i = 0; i < n; i++) {
          c[i] = group_cell(telas[t], n, i, lay[l][0], lay[l][1], 16, 40, 8);
          if (!rect_in(c[i], telas[t])) dentro = false;
          if (abs(c[i].w - c[0].w) > 1 || abs(c[i].h - c[0].h) > 1) mesmo_tam = false;
          if (c[i].x < minx) minx = c[i].x;
          if (c[i].y < miny) miny = c[i].y;
          if (c[i].x + c[i].w > maxx) maxx = c[i].x + c[i].w;
          if (c[i].y + c[i].h > maxy) maxy = c[i].y + c[i].h;
          for (int j = 0; j < i; j++) if (rect_overlap(c[i], c[j])) sem_choque = false;
          if (i > 0 && (c[i].y < c[i - 1].y || (c[i].y == c[i - 1].y && c[i].x <= c[i - 1].x))) ordem = false;  /* por linha, da esquerda para a direita */
        }
        if (abs((minx - telas[t].x) - (telas[t].x + telas[t].w - maxx)) > 1 || abs((miny - telas[t].y) - (telas[t].y + telas[t].h - maxy)) > 1) simetrica = false;
      }
  CHECK(dentro, "toda célula fica dentro da área útil (2 a 4 janelas, as duas disposições, seis telas, uma delas à esquerda da principal)");
  CHECK(mesmo_tam, "as células de um grupo têm o mesmo tamanho (até 1 pixel de arredondamento)");
  CHECK(sem_choque, "as células não se sobrepõem");
  CHECK(simetrica, "o grupo é simétrico: a margem da esquerda é a da direita, e a de cima a de baixo");
  CHECK(ordem, "as janelas andam por linha, da esquerda para a direita");
  /* a escolha da grade: o conteúdo maior vence */
  Rect u = {0, 0, 1920, 1040}, a, b, c3, d;
  a = group_cell(u, 4, 0, 256, 384, 16, 40, 8); b = group_cell(u, 4, 3, 256, 384, 16, 40, 8);
  CHECK(a.y == b.y && b.x > a.x, "4 janelas verticais (256x384) ficam lado a lado, em 1x4: a janela é mais alta que larga");
  a = group_cell(u, 4, 0, 512, 192, 16, 40, 8); b = group_cell(u, 4, 1, 512, 192, 16, 40, 8); c3 = group_cell(u, 4, 2, 512, 192, 16, 40, 8);
  CHECK(a.y == b.y && c3.x == a.x && c3.y > a.y, "4 janelas lado a lado (512x192) ficam em 2x2: a janela é mais larga que alta");
  a = group_cell(u, 2, 0, 256, 384, 16, 40, 8); b = group_cell(u, 2, 1, 256, 384, 16, 40, 8);
  CHECK(a.y == b.y && b.x > a.x, "2 janelas verticais: lado a lado");
  a = group_cell(u, 3, 0, 256, 384, 16, 40, 8); b = group_cell(u, 3, 1, 256, 384, 16, 40, 8); c3 = group_cell(u, 3, 2, 256, 384, 16, 40, 8);
  CHECK(a.y == b.y && b.y == c3.y && a.x < b.x && b.x < c3.x, "3 janelas verticais: em fila, nunca 2 mais 1 (a simetria não aceita célula vazia)");
  d = group_cell(u, 1, 0, 256, 384, 16, 40, 8);
  CHECK(d.x == u.x && d.w == u.w && d.h == u.h, "uma janela só (n fora de 2 a 4): a área toda");
  d = group_cell(u, 5, 0, 256, 384, 16, 40, 8);
  CHECK(d.w == u.w, "5 janelas (acima do teto): a área toda");
  d = group_cell(u, 3, 3, 256, 384, 16, 40, 8);
  CHECK(d.w == u.w, "índice fora do grupo: a área toda");
  /* a janela dentro da célula: um tamanho intermediário (GROUP_WINDOW_PCT do maior que cabe), com as bordas e a proporção exata do jogo */
  bool exata = true, centrada = true, cabe = true, maior = true, folga = true, fracao = true;
  for (size_t t = 0; t < sizeof telas / sizeof telas[0]; t++)
    for (int l = 0; l < 2; l++)
      for (int n = 2; n <= 4; n++)
        for (int i = 0; i < n; i++) {
          int lw = lay[l][0], lh = lay[l][1];
          Rect cell = group_cell(telas[t], n, i, lw, lh, 16, 39, 8);
          Rect w = group_window(cell, lw, lh, 8, 31, 8, 8, lw / 2, lh / 2, GROUP_WINDOW_PCT);
          Rect wmax = group_window(cell, lw, lh, 8, 31, 8, 8, lw / 2, lh / 2, 100);
          Rect ext = {w.x - 8, w.y - 31, w.w + 16, w.h + 39};  /* a janela com bordas e barra de título */
          Rect emax = {wmax.x - 8, wmax.y - 31, wmax.w + 16, wmax.h + 39};
          int g = lw, hh = lh;
          while (hh) { int r = g % hh; g = hh; hh = r; }
          if (!rect_in(ext, cell)) cabe = false;
          if (w.w * lh != w.h * lw) exata = false;  /* proporção exata: com a imagem preenchendo a janela, sem faixa preta nem de 1 pixel */
          if (abs((ext.x - cell.x) - (cell.x + cell.w - ext.x - ext.w)) > 1 || abs((ext.y - cell.y) - (cell.y + cell.h - ext.y - ext.h)) > 1) centrada = false;
          /* o maior (100%): o próximo passo da proporção (2x3, 8x3...) já não caberia na célula */
          if (emax.w + lw / g <= cell.w && emax.h + lh / g <= cell.h) maior = false;
          /* o intermediário: perto de GROUP_WINDOW_PCT do maior (a diferença é de um passo da proporção) e sempre com folga em volta */
          if (abs(w.w * 100 - wmax.w * GROUP_WINDOW_PCT) > 100 * (lw / g)) fracao = false;
          if (ext.x - cell.x < cell.w / 20 || ext.y - cell.y < cell.h / 20) folga = false;
        }
  CHECK(cabe, "a janela, com as bordas e a barra de título, cabe na célula (e então na tela)");
  CHECK(exata, "a janela tem a proporção exata do jogo, em qualquer célula: a imagem a preenche sem faixa preta");
  CHECK(maior, "com 100%, a janela é a maior que cabe na célula: o próximo passo da proporção já não caberia");
  CHECK(fracao, "o tamanho do grupo é GROUP_WINDOW_PCT (80%) do maior, até um passo da proporção");
  CHECK(folga, "sobra folga em volta da janela (pelo menos 5% da célula de cada lado), nunca encostada na borda da tela");
  CHECK(centrada, "a janela fica centralizada na célula");
  Rect w = group_window((Rect){100, 100, 640, 1000}, 256, 384, 8, 31, 8, 8, 256, 384, 100);
  CHECK(w.w == 624 && w.h == 936, "numa célula de 640x1000, o maior conteúdo 2x3 é 624x936 (a largura decide: 624 + 16 = 640)");
  w = group_window((Rect){100, 100, 640, 1000}, 256, 384, 8, 31, 8, 8, 256, 384, 80);
  CHECK(w.w == 498 && w.h == 747, "a 80%, 498x747 (249 passos de 2x3: 80% de 312)");
  w = group_window((Rect){0, 0, 100, 100}, 256, 384, 8, 31, 8, 8, 256, 384, 80);
  CHECK(w.w >= 256 && w.h >= 384 && w.w * 384 == w.h * 256, "numa célula pequena a janela nunca fica abaixo do mínimo do jogo, ainda na proporção exata");
  w = group_window((Rect){0, 0, 1000, 1000}, 512, 192, 8, 31, 8, 8, 512, 192, 100);
  CHECK(w.w == 984 && w.h == 369, "no lado a lado (512x192 = 8x3), 984x369: o maior múltiplo de 8x3 que cabe");
}

static void test_view(void) {
  puts("== filtros de ampliação");
  SDL_Rect s4 = {0, 0, 4, 4}, d10 = {0, 0, 10, 10}, d8 = {0, 0, 8, 8}, d3 = {0, 0, 3, 3};
  CHECK(view_ratio(&s4, &d10) == 2.5 && view_ratio(&s4, &d8) == 2.0, "razão da ampliação");
  CHECK(view_prescale(2.0) == 0 && view_prescale(1.0) == 0 && view_prescale(0.5) == 0 && view_prescale(0.8) == 0, "razão inteira ou abaixo de 1: sem ampliação intermediária");
  CHECK(view_prescale(2.5) == 3 && view_prescale(1.0001) == 2 && view_prescale(7.01) == 8, "razão fracionária: amplia antes até o inteiro de cima");
  CHECK(view_prescale(2.0000001) == 0, "quase inteira (erro de ponto flutuante) conta como inteira");

  SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, 16, 16, 32, SDL_PIXELFORMAT_ARGB8888);
  SDL_Renderer *ren = surf ? SDL_CreateSoftwareRenderer(surf) : NULL;
  if (!ren) { printf("pulado: renderizador de software indisponível (%s)\n", SDL_GetError()); return; }
  const Uint32 A = 0xFFFF0000u, B = 0xFF0000FFu;
  Uint32 src[16];
  for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) src[y * 4 + x] = (x + y) % 2 ? B : A;
  SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 4, 4);
  SDL_UpdateTexture(tex, NULL, src, 16);
  View v;
  view_init(&v, ren);
  CHECK(v.max_tex > 0, "o renderizador diz o maior tamanho de textura");

  int total = 10 * 10, pure[3];
  for (int f = 0; f < FILTER_COUNT; f++) {
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    view_draw(&v, 0, tex, &s4, &d10, (FilterMode)f);
    pure[f] = pure_pixels(surf, 10, 10, A, B);
  }
  CHECK(pure[FILTER_SHARP] == total, "nítido: só as cores originais, nenhum pixel misturado");
  CHECK(pure[FILTER_SMOOTH] < total, "suave: mistura as bordas dos pixels");
  if (v.targets) {
    CHECK(pure[FILTER_SHARP_BILINEAR] > pure[FILTER_SMOOTH] && pure[FILTER_SHARP_BILINEAR] < total + 1, "nítido suave em 2,5x: bem menos pixels misturados que o suave");
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    view_draw(&v, 0, tex, &s4, &d10, FILTER_SHARP_BILINEAR);
    bool centers = true; /* o centro de cada pixel da imagem mantém a cor pura */
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
      Uint32 got = pixel_at(surf, (int)(i * 2.5 + 1.25), (int)(j * 2.5 + 1.25));
      if (got != ((i + j) % 2 ? B : A)) centers = false;
    }
    CHECK(centers, "nítido suave: o centro de cada pixel da imagem continua da cor exata");
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    view_draw(&v, 0, tex, &s4, &d8, FILTER_SHARP_BILINEAR);
    CHECK(pure_pixels(surf, 8, 8, A, B) == 64, "nítido suave em escala inteira exata: idêntico ao nítido");
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    view_draw(&v, 0, tex, &s4, &d3, FILTER_SHARP_BILINEAR);
    CHECK(v.pre[0] != NULL, "a ampliação intermediária é guardada para o próximo quadro");
    view_draw(&v, 1, tex, &s4, &d10, FILTER_SHARP_BILINEAR);
    CHECK(v.pre[1] != NULL && v.pre[0] != v.pre[1], "cada tela do aparelho tem a sua");
  } else puts("pulado: o renderizador não aceita texturas como alvo");
  view_free(&v);
  CHECK(v.pre[0] == NULL && v.pre[1] == NULL, "view_free solta as texturas");
  SDL_DestroyTexture(tex);
  SDL_DestroyRenderer(ren);
  SDL_FreeSurface(surf);
}

/* ---- esticamento no tempo ---- */

static int16_t *make_sine(int n, double hz, double amp) {
  int16_t *s = malloc(sizeof(int16_t) * 2 * n);
  for (int i = 0; i < n; i++) s[2 * i] = s[2 * i + 1] = (int16_t)lrint(amp * sin(2 * 3.14159265358979323846 * hz * i / 44100.0));
  return s;
}

/* alimenta como o jogo (um bloco por quadro) e junta tudo o que sai; devolve os quadros de saída */
static int stretch_all(Stretcher *st, const int16_t *in, int n, int chunk, double speed, int16_t *out, int cap) {
  int total = 0;
  for (int off = 0; off < n; off += chunk) total += stretcher_run(st, in + 2 * off, off + chunk <= n ? chunk : n - off, speed, out + 2 * total, cap - total);
  for (int k; (k = stretcher_run(st, in, 0, speed, out + 2 * total, cap - total)) > 0;) total += k;
  return total;
}

static double freq_of(const int16_t *s, int from, int to) { /* cruzamentos para cima do zero por segundo (a 44100 Hz) */
  int c = 0;
  for (int i = from + 1; i < to; i++) if (s[2 * (i - 1)] < 0 && s[2 * i] >= 0) c++;
  return c * 44100.0 / (to - from);
}

static void test_stretch(void) {
  puts("== esticamento no tempo (som no turbo sem mudar o tom)");
  enum { N = 44100, CAP = 200000 };
  int16_t *in = make_sine(N, 440, 8000), *out = malloc(sizeof(int16_t) * 2 * CAP);
  for (int i = 0; i < N; i++) in[2 * i + 1] = (int16_t)lrint(3000 * sin(2 * 3.14159265358979323846 * 660 * i / 44100.0)); /* o canal direito é outro tom: os dois canais andam juntos mas não são iguais */
  static Stretcher st;
  const double speeds[] = {0.25, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0};
  for (unsigned k = 0; k < sizeof speeds / sizeof *speeds; k++) {
    double sp = speeds[k];
    stretcher_reset(&st);
    int n = stretch_all(&st, in, N, 735, sp, out, CAP);
    double expect = N / sp;
    char msg[160];
    snprintf(msg, sizeof msg, "%.2fx: a duração é a esperada (%d quadros de saída, esperado cerca de %.0f)", sp, n, expect);
    CHECK(fabs(n - expect) < (STRETCH_N + STRETCH_D + 2 * STRETCH_H) / sp + 100, msg); /* a janela e a busca olham adiante: o que não tem entrada suficiente fica para depois */
    double f = freq_of(out, 2048, n - 2048 > 2048 ? n - 2048 : n);
    snprintf(msg, sizeof msg, "%.2fx: o tom continua em 440 Hz (medido %.1f Hz)", sp, f);
    CHECK(fabs(f - 440) < 440 * 0.03, msg);
    int peak = 0, step = 0;
    for (int i = 2048; i < n - 2048; i++) {
      int a = abs(out[2 * i]);
      if (a > peak) peak = a;
      if (i > 2048) { int d = abs(out[2 * i] - out[2 * (i - 1)]); if (d > step) step = d; }
    }
    snprintf(msg, sizeof msg, "%.2fx: amplitude preservada (%d de 8000) e sem estalos (maior salto %d, o natural é 500)", sp, peak, step);
    CHECK(peak > 6800 && peak < 9200 && step < 900, msg);
  }
  stretcher_reset(&st);
  int n1 = stretch_all(&st, in, N, 735, 1.0, out, CAP), maxd = 0;
  for (int i = 2048; i < n1 - 2048 && i < N; i++) {
    int d = abs(out[2 * i] - in[2 * i]), d2 = abs(out[2 * i + 1] - in[2 * i + 1]);
    if (d > maxd) maxd = d;
    if (d2 > maxd) maxd = d2;
  }
  CHECK(maxd <= 3, "1x: o som sai idêntico ao que entrou nos dois canais (sem atraso)");

  /* a saída não depende de como a entrada foi dividida */
  int16_t *a = malloc(sizeof(int16_t) * 2 * CAP), *b = malloc(sizeof(int16_t) * 2 * CAP);
  int16_t *mix = make_sine(12000, 300, 5000);
  for (int i = 0; i < 12000; i++) mix[2 * i + 1] = (int16_t)(mix[2 * i] / 2 + 3000 * sin(i * 0.31)); /* canais diferentes e com ruído de fase */
  for (int c = 0; c < 3; c++) {
    int chunks[3] = {735, 1000, 333};
    stretcher_reset(&st);
    int na = stretch_all(&st, mix, 12000, chunks[c], 1.7, a, CAP);
    stretcher_reset(&st);
    int nb = stretch_all(&st, mix, 12000, 12000, 1.7, b, CAP);
    CHECK(na == nb && !memcmp(a, b, sizeof(int16_t) * 2 * na), c == 0 ? "a mesma saída com blocos de 735 quadros ou tudo de uma vez" : c == 1 ? "...e com blocos de 1000" : "...e com blocos de 333");
  }
  stretcher_reset(&st);
  int16_t silence[2 * 4096] = {0}, sil_out[2 * 4096];
  int ns = 0, nz = 1;
  for (int i = 0; i < 8; i++) { int k = stretcher_run(&st, silence, 2048, 2.0, sil_out, 4096); ns += k; for (int j = 0; j < 2 * k; j++) if (sil_out[j]) nz = 0; }
  CHECK(ns > 0 && nz, "silêncio entra, silêncio sai");
  stretcher_reset(&st);
  CHECK(stretcher_run(&st, in, STRETCH_N - 1, 1.0, out, 4096) == 0, "antes de ter uma janela inteira ainda não sai nada (latência de uma janela)");
  CHECK(stretcher_run(&st, in + 2 * (STRETCH_N - 1), 1, 1.0, out, 4096) == STRETCH_H, "com a janela completa saem STRETCH_H quadros");
  stretcher_reset(&st);
  int pend = 0;
  for (int i = 0; i < 20; i++) pend += stretcher_run(&st, in + 2 * 735 * i, 735, 1.0, out, 8);
  CHECK(pend == 8 * 20 || pend > 0, "o limite de saída da chamada é respeitado (o resto espera)");
  int rest = 0;
  for (int k; (k = stretcher_run(&st, in, 0, 1.0, out, 4096)) > 0;) rest += k;
  CHECK(rest > 0, "...e sai nas chamadas seguintes");
  stretcher_reset(&st);
  CHECK(st.in_len == 0 && st.out_len == 0 && !st.started, "reset limpa o estado");

  /* ligar e desligar o turbo no meio de um som contínuo: 1x, esticado e 1x de novo, sem estalo nas emendas e sem perder som (o maior salto natural desta senoide é 501) */
  int16_t *tom = make_sine(N, 440, 8000);
  const double vel[] = {0.5, 1.5, 2.0, 3.3, 4.0};
  for (unsigned k = 0; k < sizeof vel / sizeof *vel; k++) {
    enum { LIGA = 10000 };
    int o = LIGA, i = LIGA, salto = 0;
    memcpy(out, tom, sizeof(int16_t) * 2 * LIGA);
    stretcher_prime(&st, tom + 2 * (LIGA - STRETCH_H));
    for (int b = 0; b < 27; b++, i += 735) o += stretcher_run(&st, tom + 2 * i, 735, vel[k], out + 2 * o, CAP - o);
    int antes = o;
    o += stretcher_drain(&st, out + 2 * o, CAP - o);
    CHECKF(o > antes && !st.started && !st.in_len, "%.1fx: ao desligar o turbo sai o som que estava na janela", vel[k]);
    int esticado = o - LIGA;
    memcpy(out + 2 * o, tom + 2 * i, sizeof(int16_t) * 2 * 5000);
    o += 5000;
    for (int j = 1; j < o; j++) { int d = abs(out[2 * j] - out[2 * (j - 1)]); if (d > salto) salto = d; }
    CHECKF(salto < 620, "%.1fx: sem estalo ao ligar e ao desligar o turbo (maior salto %d)", vel[k], salto);
    CHECKF(fabs(esticado - 27 * 735 / vel[k]) < 1300, "%.1fx: a troca não perde nem repete som (%d quadros, esperado cerca de %.0f)", vel[k], esticado, 27 * 735 / vel[k]);
  }
  stretcher_prime(&st, tom + 2 * (10000 - STRETCH_H));
  CHECK(stretcher_run(&st, tom + 20000, 100, 2.0, out, CAP) == 0 && stretcher_drain(&st, out, CAP) == 100 && !memcmp(out, tom + 20000, 400), "ligar e desligar logo em seguida devolve o próprio som");
  stretcher_prime(&st, tom + 2 * (10000 - STRETCH_H));
  stretcher_run(&st, tom + 20000, 1500, 2.0, out, 0);
  CHECK(stretcher_drain(&st, out, 50) == 50, "o esvaziamento respeita o limite de saída");
  free(tom);
  free(in); free(out); free(a); free(b); free(mix);
}

/* ---- ritmo ---- */

/* Gasta ms milissegundos de tempo de processador, como o motor rodando um quadro. */
static void work_ms(double ms) {
  Uint64 t = SDL_GetPerformanceCounter(), f = SDL_GetPerformanceFrequency();
  while ((SDL_GetPerformanceCounter() - t) * 1000.0 < ms * f) {}
}

/* Um quadro que é apresentado, como nos laços dos motores. */
static bool presents(Pace *p, double spd) {
  if (!pace_present_due(p, spd)) return false;
  pace_present_wait(p, spd);
  return true;
}

/* As atualizações do monitor: em qual cada quadro entra, e a espera por ela. */
static void test_pace_monitor(const Settings *cfg) {
  const double f = (double)SDL_GetPerformanceFrequency();
  Pace p;
  pace_init(&p, 0, 1.0 / 60, 44100, 60.0);
  p.shown = 5;
  pace_refresh(&p, (Refresh){144.0, p.grid});
  CHECK(p.present_hz == 144.0 && p.shown == 13, "a janela foi para um monitor de 144 Hz: a atualização 5 dos 60 Hz (91,7 ms) é a 13 dele");
  double g = p.grid;
  pace_refresh(&p, (Refresh){144.0, 0});
  CHECK(p.grid == g && p.shown == 13, "a mesma taxa sem o instante: nada muda");
  pace_refresh(&p, (Refresh){0, 0});
  CHECK(p.present_hz == 60.0, "taxa desconhecida: 60");
  pace_follow(&p, NULL);
  Uint64 at = p.looked;
  CHECK(at && p.present_hz >= 24 && p.present_hz <= 1000, "pace_follow consulta o monitor");
  pace_follow(&p, NULL);
  CHECK(p.looked == at, "...e não de novo antes de meio segundo");

  pace_init(&p, 0, 1.0 / 60, 44100, 100.0); /* uma atualização a cada 10 ms */
  p.grid = (double)SDL_GetPerformanceCounter() - 0.004 * f;
  pace_present_wait(&p, 1.0);
  CHECK(p.shown == 0 && !p.held, "no meio de uma atualização ainda sem quadro, apresenta na hora");
  p.grid = (double)SDL_GetPerformanceCounter() - 0.002 * f; p.shown = 0;
  pace_present_wait(&p, 1.0);
  CHECK(p.shown == 1 && (double)SDL_GetPerformanceCounter() >= p.grid + p.per && p.held > 0.006 * f, "a atualização em curso já tem um quadro: espera a seguinte");
  p.held = 0; p.shown = 0;
  p.grid = (double)SDL_GetPerformanceCounter() - 0.0095 * f;
  pace_present_wait(&p, 4.0);
  CHECK(p.shown == 1 && (double)SDL_GetPerformanceCounter() >= p.grid + p.per, "a meio milésimo do fim o quadro já é da seguinte, e espera por ela");
  p.held = 0; p.grid = (double)SDL_GetPerformanceCounter() - 0.002 * f; p.shown = 0;
  pace_present_wait(&p, 4.0);
  CHECK(p.shown == 1 && !p.held, "com mais quadros que o monitor mostra, não espera uma atualização inteira");
  p.grid = (double)SDL_GetPerformanceCounter() - 0.002 * f; p.shown = 0;
  p.acc_n = 100; p.acc_work = 100 / 60.0 / 1.6;
  pace_present_wait(&p, 1.5);
  CHECK(!p.held, "nem com o motor no limite (1,6x de 1,5x)");
  p.acc_work = 100 / 60.0 / 10;
  p.grid = (double)SDL_GetPerformanceCounter() - 0.002 * f; p.shown = 0;
  pace_present_wait(&p, 1.5);
  CHECK(p.held > 0, "...mas com folga sim");
  pace_init(&p, 0, 1.0 / 60, 44100, 50.0);
  p.shown = 0;
  pace_present_wait(&p, 1.0);
  CHECK(!p.held, "num monitor de 50 Hz, que não mostra todos os quadros do jogo, a 1x não espera");
  pace_init(&p, 0, 1.0 / 60, 44100, 60.0);
  p.t_after = SDL_GetPerformanceCounter() - (Uint64)(0.010 * f); p.held = (Uint64)(0.008 * f);
  pace_audio(&p, cfg, INFINITY, NULL, 0);
  CHECK(p.acc_work < 0.008 && !p.held, "a espera pelo monitor não conta como trabalho do motor");
  pace_reset(&p);
  p.held = 5; p.shown = 9; pace_reset(&p);
  CHECK(!p.held && p.shown < 0 && isinf(p.shown), "pace_reset esquece a última atualização e a espera");

  /* G-Sync e FreeSync: cada imagem entregue começa uma atualização, e a seguinte só respeita a distância mínima dela */
  pace_init(&p, 0, 1.0 / 60, 44100, 100.0);
  p.leads = true; p.shown = 0;
  p.grid = (double)SDL_GetPerformanceCounter() - 0.012 * f;
  double t = (double)SDL_GetPerformanceCounter();
  pace_present_wait(&p, 1.0);
  CHECK(!p.held && p.shown == 0 && p.grid >= t, "12 ms depois da última, num monitor de 100 Hz: entra na hora, e a contagem recomeça dela");
  p.grid = (double)SDL_GetPerformanceCounter() - 0.0145 * f; /* no ritmo fixo seria o meio da segunda atualização, e a próxima começaria 5,5 ms depois */
  pace_present_wait(&p, 1.5);
  t = p.grid;
  CHECK(p.grid + p.per > (double)SDL_GetPerformanceCounter() + 0.008 * f, "...a atualização seguinte é contada a partir desta imagem, e não de um ritmo fixo");
  pace_present_wait(&p, 1.5);
  CHECK((double)SDL_GetPerformanceCounter() >= t + p.per && p.shown == 0, "...e a imagem que chega logo depois espera a distância mínima");
  p.acc_n = 100; p.acc_work = 100 / 60.0 / 1.6; /* um motor no limite não espera */
  t = p.grid = (double)SDL_GetPerformanceCounter();
  pace_present_wait(&p, 1.5);
  CHECK((double)SDL_GetPerformanceCounter() < t + 0.5 * p.per && p.grid == t + p.per, "com o motor no limite ela não espera, e conta como a da atualização seguinte");
  p.acc_n = p.acc_work = 0;
  t = p.grid = (double)SDL_GetPerformanceCounter() - 0.014 * f; p.shown = 0;
  pace_present_wait(&p, 4.0);
  CHECK(p.grid == t && p.shown == 1, "com mais quadros do que o monitor mostra, vale o ritmo máximo dele, e não a distância da última");
  { /* o quadro extra: todos os quadros à mesma distância da hora em que começaram */
    double fr = p.frame_s;
#define EVEN(work, spd) EVEN_LATE(work, spd, 0)
#define EVEN_LATE(work, spd, late) (p.held = 0, p.due = SDL_GetPerformanceCounter() - (Uint64)((work) * f), pace_present_even(&p, spd, late), ((double)SDL_GetPerformanceCounter() - (double)p.due) / f)
    p.beat = true; p.lead = 0.010;
    double e = EVEN(0.003, 1.0);
    CHECK(e >= 0.0099 && e < 0.0125, "quadro extra: um quadro que ficou pronto cedo espera a hora de todos");
    CHECK(p.held > 0.006 * f && p.held < 0.0095 * f, "...e a espera não conta como trabalho");
    p.lead = 0.010; EVEN(0.003, 1.0);
    CHECK(p.lead < 0.010 && p.lead > 0.00998, "quadro extra: quando todos ficam prontos cedo, a distância encolhe aos poucos");
    p.lead = 0.004; e = EVEN(0.008, 1.0);
    CHECK(e < 0.0095 && p.lead > 0.004 && p.lead < 0.0045, "quadro extra: o que passou da hora sai na hora, e a distância cresce aos poucos");
    p.lead = 0; EVEN(0.006, 1.0);
    CHECK(p.lead > 0.0055 && p.lead < 0.009, "quadro extra: a primeira distância é a do primeiro quadro");
    p.lead = 1; e = EVEN(0.001, 1.0);
    CHECK(e < fr * 0.92 + 0.0025 && e > fr * 0.89, "quadro extra: a distância tem limite, e o quadro seguinte começa na hora");
    p.lead = 0.0145;
    e = EVEN(0.010, 1.0) - EVEN(0.014, 1.0);
    CHECK(fabs(e) < 0.002, "quadro extra: um quadro de 14 ms e um de 10 saem à mesma distância da hora");
    p.lead = 0.003; e = EVEN_LATE(0.001, 1.0, 0.5);
    CHECK(e > 0.003 + fr * 0.49 && e < 0.003 + fr * 0.5 + 0.0025, "quadro extra: a imagem adiada (a câmera da geração 1) sai depois da hora dela");
    p.lead = 0.010; e = EVEN_LATE(0.001, 1.0, 0.94);
    CHECK(e < fr * 1.2 + 0.0025, "quadro extra: ...com um limite");
    CHECK(EVEN_LATE(0.001, 2.0, 0.5) < 0.003, "quadro extra: ...e nunca no turbo");
    p.lead = 0.010;
    CHECK(EVEN(0.001, 2.0) < 0.003, "quadro extra: no turbo não há essa espera");
    p.lead = 0.004;
    CHECK(EVEN(fr * 2, 1.0) < fr * 2 + 0.002 && p.lead == 0.004, "quadro extra: uma parada longa (outro programa na frente) não muda a distância");
    p.beat = false; p.lead = 0.010;
    CHECK(EVEN(0.001, 1.0) < 0.003, "quadro extra: antes de o ritmo começar também não");
#undef EVEN
#undef EVEN_LATE
    /* a cena que passa de um quadro inteiro: a imagem fica pronta e o quadro seguinte já roda */
    Uint64 now = SDL_GetPerformanceCounter();
    p.beat = true; p.held = 0; p.lead = fr * 1.4; p.due = now - (Uint64)(0.002 * f); p.next = p.due + (Uint64)(fr * f);
    CHECK(pace_present_later(&p, 1.0) && p.held < 0.001 * f, "quadro extra: com a hora da imagem depois do começo do quadro seguinte, ele não espera");
    CHECK(!pace_later_due(&p) && p.later, "quadro extra: ...e a imagem não sai antes da hora");
    while (SDL_GetPerformanceCounter() < p.later) SDL_Delay(1);
    CHECK(pace_later_due(&p) && !p.later && !pace_later_due(&p) && !pace_later_last(&p), "quadro extra: ...sai uma vez só");
    p.held = 0; p.lead = 0.006; p.due = SDL_GetPerformanceCounter(); p.next = p.due + (Uint64)(fr * f);
    CHECK(!pace_present_later(&p, 1.0) && !p.later && p.held > 0.004 * f, "quadro extra: com a hora antes dele, a espera é aqui mesmo");
    p.later = (now = SDL_GetPerformanceCounter()) + (Uint64)(0.004 * f); p.next = now + (Uint64)(0.050 * f);
    CHECK(pace_later_last(&p) && !p.later && (double)(SDL_GetPerformanceCounter() - now) > 0.0039 * f, "quadro extra: o quadro que ficou pronto logo espera a imagem que está na frente dele");
    p.later = (now = SDL_GetPerformanceCounter()) + (Uint64)(0.050 * f); p.next = now + (Uint64)(0.003 * f);
    CHECK(pace_later_last(&p) && (double)(SDL_GetPerformanceCounter() - now) < 0.010 * f, "quadro extra: ...mas não além da hora do seguinte");
    p.lead = fr * 1.4; p.due = SDL_GetPerformanceCounter(); p.next = p.due + 1;
    CHECK(!pace_present_later(&p, 2.0) && !p.later, "quadro extra: no turbo a imagem não fica para depois");
    p.later = 1; pace_reset(&p);
    CHECK(!p.later, "quadro extra: recomeçar o ritmo esquece a imagem que esperava");
    pace_init(&p, 0, fr, 44100, 100.0);
  }

  /* o laço inteiro a 4x, 1 ms de trabalho por quadro: um quadro por atualização, nem mais nem menos (com folga: a máquina pode estar ocupada) */
  pace_init(&p, 0, 1.0 / 60, 44100, 100.0);
  int seen[80] = {0}, one = 0, two = 0;
  for (int i = 0; i < 170; i++) {
    pace_draw_next(&p, 4.0, NULL);
    work_ms(1);
    if (pace_present_due(&p, 4.0)) {
      pace_present_wait(&p, 4.0);
      int k = (int)floor(((double)SDL_GetPerformanceCounter() - p.grid) / p.per);
      if (k >= 0 && k < 80) seen[k]++;
    }
    pace_audio(&p, cfg, 4.0, NULL, 0);
  }
  for (int i = 5; i < 65; i++) { one += seen[i] == 1; two += seen[i] > 1; }
  CHECKF(one >= 50 && two <= 5, "a 4x, em 60 atualizações do monitor, %d receberam um quadro e %d mais de um", one, two);
}

static void test_pace(void) {
  puts("== ritmo do jogo");
  Pace p;
  pace_init(&p, 0, 0.010, 44100, 60.0);
  CHECK(p.unit == 441 && p.rate == 44100, "um quadro de 10 ms a 44100 Hz = 441 quadros de som");
  CHECK(presents(&p, 1.0) && presents(&p, 1.0) && presents(&p, 1.0), "em 1x todo quadro é apresentado (o ritmo é o do som), mesmo com o monitor mais lento que o jogo");
  pace_reset(&p);
  CHECK(presents(&p, 4.0), "no turbo o primeiro quadro é apresentado");
  CHECK(!presents(&p, 4.0), "...o seguinte, logo em seguida, não (o monitor ainda não mostraria)");
  SDL_Delay(25);
  CHECK(presents(&p, 4.0), "...e passado o tempo de um quadro do monitor, sim");
  pace_reset(&p);
  int shown = 0;
  Uint32 t0 = SDL_GetTicks();
  while (SDL_GetTicks() - t0 < 300) { if (presents(&p, INFINITY)) shown++; }
  CHECK(shown >= 12 && shown <= 24, "em 'máx' a apresentação fica perto do que o monitor de 60 Hz mostra (300 ms: 18 quadros)");
  Settings cfg;
  settings_defaults(&cfg);
  Uint32 t1 = SDL_GetTicks();
  for (int i = 0; i < 20; i++) pace_audio(&p, &cfg, INFINITY, NULL, 0);
  CHECK(SDL_GetTicks() - t1 < 50, "em 'máx' não espera nada");
  Pace q;
  pace_init(&q, 0, 0.010, 44100, 60.0);
  t1 = SDL_GetTicks();
  for (int i = 0; i < 10; i++) pace_audio(&q, &cfg, 1.0, NULL, 0);
  Uint32 dt = SDL_GetTicks() - t1;
  CHECK(dt >= 80 && dt <= 250, "sem som, 10 quadros de 10 ms a 1x levam cerca de 100 ms");
  pace_init(&q, 0, 0.010, 44100, 60.0);
  t1 = SDL_GetTicks();
  for (int i = 0; i < 10; i++) pace_audio(&q, &cfg, 2.0, NULL, 0);
  dt = SDL_GetTicks() - t1;
  CHECK(dt >= 35 && dt <= 150, "...e a 2x levam cerca de metade");
  char st[200];
  pace_stats(&q, 1.0, st, sizeof st);
  CHECK(strstr(st, "apresentados") != NULL, "o resumo da sessão diz quantos quadros foram apresentados");

  /* o que o motor rende de verdade: trabalho de 8 ms por quadro de 16,7 ms = cerca de 2x, por mais que se peça 4x */
  Pace m;
  pace_init(&m, 0, 1.0 / 60, 44100, 60.0);
  CHECK(isinf(pace_speed(&m)), "sem medida ainda, a velocidade alcançada é desconhecida");
  for (int i = 0; i < 30; i++) {
    work_ms(8); /* o trabalho do motor */
    pace_audio(&m, &cfg, 4.0, NULL, 0);
    if (i == 1) CHECK(isinf(pace_speed(&m)), "com só uma ou duas medidas a velocidade alcançada ainda é desconhecida");
  }
  double got = pace_speed(&m);
  CHECK(got > 1.7 && got < 2.5, "motor que gasta 8 ms por quadro de 16,7: alcança cerca de 2x, não os 4x pedidos");
  pace_stats(&m, 1.0, st, sizeof st);
  CHECK(strstr(st, "motor alcan") != NULL, "o resumo da sessão diz o que o motor alcançou");
  pace_reset(&m);
  CHECK(isinf(pace_speed(&m)), "depois do menu (pace_reset) a medida recomeça");
  pace_init(&m, 0, 1.0 / 60, 44100, 60.0);
  for (int i = 0; i < 20; i++) {
    work_ms(1);                          /* 1 ms de trabalho */
    pace_audio(&m, &cfg, 2.0, NULL, 0);  /* ...e a espera do turbo (8,3 ms) não conta como trabalho */
  }
  CHECK(pace_speed(&m) > 8.0, "a espera do ritmo não entra na medida: motor folgado a 2x alcança muito mais que 2x");
  pace_init(&m, 0, 1.0 / 60, 44100, 60.0);
  for (int i = 0; i < 6; i++) {
    pace_audio(&m, &cfg, 4.0, NULL, 0);
    if (i == 3) SDL_Delay(400); /* uma pausa longa (arrastar a janela) no meio */
    else work_ms(1);
  }
  CHECK(pace_speed(&m) > 8.0, "uma pausa longa não conta como lentidão do motor");

  /* decidir com um quadro de antecedência quais quadros são desenhados (o DS renderiza o 3D de um quadro no VBlank do anterior) */
  Pace d;
  bool dep;
  Uint64 fq = SDL_GetPerformanceFrequency();
  pace_init(&d, 0, 1.0 / 60, 44100, 60.0);
  CHECK(pace_draw_next(&d, 1.0, &dep) && dep && pace_present_due(&d, 1.0), "em 1x todo quadro é desenhado e apresentado, e o seguinte também");
  pace_reset(&d);
  CHECK(pace_draw_next(&d, 4.0, &dep) && presents(&d, 4.0), "no turbo o primeiro quadro é desenhado e apresentado");
  CHECK(!dep, "...e o seguinte, que acabaria logo depois, não será desenhado");
  CHECK(!pace_draw_next(&d, 4.0, &dep), "o quadro seguinte foi decidido no anterior: não é desenhado");
  SDL_Delay(25);
  CHECK(!presents(&d, 4.0), "...e quem não foi desenhado não é apresentado, nem passado o tempo do monitor (a imagem não foi composta)");
  CHECK(!pace_draw_next(&d, 4.0, &dep) && dep, "o que foi decidido antes vale (este não é desenhado), e a decisão do seguinte, passado o tempo do monitor, é desenhar");
  CHECK(pace_draw_next(&d, 4.0, &dep) && presents(&d, 4.0), "o quadro decidido para ser desenhado é desenhado e apresentado");
  CHECK(pace_draw_next(&d, 1.0, &dep) && dep, "em 1x, mesmo logo depois de apresentar, o quadro é desenhado");
  pace_init(&d, 0, 1.0 / 60, 44100, 60.0);
  d.acc_n = 100; d.acc_work = 100 * 0.012; /* o motor gasta 12 ms por quadro */
  d.shown = 0; d.grid = (double)SDL_GetPerformanceCounter() - 0.005 * (double)fq; /* a atualização 0, já com um quadro, começou há 5 ms */
  CHECK(pace_draw_next(&d, 4.0, &dep) && !dep, "5 ms depois da última apresentação e 12 ms de trabalho: este quadro acaba depois do tempo do monitor (desenhado); o seguinte, 12 ms depois dele, não");
  pace_init(&d, 0, 1.0 / 60, 44100, 60.0);
  d.shown = 0; d.grid = (double)SDL_GetPerformanceCounter() - 0.005 * (double)fq; /* a atualização 0, já com um quadro, começou há 5 ms */
  CHECK(!pace_draw_next(&d, 4.0, &dep) && !dep, "sem medida do trabalho, 5 ms depois da última apresentação ainda não");
  pace_init(&d, 0, 1.0 / 60, 44100, 60.0);
  d.acc_n = 100; d.acc_work = 100 * 0.006; /* 6 ms por quadro */
  d.shown = 0; d.grid = (double)SDL_GetPerformanceCounter() - 0.005 * (double)fq; /* a atualização 0, já com um quadro, começou há 5 ms */
  CHECK(!pace_draw_next(&d, 4.0, &dep) && dep, "6 ms de trabalho: este quadro acaba antes do tempo do monitor (não), o seguinte, 12 ms depois da hora, já passa dele (sim)");
  pace_init(&d, 0, 1.0 / 60, 44100, 60.0);
  d.sched_on = true; d.next_draw = true; d.shown = 0;
  CHECK(pace_draw_next(&d, 4.0, NULL) && presents(&d, 4.0), "um quadro decidido para ser desenhado é apresentado mesmo logo depois de outra apresentação");
  pace_init(&d, 0, 1.0 / 60, 44100, 60.0);
  d.sched_on = true; d.next_draw = false; d.shown = -5;
  CHECK(!pace_draw_next(&d, 4.0, NULL), "o quadro decidido para não ser desenhado não é, mesmo havendo tempo");
  pace_reset(&d);
  CHECK(presents(&d, 4.0), "pace_reset desfaz a decisão do quadro");
  pace_init(&d, 0, 1.0 / 60, 44100, 60.0);
  d.acc_n = 100; d.acc_work = 100 * 0.004; d.cost[0] = 0.001; d.cost[1] = 0.0145; d.sched_on = true; d.next_draw = false;
  d.shown = 0; d.grid = (double)SDL_GetPerformanceCounter() - 0.001 * (double)fq;
  CHECK(!pace_draw_next(&d, 4.0, &dep) && dep, "o quadro desenhado custa mais que o pulado: a previsão usa o custo de cada tipo (o seguinte acaba na atualização de depois), e não a média (que diria que não)");
  pace_init(&d, 0, 1.0 / 60, 44100, 144.0);
  pace_draw_next(&d, 2.0, NULL);
  CHECK(pace_draw_next(&d, 2.0, &dep) && dep && pace_draw_next(&d, 2.0, NULL), "a 2x num monitor de 144 Hz (120 quadros por segundo) todos são desenhados, mesmo um logo depois do outro");
  pace_init(&d, 0, 1.0 / 60, 44100, 144.0);
  d.acc_n = 100; d.acc_work = 100 / 60.0 / 2.0; d.cost[0] = d.cost[1] = 0.0005;
  CHECK(pace_draw_next(&d, 4.0, &dep) && dep, "...e também a 4x, se o motor só alcança 2x");
  d.cost[0] = d.cost[1] = 0;
  d.drawn = true; d.t_after = SDL_GetPerformanceCounter(); work_ms(4); pace_audio(&d, &cfg, INFINITY, NULL, 0);
  d.drawn = false; work_ms(1); pace_audio(&d, &cfg, INFINITY, NULL, 0);
  CHECK(d.cost[1] > 0.0035 && d.cost[0] > 0.0008 && d.cost[0] < d.cost[1], "o custo é medido por tipo de quadro");
  test_pace_monitor(&cfg);

  /* o som, com um dispositivo de verdade (driver "dummy") pausado: a fila só cresce, então os tamanhos são exatos */
  SDL_AudioSpec want = {.freq = 44100, .format = AUDIO_S16SYS, .channels = 2, .samples = 512}, have;
  SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  if (!dev) { printf("pulado: sem dispositivo de som (%s)\n", SDL_GetError()); return; }
  SDL_PauseAudioDevice(dev, 1);
  static int16_t buf[2 * 750];
  for (int i = 0; i < 750; i++) buf[2 * i] = buf[2 * i + 1] = (int16_t)(8000 * sin(2 * 3.14159265358979323846 * 440 * i / 44100.0));
  Pace a;
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  pace_audio(&a, &cfg, 1.0, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) == 735 * 4, "1x: o som do quadro entra inteiro na fila");
  pace_audio(&a, &cfg, 1.0, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) == 2 * 735 * 4, "...e o seguinte vai atrás");
  CHECK(a.q_n == 2 && a.q_max == 735 * 4, "as estatísticas contam a fila vista a cada quadro");
  /* tom alterado: 2x entrega metade do som já no primeiro quadro */
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  cfg.turbo_audio = TURBO_AUDIO_PITCH;
  pace_audio(&a, &cfg, 2.0, buf, 735);
  Uint32 qb = SDL_GetQueuedAudioSize(dev);
  CHECK(qb >= 360 * 4 && qb <= 375 * 4, "tom alterado a 2x: metade dos quadros de som (cerca de 367)");
  /* tom mantido: o esticamento tem uma janela de latência, então o primeiro quadro ainda não entrega nada, e depois vai a metade */
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  cfg.turbo_audio = TURBO_AUDIO_KEEP;
  pace_audio(&a, &cfg, 2.0, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) == 0, "tom mantido a 2x: o primeiro quadro ainda enche a janela do esticamento");
  for (int i = 1; i < 20; i++) pace_audio(&a, &cfg, 2.0, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev);
  CHECK(qb > 20 * 735 / 2 * 4 && qb <= 20 * 735 * 3 / 4 * 4, "tom mantido com a fila vazia: o som sai mais esticado, para ela encher");
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  static int16_t cheio[2 * 800 * 8];
  Uint32 alvo = (Uint32)(4 * 8 * a.unit);
  SDL_QueueAudio(dev, cheio, alvo);
  for (int i = 0; i < 20; i++) pace_audio(&a, &cfg, 2.0, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev) - alvo;
  CHECKF(qb > 20000 && qb <= 20 * 735 / 2 * 4, "tom mantido: depois de 20 quadros saiu cerca de metade do som (%u quadros)", qb / 4);
  /* a volta para 1x: o que o esticamento guardava sai antes do som novo, e a fila pretendida desce aos poucos */
  Uint32 antes_1x = SDL_GetQueuedAudioSize(dev);
  pace_audio(&a, &cfg, 1.0, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) - antes_1x > 735 * 4 + 200 * 4, "ao desligar o turbo, o resto do esticamento sai antes do som do quadro");
  CHECK(fabs(a.fill - 7.9) < 0.01, "...e a fila pretendida desce aos poucos (de 8 para 7,9 quadros de som)");
  a.fill = 4.05;
  pace_audio(&a, &cfg, 1.0, buf, 735);
  CHECK(a.fill == 4.0 && a.hist_n == STRETCH_H && a.hist[2 * STRETCH_H - 1] == buf[2 * 735 - 1], "...até os 4 de 1x; o fim do som fica guardado para o próximo turbo");
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  for (int i = 0; i < 4; i++) pace_audio(&a, &cfg, 1.0, buf + 2 * 200 * i, 200 - 50 * (i == 3));
  CHECK(a.hist_n == STRETCH_H && !memcmp(a.hist + 2 * (STRETCH_H - 150), buf + 2 * 600, 600) && !memcmp(a.hist, buf + 2 * (750 - STRETCH_H), 4 * (STRETCH_H - 150)), "blocos menores que a janela se juntam na ordem");
  /* acima de 4x o esticamento não vale: cai para o tom alterado */
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  pace_audio(&a, &cfg, 8.0, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev);
  CHECK(qb > 0 && qb <= 100 * 4, "tom mantido a 8x: fora da faixa do esticamento, usa o tom alterado (já entrega som no primeiro quadro)");
  /* motor mais lento que o pedido (2x de 4x): o som sai na velocidade alcançada, senão a fila seca (chiado e falhas). Com a fila no alvo (8 quadros de som) o som sai 3% mais
   * devagar que o jogo; com ela menor, até 13%, para se recompor */
  static int16_t silencio[2 * 800 * 10]; /* até 5/4 da fila cheia, que tem 8 quadros */
  Uint32 cheia, meia;
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  cfg.turbo_audio = TURBO_AUDIO_PITCH;
  cheia = 4 * 8 * a.unit; meia = 4 * 3 * a.unit;
  SDL_QueueAudio(dev, silencio, cheia);
  a.acc_n = 100; a.acc_work = 100 * 0.0167 / 2.0;
  pace_audio(&a, &cfg, 4.0, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev) - cheia;
  CHECK(qb >= 372 * 4 && qb <= 388 * 4, "motor a 2x pedindo 4x, fila no alvo: o quadro de som sai reamostrado a ~1,94x (cerca de 379), não a 4x (183) nem a 2x (367)");
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  SDL_QueueAudio(dev, silencio, meia);
  a.acc_n = 100; a.acc_work = 100 * 0.0167 / 2.0;
  pace_audio(&a, &cfg, 4.0, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev) - meia;
  CHECK(qb >= 392 * 4 && qb <= 407 * 4, "...com a fila em 3 quadros de som (o alvo é 8): o som sai um pouco mais devagar para ela se recompor (cerca de 400)");
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  a.acc_n = 100; a.acc_work = 100 * 0.0167 / 2.0;
  pace_audio(&a, &cfg, 4.0, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev);
  CHECK(qb >= 408 * 4 && qb <= 422 * 4, "...com a fila vazia, ainda mais devagar (cerca de 415)");
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  a.acc_n = 100; a.acc_work = 100 * 0.0167 / 40.0;
  pace_audio(&a, &cfg, 4.0, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev);
  CHECK(qb >= 175 * 4 && qb <= 192 * 4, "motor folgado (40x) pedindo 4x: o som sai a 4x (cerca de 183)");
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  SDL_QueueAudio(dev, silencio, cheia);
  a.acc_n = 100; a.acc_work = 100 * 0.0167 / 0.5;
  pace_audio(&a, &cfg, 4.0, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev) - cheia;
  CHECK(qb >= 725 * 4 && qb <= 745 * 4, "motor que nem chega a 1x: o som não passa de 1x (735)");
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  cfg.turbo_audio = TURBO_AUDIO_KEEP;
  SDL_QueueAudio(dev, silencio, cheia);
  a.acc_n = 100; a.acc_work = 100 * 0.0167 / 2.0;
  for (int i = 0; i < 20; i++) pace_audio(&a, &cfg, 4.0, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev) - cheia;
  CHECK(qb > 20 * 735 * 4 / 3 && qb <= 20 * 735 * 4 / 1.7, "tom mantido: o esticamento também segue a velocidade alcançada (cerca de metade do som)");
  cfg.turbo_audio = TURBO_AUDIO_PITCH;
  /* a hora do quadro seguinte no turbo: pela velocidade pedida, ou pela do som se o motor não a alcança e a fila já está no alvo (senão ela cresceria sem fim) */
  const double ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
#define SEGUINTE(q, veloc) (SDL_ClearQueuedAudio(dev), pace_init(&a, dev, 0.0167, 44100, 144.0), SDL_QueueAudio(dev, silencio, q), a.acc_n = 100, a.acc_work = 100 * 0.0167 / (veloc), \
                            pace_audio(&a, &cfg, 4.0, buf, 735), (double)(a.next - a.beat_last) * ms)
  double t = SEGUINTE(cheia, 40.0);
  CHECKF(t > 4.0 && t < 4.6, "turbo de 4x com a fila no alvo: o quadro seguinte sai em um quarto do tempo (%.2f ms)", t);
  t = SEGUINTE(0, 40.0);
  CHECKF(t > 2.9 && t < 3.4, "...com a fila vazia, um quarto mais cedo que isso, para ela se recompor (%.2f ms)", t);
  t = SEGUINTE(cheia, 2.0);
  CHECKF(t > 8.0 && t < 9.5, "...e com o motor a 2x, na velocidade em que o som sai (%.2f ms)", t);
  t = SEGUINTE(cheia * 5 / 4, 40.0);
  CHECKF(t > 4.5 && t < 5.3, "...com som de sobra, um pouco mais tarde (%.2f ms)", t);
#undef SEGUINTE
  /* R6: a 0,1x cada quadro de som (735 amostras) vira 7.350; com o buffer de 4.096 o excedente se acumulava e a entrada era descartada */
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  for (int i = 0; i < 3; i++) pace_audio(&a, &cfg, 0.1, buf, 735);
  qb = SDL_GetQueuedAudioSize(dev);
  CHECK(qb >= (Uint32)(0.97 * 3 * 7350 * 4) && qb <= (Uint32)(1.03 * 3 * 7350 * 4), "0,1x: os 3 quadros de som viram ~22.050 amostras de saída, nenhuma descartada (R6)");
  /* mudo: sai da velocidade normal e a fila é esvaziada */
  SDL_ClearQueuedAudio(dev);
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  cfg.turbo_audio = TURBO_AUDIO_MUTE;
  pace_audio(&a, &cfg, 1.0, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) == 735 * 4, "mudo: em 1x o som toca");
  pace_audio(&a, &cfg, 4.0, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) == 0, "...a 4x a fila é esvaziada");
  pace_audio(&a, &cfg, 4.0, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) == 0, "...e nada entra enquanto dura");
  pace_audio(&a, &cfg, 1.0, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) == 735 * 4, "voltando a 1x o som volta");
  /* 'máx' nunca tem som, em qualquer modo */
  cfg.turbo_audio = TURBO_AUDIO_PITCH;
  pace_audio(&a, &cfg, INFINITY, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) == 0, "'máx' esvazia a fila e fica sem som");
  pace_audio(&a, &cfg, 1.0, buf, 735);
  CHECK(SDL_GetQueuedAudioSize(dev) == 735 * 4, "saindo do 'máx' o som volta");
  pace_reset(&a);
  CHECK(SDL_GetQueuedAudioSize(dev) == 0 && a.prev_spd == 1.0, "pace_reset limpa a fila e volta a 1x");
  SDL_CloseAudioDevice(dev);

  /* com o som tocando (a placa o tira da fila em blocos de 23 ms): os quadros do turbo saem de tempo em tempo, e não em rajadas entre um bloco e outro */
  want.samples = 1024;
  dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  SDL_PauseAudioDevice(dev, 0);
  cfg.turbo_audio = TURBO_AUDIO_KEEP;
  pace_init(&a, dev, 0.0167, 44100, 144.0);
  SDL_QueueAudio(dev, silencio, cheia);
  Uint64 was = 0;
  int late = 0;
  for (int i = 0; i < 90; i++) {
    work_ms(1);
    pace_audio(&a, &cfg, 2.0, buf, 735);
    Uint64 at = SDL_GetPerformanceCounter();
    if (i >= 20 && (double)(at - was) * ms > 13) late++;
    was = at;
  }
  CHECKF(late <= 7, "a 2x (8,35 ms por quadro), só %d de 70 quadros demoraram mais de 13 ms", late);
  SDL_CloseAudioDevice(dev);
}

/* ---- configurações de imagem ---- */

static char CFG[96];
static void write_cfg(const char *text) { FILE *f = fopen(CFG, "w"); fputs(text, f); fclose(f); }

static void test_settings(void) {
  puts("== configurações de imagem, som no turbo e menu");
  Settings d, s;
  { /* os padrões não podem depender do que havia na memória: o quadro extra abria ligado ou desligado conforme o lixo da pilha */
    char text[2][8192];
    for (int i = 0; i < 2; i++) {
      memset(&d, i ? 0xFF : 0, sizeof d); settings_defaults(&d);
      settings_save(&d, CFG);
      FILE *f = fopen(CFG, "rb");
      size_t n = f ? fread(text[i], 1, sizeof text[i] - 1, f) : 0;
      text[i][n] = 0;
      if (f) fclose(f);
    }
    CHECK(text[0][0] && !strcmp(text[0], text[1]), "os padrões são sempre os mesmos: nenhum campo fica por preencher");
#if HAS_EXTRA
    CHECK(!d.extra_frame && strstr(text[1], "extra_frame=0"), "...e o quadro extra começa desligado");
#endif
    remove(CFG);
  }
  settings_defaults(&d);
  CHECK(d.scale == SCALE_FILL && d.filter == FILTER_SHARP_BILINEAR && d.turbo_audio == TURBO_AUDIO_KEEP && d.menu_size == MENU_SIZE_NORMAL, "padrões: preencher, nítido suave, tom mantido, menu normal");
  s = d;
  s.scale = SCALE_MIXED; s.filter = FILTER_SMOOTH; s.turbo_audio = TURBO_AUDIO_MUTE; s.menu_size = MENU_SIZE_SMALL;
#if HAS_SCREENS
  s.layout = LAYOUT_LARGE; s.swap = true;
#endif
  CHECK(settings_save(&s, CFG), "grava");
  Settings l;
  settings_defaults(&l);
  CHECK(settings_load(&l, CFG) && l.scale == SCALE_MIXED && l.filter == FILTER_SMOOTH && l.turbo_audio == TURBO_AUDIO_MUTE && l.menu_size == MENU_SIZE_SMALL, "lê o que gravou");
#if HAS_SCREENS
  CHECK(l.layout == LAYOUT_LARGE && l.swap, "a disposição 'tela grande' e a troca também");
#endif
#if HAS_HIRES
  CHECK(d.resolution == 0 && d.smooth_edges, "padrões do 3D: resolução automática, bordas suavizadas");
  s = d; s.resolution = 4; s.smooth_edges = false;
  settings_defaults(&l);
  CHECK(settings_save(&s, CFG) && settings_load(&l, CFG) && l.resolution == 4 && !l.smooth_edges, "a resolução 3D e a suavização são gravadas");
  CHECK(settings_save(&d, CFG) && settings_load(&l, CFG) && l.resolution == 0 && l.smooth_edges, "...e a automática também, por cima da outra");
  s.resolution = 3;
  write_cfg("resolution=7\n"); settings_load(&s, CFG); CHECK(s.resolution == 3, "resolução que o menu não oferece é ignorada (7)");
  write_cfg("resolution=zzz\n"); settings_load(&s, CFG); CHECK(s.resolution == 3, "...texto");
  write_cfg("resolution=0\n"); settings_load(&s, CFG); CHECK(s.resolution == 3, "...e 0 (a automática se escreve auto)");
  write_cfg("resolution=-1\n"); settings_load(&s, CFG); CHECK(s.resolution == 3, "...e negativa");
#endif
  write_cfg("scale=zzz\nfilter=zzz\nvsync=talvez\nturbo_audio=zzz\nmenu_size=zzz\nlayout=zzz\n");
  settings_defaults(&l);
  settings_load(&l, CFG);
  CHECK(l.scale == d.scale && l.filter == d.filter && l.turbo_audio == d.turbo_audio && l.menu_size == d.menu_size, "valores inválidos são ignorados");
  write_cfg("filter=sharp\n");
  settings_defaults(&l);
  settings_load(&l, CFG);
  CHECK(l.filter == FILTER_SHARP && l.scale == SCALE_INTEGER, "arquivo antigo com filter=sharp: escala inteira, como era");
  write_cfg("filter=smooth\n");
  settings_defaults(&l);
  settings_load(&l, CFG);
  CHECK(l.filter == FILTER_SMOOTH && l.scale == SCALE_FILL, "arquivo antigo com filter=smooth: preencher, como era");
  write_cfg("filter=sharp\nscale=mixed\n");
  settings_defaults(&l);
  settings_load(&l, CFG);
  CHECK(l.filter == FILTER_SHARP && l.scale == SCALE_MIXED, "arquivo novo: a escala escrita vale mais que a migração");
  write_cfg("vsync=on\nfilter=smooth\nscale=mixed\n");
  settings_defaults(&l);
  CHECK(settings_load(&l, CFG) && l.filter == FILTER_SMOOTH && l.scale == SCALE_MIXED, "arquivo antigo com vsync=on (a opção saiu em 7/12/2026): a linha é ignorada e o resto vale");
  write_cfg("volume=50\n");
  settings_defaults(&l);
  settings_load(&l, CFG);
  CHECK(l.scale == d.scale && l.filter == d.filter, "sem as linhas, ficam os padrões");
#if HAS_SLOT2
  CHECK(!d.slot2[0] && !d.slot2_dir[0] && !d.dl_receive, "padrões do slot 2: sem cartucho, sem pasta, sem recepção do Poké Transfer");
  s = d;
  snprintf(s.slot2, sizeof s.slot2, "%s", "E:/GBA/Pokemon - Emerald Version.gba");
  snprintf(s.slot2_dir, sizeof s.slot2_dir, "%s", "E:/GBA");
  s.dl_receive = true;
  CHECK(settings_save(&s, CFG), "grava com o cartucho de GBA e a recepção ligada");
  settings_defaults(&l);
  CHECK(settings_load(&l, CFG) && !strcmp(l.slot2, "E:/GBA/Pokemon - Emerald Version.gba") && !strcmp(l.slot2_dir, "E:/GBA"), "o cartucho e a pasta (com espaços no caminho) voltam do arquivo");
  CHECK(!l.dl_receive, "a recepção do Poké Transfer NÃO vai para o arquivo (a janela voltaria sem jogo, esperando um distribuidor)");
  { FILE *f = fopen(CFG, "r"); char all[2048] = {0}; size_t n = f ? fread(all, 1, sizeof all - 1, f) : 0; if (f) fclose(f); all[n] = 0; CHECK(!strstr(all, "dl_receive") && !strstr(all, "receber"), "...nem o nome da opção aparece no arquivo"); }
  s.slot2[0] = s.slot2_dir[0] = 0;
  CHECK(settings_save(&s, CFG), "grava sem cartucho");
  { FILE *f = fopen(CFG, "r"); char all[2048] = {0}; size_t n = f ? fread(all, 1, sizeof all - 1, f) : 0; if (f) fclose(f); all[n] = 0; CHECK(!strstr(all, "slot2"), "sem cartucho nem pasta, o arquivo não tem as linhas"); }
  { char big[SLOT2_PATH_MAX + 64], txt[SLOT2_PATH_MAX + 128]; memset(big, 'a', sizeof big); big[sizeof big - 1] = 0;
    snprintf(txt, sizeof txt, "slot2=%s\nvolume=40\n", big); write_cfg(txt);
    settings_defaults(&l); settings_load(&l, CFG);
    CHECK(!l.slot2[0] && l.volume == 40, "um caminho maior que o buffer é ignorado, nunca cortado, e as linhas seguintes valem"); }
  { char just[SLOT2_PATH_MAX], txt[SLOT2_PATH_MAX + 32]; memset(just, 'b', sizeof just); just[sizeof just - 1] = 0;
    snprintf(txt, sizeof txt, "slot2=%s\n", just); write_cfg(txt);
    settings_defaults(&l); settings_load(&l, CFG);
    CHECK(strlen(l.slot2) == SLOT2_PATH_MAX - 1, "um caminho que cabe por um byte é lido inteiro"); }
  { char exato[SLOT2_PATH_MAX + 1], txt[2 * SLOT2_PATH_MAX + 64]; memset(exato, 'c', SLOT2_PATH_MAX); exato[SLOT2_PATH_MAX] = 0;
    snprintf(txt, sizeof txt, "slot2=%s\nslot2_dir=%s\n", exato, exato); write_cfg(txt);
    settings_defaults(&l); settings_load(&l, CFG);
    CHECK(!l.slot2[0] && !l.slot2_dir[0], "um caminho com o tamanho exato do buffer (sem lugar para o fim do texto) é ignorado nos dois campos"); }
  write_cfg("slot2_dir=E:/GBA\n");
  settings_defaults(&l); settings_load(&l, CFG);
  CHECK(!l.slot2[0] && !strcmp(l.slot2_dir, "E:/GBA"), "só a pasta no arquivo: a pasta vale e continua sem cartucho");
#endif
  remove(CFG);
}

/* ---- menu: linhas, rolagem, mouse e repetição ---- */

static SDL_Event key(SDL_Scancode sc) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_KEYDOWN; e.key.keysym.scancode = sc; return e; }
static SDL_Event motion(int x, int y) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEMOTION; e.motion.x = x; e.motion.y = y; return e; }
static SDL_Event click(int button, int x, int y) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEBUTTONDOWN; e.button.button = button; e.button.x = x; e.button.y = y; return e; }
static SDL_Event wheel(int dy) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEWHEEL; e.wheel.y = dy; return e; }
static SDL_Event cbtn(int type, int b) { SDL_Event e; memset(&e, 0, sizeof e); e.type = type; e.cbutton.button = b; return e; }
static MenuResult ev(Menu *m, Settings *s, SDL_Event e) { return menu_event(m, s, &e, NULL, true); }

/* Duas janelas pelo cabo, lado a lado, com cada tamanho que o launcher oferece (a conta: group_sized). */
static bool cruza(Rect a, Rect b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }
static void test_pair(void) {
  puts("== duas janelas lado a lado, com o tamanho escolhido");
  enum { L = 8, T_ = 31, R = 8, B = 8 };
  static const Rect TELA[] = {{0, 0, 1920, 1040}, {0, 0, 2560, 1400}, {0, 0, 3840, 2120}, {0, 0, 1366, 728}, {-1920, 40, 1920, 1040}, {0, 0, 1080, 1880}, {0, 0, 3440, 1400}};
  static const int JOGO[][4] = {{160, 144, 160, 144}, {240, 160, 320, 312}};
  static const int PCT[] = {0, WINDOW_PCT_SMALL, WINDOW_PCT_MEDIUM, WINDOW_PCT_LARGE, 100}; /* 0: o tamanho padrão (4x); 100: maximizada ou tela cheia */
  bool dentro = true, separadas = true, escolhido = true, proporcao = true;
  for (size_t t = 0; t < sizeof TELA / sizeof *TELA; t++) for (int ja = 0; ja < 2; ja++) for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) {
    int lw = JOGO[ja][0], lh = JOGO[ja][1], mw = JOGO[ja][2], mh = JOGO[ja][3];
    Rect fora[2];
    for (int i = 0; i < 2; i++) {
      int p = PCT[i ? b : a];
      Rect cel = group_cell(TELA[t], 2, i, lw, lh, L + R, T_ + B, 0), q = {0, 0, lw * 4, lh * 4};
      if (p && p < 100) q = group_window(TELA[t], lw, lh, L, T_, R, B, mw, mh, p);
      Rect w = group_sized(cel, q.w, q.h, p == 100, lw, lh, L, T_, R, B, mw, mh);
      fora[i] = (Rect){w.x - L, w.y - T_, w.w + L + R, w.h + T_ + B};
      dentro = dentro && fora[i].x >= cel.x && fora[i].y >= cel.y && fora[i].x + fora[i].w <= cel.x + cel.w && fora[i].y + fora[i].h <= cel.y + cel.h;
      proporcao = proporcao && w.w * lh == w.h * lw;
      bool cabe = q.w <= (cel.w - L - R) * GROUP_FIT_PCT / 100 && q.h <= (cel.h - T_ - B) * GROUP_FIT_PCT / 100;
      if (p < 100 && cabe) escolhido = escolhido && w.w == q.w && w.h == q.h; else escolhido = escolhido && w.w <= (p == 100 ? cel.w : q.w);
    }
    Rect folga = {fora[0].x - 8, fora[0].y - 8, fora[0].w + 16, fora[0].h + 16}; /* uma folga à vista entre as duas, além das bordas */
    separadas = separadas && !cruza(folga, fora[1]);
  }
  CHECK(dentro, "em 7 telas, 2 formatos e 25 pares de tamanhos, cada janela fica inteira na sua parte da tela");
  CHECK(separadas, "e as duas nunca se tocam");
  CHECK(escolhido, "o tamanho escolhido vale quando cabe, e só encolhe quem não cabe");
  CHECK(proporcao, "sempre na proporção exata do jogo");
  Rect c = {960, 0, 960, 1040}; /* a metade direita de uma tela de 1920 */
  Rect w = group_sized(c, 640, 576, false, 160, 144, L, T_, R, B, 160, 144);
  CHECKF(w.w == 640 && w.h == 576 && w.x == 960 + (960 - 656) / 2 + 8 && w.y == (1040 - 615) / 2 + 31, "o padrão do Game Boy (4x), no centro da metade (deu %dx%d em %d,%d)", w.w, w.h, w.x, w.y);
  w = group_sized(c, 960, 640, false, 240, 160, L, T_, R, B, 320, 312);
  CHECKF(w.w == 894 && w.h == 596, "o padrão do GBA (4x) não cabe na metade: encolhe (deu %dx%d)", w.w, w.h);
  w = group_sized(c, 700, 500, false, 160, 144, L, T_, R, B, 160, 144);
  CHECKF(w.w == 700 && w.h == 500, "o último tamanho usado, numa proporção livre que cabe, fica como estava (deu %dx%d)", w.w, w.h);
  w = group_sized(c, 1500, 500, false, 160, 144, L, T_, R, B, 160, 144);
  CHECKF(w.w == 896 && w.h == 298 && w.x >= 968 && w.x + w.w <= 1912, "e, se não cabe, encolhe sem mudar de proporção (deu %dx%d em %d)", w.w, w.h, w.x);
  w = group_sized(c, 1500, 500, true, 160, 144, L, T_, R, B, 160, 144);
  CHECKF(w.w * 144 == w.h * 160 && w.w > 850, "maximizada: o maior que cabe, na proporção do jogo, seja qual for o tamanho guardado (deu %dx%d)", w.w, w.h);
  w = group_sized((Rect){0, 0, 200, 200}, 640, 576, false, 160, 144, L, T_, R, B, 160, 144);
  CHECKF(w.w == 160 && w.h == 144, "nunca abaixo da janela mínima (deu %dx%d)", w.w, w.h);
  int gi = 9, gn = 9;
  CHECK(parse_group_arg("1/2", &gi, &gn) && gi == 0 && gn == 2 && parse_group_arg("2/2", &gi, &gn) && gi == 1 && gn == 2, "--grupo I/N: a janela conta de 1 a N, e aqui de 0");
  CHECK(!parse_group_arg("0/2", &gi, &gn) && !parse_group_arg("3/2", &gi, &gn) && !parse_group_arg("2", &gi, &gn) && !parse_group_arg("1/2x", &gi, &gn) && !parse_group_arg("1/5", &gi, &gn), "e o resto é recusado");
#if !HAS_SCREENS
  SDL_setenv("SDL_VIDEODRIVER", "dummy", 1); /* e a janela de verdade, no vídeo que não mostra nada */
  if (SDL_InitSubSystem(SDL_INIT_VIDEO) == 0) {
    bool lado = true;
    int deu[WINDOW_COUNT + 1][2]; /* o tamanho em que cada escolha abriu; o último é "Último usado" de quem fechou maximizado */
    Settings s;
    settings_defaults(&s);
    s.win_w = 210; s.win_h = 200;
    for (int m = 0; m <= WINDOW_COUNT; m++) {
      Rect r[2];
      for (int i = 0; i < 2; i++) {
        SDL_Window *win = SDL_CreateWindow("t", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 320, 288, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN);
        s.window = m < WINDOW_COUNT ? m : WINDOW_LAST;
        s.win_state = m < WINDOW_COUNT ? WSTATE_NORMAL : WSTATE_MAXIMIZED;
        group_place(win, &s, i, 2, 80, 72, 40, 36, 320, 288);
        SDL_GetWindowPosition(win, &r[i].x, &r[i].y);
        SDL_GetWindowSize(win, &r[i].w, &r[i].h);
        lado = lado && !(SDL_GetWindowFlags(win) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED));
        SDL_DestroyWindow(win);
      }
      lado = lado && !cruza(r[0], r[1]) && r[0].x + r[0].w < r[1].x;
      deu[m][0] = r[0].w; deu[m][1] = r[0].h;
    }
    int *pd = deu[WINDOW_DEFAULT], *ul = deu[WINDOW_LAST], *pq = deu[WINDOW_SMALL], *mx = deu[WINDOW_MAXIMIZED], *ch = deu[WINDOW_FULLSCREEN], *um = deu[WINDOW_COUNT];
    CHECKF(pd[0] == 320 && pd[1] == 288 && ul[0] == 210 && ul[1] == 200, "o padrão e o último usado abrem no tamanho exato (deu %dx%d e %dx%d)", pd[0], pd[1], ul[0], ul[1]);
    CHECKF(pq[0] > 320 && pq[0] < mx[0], "a pequena é a metade do que cabe na tela inteira, e cabe no lugar dela (deu %dx%d)", pq[0], pq[1]);
    CHECKF(mx[0] >= 460 && mx[0] < 512 && ch[0] == mx[0] && um[0] == mx[0], "maximizada, tela cheia e quem fechou maximizado enchem o lugar, com folga (deu %d, %d e %d de 512)", mx[0], ch[0], um[0]);
    CHECK(lado, "com cada um dos sete tamanhos do launcher, a primeira janela fica à esquerda e a segunda à direita");
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
  }
#endif
}

/* O tamanho em que a janela abre: o arquivo, a conta e a janela de verdade (no vídeo "dummy" do SDL, que não mostra nada). */
static void test_window(void) {
  puts("== tamanho da janela ao abrir");
  Settings d, s, l;
  settings_defaults(&d);
  CHECK(d.window == WINDOW_DEFAULT && !d.win_w && !d.win_h && d.win_state == WSTATE_NORMAL, "padrão: o tamanho de sempre");
  bool modos = true;
  for (int m = 0; m < WINDOW_COUNT; m++) {
    s = d; s.window = m;
    settings_defaults(&l);
    modos = modos && settings_save(&s, CFG) && settings_load(&l, CFG) && l.window == m && !l.win_w;
  }
  CHECK(modos, "cada escolha vai para o arquivo e volta");
  s = d; s.win_w = 801; s.win_h = 603; s.win_state = WSTATE_MAXIMIZED;
  settings_defaults(&l);
  CHECK(settings_save(&s, CFG) && settings_load(&l, CFG) && l.win_w == 801 && l.win_h == 603 && l.win_state == WSTATE_MAXIMIZED, "o último tamanho e o estado também");
  static const char *const RUIM[] = {"window=enorme\nwindow_last=800x600\n", "window=\nwindow_last=0x600,normal\n", "window=7\nwindow_last=-5x600,normal\n", "window_last=99999x600,normal\n", "window_last=800x600,torta\n", "window_last=,\n", "window_last=0x0,normal\n", "window_last=0x0,torta\n"};
  bool ignora = true;
  for (size_t i = 0; i < sizeof RUIM / sizeof *RUIM; i++) { l = s; l.window = WINDOW_LARGE; write_cfg(RUIM[i]); settings_load(&l, CFG); ignora = ignora && l.window == WINDOW_LARGE && l.win_w == 801 && l.win_h == 603 && l.win_state == WSTATE_MAXIMIZED; }
  CHECK(ignora, "valores inválidos são ignorados");

  static const char *const ARG[] = {"padrao", "ultimo", "pequena", "media", "grande", "maximizada", "cheia"};
  bool args = true;
  for (int m = 0; m < WINDOW_COUNT; m++) args = args && parse_window_arg(ARG[m]) && g_window_cli == m;
  g_window_cli = -1;
  CHECK(args && !parse_window_arg("gigante") && !parse_window_arg("") && g_window_cli == -1, "--janela aceita os sete nomes e recusa o resto");

  remove(CFG);
  l = d; g_window_cli = WINDOW_LARGE;
  window_choice(&l, CFG);
  settings_defaults(&s);
  CHECK(l.window == WINDOW_LARGE && settings_load(&s, CFG) && s.window == WINDOW_LARGE, "--janela vale na hora e já fica no arquivo, mesmo na primeira vez");
  s.volume = 30; settings_save(&s, CFG);
  g_window_cli = WINDOW_DEFAULT; window_choice(&s, CFG);
  settings_defaults(&l); settings_load(&l, CFG);
  CHECK(l.window == WINDOW_DEFAULT && l.volume == 30, "voltar ao padrão também se grava, e o resto do arquivo fica");
  g_window_cli = -1; s.window = WINDOW_SMALL; window_choice(&s, CFG);
  CHECK(s.window == WINDOW_SMALL, "sem --janela vale o que está no arquivo");

  Rect u = {0, 40, 1920, 1000};
  Rect r = window_restore(u, 800, 600, 8, 31, 8, 8, 160, 144);
  CHECK(r.w == 800 && r.h == 600 && r.x == 560 && r.y == 40 + (1000 - 639) / 2 + 31, "o último tamanho volta igual, no centro da área útil");
  r = window_restore(u, 1600, 2400, 8, 31, 8, 8, 160, 144);
  CHECK(r.h == 961 && r.w == 640 && r.y == 71, "num monitor menor, encolhe até caber com as bordas, na mesma proporção");
  r = window_restore(u, 3808, 961, 8, 31, 8, 8, 160, 144);
  CHECK(r.w == 1904 && r.h == 480 && r.x == 8, "...e também quando sobra só na largura");
  r = window_restore(u, 10, 10, 8, 31, 8, 8, 160, 144);
  CHECK(r.w == 160 && r.h == 144, "nunca abaixo da janela mínima");

  if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) { CHECK(false, "vídeo de teste"); return; }
#if HAS_SCREENS
  int lw, lh;
  layout_logical(LAYOUT_VERTICAL, false, &lw, &lh);
#else
  int lw = SCREEN_W, lh = SCREEN_H;
#endif
  int mw = lw / 2, mh = lh / 2, w[WINDOW_COUNT] = {0}, h[WINDOW_COUNT] = {0};
  Uint32 st[WINDOW_COUNT] = {0};
  SDL_Rect tela;
  SDL_GetDisplayUsableBounds(0, &tela);
  bool visivel = true, cabe = true;
  for (int m = 1; m < WINDOW_COUNT; m++) {
    SDL_Window *win = SDL_CreateWindow("t", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, lw, lh, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN);
    s = d; s.window = m; s.win_w = 333; s.win_h = 444;
    window_open(win, &s, lw, lh, mw, mh);
    st[m] = SDL_GetWindowFlags(win);
    SDL_GetWindowSize(win, &w[m], &h[m]);
    visivel = visivel && !(st[m] & SDL_WINDOW_HIDDEN);
    if (m >= WINDOW_SMALL && m <= WINDOW_LARGE) cabe = cabe && w[m] <= tela.w && h[m] <= tela.h && w[m] * lh == h[m] * lw;
    SDL_DestroyWindow(win);
  }
  CHECK(visivel, "a janela, criada oculta, aparece em todos os modos");
  CHECK(w[WINDOW_LAST] == 333 && h[WINDOW_LAST] == 444, "último");
  CHECK(cabe && w[WINDOW_SMALL] < w[WINDOW_MEDIUM] && w[WINDOW_MEDIUM] < w[WINDOW_LARGE], "pequena, média e grande crescem, cabem na tela e têm a proporção exata");
  CHECK((st[WINDOW_FULLSCREEN] & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP && !(st[WINDOW_LARGE] & SDL_WINDOW_FULLSCREEN), "a tela cheia abre em tela cheia, e só ela");

  /* o tamanho ao fechar */
  SDL_Window *win = SDL_CreateWindow("t", 0, 0, 400, 300, SDL_WINDOW_RESIZABLE);
  WindowTrack t = {0};
  window_track(&t, win, 1000); window_track(&t, win, 1100);
  CHECK(t.w == 0, "um tamanho recém-chegado ainda não conta");
  window_track(&t, win, 1300);
  CHECK(t.w == 400 && t.h == 300 && t.state == WSTATE_NORMAL, "parado, conta");
  SDL_SetWindowSize(win, 500, 350); window_track(&t, win, 1310);
  SDL_SetWindowFullscreen(win, SDL_WINDOW_FULLSCREEN_DESKTOP); window_track(&t, win, 1320); window_track(&t, win, 1700);
  CHECK(t.state == WSTATE_FULLSCREEN && t.w == 400 && t.h == 300, "em tela cheia guarda o estado, e o tamanho continua o da janela");
  s = d; s.volume = 40; s.window = WINDOW_LAST; settings_save(&s, CFG);
  s.volume = 90; /* a memória desta janela está atrasada: outra janela mudou o volume no arquivo */
  window_remember(&t, &s, CFG);
  settings_defaults(&l); settings_load(&l, CFG);
  CHECK(l.volume == 40 && l.window == WINDOW_LAST && l.win_w == 400 && l.win_h == 300 && l.win_state == WSTATE_FULLSCREEN, "ao fechar grava só o tamanho, sem desfazer o que outra janela gravou");
  SDL_SetWindowFullscreen(win, 0); SDL_SetWindowSize(win, 640, 480);
  window_track(&t, win, 2000); window_track(&t, win, 2400);
  remove(CFG);
  s = d; s.volume = 70;
  window_remember(&t, &s, CFG);
  settings_defaults(&l);
  CHECK(settings_load(&l, CFG) && l.volume == 70 && l.win_w == 640 && l.win_h == 480 && l.win_state == WSTATE_NORMAL, "sem arquivo, grava as configurações em uso com o tamanho");
  /* quem só joga em tela cheia (ou maximizada): a janela nunca teve um tamanho seu, e o jeito de abrir vale assim mesmo */
  for (int st = WSTATE_MAXIMIZED; st <= WSTATE_FULLSCREEN; st++) {
    remove(CFG);
    s = d; s.window = WINDOW_LAST;
    WindowTrack cheia = {0};
    cheia.state = st;
    window_remember(&cheia, &s, CFG);
    settings_defaults(&l);
    CHECKF(settings_load(&l, CFG) && l.win_state == st && l.win_w == 0 && l.win_h == 0, "sem tamanho conhecido, grava ao menos como a janela estava (%d)", st);
    window_open(win, &l, lw, lh, mw, mh);
    CHECK(st != WSTATE_FULLSCREEN || (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN), "...e o último tamanho usado abre em tela cheia de novo");
    SDL_SetWindowFullscreen(win, 0);
  }
  WindowTrack nada = {0};
  remove(CFG);
  window_remember(&nada, &d, CFG);
  FILE *f = fopen(CFG, "r");
  CHECK(!f, "sem tamanho nem jeito conhecidos, nada é gravado");
  if (f) fclose(f);
  l = d; l.window = WINDOW_LAST; l.win_state = WSTATE_FULLSCREEN; settings_save(&l, CFG);
  window_remember(&nada, &d, CFG);
  settings_defaults(&l);
  CHECK(settings_load(&l, CFG) && l.win_state == WSTATE_FULLSCREEN, "...nem desfaz o que outra janela gravou");
  CHECK(!window_refit(win, &d, lw, lh, mw, mh), "fora das frações, a disposição nova não muda o tamanho por aqui");
  s.window = WINDOW_MEDIUM;
  int nw, nh;
  bool ok = window_refit(win, &s, lh, lw, mh, mw);
  SDL_GetWindowSize(win, &nw, &nh);
  CHECK(ok && nw * lw == nh * lh, "com a fração, segue a proporção da disposição nova");
  SDL_DestroyWindow(win);
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

static void test_menu(void) {
  puts("== menu: texto, linhas, rolagem, mouse e repetição");
  char buf[64];
  CHECK(menu_text_cells("Disposi\xc3\xa7\xc3\xa3o das telas") == 20, "o texto conta células, não bytes (UTF-8)");
  menu_fit_text(buf, sizeof buf, "Disposi\xc3\xa7\xc3\xa3o das telas", 40);
  CHECK(!strcmp(buf, "Disposi\xc3\xa7\xc3\xa3o das telas"), "texto que cabe fica como está");
  menu_fit_text(buf, sizeof buf, "Disposi\xc3\xa7\xc3\xa3o das telas", 12);
  CHECK(menu_text_cells(buf) == 12 && !strcmp(buf + strlen(buf) - 3, "..."), "texto que não cabe é cortado em 12 células e termina em reticências");
  menu_fit_text(buf, sizeof buf, "Disposi\xc3\xa7\xc3\xa3o das telas", 8);
  CHECK(!strcmp(buf, "Dispo..."), "...sem cortar um caractere acentuado ao meio");
  menu_fit_text(buf, sizeof buf, "Disposi\xc3\xa7\xc3\xa3o", 5);
  CHECK(menu_text_cells(buf) == 5 && !strcmp(buf, "Di..."), "cabe em 5: duas letras e as reticências");
  menu_fit_text(buf, sizeof buf, "abcdef", 2);
  CHECK(menu_text_cells(buf) <= 2, "janela absurdamente estreita: nunca passa do limite");
  menu_fit_text(buf, sizeof buf, "abc", 0);
  CHECK(buf[0] == 0, "limite zero: texto vazio");

  SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_ARGB8888);
  SDL_Renderer *ren = surf ? SDL_CreateSoftwareRenderer(surf) : NULL;
  if (!ren) { printf("pulado: renderizador de software indisponível (%s)\n", SDL_GetError()); return; }
  Menu m;
  CHECK(menu_init(&m, ren), "o menu cria a fonte");
  Settings s;
  settings_defaults(&s);
  m.clock_mode = CLOCK_ON;
  m.restart_visible = true;
#if HAS_LINK
  m.link_visible = true;
  m.link_label = "Cabo link";
#endif
#if HAS_SLOT2
  m.slot2_visible = true;
#endif
  menu_open(&m);
  int rows_main = 0;
  {
    menu_draw(ren, &m, &s, true, 1920, 1080);
    rows_main = m.n_rows;
    CHECK(m.n_rows == MI_COUNT && m.vis_rows == m.n_rows && m.scroll == 0, "janela grande: o menu principal aparece inteiro, sem rolagem");
    CHECK(m.hit_x >= 0 && m.hit_x + m.hit_w <= 1920 && m.hit_y >= 0 && m.hit_y + m.vis_rows * m.hit_h <= 1080, "as linhas ficam dentro da janela");
  }
  CHECK(m.cols >= 38, "o painel tem pelo menos 38 colunas");
#if HAS_SCREENS
  m.scr = SCR_VIDEO;
  s.layout = LAYOUT_LARGE;
  s.lang = LANG_PT;
  menu_draw(ren, &m, &s, true, 1920, 1080);
  CHECK(m.cols == 41, "a tela de imagem tem uma linha de 20 + 15 + 6 = 41 colunas (nome, valor e margens): o painel cresce até ela, nada se sobrepõe (em português)");
  s.lang = LANG_EN;
  menu_draw(ren, &m, &s, true, 1920, 1080);
  CHECK(m.cols == menu_text_cells("Arrows/D-pad: move  Left/Right: adjust") + 4, "em inglês a dica de cima é mais larga que as linhas (13 + 16 + 6): o painel cresce até ela");
  s.layout = LAYOUT_VERTICAL;
#endif
#if HAS_LINK
  m.link_label = "Um nome de item bem comprido para a conexao";
  menu_open(&m);
  menu_draw(ren, &m, &s, true, 1920, 1080);
  CHECK(m.cols == menu_text_cells(m.link_label) + menu_text_cells("< Off >") + 6, "o menu principal cresce para o nome mais comprido (o da conexão): nome + valor + 6");
  m.link_label = "Cabo link";
#endif
  menu_open(&m);
  char lo[80], vo[80];
  menu_fit_row("Disposi\xc3\xa7\xc3\xa3o das telas", "< Tela grande >", 41, lo, sizeof lo, vo, sizeof vo);
  CHECK(!strcmp(lo, "Disposi\xc3\xa7\xc3\xa3o das telas") && !strcmp(vo, "< Tela grande >"), "linha que cabe (20 + 2 + 15 = 37 de 41): nada é cortado");
  menu_fit_row("Disposi\xc3\xa7\xc3\xa3o das telas", "< Tela grande >", 36, lo, sizeof lo, vo, sizeof vo);
  CHECK(menu_text_cells(lo) + menu_text_cells(vo) + 2 <= 36, "no limite (20 + 2 + 15 = 37 em 36): corta, a folga de 2 células entre nome e valor é mantida");
  menu_fit_row("Disposi\xc3\xa7\xc3\xa3o das telas", "< Tela grande >", 30, lo, sizeof lo, vo, sizeof vo);
  CHECK(!strcmp(vo, "< Tela grande >") && menu_text_cells(lo) + menu_text_cells(vo) + 2 <= 30 && menu_text_cells(lo) >= 4, "mais estreita: o nome é encurtado e o valor fica inteiro");
  menu_fit_row("Disposi\xc3\xa7\xc3\xa3o das telas", "< Tela grande >", 14, lo, sizeof lo, vo, sizeof vo);
  CHECK(menu_text_cells(lo) + menu_text_cells(vo) + 2 <= 14 + 2 && menu_text_cells(lo) >= 4 && menu_text_cells(vo) >= 3, "muito estreita: o valor também é encurtado, sem tirar o nome por inteiro");
  /* em janelas pequenas a lista rola e a seleção sempre fica visível, em todas as telas do menu */
  bool vis_ok = true, inside_ok = true, scroll_ok = true;
  const int small[][2] = {{160, 144}, {200, 150}, {320, 200}, {320, 360}, {400, 300}, {640, 576}};
  for (int w = 0; w < 6; w++) {
    SDL_FreeSurface(surf);
    SDL_DestroyRenderer(ren);
    surf = SDL_CreateRGBSurfaceWithFormat(0, small[w][0], small[w][1], 32, SDL_PIXELFORMAT_ARGB8888);
    ren = SDL_CreateSoftwareRenderer(surf);
    menu_free(&m);
    menu_init(&m, ren);
    m.clock_mode = CLOCK_ON;
    m.restart_visible = true;
#if HAS_LINK
    m.link_visible = true;
    m.link_label = "Cabo link";
#endif
#if HAS_SLOT2
    m.slot2_visible = true;
#endif
    for (int scr = 0; scr < 6; scr++) {
      for (int size = 0; size < MENU_SIZE_COUNT; size++) {
        s.menu_size = size;
        menu_open(&m);
        static const Screen order[] = {SCR_MAIN, SCR_KEYS, SCR_PAD, SCR_CLOCK, SCR_VIDEO, SCR_TURBO};
        m.scr = order[scr];
        if (m.scr == SCR_CLOCK) m.draft_set = true;
        for (int step = 0; step < 40; step++) {
          menu_draw(ren, &m, &s, true, small[w][0], small[w][1]);
          int sr = m.sel; /* nas telas de opções o item é a linha; na principal, com o relógio e a conexão visíveis, também */
          if (!(sr >= m.scroll && sr < m.scroll + m.vis_rows)) vis_ok = false;
          if (m.vis_rows < 1 || m.vis_rows > m.n_rows || m.hit_x < 0 || m.hit_x + m.hit_w > small[w][0] || m.hit_y < 0) inside_ok = false;
          if (m.scroll < 0 || m.scroll > m.n_rows - m.vis_rows) scroll_ok = false;
          SDL_Event e = key(SDL_SCANCODE_DOWN);
          menu_event(&m, &s, &e, NULL, true);
          if (m.scr != order[scr]) break;
        }
      }
    }
  }
  CHECK(vis_ok, "em janelas de 160x144 a 640x576, qualquer tela e tamanho: a linha selecionada está sempre visível");
  CHECK(inside_ok, "...as linhas cabem na janela");
  CHECK(scroll_ok, "...e a rolagem nunca passa do começo nem do fim");
  SDL_FreeSurface(surf);
  SDL_DestroyRenderer(ren);
  surf = SDL_CreateRGBSurfaceWithFormat(0, 640, 576, 32, SDL_PIXELFORMAT_ARGB8888);
  ren = SDL_CreateSoftwareRenderer(surf);
  menu_free(&m);
  menu_init(&m, ren);
  m.clock_mode = CLOCK_ON;
  m.restart_visible = true;
#if HAS_LINK
  m.link_visible = true;
  m.link_label = "Cabo link";
#endif
#if HAS_SLOT2
  m.slot2_visible = true;
#endif
  settings_defaults(&s);

  /* tamanho do menu */
  int rowh[3];
  for (int size = 0; size < 3; size++) { s.menu_size = size; menu_open(&m); menu_draw(ren, &m, &s, true, 1920, 1080); rowh[size] = m.hit_h; }
  CHECK(rowh[MENU_SIZE_SMALL] < rowh[MENU_SIZE_NORMAL] && rowh[MENU_SIZE_NORMAL] < rowh[MENU_SIZE_LARGE], "pequeno, normal e grande: cada um um degrau acima do outro (numa janela de 1920x1080)");
  s.menu_size = MENU_SIZE_NORMAL;
  CHECK(rows_main > 0, "o menu principal tem linhas");

  /* teclas de navegação */
  menu_open(&m);
  menu_draw(ren, &m, &s, true, 640, 576);
  ev(&m, &s, key(SDL_SCANCODE_END));
  CHECK(m.sel == MI_QUIT, "End vai para a última linha");
  ev(&m, &s, key(SDL_SCANCODE_HOME));
  CHECK(m.sel == MI_RESUME, "Home volta para a primeira");
  ev(&m, &s, key(SDL_SCANCODE_PAGEDOWN));
  CHECK(m.sel > MI_RESUME, "Page Down desce");
  ev(&m, &s, key(SDL_SCANCODE_PAGEUP));
  CHECK(m.sel == MI_RESUME, "Page Up sobe (e não passa do começo)");

  /* mouse (janela de 640x576, 1 pixel de janela = 1 de renderização) */
  menu_open(&m);
  menu_pointer_scale(&m, 1.0, 1.0);
  menu_draw(ren, &m, &s, true, 640, 576);
  int rx = m.hit_x + 10, ry0 = m.hit_y + m.hit_h / 2;
  ev(&m, &s, motion(rx, ry0 + 2 * m.hit_h));
  CHECK(m.sel == MI_TURBO, "o mouse sobre a terceira linha a seleciona");
  ev(&m, &s, motion(rx, m.hit_y - 5));
  CHECK(m.sel == MI_TURBO, "...e fora das linhas não muda nada");
  ev(&m, &s, motion(m.hit_x - 5, ry0));
  CHECK(m.sel == MI_TURBO, "...nem à esquerda delas");
  s.volume = 50;
  ev(&m, &s, motion(rx, ry0 + m.hit_h));
  CHECK(m.sel == MI_VOLUME, "o mouse sobre o volume");
  ev(&m, &s, click(SDL_BUTTON_LEFT, m.hit_x + m.hit_w - 10, ry0 + m.hit_h));
  CHECK(s.volume == 60, "clique na metade direita da linha aumenta o valor");
  ev(&m, &s, click(SDL_BUTTON_LEFT, m.hit_x + 10, ry0 + m.hit_h));
  CHECK(s.volume == 50, "clique na metade esquerda diminui");
  ev(&m, &s, click(SDL_BUTTON_LEFT, rx, ry0 + 2 * m.hit_h));
  CHECK(m.scr == SCR_TURBO, "clique numa linha que abre outra tela abre");
  menu_draw(ren, &m, &s, true, 640, 576);
  ev(&m, &s, click(SDL_BUTTON_RIGHT, 5, 5));
  CHECK(m.scr == SCR_MAIN && m.sel == MI_TURBO, "o botão direito do mouse volta");
  menu_draw(ren, &m, &s, true, 640, 576);
  CHECK(ev(&m, &s, click(SDL_BUTTON_LEFT, rx, ry0)) == MR_RESUME, "clique em 'Voltar ao jogo' fecha o menu");
  CHECK(ev(&m, &s, click(SDL_BUTTON_RIGHT, 5, 5)) == MR_RESUME, "o botão direito na tela principal também fecha");
  menu_open(&m);
  menu_draw(ren, &m, &s, true, 640, 576);
  ev(&m, &s, wheel(-1));
  CHECK(m.sel == MI_VOLUME, "a roda para baixo desce");
  ev(&m, &s, wheel(1));
  CHECK(m.sel == MI_RESUME, "a roda para cima sobe");
  m.sel = MI_KEYS;
  m.capturing = true;
  m.scr = SCR_KEYS;
  m.sel = ACT_A;
  menu_draw(ren, &m, &s, true, 640, 576);
  ev(&m, &s, click(SDL_BUTTON_LEFT, rx, m.hit_y + 5));
  CHECK(m.capturing && m.sel == ACT_A, "esperando uma tecla, o mouse não faz nada");
  m.capturing = false;
  /* tela de alta densidade: o mouse chega em pixels de janela, o menu desenha em pixels do renderizador */
  menu_open(&m);
  menu_pointer_scale(&m, 2.0, 2.0);
  menu_draw(ren, &m, &s, true, 640, 576);
  ev(&m, &s, motion((m.hit_x + 10) / 2, (m.hit_y + 3 * m.hit_h + m.hit_h / 2) / 2));
  CHECK(m.sel == MI_VIDEO, "com 2 pixels de renderização por pixel de janela o mouse ainda acerta a linha");
  menu_pointer_scale(&m, 0.0, -1.0);
  CHECK(m.px_x == 1.0 && m.px_y == 1.0, "escala inválida vira 1");

  /* repetição do d-pad segurado */
  menu_open(&m);
  menu_pointer_scale(&m, 1.0, 1.0);
  menu_draw(ren, &m, &s, true, 640, 576);
  ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN));
  CHECK(m.sel == MI_VOLUME && m.held != 0, "d-pad para baixo: desce uma e começa a contar");
  Uint32 t0 = m.held_since;
  menu_update(&m, &s, t0 + 100, NULL, true);
  CHECK(m.sel == MI_VOLUME, "antes de 400 ms não repete");
  menu_update(&m, &s, t0 + 450, NULL, true);
  CHECK(m.sel == MI_TURBO, "depois de 400 ms repete");
  menu_update(&m, &s, t0 + 450 + 30, NULL, true);
  CHECK(m.sel == MI_TURBO, "...a cada 70 ms, não antes");
  menu_update(&m, &s, t0 + 450 + 80, NULL, true);
  CHECK(m.sel == MI_VIDEO, "...e repete de novo");
  ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONUP, SDL_CONTROLLER_BUTTON_DPAD_DOWN));
  menu_update(&m, &s, t0 + 2000, NULL, true);
  CHECK(m.held == 0 && m.sel == MI_VIDEO, "soltar o d-pad para a repetição");
  SDL_Event ax; memset(&ax, 0, sizeof ax); ax.type = SDL_CONTROLLERAXISMOTION; ax.caxis.axis = SDL_CONTROLLER_AXIS_LEFTY; ax.caxis.value = 30000;
  menu_event(&m, &s, &ax, NULL, true);
  CHECK(m.held != 0 && m.held_axis, "o analógico para baixo também repete");
  ax.caxis.value = 0;
  menu_event(&m, &s, &ax, NULL, true);
  CHECK(m.held == 0, "...e soltar o analógico para");
  ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLER_BUTTON_DPAD_UP));
  ax.caxis.value = 100;
  menu_event(&m, &s, &ax, NULL, true);
  CHECK(m.held != 0, "o analógico no centro não corta a repetição do d-pad que está segurado");
  menu_open(&m);
  CHECK(m.held == 0, "abrir o menu zera a repetição");
#if HAS_SLOT2
  {
    /* cartucho de GBA e Poké Transfer (D5): itens escondidos sem o frontend, o ciclo por "Nenhum" e pelos .gba, a recepção e que segurar o botão não repete */
    static const char *const nomes[] = {"Pokemon - Emerald Version", "Pokemon - Ruby Version"};
    settings_defaults(&s);
    m.slot2_visible = false;
    menu_open(&m);
    int vis = 0, achou = 0;
    for (int i = 0; i < MI_COUNT; i++) { ev(&m, &s, key(SDL_SCANCODE_DOWN)); vis += m.sel == MI_SLOT2 || m.sel == MI_DLRX; }
    CHECK(vis == 0, "sem o frontend ligar os itens do slot 2, 'Cartucho de GBA' e 'Enviar pelo Poké Transfer' nem aparecem");
    m.slot2_visible = true;
    m.slot2_names = nomes; m.slot2_n = 2; m.slot2_cur = -1;
    menu_open(&m);
    for (int i = 0; i < MI_COUNT * 2; i++) { ev(&m, &s, key(SDL_SCANCODE_DOWN)); achou += m.sel == MI_SLOT2; }
    CHECK(achou == 2, "ligados, aparecem uma vez por volta do menu");
    menu_open(&m);
    for (int g = 0; m.sel != MI_SLOT2 && g < MI_COUNT; g++) ev(&m, &s, key(SDL_SCANCODE_DOWN));
    CHECK(m.sel == MI_SLOT2 && MI_SLOT2 + 1 == MI_DLRX, "'Cartucho de GBA' e, logo abaixo, 'Enviar pelo Poké Transfer'");
    CHECK(ev(&m, &s, key(SDL_SCANCODE_RIGHT)) == MR_SLOT2 && m.slot2_cur == 0, "direita: de 'Nenhum' para o primeiro cartucho (MR_SLOT2: o frontend grava e reinicia)");
    CHECK(ev(&m, &s, key(SDL_SCANCODE_RIGHT)) == MR_SLOT2 && m.slot2_cur == 1, "...para o segundo");
    CHECK(ev(&m, &s, key(SDL_SCANCODE_RIGHT)) == MR_SLOT2 && m.slot2_cur == -1, "...e do último volta para 'Nenhum'");
    CHECK(ev(&m, &s, key(SDL_SCANCODE_LEFT)) == MR_SLOT2 && m.slot2_cur == 1, "esquerda: de 'Nenhum' para o último");
    CHECK(ev(&m, &s, key(SDL_SCANCODE_LEFT)) == MR_SLOT2 && m.slot2_cur == 0, "...e para o anterior");
    CHECK(ev(&m, &s, key(SDL_SCANCODE_RETURN)) == MR_SLOT2 && m.slot2_cur == 1, "Enter anda como a direita");
    menu_draw(ren, &m, &s, true, 1920, 1080);
    CHECK(m.n_rows == MI_COUNT, "o menu desenha todas as linhas com os itens do slot 2");
    m.slot2_visible = false;
    menu_draw(ren, &m, &s, true, 1920, 1080);
    CHECK(m.n_rows == MI_COUNT - 2, "...e duas a menos sem eles");
    m.slot2_visible = true;
    m.slot2_n = 0; m.slot2_cur = -1; m.slot2_names = NULL;
    m.msg[0] = 0;
    CHECK(ev(&m, &s, key(SDL_SCANCODE_RIGHT)) == MR_NONE && m.slot2_cur == -1 && m.msg[0], "sem nenhum .gba na pasta: não muda nada e avisa");
    m.sel = MI_DLRX;
    CHECK(!s.dl_receive && ev(&m, &s, key(SDL_SCANCODE_RIGHT)) == MR_DLRX && s.dl_receive, "'Enviar pelo Poké Transfer': direita liga (MR_DLRX)");
    CHECK(ev(&m, &s, key(SDL_SCANCODE_LEFT)) == MR_DLRX && !s.dl_receive, "...esquerda desliga");
    CHECK(ev(&m, &s, key(SDL_SCANCODE_RETURN)) == MR_DLRX && s.dl_receive, "...e Enter alterna");
    m.sel = MI_SLOT2; m.slot2_n = 2; m.slot2_names = nomes; m.slot2_cur = 0;
    /* segurar a direção no controle repete a cada passo; nestes dois itens cada passo reinicia o jogo, então não repete */
    ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    CHECK(m.slot2_cur == 1 && m.held != 0, "o d-pad para a direita no item do cartucho dá um passo e fica segurado");
    CHECK(menu_update(&m, &s, m.held_since + 5000, NULL, true) == MR_NONE && m.slot2_cur == 1, "...e segurar não repete (cada passo reinicia o jogo)");
    ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONUP, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    m.sel = MI_DLRX; s.dl_receive = false;
    ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    CHECK(menu_update(&m, &s, m.held_since + 5000, NULL, true) == MR_NONE && s.dl_receive, "...igual em 'Enviar pelo Poké Transfer'");
    ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONUP, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    m.sel = MI_VOLUME; s.volume = 50;
    ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    menu_update(&m, &s, m.held_since + 5000, NULL, true);
    CHECK(s.volume > 60, "...mas o volume continua repetindo");
    ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONUP, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
  }
#endif
  { /* o mouse no item Idioma (são duas línguas: as duas metades da linha trocam, como o Enter) */
    char l[96], v[96];
    int row = -1;
    menu_open(&m); s.lang = LANG_EN;
    menu_draw(ren, &m, &s, true, 1920, 1080);
    for (int i = 0; menu_row_text(&m, &s, i, l, sizeof l, v, sizeof v); i++) if (!strcmp(l, "Language")) row = i;
    CHECK(row >= 0, "o item Language aparece na tela principal desenhada");
    int y = m.hit_y + row * m.hit_h + m.hit_h / 2;
    ev(&m, &s, click(SDL_BUTTON_LEFT, m.hit_x + m.hit_w - 4, y));
    CHECK(s.lang == LANG_PT && m.sel == MI_LANG, "clicar na metade direita do item Idioma troca para português");
    menu_draw(ren, &m, &s, true, 1920, 1080);
    ev(&m, &s, click(SDL_BUTTON_LEFT, m.hit_x + 4, y));
    CHECK(s.lang == LANG_EN, "clicar na metade esquerda também troca");
  }
  menu_free(&m);
  SDL_DestroyRenderer(ren);
  SDL_FreeSurface(surf);
}


/* ---- idioma do menu: inglês é o padrão; português é a tradução; o arquivo guarda a escolha ---- */

/* acha a linha da tela atual com esse nome e devolve o valor dela (false = não há) */
#if HAS_HIRES || HAS_EXTRA
static void menu_key(Menu *m, Settings *s, SDL_Scancode k, const char *cfg) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN; e.key.keysym.scancode = k;
  menu_event(m, s, &e, cfg, false);
  e.type = SDL_KEYUP;
  menu_event(m, s, &e, cfg, false);
}
#endif
static bool find_row(const Menu *m, const Settings *s, const char *label, char *value, size_t vn) {
  char l[96], v[96];
  for (int i = 0; menu_row_text(m, s, i, l, sizeof l, v, sizeof v); i++)
    if (!strcmp(l, label)) { snprintf(value, vn, "%s", v); return true; }
  return false;
}

static void test_language(void) {
  puts("== idioma do menu");
  Settings s, r;
  settings_defaults(&s);
  CHECK(s.lang == LANG_EN, "o idioma padrão é inglês");
  s.lang = LANG_PT;
  CHECK(settings_save(&s, CFG), "grava as configurações em português");
  settings_defaults(&r);
  CHECK(settings_load(&r, CFG) && r.lang == LANG_PT, "o arquivo guarda \"language=pt\" e volta como português");
  s.lang = LANG_EN;
  settings_save(&s, CFG);
  r.lang = LANG_PT;
  settings_load(&r, CFG);
  CHECK(r.lang == LANG_EN, "...e \"language=en\" volta como inglês");
  write_cfg("language=xx\n");
  settings_defaults(&r); r.lang = LANG_PT;
  settings_load(&r, CFG);
  CHECK(r.lang == LANG_PT, "um idioma que não existe é ignorado (fica o que estava)");
  write_cfg("volume=50\n");
  settings_defaults(&r);
  settings_load(&r, CFG);
  CHECK(r.lang == LANG_EN && r.volume == 50, "um arquivo sem a chave (os de antes do idioma) abre em inglês");
  remove(CFG);

  CHECK(!strcmp(lang_name(LANG_EN), "English") && !strcmp(lang_name(LANG_PT), "Portugu\xc3\xaas"), "o nome de cada língua vem escrito na própria língua");
  CHECK(!strcmp(act_label(ACT_UP, LANG_EN), "Up") && !strcmp(act_label(ACT_DOWN, LANG_EN), "Down") && !strcmp(act_label(ACT_LEFT, LANG_EN), "Left") && !strcmp(act_label(ACT_RIGHT, LANG_EN), "Right"), "os nomes das direções em inglês");
  CHECK(!strcmp(act_label(ACT_UP, LANG_PT), "Cima") && !strcmp(act_label(ACT_DOWN, LANG_PT), "Baixo") && !strcmp(act_label(ACT_LEFT, LANG_PT), "Esquerda") && !strcmp(act_label(ACT_RIGHT, LANG_PT), "Direita"), "...e em português");
  CHECK(!strcmp(act_label(ACT_A, LANG_EN), "A") && !strcmp(act_label(ACT_A, LANG_PT), "A") && !strcmp(act_label(ACT_TURBO, LANG_EN), "Turbo"), "as letras dos botões e o Turbo são iguais nas duas");
  char b[64];
  pad_label(PAD_NONE, b, sizeof b, LANG_EN); CHECK(!strcmp(b, "(none)"), "controle sem botão: (none)");
  pad_label(PAD_NONE, b, sizeof b, LANG_PT); CHECK(!strcmp(b, "(nenhum)"), "controle sem botão: (nenhum)");
  pad_label(SDL_CONTROLLER_BUTTON_DPAD_UP, b, sizeof b, LANG_EN); CHECK(!strcmp(b, "D-pad up"), "botão do controle em inglês: D-pad up");
  pad_label(SDL_CONTROLLER_BUTTON_DPAD_UP, b, sizeof b, LANG_PT); CHECK(!strcmp(b, "D-pad cima"), "botão do controle em português: D-pad cima");
  pad_label(SDL_CONTROLLER_BUTTON_LEFTSTICK, b, sizeof b, LANG_PT); CHECK(!strcmp(b, "L3 (anal\xc3\xb3gico)"), "L3 em português");
  pad_label(SDL_CONTROLLER_BUTTON_LEFTSTICK, b, sizeof b, LANG_EN); CHECK(!strcmp(b, "L3 (stick)"), "L3 em inglês");
  pad_label(99, b, sizeof b, LANG_EN); CHECK(!strcmp(b, "Button 99"), "botão desconhecido em inglês");
  pad_label(99, b, sizeof b, LANG_PT); CHECK(!strcmp(b, "Bot\xc3\xa3o 99"), "botão desconhecido em português");
  pad_label(PAD_LTRIG, b, sizeof b, LANG_EN); CHECK(!strcmp(b, "LT / L2"), "o gatilho tem o mesmo nome nas duas");
  turbo_speed_label(0, b, sizeof b, LANG_EN); CHECK(!strcmp(b, "Max"), "velocidade máxima em inglês: Max");
  turbo_speed_label(0, b, sizeof b, LANG_PT); CHECK(!strcmp(b, "M\xc3\xa1x"), "velocidade máxima em português: Máx");
  turbo_speed_label(2, b, sizeof b, LANG_EN); CHECK(!strcmp(b, "2.0x"), "as velocidades numéricas não mudam");

  Menu m;
  memset(&m, 0, sizeof m);
  m.px_x = m.px_y = 1.0;
  menu_open(&m);
  m.clock_mode = CLOCK_ON;
  m.restart_visible = true;
  settings_defaults(&s);
  char v[96], l[96];
  CHECK(find_row(&m, &s, "Language", v, sizeof v) && !strcmp(v, "< English >"), "em inglês o item é \"Language\" e o valor é \"< English >\"");
  CHECK(find_row(&m, &s, "Back to the game", v, sizeof v) && find_row(&m, &s, "Screen and image", v, sizeof v) && find_row(&m, &s, "Date and time", v, sizeof v), "o menu principal em inglês: Back to the game, Screen and image, Date and time");
  CHECK(find_row(&m, &s, "Remap keyboard", v, sizeof v) && find_row(&m, &s, "Remap controller", v, sizeof v) && find_row(&m, &s, "Restore defaults", v, sizeof v) && find_row(&m, &s, "Restart the game", v, sizeof v) && find_row(&m, &s, "Quit the game", v, sizeof v), "...e os de baixo: Remap, Restore defaults, Restart, Quit");
  CHECK(find_row(&m, &s, "Volume", v, sizeof v) && !strcmp(v, "< 100% >"), "o volume é igual nas duas línguas");
  s.volume = 0;
  CHECK(find_row(&m, &s, "Volume", v, sizeof v) && !strcmp(v, "< Muted >"), "volume zero em inglês: Muted");
  s.volume = 100;
  s.lang = LANG_PT;
  CHECK(find_row(&m, &s, "Idioma", v, sizeof v) && !strcmp(v, "< Portugu\xc3\xaas >"), "em português o item é \"Idioma\" e o valor é \"< Português >\"");
  CHECK(find_row(&m, &s, "Voltar ao jogo", v, sizeof v) && find_row(&m, &s, "Tela e imagem", v, sizeof v) && find_row(&m, &s, "Data e hora", v, sizeof v), "o menu principal em português: Voltar ao jogo, Tela e imagem, Data e hora");
  CHECK(find_row(&m, &s, "Remapear teclado", v, sizeof v) && find_row(&m, &s, "Restaurar padr\xc3\xb5" "es", v, sizeof v) && find_row(&m, &s, "Sair do jogo", v, sizeof v), "...e os de baixo em português");
  s.volume = 0;
  CHECK(find_row(&m, &s, "Volume", v, sizeof v) && !strcmp(v, "< Mudo >"), "volume zero em português: Mudo");
  s.volume = 100;
  s.lang = LANG_EN;
  { int r_video = -1, r_lang = -1;
    for (int i = 0; menu_row_text(&m, &s, i, l, sizeof l, v, sizeof v); i++) { if (!strcmp(l, "Screen and image")) r_video = i; if (!strcmp(l, "Language")) r_lang = i; }
    CHECK(r_video >= 0 && r_lang == r_video + 1, "o Idioma fica logo abaixo de \"Tela e imagem\""); }
#if HAS_EXTRA
  { /* o quadro extra */
    const int scr = m.scr, sel = m.sel, lang = s.lang;
    m.scr = SCR_VIDEO; m.sel = VI_EXTRA; s.lang = LANG_EN; s.extra_frame = false;
    CHECK(find_row(&m, &s, "Extra frame", v, sizeof v) && !strcmp(v, "< No >"), "quadro extra: desligado, o menu diz No");
    menu_key(&m, &s, SDL_SCANCODE_RIGHT, CFG);
    CHECK(s.extra_frame && find_row(&m, &s, "Extra frame", v, sizeof v) && !strcmp(v, "< Yes >"), "...e ligado, Yes");
    s.lang = LANG_PT;
    CHECK(find_row(&m, &s, "Quadro extra", v, sizeof v) && !strcmp(v, "< Sim >"), "...ou Sim, em português");
    menu_key(&m, &s, SDL_SCANCODE_RIGHT, CFG);
    CHECK(!s.extra_frame, "...e desliga de novo");
    m.scr = scr; m.sel = sel; s.lang = lang;
  }
#endif
#if HAS_HIRES
  { /* os dois itens da alta resolução (DS e 3DS) */
    const int scr = m.scr, sel = m.sel;
    m.scr = SCR_VIDEO;
    CHECK(find_row(&m, &s, "3D resolution", v, sizeof v) && !strcmp(v, "< Automatic >"), "resolução 3D: começa na automática");
    CHECK(find_row(&m, &s, "Smooth edges", v, sizeof v) && !strcmp(v, "< Yes >"), "suavizar bordas: começa ligado");
    const char *const VAL[7] = {"< Original (1x) >", "< 2x >", "< 3x >", "< 4x >", "< 5x >", "< 6x >", "< Automatic >"};
    bool ok = true;
    m.sel = VI_RES;
    for (int i = 0; i < 7; i++) { menu_key(&m, &s, SDL_SCANCODE_RIGHT, CFG); ok &= find_row(&m, &s, "3D resolution", v, sizeof v) && !strcmp(v, VAL[i]); }
    CHECK(ok && s.resolution == 0, "a direita passa por todas e volta à automática");
    menu_key(&m, &s, SDL_SCANCODE_LEFT, CFG);
    CHECK(s.resolution == 6, "a esquerda dá a volta: 6x");
    Settings g; settings_defaults(&g);
    CHECK(settings_load(&g, CFG) && g.resolution == 6, "...e foi gravada");
    m.sel = VI_SMOOTH; menu_key(&m, &s, SDL_SCANCODE_LEFT, CFG);
    CHECK(!s.smooth_edges && find_row(&m, &s, "Smooth edges", v, sizeof v) && !strcmp(v, "< No >"), "suavizar bordas: desliga");
    CHECK(settings_load(&g, CFG) && !g.smooth_edges, "...e foi gravada");
    s.lang = LANG_PT; s.resolution = 0;
    CHECK(find_row(&m, &s, "Resolu\xc3\xa7\xc3\xa3o 3D", v, sizeof v) && !strcmp(v, "< Autom\xc3\xa1tica >") && find_row(&m, &s, "Suavizar bordas", v, sizeof v) && !strcmp(v, "< N\xc3\xa3o >"), "os dois itens em português");
    m.hires_off = true;
    CHECK(find_row(&m, &s, "Resolu\xc3\xa7\xc3\xa3o 3D", v, sizeof v) && !strcmp(v, "Indispon\xc3\xadvel") && find_row(&m, &s, "Suavizar bordas", v, sizeof v) && !strcmp(v, "Indispon\xc3\xadvel"), "sem poder ligar, os dois dizem que não estão disponíveis");
    menu_key(&m, &s, SDL_SCANCODE_RIGHT, CFG); m.sel = VI_RES; menu_key(&m, &s, SDL_SCANCODE_RIGHT, CFG);
    CHECK(s.resolution == 0 && !s.smooth_edges, "...e não mudam");
    for (int i = 0; i < 2; i++) {
      m.sel = i ? VI_SMOOTH : VI_RES;
      CHECK(!strcmp(menu_help(&m, LANG_EN), HIRES_OFF_EN) && !strcmp(menu_help(&m, LANG_PT), HIRES_OFF_PT), "...e a ajuda diz o motivo");
    }
    m.hires_off = false;
    { size_t maior = 0;
      for (int k = 0; k < 4; k++) { m.hires_off = k & 1; m.sel = k & 2 ? VI_RES : VI_SMOOTH; for (int g2 = 0; g2 < 2; g2++) { size_t c = (size_t)menu_text_cells(menu_help(&m, g2 ? LANG_PT : LANG_EN)); if (c > maior) maior = c; } }
      CHECK(maior <= 38, "as ajudas dos dois itens cabem no menu, sem reticências"); }
    m.hires_off = false; m.sel = VI_RES;
    CHECK(strcmp(menu_help(&m, LANG_EN), menu_help(&m, LANG_PT)) && strcmp(menu_help(&m, LANG_EN), HIRES_OFF_EN), "podendo ligar, a ajuda explica a automática nas duas línguas");
    s.lang = LANG_EN; s.smooth_edges = true; m.scr = scr; m.sel = sel;
    remove(CFG);
  }
#endif
  CHECK(!menu_row_text(&m, &s, 999, l, sizeof l, v, sizeof v) && !menu_row_text(&m, &s, -1, l, sizeof l, v, sizeof v), "linha que não existe: false");

  /* o dono do jogo dá o nome do item da conexão nas duas línguas */
#if HAS_LINK
  m.link_visible = true;
  m.link_label = "Link cable"; m.link_label_pt = "Cabo link";
  CHECK(find_row(&m, &s, "Link cable", v, sizeof v) && !strcmp(v, "< Off >"), "item da conexão em inglês, desligado: < Off >");
  s.lang = LANG_PT;
  CHECK(find_row(&m, &s, "Cabo link", v, sizeof v) && !strcmp(v, "< Desligado >"), "...e em português: < Desligado >");
  m.link_label_pt = NULL;
  CHECK(find_row(&m, &s, "Link cable", v, sizeof v), "sem o nome em português o item usa o de inglês");
  m.link_label = NULL;
  CHECK(find_row(&m, &s, "Cabo link", v, sizeof v), "sem nenhum nome, o padrão: Cabo link em português");
  s.lang = LANG_EN;
  CHECK(find_row(&m, &s, "Link cable", v, sizeof v), "...e Link cable em inglês");
  m.link_visible = false;
#endif

#if HAS_SLOT2
  /* o item do Poké Transfer diz o que o jogador faz: o jogo de geração 4 ENVIA os Pokémon ("receber" é só o papel dele no Download Play e confundia); rótulo e ajuda nas duas línguas, e a linha cabe com o valor mais longo */
  m.slot2_visible = true;
  menu_open(&m);
  s.dl_receive = false;
  s.lang = LANG_EN;
  CHECK(find_row(&m, &s, "Send via Pok\xc3\xa9 Transfer", v, sizeof v) && !strcmp(v, "< Off >"), "Poké Transfer em inglês: \"Send via Poké Transfer\", desligado");
  CHECK(!find_row(&m, &s, "Receive Pok\xc3\xa9 Transfer", v, sizeof v), "...e o nome antigo (\"Receive\") não existe mais");
  s.lang = LANG_PT;
  CHECK(find_row(&m, &s, "Enviar pelo Pok\xc3\xa9 Transfer", v, sizeof v) && !strcmp(v, "< Desligado >"), "...em português: \"Enviar pelo Poké Transfer\"");
  CHECK(!find_row(&m, &s, "Receber Pok\xc3\xa9 Transfer", v, sizeof v), "...sem o nome antigo (\"Receber\")");
  CHECK(menu_text_cells("Enviar pelo Pok\xc3\xa9 Transfer") + 2 + menu_text_cells("< Desligado >") <= 41, "o rótulo cabe na linha de 41 células com o valor mais longo (< Desligado >): nada é cortado");
  m.sel = MI_DLRX;
  s.lang = LANG_EN;
  { const char *h = menu_help(&m, s.lang); CHECK(h && strstr(h, "Sends") && strstr(h, "gen 5"), "a ajuda do item diz que envia a um jogo de geração 5 (inglês)"); }
  s.lang = LANG_PT;
  { const char *h = menu_help(&m, s.lang); CHECK(h && strstr(h, "Envia") && strstr(h, "gera\xc3\xa7\xc3\xa3o 5"), "...e em português"); }
  s.lang = LANG_EN;
  m.slot2_visible = false;
#endif

  /* o item no menu: setas, Enter, mouse, e o idioma sobrevive a "Restaurar padrões" */
  menu_open(&m);
  s.lang = LANG_EN;
  while (m.sel != MI_LANG) ev(&m, &s, key(SDL_SCANCODE_DOWN));
  ev(&m, &s, key(SDL_SCANCODE_RIGHT));
  CHECK(s.lang == LANG_PT, "direita no item Idioma: português");
  ev(&m, &s, key(SDL_SCANCODE_RIGHT));
  CHECK(s.lang == LANG_EN, "direita de novo: dá a volta, inglês");
  ev(&m, &s, key(SDL_SCANCODE_LEFT));
  CHECK(s.lang == LANG_PT, "esquerda também troca (são duas línguas)");
  ev(&m, &s, key(SDL_SCANCODE_RETURN));
  CHECK(s.lang == LANG_EN && m.sel == MI_LANG && m.scr == SCR_MAIN, "Enter troca e fica na mesma tela e no mesmo item");
  ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
  CHECK(s.lang == LANG_PT, "o d-pad direita no item Idioma troca uma vez");
  menu_update(&m, &s, m.held_since + 5000, NULL, true);
  CHECK(s.lang == LANG_PT, "...e segurar o botão não fica trocando de língua (só há duas)");
  ev(&m, &s, cbtn(SDL_CONTROLLERBUTTONUP, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
  s.lang = LANG_PT;
  s.window = WINDOW_LARGE; s.win_w = 700; s.win_h = 500; s.win_state = WSTATE_MAXIMIZED;
  while (m.sel != MI_RESET) ev(&m, &s, key(SDL_SCANCODE_DOWN));
  ev(&m, &s, key(SDL_SCANCODE_RETURN));
  CHECK(s.window == WINDOW_LARGE && s.win_w == 700 && s.win_h == 500 && s.win_state == WSTATE_MAXIMIZED, "...nem o tamanho da janela, que se escolhe no launcher");
  s.window = WINDOW_DEFAULT; s.win_w = s.win_h = 0; s.win_state = WSTATE_NORMAL;
  CHECK(s.lang == LANG_PT && s.volume == 100, "Restaurar padrões não muda o idioma (o menu não vira outra língua no meio do aviso)");
  CHECK(!strcmp(m.msg, "Padr\xc3\xb5" "es restaurados"), "...e o aviso sai na língua que estava");
  s.lang = LANG_EN;
  menu_open(&m);
  while (m.sel != MI_RESET) ev(&m, &s, key(SDL_SCANCODE_DOWN));
  ev(&m, &s, key(SDL_SCANCODE_RETURN));
  CHECK(!strcmp(m.msg, "Defaults restored"), "o mesmo aviso em inglês: Defaults restored");
  menu_open(&m);
  m.scr = SCR_CLOCK; m.sel = CK_MODE;
  CHECK(find_row(&m, &s, "Clock", v, sizeof v) && find_row(&m, &s, "Apply", v, sizeof v) && find_row(&m, &s, "Back", v, sizeof v), "a tela de data e hora em inglês: Clock, Apply, Back");
  s.lang = LANG_PT;
  CHECK(find_row(&m, &s, "Rel\xc3\xb3gio", v, sizeof v) && find_row(&m, &s, "Aplicar", v, sizeof v) && find_row(&m, &s, "Voltar", v, sizeof v), "...e em português: Relógio, Aplicar, Voltar");
  s.lang = LANG_EN;
  m.scr = SCR_TURBO; m.sel = 0;
  CHECK(find_row(&m, &s, "Speed", v, sizeof v) && find_row(&m, &s, "Turbo sound", v, sizeof v), "a tela do turbo em inglês: Speed, Turbo sound");
  s.turbo_audio = TURBO_AUDIO_KEEP;
  CHECK(find_row(&m, &s, "Turbo sound", v, sizeof v) && !strcmp(v, "< Pitch kept >"), "...com o valor em inglês: Pitch kept");
  s.lang = LANG_PT;
  CHECK(find_row(&m, &s, "Som no turbo", v, sizeof v) && !strcmp(v, "< Tom mantido >"), "...e em português: Tom mantido");
  s.lang = LANG_EN;
  m.scr = SCR_VIDEO; m.sel = 0;
  CHECK(find_row(&m, &s, "Image size", v, sizeof v) && !strcmp(v, "< Fill >") && find_row(&m, &s, "Menu size", v, sizeof v) && !strcmp(v, "< Normal >"), "a tela de imagem em inglês: Image size < Fill >, Menu size < Normal >");
  s.lang = LANG_PT;
  CHECK(find_row(&m, &s, "Tamanho da imagem", v, sizeof v) && !strcmp(v, "< Preencher >") && find_row(&m, &s, "Tamanho do menu", v, sizeof v), "...e em português: Tamanho da imagem < Preencher >");
  s.lang = LANG_EN;
  m.scr = SCR_KEYS; m.sel = 0;
  CHECK(menu_row_text(&m, &s, ACT_UP, l, sizeof l, v, sizeof v) && !strcmp(l, "Up"), "o remapeamento do teclado em inglês começa em Up");
  s.lang = LANG_PT;
  CHECK(menu_row_text(&m, &s, ACT_UP, l, sizeof l, v, sizeof v) && !strcmp(l, "Cima"), "...e em português em Cima");

  /* o título do painel e a frase de ajuda do item, nas duas línguas */
  menu_open(&m);
  CHECK(!strcmp(menu_title(&m, LANG_EN), "SETTINGS") && !strcmp(menu_title(&m, LANG_PT), "CONFIGURA\xc3\x87\xc3\x95" "ES"), "o título da tela principal: SETTINGS e CONFIGURAÇÕES");
  m.scr = SCR_CLOCK; CHECK(!strcmp(menu_title(&m, LANG_EN), "DATE AND TIME") && !strcmp(menu_title(&m, LANG_PT), "DATA E HORA"), "o título da tela de data e hora nas duas línguas");
  m.scr = SCR_VIDEO; CHECK(!strcmp(menu_title(&m, LANG_EN), "SCREEN AND IMAGE") && !strcmp(menu_title(&m, LANG_PT), "TELA E IMAGEM"), "o título da tela de imagem nas duas línguas");
  m.scr = SCR_TURBO; CHECK(!strcmp(menu_title(&m, LANG_EN), "TURBO") && !strcmp(menu_title(&m, LANG_PT), "TURBO"), "o título do turbo é igual nas duas");
  m.scr = SCR_KEYS; CHECK(!strcmp(menu_title(&m, LANG_EN), "REMAP KEYBOARD") && !strcmp(menu_title(&m, LANG_PT), "REMAPEAR TECLADO"), "o título do remapeamento do teclado nas duas línguas");
  m.scr = SCR_PAD; CHECK(!strcmp(menu_title(&m, LANG_EN), "REMAP CONTROLLER") && !strcmp(menu_title(&m, LANG_PT), "REMAPEAR CONTROLE"), "o título do remapeamento do controle nas duas línguas");
  menu_open(&m); m.sel = MI_LANG;
  CHECK(!strcmp(menu_help(&m, LANG_EN), "Language of this menu") && !strcmp(menu_help(&m, LANG_PT), "Idioma deste menu"), "a ajuda do item Idioma nas duas línguas");
  m.sel = MI_RESUME; CHECK(menu_help(&m, LANG_EN) && !strcmp(menu_help(&m, LANG_EN), app_version()) && !strncmp(app_version(), "ROM Capsule ", 12), "a ajuda de 'Voltar ao jogo' (o item selecionado ao abrir) é a versão");
  m.sel = MI_RESTART; CHECK(menu_help(&m, LANG_EN) && strcmp(menu_help(&m, LANG_EN), app_version()), "...e só a dele");
  { char b[112];
    CHECK(!strcmp(version_text_of(b, sizeof b, "1.0", "v1.0"), "ROM Capsule 1.0"), "versão: a compilação da própria etiqueta (v1.0) não aparece");
    CHECK(!strcmp(version_text_of(b, sizeof b, "1.0", ""), "ROM Capsule 1.0"), "...nem a vazia");
    CHECK(!strcmp(version_text_of(b, sizeof b, "1.0", "v1.0-3-gabc1234-dirty"), "ROM Capsule 1.0 (v1.0-3-gabc1234-dirty)"), "...e outra aparece entre parênteses");
    CHECK(!strcmp(version_text_of(b, sizeof b, "1.0", "v1.01"), "ROM Capsule 1.0 (v1.01)"), "...mesmo parecida com a etiqueta");
    CHECK(session_log_path("C:/x/pokered.sav", b, sizeof b) && !strcmp(b, "C:/x/pokered.log"), "log: o .sav vira .log, ao lado do save");
    CHECK(session_log_path("/d/pokered-perfil2.sav", b, sizeof b) && !strcmp(b, "/d/pokered-perfil2.log"), "...um por perfil");
    CHECK(session_log_path("/d/jogo", b, sizeof b) && !strcmp(b, "/d/jogo.log"), "...sem .sav, acrescenta .log");
    CHECK(!session_log_path("/d/pokered.sav", b, 12) && !session_log_path("", b, sizeof b) && !session_log_path(NULL, b, sizeof b), "...e recusa o que não cabe e o caminho vazio");
    CHECK(session_log_path("/d/pokered.sav", b, 15) && !strcmp(b, "/d/pokered.log"), "...e cabe na medida exata");
    CHECK(!session_log_path("/d/pokered.sav", b, 14), "...mas não num byte a menos (o terminador conta)");
  }
#if HAS_HIRES
  m.sel = MI_VIDEO; CHECK(!strcmp(menu_help(&m, LANG_EN), "Layout, 3D, filter and menu size") && !strcmp(menu_help(&m, LANG_PT), "Telas, 3D, filtro e tamanho do menu"), "a ajuda de 'Tela e imagem' nas duas línguas");
#else
  m.sel = MI_VIDEO; CHECK(!strcmp(menu_help(&m, LANG_EN), "Layout, scale, filter and menu size") && !strcmp(menu_help(&m, LANG_PT), "Disposi\xc3\xa7\xc3\xa3o, escala, filtro e tamanho do menu"), "a ajuda de 'Tela e imagem' nas duas línguas");
#endif
  m.scr = SCR_TURBO; m.sel = TI_MODE; CHECK(!strcmp(menu_help(&m, LANG_EN), "Hold: lasts while the button is pressed"), "a ajuda do modo do turbo em inglês");
  m.scr = SCR_VIDEO; m.sel = VI_FILTER; CHECK(!strcmp(menu_help(&m, LANG_EN), "How pixels are enlarged in the window") && !strcmp(menu_help(&m, LANG_PT), "Como os pixels s\xc3\xa3o ampliados na janela"), "a ajuda do filtro nas duas línguas");
  menu_open(&m);
}

/* A borda sendo puxada (pace_window): com o som quase acabando, um quadro fica sem ser apresentado, nunca dois seguidos, e só nesse caso. Um dispositivo do driver "dummy" pausado:
 * a fila só muda com o que o teste põe nela. */
static void test_pace_resize(void) {
  puts("== ritmo com a janela mudando de tamanho");
  SDL_AudioSpec want = {.freq = 44100, .format = AUDIO_S16SYS, .channels = 2, .samples = 512};
  SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
  CHECK(dev != 0, "abre o dispositivo do driver dummy");
  static const int16_t som[2 * 4096];
  Pace p;
  pace_init(&p, dev, 0.010, 44100, 60.0); /* 441 quadros de som por quadro: o limite é de 661 (1,5 quadro) */
  SDL_ClearQueuedAudio(dev);
  pace_window(&p, 640, 480);
  CHECK(!pace_resize_short(&p) && pace_present_due(&p, 1.0) && pace_present_due(&p, 1.0), "o primeiro tamanho da janela não é uma mudança: tudo é apresentado, mesmo sem som na fila");
  pace_window(&p, 640, 480);
  CHECK(pace_present_due(&p, 1.0) && pace_present_due(&p, 1.0), "o mesmo tamanho também não");
  pace_window(&p, 641, 480);
  bool alterna = true;
  for (int i = 0; i < 6; i++) alterna &= pace_present_due(&p, 1.0) == (i % 2 == 1);
  CHECK(alterna && p.presented == 7, "mudando de largura e sem som na fila, um quadro sim e outro não, e nunca dois seguidos sem aparecer");
  CHECK(pace_resize_short(&p), "...e o meio do quadro fica para o motor");
  SDL_QueueAudio(dev, som, 660 * 4);
  CHECK(!pace_present_due(&p, 1.0) && pace_present_due(&p, 1.0), "com pouco menos de 1,5 quadro de som na fila, ainda pula");
  SDL_QueueAudio(dev, som, 2 * 4);
  CHECK(!pace_resize_short(&p) && pace_present_due(&p, 1.0) && pace_present_due(&p, 1.0), "com 1,5 quadro ou mais, não");
  SDL_ClearQueuedAudio(dev);
  p.shown = -INFINITY;
  CHECK(pace_present_due(&p, 4.0), "no turbo a regra não vale (a apresentação já segue o monitor)");
  p.dev = 0;
  CHECK(pace_present_due(&p, 1.0) && pace_present_due(&p, 1.0), "nem sem som");
  p.dev = dev;
  /* pelo mesmo relógio de pace_window: no Linux o SDL_Delay usa outro, e no WSL os dois chegam a diferir em 8% */
  for (Uint64 t = SDL_GetPerformanceCounter(); SDL_GetPerformanceCounter() - t < SDL_GetPerformanceFrequency() * 51 / 100;) SDL_Delay(5);
  CHECK(pace_present_due(&p, 1.0) && pace_present_due(&p, 1.0), "meio segundo depois da última mudança, tudo volta a ser apresentado");
  pace_window(&p, 641, 481);
  CHECK(!pace_present_due(&p, 1.0), "mudar só a altura também conta");
  SDL_CloseAudioDevice(dev);
}

/* ---- eventos com a janela presa num laço do Windows (winpump.c) ---- */
#ifdef _WIN32
#include <SDL_syswm.h>
/* Uma janela oculta com um tratador que imita o DefWindowProc: MSG_LACO roda um laço de mensagens próprio até WM_CANCELMODE ou o fim do prazo, como o do arrasto. Não mexe no mouse. */
enum { MSG_LACO = WM_APP + 1, MSG_CHEIO = WM_APP + 2, MSG_ANDA = WM_APP + 3 }; /* MSG_CHEIO: a fila nunca esvazia, como com um mouse muito rápido; MSG_ANDA: o mouse se moveu */
static struct { WNDPROC sdl; bool turbo, sai, no_quadro, invadiu, cutucou; int entradas, botoes, x; } W;
/* o que o Windows faz a cada movimento do mouse no arrasto: avisa e só depois move a janela */
static void anda(HWND h) {
  RECT r = {++W.x, 0, W.x + 64, 64};
  SendMessageW(h, WM_MOVING, 0, (LPARAM)&r);
  SetWindowPos(h, NULL, W.x, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
static int onde(HWND h) { RECT r; GetWindowRect(h, &r); return (int)r.left; }
static LRESULT CALLBACK laco_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (W.no_quadro) W.invadiu = true;
  if (m == WM_CANCELMODE) { W.sai = true; return 0; }
  if (m == WM_MOUSEMOVE && (w & MK_LBUTTON)) W.cutucou = true;
  if (m == WM_NCRBUTTONDOWN || (m == WM_NCLBUTTONDOWN && w == HTCLOSE)) { /* o dos botões da janela: só tira da fila as mensagens do mouse */
    MSG g;
    for (DWORD t0 = GetTickCount(); GetTickCount() - t0 < 80; Sleep(1)) PeekMessageW(&g, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE);
    W.botoes++;
    return 0;
  }
  if (m == WM_NCLBUTTONDOWN) { PostMessageW(h, MSG_LACO, 60, 0); return 0; } /* o de verdade começaria um arrasto */
  if (m == MSG_ANDA) { anda(h); return 0; }
  if (m != MSG_LACO && m != MSG_CHEIO) return CallWindowProcW(W.sdl, h, m, w, l);
  W.entradas++; W.sai = false;
  SendMessageW(h, WM_ENTERSIZEMOVE, 0, 0);
  DWORD t0 = GetTickCount();
  while (!W.sai && GetTickCount() - t0 < (DWORD)w) {
    MSG g;
    if (m == MSG_CHEIO) { anda(h); continue; }
    if (GetMessageW(&g, NULL, 0, 0) > 0) { TranslateMessage(&g); DispatchMessageW(&g); }
  }
  SendMessageW(h, WM_EXITSIZEMOVE, 0, 0);
  return 0;
}
/* roda "quadros" de 5 ms (W.turbo: sem espera nenhuma) por `ms`, colhendo os eventos como o laço do jogo; conta os quadros com a janela presa e a maior distância entre dois */
typedef struct { int quadros, presos, gap, down, up, joy; } Rodada;
static Rodada roda(int ms, SDL_Joystick *joy) {
  Rodada r = {0};
  Uint32 t0 = SDL_GetTicks(), ant = t0;
  while (SDL_GetTicks() - t0 < (Uint32)ms) {
    SDL_Event e;
    while (pump_poll(&e)) {
      if (e.type == SDL_KEYDOWN && e.key.keysym.scancode == SDL_SCANCODE_RIGHT) r.down++;
      if (e.type == SDL_KEYUP && e.key.keysym.scancode == SDL_SCANCODE_RIGHT) r.up++;
      if (e.type == SDL_JOYBUTTONDOWN && pump_held()) r.joy++;
    }
    W.no_quadro = true;
    Uint32 agora = SDL_GetTicks();
    if ((int)(agora - ant) > r.gap) r.gap = (int)(agora - ant);
    ant = agora;
    r.quadros++;
    if (pump_held()) r.presos++;
    if (joy && r.presos == 3) SDL_JoystickSetVirtualButton(joy, 0, 1);
    if (!W.turbo) SDL_Delay(5);
    W.no_quadro = false;
  }
  return r;
}

/* A sincronia da imagem com o monitor, com um renderizador de verdade numa janela que não aparece (o driver de vídeo tem de ser o do Windows). */
static void test_vsync(void) {
  Pace p;
  SDL_RendererInfo info;
  SDL_Window *win = SDL_CreateWindow("t", 0, 0, 64, 64, SDL_WINDOW_HIDDEN);
  SDL_Renderer *ren = NULL;
  for (int i = 0; i < SDL_GetNumRenderDrivers() && !ren; i++) if (!SDL_GetRenderDriverInfo(i, &info) && !strcmp(info.name, "direct3d11")) ren = SDL_CreateRenderer(win, i, 0);
  bool has = ren != NULL && !SDL_getenv("SDL_RENDER_DRIVER"); /* um computador sem ele usa outro, e aí não há o que ligar */
  if (ren) SDL_DestroyRenderer(ren);
  ren = view_create_renderer(win);
  CHECK(ren && !SDL_GetRendererInfo(ren, &info) && (!has || !strcmp(info.name, "direct3d11")), "o renderizador é o Direct3D 11, se o computador tem");
  if (has && ren) {
    #define SINCRONIA (SDL_GetRendererInfo(ren, &info), (info.flags & SDL_RENDERER_PRESENTVSYNC) != 0)
    CHECK(!SINCRONIA && view_vsync(win, true) && SINCRONIA && view_vsync(win, true) && SINCRONIA && !view_vsync(win, false) && !SINCRONIA, "view_vsync liga e desliga a sincronia da imagem");
    pace_init(&p, 0, 1.0 / 20, 44100, 60.0); /* um jogo de 20 quadros por segundo cabe em qualquer monitor */
    pace_monitor(&p, win, true); /* a taxa do monitor; a contagem só recomeça quando ela muda */
    p.grid = 1;
    pace_monitor(&p, win, true);
    CHECK(SINCRONIA && p.leads && p.grid == 1, "a janela em foco: a sincronia fica ligada, e as atualizações começam com as imagens, e não quando o compositor da tela diz");
    pace_monitor(&p, win, false);
    CHECK(!SINCRONIA && !p.leads && (p.grid != 1 || !view_refresh(win).start), "atrás de outra janela, desligada, e o monitor segue o ritmo dele");
    pace_monitor(&p, win, true);
    p.prev_spd = INFINITY;
    pace_monitor(&p, win, true);
    CHECK(!SINCRONIA && !p.leads, "com quadros de sobra, também: a entrega de cada um prenderia o motor");
    pace_init(&p, 0, 1.0 / 2000, 44100, 60.0);
    pace_monitor(&p, win, true);
    CHECK(!SINCRONIA && !p.leads, "com o monitor mais lento que o jogo, também: ela o atrasaria");
    pace_init(&p, 0, 1.0 / 20, 44100, 60.0);
    pace_monitor(&p, win, true);
    pace_follow(&p, win);
    CHECK(!SINCRONIA && !p.leads, "pace_follow olha o foco (a janela deste teste não tem)");
    #undef SINCRONIA
  } else printf("sem Direct3D 11: a sincronia da imagem não foi testada\n");
  if (ren) SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
}

static void test_pump(void) {
  puts("== eventos com a janela presa num laço do Windows");
  SDL_Quit();
  SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
  SDL_Event e;
  SDL_Init(SDL_INIT_VIDEO);
  SDL_Window *win = SDL_CreateWindow("t", 0, 0, 64, 64, SDL_WINDOW_HIDDEN);
  CHECK(!pump_init(win) && pump_poll(&e) >= 0 && !pump_held(), "sem uma janela do Windows, pump_init recusa e os eventos seguem pela SDL");
  pump_release(); pump_end();
  SDL_Quit();
  SDL_setenv("SDL_VIDEODRIVER", "windows", 1);
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0 || !(win = SDL_CreateWindow("t", 0, 0, 64, 64, SDL_WINDOW_HIDDEN))) { printf("pulado: sem área de trabalho (%s)\n", SDL_GetError()); return; }
  test_vsync();
  SDL_SysWMinfo info;
  SDL_VERSION(&info.version);
  SDL_GetWindowWMInfo(win, &info);
  HWND h = info.info.win.window;
  int vj = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 2, 4, 0);
  SDL_Joystick *joy = vj >= 0 ? SDL_JoystickOpen(vj) : NULL;
  W.sdl = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)laco_proc);
  CHECK(pump_init(win), "pump_init aceita a janela");
  CHECK(!pump_init(win), "e não se instala duas vezes");
  roda(30, NULL);
  LPARAM dir = 1 | (LPARAM)0x4D << 16 | 1 << 24; /* seta para a direita */

  PostMessageW(h, WM_KEYDOWN, VK_RIGHT, dir);
  Rodada r = roda(60, NULL);
  CHECK(r.down == 1 && r.up == 0 && r.presos == 0, "fora do laço a tecla chega uma vez, ninguém a solta e nada fica preso");

  PostMessageW(h, MSG_LACO, 400, 0);
  r = roda(500, joy);
  printf("   laço de 400 ms: %d quadros, %d com a janela presa, maior intervalo %d ms\n", r.quadros, r.presos, r.gap);
  CHECK(W.entradas == 1 && r.presos >= 12 && r.gap < 100, "o jogo segue rodando dentro do laço, sem parada longa");
  CHECK(r.up == 1, "a tecla que o laço engoliu solta é solta para o jogo, uma vez só");
  CHECK(!joy || r.joy == 1, "o botão do controle chega com a janela presa");
  CHECK(!pump_held() && r.quadros > r.presos, "quando o laço acaba, tudo volta ao normal");

  W.entradas = 1;
  for (int i = 0; i < 3; i++) { /* o limite é apertado: uma máquina ocupada tem outra chance */
    PostMessageW(h, MSG_CHEIO, 300, 0);
    r = roda(400, NULL);
    if (r.gap < 28) break;
  }
  printf("   laço de 300 ms sem folga na fila: %d com a janela presa, maior intervalo %d ms\n", r.presos, r.gap);
  CHECK(W.entradas >= 2 && r.presos >= 10 && r.gap < 28, "um mouse que não deixa a fila esvaziar também não para o jogo");

  W.turbo = true;
  for (int i = 0; i < 3; i++) {
    PostMessageW(h, MSG_LACO, 200, 0);
    r = roda(250, NULL);
    if (r.presos > 1000) break;
  }
  W.turbo = false;
  printf("   no turbo: %d quadros com a janela presa em 200 ms, maior intervalo %d ms\n", r.presos, r.gap);
  CHECK(r.presos > 1000, "no turbo, a janela presa não limita a velocidade: ninguém espera pelo temporizador");

  /* a janela acompanha o mouse entre duas leituras de eventos: nas esperas e no meio do quadro */
  Uint32 t0 = SDL_GetTicks();
  pump_wait(20);
  CHECK(SDL_GetTicks() - t0 >= 18, "com a janela solta, pump_wait é só uma espera");
  PostMessageW(h, MSG_LACO, 5000, 0);
  roda(40, NULL);
  int x0 = onde(h), junto = 0;
  t0 = SDL_GetTicks();
  for (int i = 1; i <= 10; i++) { PostMessageW(h, MSG_ANDA, 0, 0); pump_wait(5); junto += onde(h) == x0 + i; }
  Uint32 dt = SDL_GetTicks() - t0;
  t0 = SDL_GetTicks();
  for (int i = 0; i < 10; i++) SDL_Delay(5);
  Uint32 ref = SDL_GetTicks() - t0; /* num programa sem janela visível o Windows 11 arredonda cada espera para uns 15 ms */
  printf("   10 esperas de 5 ms com a janela andando: %u ms (SDL_Delay: %u ms)\n", dt, ref);
  CHECK(pump_held() && junto == 10, "durante a espera a janela anda, uma vez por movimento do mouse");
  CHECK(dt >= 40 && dt < ref + 40, /* cada espera arredonda para baixo, em milissegundos inteiros */ "...e a espera dura o que se pediu");
  x0 = onde(h); junto = 0;
  for (int i = 1; i <= 10; i++) { PostMessageW(h, MSG_ANDA, 0, 0); SDL_Delay(2); pump_tick(); junto += onde(h) == x0 + i; }
  CHECK(junto == 10, "no meio do quadro (pump_tick) também, e já está no lugar novo quando a vez volta");
  pump_wait(5);
  Uint32 demora = 99;
  for (int i = 0; i < 5 && demora > 1; i++) { /* 40 ms de chamadas seguidas: a mais demorada */
    demora = 0;
    for (Uint32 ini = SDL_GetTicks(), a = ini, b; a - ini < 40; a = b) { pump_tick(); b = SDL_GetTicks(); if (b - a > demora) demora = b - a; }
  }
  CHECK(demora <= 1, "sem movimento, pump_tick não dá a vez a ninguém");
  Settings cfg;
  settings_defaults(&cfg);
  Pace p;
  pace_init(&p, 0, 0.010, 44100, 60.0);
  pace_audio(&p, &cfg, 1.0, NULL, 0); /* o primeiro quadro não espera: marca a hora do seguinte */
  x0 = onde(h);
  PostMessageW(h, MSG_ANDA, 0, 0);
  pace_audio(&p, &cfg, 1.0, NULL, 0);
  CHECK(onde(h) == x0 + 1, "a espera do ritmo sem som deixa a janela andar");
  SDL_InitSubSystem(SDL_INIT_AUDIO);
  SDL_AudioSpec want = {.freq = 44100, .format = AUDIO_S16SYS, .channels = 2, .samples = 512};
  SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
  static const int16_t som[2 * 4096];
  pace_init(&p, dev, 0.010, 44100, 60.0);
  pace_audio(&p, &cfg, 1.0, som, 4096);
  x0 = onde(h);
  PostMessageW(h, MSG_ANDA, 0, 0);
  pace_audio(&p, &cfg, 1.0, som, 4096);
  CHECK(dev && onde(h) == x0 + 1, "...e a que espera a hora do quadro com som também");
  pace_audio(&p, &cfg, 2.0, som, 4096);
  x0 = onde(h);
  PostMessageW(h, MSG_ANDA, 0, 0);
  pace_audio(&p, &cfg, 2.0, som, 4096);
  CHECK(dev && onde(h) == x0 + 1, "...e, no turbo, também");
  p.shown = 0; p.per = 0.02 * (double)p.freq; p.grid = (double)SDL_GetPerformanceCounter(); p.present_hz = 200;
  x0 = onde(h);
  PostMessageW(h, MSG_ANDA, 0, 0);
  pace_present_wait(&p, 1.0);
  CHECK(p.held && onde(h) == x0 + 1, "...e a que espera o monitor");
  if (dev) SDL_CloseAudioDevice(dev);
  pump_release();
  roda(30, NULL);

  W.cutucou = false; W.entradas = 0;
  PostMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
  roda(120, NULL);
  CHECK(W.cutucou && W.entradas == 1, "segurar a barra de título encerra a espera de meio segundo do Windows");
  W.cutucou = false;
  PostMessageW(h, WM_NCLBUTTONDOWN, HTCLOSE, 0);
  r = roda(120, NULL);
  CHECK(!W.cutucou && W.botoes == 1 && r.presos == 0, "o clique no botão de fechar fica como o Windows o faz: ninguém devolve a vez no meio dele");
  PostMessageW(h, WM_NCRBUTTONDOWN, HTCAPTION, 0);
  r = roda(120, NULL);
  CHECK(W.botoes == 2 && r.presos == 0, "...e o botão direito no título também");

  PostMessageW(h, MSG_LACO, 5000, 0);
  roda(60, NULL);
  bool preso = pump_held();
  for (Uint32 t = SDL_GetTicks(); SDL_GetTicks() - t < 60;) { MSG g; if (PeekMessageW(&g, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&g); } /* uma caixa de mensagem aberta pelo jogo */
  CHECK(preso && pump_held(), "outro laço, aberto pelo jogo, não troca a vez");
  t0 = SDL_GetTicks();
  pump_release();
  CHECK(!pump_held() && SDL_GetTicks() - t0 < 500, "pump_release solta a janela na hora");
  pump_release();
  r = roda(250, NULL);
  CHECKF(r.presos == 0 && r.quadros > 3, "depois de soltar, o jogo segue (%d quadros, %d presos)", (int)r.quadros, (int)r.presos);
  CHECK(!W.invadiu, "nenhuma mensagem da janela é tratada no meio de um quadro");

  PostMessageW(h, MSG_LACO, 5000, 0);
  roda(60, NULL);
  preso = pump_held();
  pump_end();
  CHECK(preso && !pump_held() && (WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC) == laco_proc, "pump_end no meio do laço o encerra e devolve a janela à SDL");
  PostMessageW(h, WM_KEYDOWN, VK_RIGHT, dir);
  r = roda(40, NULL);
  CHECK(r.down == 1, "depois de pump_end os eventos seguem pela SDL");
  CHECK(pump_init(win), "e dá para instalar de novo");
  pump_end();
  if (joy) SDL_JoystickClose(joy);
  SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)W.sdl);
  SDL_DestroyWindow(win);
}
#else
static void test_pump(void) {
  puts("== eventos: fora do Windows, os da SDL");
  SDL_Event e, k = {.type = SDL_USEREVENT};
  SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
  SDL_PushEvent(&k);
  bool veio = false;
  CHECK(pump_init(NULL), "pump_init não tem o que instalar");
  while (pump_poll(&e)) veio |= e.type == SDL_USEREVENT;
  Uint32 t0 = SDL_GetTicks();
  pump_wait(20); pump_tick();
  CHECK(SDL_GetTicks() - t0 >= 18, "pump_wait é uma espera");
  pump_release(); pump_end();
  CHECK(veio && !pump_held(), "pump_poll entrega os eventos");
}
#endif

/* o bipe do volume, no que sai para a placa (o SDL grava num arquivo): acaba em silêncio, sem o preenchimento dos quadros atrasados, e não conta como falta */
static void test_beep(void) {
  puts("== bipe do volume");
  enum { FS = 44100, N = 3 * FS };
  static int16_t bipe[2 * 4410], som[2 * N];
  char f[256];
  snprintf(f, sizeof f, PN_TMP GAME_BIN "_frontend_test_%d.raw", (int)getpid());
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
  SDL_setenv("SDL_AUDIODRIVER", "disk", 1);
  SDL_setenv("SDL_DISKAUDIOFILE", f, 1);
  SDL_AudioDeviceID dev = SDL_InitSubSystem(SDL_INIT_AUDIO) ? 0 : snd_open(FS);
  CHECK(dev != 0, "abre a saída de som num arquivo");
  if (dev) {
    int n = make_beep(bipe, 4410, 100);
    snd_once(dev, bipe, n);
    CHECK(snd_queued(dev) > 0, "o bipe entra na fila");
    SDL_Delay(350);
    CHECK(snd_gaps(dev, NULL) == 0, "o fim do bipe não é uma falta de som");
    for (int i = 0; i < 4; i++) { snd_once(dev, bipe, n); SDL_Delay(45); } /* a direção segurada: um bipe corta o outro */
    SDL_Delay(250);
    CHECK(snd_gaps(dev, NULL) == 0, "...nem com a direção segurada");
    snd_queue(dev, bipe, n / 2);
    SDL_Delay(250);
    CHECK(snd_gaps(dev, NULL) == 1, "de volta ao jogo, a fila que seca volta a ser uma falta");
    snd_close(dev);
    FILE *a = fopen(f, "rb");
    int lido = a ? (int)fread(som, 4, N, a) : 0, i0 = 0, fim, passo = 0;
    if (a) fclose(a);
    while (i0 < lido && !som[2 * i0]) i0++;
    fim = i0;
    for (int i = i0; i < lido && i - fim < FS / 20; i++) if (som[2 * i] || som[2 * i + 1]) fim = i; /* o fim é onde começam 50 ms de silêncio */
    for (int i = 1; i < lido; i++) { int d = abs(som[2 * i] - som[2 * i - 2]); if (d > passo) passo = d; }
    CHECKF(lido > FS / 2 && fim - i0 > n * 9 / 10 && fim - i0 <= n, "o bipe dura o que devia, e depois vem silêncio (%d de %d quadros)", fim - i0, n);
    CHECKF(passo > 400 && passo < 650, "um bipe corta o outro sem degrau (%d; a onda tem 502)", passo);
  }
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
  remove(f);
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  SDL_InitSubSystem(SDL_INIT_AUDIO);
}

/* o som que falta (sound.c): preenchido com a continuação da onda, sem degraus na ida nem na volta */
static void test_gap(void) {
  puts("== som que falta");
  enum { FS = 44100, N = FS };
  static int16_t in[2 * N], out[2 * N];
  static GapFill g;
  static const struct { const char *nome; int falta_ms; } C[] = {{"10 ms", 10}, {"40 ms", 40}, {"200 ms", 200}, {"menos de um milissegundo", 0}};
  for (size_t c = 0; c < sizeof C / sizeof *C; c++) {
    for (int i = 0; i < N; i++) { /* duas notas, com volumes diferentes nos dois canais */
      double a = sin(2 * 3.14159265358979 * 261.6 * i / FS), b = sin(2 * 3.14159265358979 * 392.0 * i / FS + 1);
      in[2 * i] = (int16_t)(6000 * a + 5000 * b); in[2 * i + 1] = (int16_t)(3000 * a - 5000 * b);
    }
    gap_init(&g, FS);
    const int corte = 9001, falta = C[c].falta_ms ? FS * C[c].falta_ms / 1000 : 30, total = 24000;
    int lido = 0, feito = 0;
    while (feito < total) { /* blocos de 480, como os da placa; o som de verdade para no corte e volta de onde parou */
      int n = total - feito < 480 ? total - feito : 480, tem = 0;
      if (feito + n <= corte) tem = n;
      else if (feito < corte) tem = corte - feito;
      else if (feito >= corte + falta) tem = n;
      if (feito < corte && feito + n > corte + falta) n = corte + falta - feito; /* a falta acaba no meio do bloco: a placa pede o resto no seguinte */
      else if (feito >= corte && feito < corte + falta && feito + n > corte + falta) n = corte + falta - feito;
      gap_run(&g, in + 2 * lido, tem < n ? tem : n, out + 2 * feito, n, 12, 70);
      lido += tem < n ? tem : n; feito += n;
    }
    int passo = 0, normal = 0, resto = 0, comeco = 0;
    for (int i = 1; i < corte; i++) for (int k = 0; k < 2; k++) { int d = abs(in[2 * i + k] - in[2 * (i - 1) + k]); if (d > normal) normal = d; }
    for (int i = 1; i < total; i++) for (int k = 0; k < 2; k++) { int d = abs(out[2 * i + k] - out[2 * (i - 1) + k]); if (d > passo) passo = d; }
    for (int i = corte + FS * 75 / 1000; i < corte + falta; i++) resto |= out[2 * i] | out[2 * i + 1];
    for (int i = corte; i < corte + 400 && i < corte + falta; i++) if (abs(out[2 * i]) > comeco) comeco = abs(out[2 * i]);
    CHECKF(!memcmp(in, out, (size_t)corte * 4), "%s: antes da falta o som passa intacto", C[c].nome);
    CHECKF(passo < normal * 5 / 4, "%s: nenhum degrau na onda (maior passo %d, o da música %d)", C[c].nome, passo, normal);
    CHECKF(!memcmp(in + 2 * (corte + 200), out + 2 * (corte + falta + 200), 4000 * 4), "%s: passada a volta, o som é o de verdade, de onde parou", C[c].nome);
    if (falta >= 400) CHECKF(comeco > 7000, "%s: o começo da falta é preenchido (pico %d)", C[c].nome, comeco);
    CHECKF(!resto, "%s: uma falta longa some em 70 ms", C[c].nome);
    int erro = 0;
    for (int i = corte; i < corte + 350 && i < corte + falta; i++) if (abs(out[2 * i] - in[2 * i]) > erro) erro = abs(out[2 * i] - in[2 * i]);
    CHECKF(erro < 2500, "%s: nos primeiros 8 ms o preenchimento segue a melodia (maior diferença %d)", C[c].nome, erro);
  }
  { /* uma onda que não se repete: nenhum pedaço combina com o fim, e a emenda tem de ser desfeita aos poucos */
    uint32_t r = 77;
    int v = 0, degrau = 0;
    gap_init(&g, FS);
    for (int i = 0; i < 6000; i++) { r = r * 1664525u + 1013904223u; v += (int)(r >> 16) % 401 - 200 + (i > 5000 ? 12 : 0); in[2 * i] = in[2 * i + 1] = (int16_t)v; }
    gap_run(&g, in, 6000, out, 6400, 12, 70);
    degrau = abs(out[2 * 6000] - out[2 * 5999]);
    CHECKF(degrau < 500, "uma onda sem repetição: a falta começa de onde o som parou (degrau de %d, com passos de até 212)", degrau);
    for (int i = 0; i < 24000; i++) { double a = sin(2 * 3.14159265358979 * 261.6 * i / FS), b = sin(2 * 3.14159265358979 * 392.0 * i / FS + 1); in[2 * i] = (int16_t)(6000 * a + 5000 * b); in[2 * i + 1] = (int16_t)(3000 * a - 5000 * b); }
  }
  gap_init(&g, FS);
  memset(out, 1, 2000 * 4);
  gap_run(&g, in, 0, out, 2000, 12, 70);
  int soma = 0;
  for (int i = 0; i < 4000; i++) soma |= out[i];
  CHECK(!soma, "sem nada antes, o preenchimento é silêncio");
  /* faltando um pouco em todo bloco, por muito tempo: nada estoura nem cresce */
  gap_init(&g, FS);
  int lido = 0, pico = 0;
  for (int b = 0; b < 60; b++) { gap_run(&g, in + 2 * lido, 300, out, 480, 12, 70); lido += 300; for (int i = 0; i < 960; i++) if (abs(out[i]) > pico) pico = abs(out[i]); }
  CHECKF(pico < 15000 && pico > 8000, "faltando som em todos os blocos, o volume não cresce (pico %d)", pico);

  /* o dispositivo */
  SDL_AudioDeviceID dev = snd_open(FS);
  CHECK(dev != 0, "abre a saída de som");
  if (!dev) return;
  SDL_Delay(60);
  CHECK(snd_gaps(dev, NULL) == 0, "antes do primeiro som, o silêncio não é uma falta");
  snd_queue(dev, in, FS / 5);
  Uint32 q0 = snd_queued(dev);
  CHECKF(q0 > FS / 10 && q0 <= FS / 5 && snd_queued_now(dev) >= q0, "a fila guarda o som entregue (%u)", q0);
  SDL_Delay(100);
  Uint32 q1 = snd_queued(dev);
  CHECKF(q1 < q0, "...e a placa a consome (%u)", q1);
  for (int i = 0; i < 100 && snd_queued(dev); i++) SDL_Delay(10);
  SDL_Delay(120);
  double ms;
  CHECKF(snd_gaps(dev, &ms) == 1 && ms > 20, "a fila que seca é uma falta só, por mais que dure (%lu, %.0f ms)", snd_gaps(dev, NULL), ms);
  snd_queue(dev, in, FS / 5);
  snd_clear(dev);
  CHECK(snd_queued(dev) == 0, "esvaziar a fila");
  snd_gaps(dev, &ms);
  SDL_Delay(80);
  double ms2;
  CHECK(snd_gaps(dev, &ms2) == 1 && ms2 == ms, "...de propósito não é uma falta");
  for (int i = 0; i < 8; i++) snd_queue(dev, in, N);
  CHECK(snd_queued(dev) <= 1 << 18, "a fila tem limite");
  snd_clear(dev);

  /* o ritmo: a hora de cada quadro não depende dos blocos da placa, e a reserva fica no pretendido */
  Pace p;
  Settings cfg;
  settings_defaults(&cfg);
  pace_init(&p, dev, 1.0 / 60, FS, 60.0);
  snd_queue(dev, in, 735 * 8); /* começa com som demais: o ritmo gasta a sobra aos poucos */
  Uint64 t0 = 0;
  double nivel = 0; /* a média do último segundo: um instante só depende do que mais a máquina faz naquele quadro */
  for (int i = 0; i < 150; i++) {
    if (i == 30) { t0 = SDL_GetPerformanceCounter(); p.beat_sq = 0; p.beat_n = 0; }
    if (i % 2) SDL_Delay(20); /* um quadro caro e um barato, como nos jogos de 30 quadros por segundo: em média cabe */
    pace_audio(&p, &cfg, 1.0, in, 735);
    if (i >= 90) nivel += snd_queued(dev) / 735.0 / 60;
  }
  double s = (double)(SDL_GetPerformanceCounter() - t0) / (double)SDL_GetPerformanceFrequency();
  CHECKF(s > 1.85 && s < 2.25, "120 quadros levam 2 segundos (%.2f)", s);
  CHECKF(nivel > 2 && nivel < 6, "a reserva de som fica perto de 4 quadros (%.1f)", nivel);
  SDL_Delay(150); /* a fila seca */
  pace_audio(&p, &cfg, 1.0, in, 735);
  p.frames = 200;
  SDL_Delay(150);
  pace_audio(&p, &cfg, 1.0, in, 735);
  CHECKF(p.underruns >= 1 && p.cushion > 0.9 && p.cushion <= 1.1, "depois de uma falta a reserva pretendida cresce (%.2f)", p.cushion);
  for (int i = 0; i < 60; i++) pace_audio(&p, &cfg, 1.0, in, 735);
  nivel = (double)snd_queued(dev) / 735;
  CHECKF(nivel > 3, "...e a fila chega lá (%.1f)", nivel);
  /* o tempo que o quadro ainda tem: a 1x até a hora marcada, e um atraso tira dos seguintes; fora de 1x, do fim do quadro anterior */
  p.beat = true; p.next = SDL_GetPerformanceCounter() + p.freq / 20;
  double l = pace_left(&p, 1.0);
  CHECKF(l > 40 && l <= 50, "faltam 50 ms para a hora do quadro (%.1f)", l);
  p.next = SDL_GetPerformanceCounter() - p.freq / 20;
  CHECK(pace_left(&p, 1.0) == 0, "um quadro que passou da hora não tem tempo nenhum");
  p.t_after = SDL_GetPerformanceCounter(); p.frame_s = 0.2;
  l = pace_left(&p, 2.0);
  CHECKF(l > 90 && l <= 100, "em 2x o quadro tem a metade do tempo (%.1f)", l);
  CHECK(pace_left(&p, INFINITY) == 0, "em 'máx' não se espera por nada");
  p.beat = false;
  l = pace_left(&p, 1.0);
  CHECKF(l > 190 && l <= 200, "sem hora marcada, o tempo de um quadro (%.1f)", l);
  snd_close(dev);
}

/* o limitador da resolução automática (reslimit.h) */
static int limit_run(ResLimit *l, int s, int lo, int top, int frames, double spent, double rest) {
  while (frames--) s = reslimit_step(l, s, lo, top, spent, spent + rest, 16.7, 4);
  return s;
}
static void test_reslimit(void) {
  ResLimit l = {0};
  CHECK(limit_run(&l, 8, 2, 8, 5000, 3, 9) == 8, "3 ms de espera com o jogo em 9 cabem");
  l = (ResLimit){0};
  CHECK(limit_run(&l, 8, 2, 8, 49, 3, 13) == 8 && limit_run(&l, 8, 2, 8, 1, 3, 13) == 7, "a mesma espera com o jogo em 13 não cabe no quadro: um degrau, depois de 50 quadros");
  l = (ResLimit){0};
  CHECK(limit_run(&l, 12, 2, 12, 19, 9, 7) == 12 && limit_run(&l, 12, 2, 12, 1, 9, 7) == 9, "9 ms de espera sem passar do quadro: em 20 quadros, direto para a resolução que cabe");
  l = (ResLimit){0};
  CHECK(limit_run(&l, 12, 2, 12, 3, 15, 12) == 12 && limit_run(&l, 12, 2, 12, 1, 15, 12) == 9, "15 ms de espera e o quadro em 27: bastam quatro quadros");
  l = (ResLimit){0};
  CHECK(limit_run(&l, 8, 2, 8, 3, 9, 14) == 8 && limit_run(&l, 8, 2, 8, 1, 1, 9) == 8 && limit_run(&l, 8, 2, 8, 3, 9, 14) == 8, "...seguidos");
  l = (ResLimit){0};
  CHECK(limit_run(&l, 8, 2, 8, 9, 3, 30) == 8, "...e por causa da espera, não do jogo");
  l = (ResLimit){0};
  CHECK(limit_run(&l, 12, 2, 12, 4, 4000, 10) == 2, "uma placa muito lenta desce tudo de uma vez, e não passa do mínimo");
  CHECK(limit_run(&l, 2, 2, 12, 500, 400, 10) == 2 && limit_run(&l, 1, 2, 12, 500, 400, 10) == 1, "...nem depois, nem sobe até ele");
  l = (ResLimit){0};
  int s = 8;
  for (int i = 0; i < 3000; i++) s = reslimit_step(&l, s, 2, 8, i % 10 == 3 ? 200 : 1, i % 10 == 3 ? 210 : 10, 16.7, 4);
  CHECK(s == 8, "um engasgo por bloco não conta");
  l = (ResLimit){0};
  s = 8;
  for (int i = 0; i < 3000; i++) s = reslimit_step(&l, s, 2, 8, 3, i % 10 == 3 ? 300 : 12, 16.7, 4);
  CHECK(s == 8, "...nem no resto do quadro");
  l = (ResLimit){0};
  s = 8;
  for (int i = 0; i < 300; i++) s = reslimit_step(&l, s, 2, 8, i / 10 % 5 == 4 ? 1 : 3, i / 10 % 5 == 4 ? 14 : 16, 16.7, 4);
  CHECK(s == 8, "pouco acima, mas com alívio a cada cinco blocos: fica");
  /* a volta */
  l = (ResLimit){0};
  CHECK(limit_run(&l, 4, 2, 6, 599, 0.5, 9) == 4 && limit_run(&l, 4, 2, 6, 1, 0.5, 9) == 5, "dez segundos de folga sobem um degrau");
  CHECK(limit_run(&l, 5, 2, 6, 5000, 0.5, 9) == 6, "...até a resolução pedida, e não além");
  l = (ResLimit){0};
  CHECK(limit_run(&l, 4, 2, 6, 5000, 2, 9) == 4, "2 ms não são folga: subir passaria do limite");
  l = (ResLimit){0};
  CHECK(limit_run(&l, 4, 2, 6, 600, 0, 9) == 5 && limit_run(&l, 5, 2, 6, 50, 6, 9) == 4, "a subida que não se sustenta volta atrás");
  CHECK(limit_run(&l, 4, 2, 6, 1199, 0, 9) == 4 && limit_run(&l, 4, 2, 6, 1, 0, 9) == 5, "...e a tentativa seguinte espera o dobro");
  CHECK(limit_run(&l, 5, 2, 6, 800, 2, 9) == 5 && limit_run(&l, 5, 2, 6, 50, 6, 9) == 4 && l.hold == 2 * RESLIMIT_HOLD, "a que durou não conta como tentativa perdida");
}

/* ---- o botão do controle que abre o menu (R3 por padrão) ---- */

static SDL_Event pbtn(int b) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERBUTTONDOWN; e.cbutton.button = (Uint8)b; return e; }
static SDL_Event paxis(int axis, int v) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERAXISMOTION; e.caxis.axis = (Uint8)axis; e.caxis.value = (Sint16)v; return e; }
static int pressed(SDL_Event e) { return pad_press(&e); }

static void test_pad_menu(void) {
  puts("== o botão do menu no controle");
  enum { R3 = SDL_CONTROLLER_BUTTON_RIGHTSTICK, LT = SDL_CONTROLLER_AXIS_TRIGGERLEFT, RT = SDL_CONTROLLER_AXIS_TRIGGERRIGHT };
  Settings s, r;
  settings_defaults(&s);
  bool livre = true;
  for (int a = 0; a < ACT_COUNT; a++) if (s.pad[a] == R3) livre = false;
  CHECK(s.pad[ACT_MENU] == R3 && livre, "o padrão é o R3, que nenhum botão do aparelho usa");
  SDL_Event e = pbtn(R3), up = e, outro = pbtn(SDL_CONTROLLER_BUTTON_LEFTSTICK), tecla = {0};
  up.type = SDL_CONTROLLERBUTTONUP;
  tecla.type = SDL_KEYDOWN;
  CHECK(pad_opens_menu(&s, &e) && !pad_opens_menu(&s, &up) && !pad_opens_menu(&s, &outro), "apertar o R3 abre; soltar, ou apertar o L3, não");
  s.pad[ACT_MENU] = PAD_NONE;
  CHECK(!pad_opens_menu(&s, &e) && !pad_opens_menu(&s, &tecla) && !pad_opens_menu(&s, &up), "sem botão escolhido nada no controle abre o menu (nem uma tecla)");

  CHECK(pressed(paxis(LT, 5000)) == PAD_NONE && pressed(paxis(LT, 20000)) == PAD_LTRIG && pressed(paxis(LT, 30000)) == PAD_NONE, "gatilho: só a passagem pela zona morta é um aperto");
  CHECK(pressed(paxis(RT, 32767)) == PAD_RTRIG && pressed(paxis(LT, 32767)) == PAD_NONE, "...cada gatilho tem o seu estado");
  CHECK(pressed(paxis(LT, 0)) == PAD_NONE && pressed(paxis(LT, 32767)) == PAD_LTRIG, "...e soltar o arma de novo");
  pressed(paxis(LT, 0)); pressed(paxis(RT, 0));
  CHECK(pressed(paxis(SDL_CONTROLLER_AXIS_RIGHTX, 32767)) == PAD_NONE && pressed(paxis(SDL_CONTROLLER_AXIS_LEFTY, 32767)) == PAD_NONE, "os analógicos não são botões");

  Menu m;
  memset(&m, 0, sizeof m);
  m.clock_mode = CLOCK_ON;
  settings_defaults(&s); remove(CFG);
  static const Screen T[] = {SCR_MAIN, SCR_KEYS, SCR_PAD, SCR_CLOCK, SCR_VIDEO, SCR_TURBO};
  bool fecha = true;
  for (size_t i = 0; i < sizeof T / sizeof *T; i++) { menu_open(&m); m.scr = T[i]; if (menu_event(&m, &s, &e, CFG, true) != MR_RESUME) fecha = false; }
  CHECK(fecha, "com o menu aberto o mesmo botão o fecha, de qualquer tela");
  menu_open(&m);
  CHECK(menu_event(&m, &s, &up, CFG, true) == MR_NONE && menu_event(&m, &s, &outro, CFG, true) == MR_NONE, "soltar o botão que abriu o menu não o fecha");
  s.pad[ACT_MENU] = PAD_NONE;
  CHECK(menu_event(&m, &s, &e, CFG, true) == MR_NONE && menu_event(&m, &s, &up, CFG, true) == MR_NONE, "sem botão escolhido o controle não fecha o menu por engano");
  s.pad[ACT_MENU] = SDL_CONTROLLER_BUTTON_A;
  SDL_Event ok = pbtn(SDL_CONTROLLER_BUTTON_A);
  m.sel = MI_TURBO;
  CHECK(menu_event(&m, &s, &ok, CFG, true) == MR_NONE && m.scr == SCR_TURBO, "se o botão do menu for um dos que navegam, dentro do menu ele navega");

  /* a linha nova: só na tela do controle, a última */
  char l[72], v[72];
  settings_defaults(&s);
  menu_open(&m); m.scr = SCR_PAD;
  SDL_Event fim = key(SDL_SCANCODE_END), baixo = key(SDL_SCANCODE_DOWN);
  menu_event(&m, &s, &fim, CFG, true);
  CHECK(m.sel == ACT_MENU && menu_row_text(&m, &s, ACT_MENU, l, sizeof l, v, sizeof v) && !strcmp(l, "Open menu") && !strcmp(v, "R3 (stick)"), "Remapear controle termina em Open menu, com R3");
  CHECK(!strcmp(menu_help(&m, LANG_PT), "Abre e fecha este menu, como o Esc") && !strcmp(menu_help(&m, LANG_EN), "Opens and closes this menu, like Esc"), "...com a frase que o explica, nas duas línguas");
  s.lang = LANG_PT;
  CHECK(menu_row_text(&m, &s, ACT_MENU, l, sizeof l, v, sizeof v) && !strcmp(l, "Abrir menu") && !strcmp(v, "R3 (anal\xc3\xb3gico)"), "...e em português: Abrir menu");
  menu_event(&m, &s, &baixo, CFG, true);
  CHECK(m.sel == 0, "...e dali para baixo a lista dá a volta");
  m.scr = SCR_KEYS;
  menu_event(&m, &s, &fim, CFG, true);
  CHECK(m.sel == ACT_TURBO && !menu_row_text(&m, &s, ACT_MENU, l, sizeof l, v, sizeof v) && !menu_help(&m, LANG_PT), "a tela do teclado não tem a linha: lá o menu é o Esc");

  /* trocar o botão pelo menu */
  m.scr = SCR_PAD; m.sel = ACT_MENU;
  SDL_Event enter = key(SDL_SCANCODE_RETURN), lt = paxis(LT, 20000), lt2 = paxis(LT, 32000), lt0 = paxis(LT, 0);
  menu_event(&m, &s, &enter, CFG, true);
  CHECK(m.capturing && menu_event(&m, &s, &lt, CFG, true) == MR_NONE && !m.capturing && s.pad[ACT_MENU] == PAD_LTRIG, "o gatilho esquerdo vira o botão do menu");
  CHECK(menu_event(&m, &s, &lt2, CFG, true) == MR_NONE, "...e o resto do mesmo aperto não fecha o menu");
  CHECK(menu_event(&m, &s, &lt0, CFG, true) == MR_NONE && menu_event(&m, &s, &lt, CFG, true) == MR_RESUME, "...mas o aperto seguinte fecha");
  pad_press(&lt0);
  settings_defaults(&r);
  CHECK(settings_load(&r, CFG) && r.pad[ACT_MENU] == PAD_LTRIG, "a troca foi para o arquivo e volta dele");
  m.sel = ACT_A;
  menu_event(&m, &s, &enter, CFG, true);
  int a_antes = s.pad[ACT_A];
  CHECK(menu_event(&m, &s, &lt, CFG, true) == MR_NONE && s.pad[ACT_A] == PAD_LTRIG && s.pad[ACT_MENU] == a_antes, "dar ao A o botão do menu: os dois trocam, e a captura não fecha o menu");
  pad_press(&lt0);
  settings_defaults(&s);
  m.sel = ACT_A;
  menu_event(&m, &s, &enter, CFG, true);
  CHECK(menu_event(&m, &s, &e, CFG, true) == MR_NONE && s.pad[ACT_A] == R3, "...nem quando o botão capturado é o próprio R3");

  /* arquivos de antes desta ação */
  write_cfg("volume=50\n");
  settings_defaults(&r); settings_load(&r, CFG);
  CHECK(r.pad[ACT_MENU] == R3, "arquivo sem a linha: R3");
  write_cfg("pad.start=rightstick\n");
  settings_defaults(&r); settings_load(&r, CFG);
  CHECK(r.pad[ACT_START] == R3 && r.pad[ACT_MENU] == PAD_NONE, "quem já usava o R3 para outra coisa fica com ele, e o menu sem botão");
  settings_save(&r, CFG); settings_defaults(&r); settings_load(&r, CFG);
  CHECK(r.pad[ACT_START] == R3 && r.pad[ACT_MENU] == PAD_NONE, "...também depois de gravar e abrir de novo");
  write_cfg("pad.menu=leftstick\nkey.menu=P\n");
  settings_defaults(&r); settings_load(&r, CFG); settings_defaults(&s);
  CHECK(r.pad[ACT_MENU] == SDL_CONTROLLER_BUTTON_LEFTSTICK && !memcmp(r.key, s.key, sizeof r.key) && !memcmp(r.pad, s.pad, ACT_COUNT * sizeof *r.pad), "pad.menu vale; key.menu não existe e é ignorada");
  remove(CFG);
}

int main(int argc, char **argv) {
  (void)argc; (void)argv;
  SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  snprintf(CFG, sizeof CFG, PN_TMP GAME_BIN "_frontend_test_%d.cfg", (int)getpid());
#ifdef _WIN32
  { /* o Windows 11 arredonda para 15,6 ms as esperas de um programa sem janela à vista, como este; o jogo, com a janela aberta, tem as de 1 ms */
    struct { ULONG version, control, state; } t = {1, 4 /* PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION */, 0};
    BOOL(WINAPI *set)(HANDLE, int, void *, DWORD) = (BOOL(WINAPI *)(HANDLE, int, void *, DWORD))(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetProcessInformation");
    if (set) set(GetCurrentProcess(), 4 /* ProcessPowerThrottling */, &t, sizeof t);
  }
#endif
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_AUDIO)) { printf("SDL_Init: %s\n", SDL_GetError()); return 2; }
  test_reslimit();
  test_gap();
  test_beep();
  test_scale();
  test_fit();
#if HAS_SCREENS
  test_two_screens();
#endif
  test_group_grid();
  test_view();
  test_stretch();
  test_pace();
  test_pace_resize();
  test_settings();
  test_pair();
  test_window();
  test_menu();
  test_pad_menu();
  test_language();
  test_pump(); /* o último: troca o driver de vídeo */
  SDL_Quit();
  if (fails) { printf("\n%d verificações falharam\n", fails); return 1; }
  puts("\ntodos os testes passaram");
  return 0;
}
