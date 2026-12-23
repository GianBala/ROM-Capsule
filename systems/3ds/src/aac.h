/* Decodificador AAC-LC (ISO/IEC 14496-3), um ou dois canais, quadros de 1.024 amostras: é o que a biblioteca de som do 3DS pede ao DSP pelo pipe binário. */
#ifndef PN_AAC_H
#define PN_AAC_H
#include <stddef.h>
#include <stdint.h>

enum { AAC_FRAME = 1024 };

typedef struct Aac Aac;

typedef struct {
  int rate;       /* índice da taxa no padrão: 0 = 96 kHz, 3 = 48 kHz, 4 = 44,1 kHz ... 11 = 8 kHz */
  int channels;   /* 1 ou 2 */
} AacInfo;

Aac *aac_new(void);
void aac_free(Aac *a);
void aac_reset(Aac *a); /* esquece o quadro anterior (a metade que se soma ao próximo) */

/* Decodifica um quadro ADTS de `src`. Devolve os bytes gastos, ou -1 se não há um quadro válido (nada é escrito em `pcm` e o estado não muda). Com um canal, os dois lados saem iguais. */
int aac_decode(Aac *a, const uint8_t *src, size_t len, int16_t pcm[2][AAC_FRAME], AacInfo *info);

#endif
