/* A imagem do 3DS em alta resolução (hires_gl.c), para a janela. O motor rasteriza em software na resolução do aparelho (400x240 e 320x240), e é essa imagem que o jogo lê e que os testes
 * conferem; ampliada para a janela ela fica serrilhada, porque o serrilhado já está nos pixels. Aqui os mesmos triângulos são desenhados de novo na placa de vídeo, numa resolução maior. */
#pragma once
#include "n3ds.h"
#include <SDL.h>

/* Liga o espelho (cria um contexto OpenGL 3.3 numa janela escondida). false = a placa de vídeo não serve, e hires_reason diz por quê: a imagem fica na resolução do aparelho. */
bool hires_start(N3DS *n);
void hires_stop(N3DS *n);
void hires_attach(N3DS *n);           /* depois de "Reiniciar o jogo": o motor novo volta a avisar o espelho */
const char *hires_reason(void);
/* A resolução: `res` vezes a do aparelho (0 = automática, pela ampliação `ratio` da janela), e o dobro disso em cada eixo com `aa`, para suavizar as bordas. */
void hires_config(int res, bool aa, double ratio);
int hires_scale(void);                /* quantos pixels por pixel do aparelho, fora de uma cena nova (0 = desligado) */
/* A tela (0 = de cima, 1 = de baixo) reduzida para w x h, em RGBA (R no byte baixo) a partir da linha de cima; false se o que está na tela não veio da GPU (vídeo, imagem copiada pela CPU):
 * aí vale a imagem do aparelho. 2 = a placa ainda não terminou, e `out` não mudou: repetir a imagem anterior; não acontece com `must`. */
int hires_screen(N3DS *n, int screen, int w, int h, uint32_t *out, bool must);
/* Depois de cada quadro apresentado: `frame` = quanto ele levou, em ms (o jogo e o desenho da janela, sem a espera do ritmo), ou < 0 fora da velocidade normal. É por aqui que a resolução automática
 * se ajusta à máquina. */
void hires_paced(double frame);
/* Antes de desenhar a janela: quantos ms sobram do quadro. A imagem é esperada no máximo por esse tempo; num quadro que já passou da hora ela sai no próximo. */
void hires_left(double ms);
void hires_done(void);                /* devolve o contexto do OpenGL a quem o usava: chamar antes de voltar a usar o SDL_Renderer */
void hires_report(FILE *f);
