#pragma once
/* O pacote de ícones que o launcher leva dentro (launcher/tools/pack-assets.py gera; o formato está lá). Sem SDL. Não confia no que lê: confere o selo, as contagens e os
 * limites de cada arquivo antes de entregar um ponteiro para dentro do bloco. */
#include <stddef.h>
#include <stdint.h>

typedef struct {
  const uint8_t *blob;
  size_t size;
  uint32_t count;
} PknAssets;

/* 0 ok, -1 com a mensagem em err. `blob` precisa continuar valendo enquanto se usa `a`. */
int pkn_assets_open(PknAssets *a, const void *blob, size_t size, char *err, size_t errn);

/* O arquivo da chave ("Red", "_launcher"): aponta para dentro do bloco, sem copiar. 0 achou, -1 não existe. */
int pkn_assets_get(const PknAssets *a, const char *key, const uint8_t **data, size_t *n);
