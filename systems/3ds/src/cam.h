#pragma once
/* As câmeras do 3DS (serviço cam:u): em vez da lente, a imagem que o jogador mostrou (arrastou para a janela ou colou). */
#include "n3ds.h"

void cam_request(Cpu *c, KObj *s, uint32_t *cmd);
void cam_tick(N3DS *n);                                                       /* a cada quadro de vídeo */
void cam_free(N3DS *n);
bool n3ds_cam_picture(N3DS *n, const uint32_t *rgba, int w, int h);           /* copia a imagem (R no byte baixo); NULL = tira a que está */
bool n3ds_cam_on(const N3DS *n);                                              /* o jogo está filmando agora */
bool n3ds_cam_has(const N3DS *n);                                             /* há uma imagem na frente da câmera */
