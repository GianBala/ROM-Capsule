#pragma once
/* Imagens de fora do jogo (a que o jogador mostra à câmera): PNG, JPEG e BMP, sem biblioteca. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* As três devolvem os pixels (malloc; R no byte baixo, alfa sobre branco, de cima para baixo) ou NULL se o arquivo não presta, é grande demais ou usa um recurso que elas não leem. */
uint32_t *picture_decode(const uint8_t *d, size_t len, int *w, int *h);
uint32_t *picture_dib(const uint8_t *d, size_t len, int *w, int *h); /* um BMP sem o cabeçalho do arquivo: o que a área de transferência do Windows traz */
uint32_t *picture_load(const char *path, int *w, int *h);
uint32_t *picture_clipboard(int *w, int *h); /* a imagem copiada, ou o arquivo de imagem copiado; fora do Windows, sempre NULL */
/* Procura um QR Code na imagem e devolve o quadrado (em pixels, com os cantos por fora do código) onde ele está. */
bool picture_code(const uint32_t *rgba, int w, int h, float *x0, float *y0, float *x1, float *y1, int *modules);
