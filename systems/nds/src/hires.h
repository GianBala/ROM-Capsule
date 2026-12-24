/* A imagem do DS em alta resolução, para a janela. O motor desenha o 3D na resolução do aparelho (256x192, gpu3d.c), e é essa imagem que o jogo captura e que os testes conferem; ampliada
 * ela mostra degraus, e os modelos pequenos (os Pokémon e os personagens da geração 5) perdem pontos que só existem nas texturas. Aqui os mesmos polígonos são desenhados de novo com mais pontos por
 * pixel e recebem por cima as mesmas camadas 2D, com as mesmas janelas e misturas. Nada disto volta para o motor: ligada ou desligada, o jogo é o mesmo.
 *
 * Um quadro: no VBlank o motor 3D entrega a cena (hires_scene_begin e hires_scene_end) e o desenho dela corre em outras threads enquanto o motor roda o quadro seguinte; a cada linha o 2D anota o que fica por cima e por baixo do
 * 3D (hires_line_slot); no VBlank seguinte as duas partes se juntam na imagem (hires_frame). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

struct NDS;
typedef struct Hires Hires;

Hires *hires_new(void);                       /* NULL = sem memória */
void hires_free(Hires *h);
/* As threads, de quem roda o jogo: `begin` começa fn(ctx, 0..count-1) e volta na hora, `wait` só volta com tudo feito. Sem elas o desenho é feito ali mesmo. */
void hires_set_pool(Hires *h, void (*begin)(void (*fn)(void *, int), void *ctx, int count), void (*wait)(void));
void hires_attach(Hires *h, struct NDS *n);   /* passa a acompanhar o motor (também depois de reiniciar o jogo); chamar de novo com o mesmo motor não faz nada */
void hires_detach(Hires *h, struct NDS *n);
/* A resolução: `res` vezes a do aparelho (0 = automática, pela ampliação `ratio` da janela) e, com `aa`, o dobro disso em cada eixo, reduzido no fim, para suavizar as bordas. A imagem que já
 * está pronta é refeita na resolução nova. */
void hires_config(Hires *h, int res, bool aa, double ratio);
int hires_scale(const Hires *h);              /* pixels desenhados por pixel do aparelho, em cada eixo, antes de reduzir (0 = desligado) */
/* A imagem da tela do motor A (a do 3D), ARGB, *w x *h; NULL quando o quadro não tem 3D na tela: aí vale a do aparelho */
const uint32_t *hires_image(const Hires *h, int *w, int *hh);
unsigned hires_serial(const Hires *h);        /* muda a cada imagem nova */
/* Depois de cada quadro apresentado em velocidade normal: quanto o jogo esperou pela imagem e quanto o quadro levou ao todo, em ms. É por aqui que a resolução automática se ajusta à máquina (reslimit.h). */
void hires_waited(Hires *h, double ms, double frame);

/* ---- chamadas do motor ---- */
bool hires_has_scene(const Hires *h);
void hires_kick(struct NDS *n);               /* começa o desenho da cena que ficou esperando, se houver */
void hires_frame(struct NDS *n);              /* no VBlank, antes de o motor 3D trocar de cena: monta a imagem do quadro que terminou */
