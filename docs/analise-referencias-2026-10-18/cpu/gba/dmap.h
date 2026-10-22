/* Preempção de DMA: um DMA imediato longo (canal 3) corre enquanto um DMA de HBlank (canal 0) pede transferências a cada linha. No aparelho o canal de maior prioridade interrompe o outro entre
 * duas unidades, então o canal 0 transfere uma palavra por HBlank mesmo com o canal 3 em andamento. Cenário por semente: tamanho do canal 3 (em palavras) e tipo de gatilho do canal 0 (HBlank ou VBlank). */
#ifndef DMAP_H
#define DMAP_H
#include <stdint.h>
typedef struct { uint32_t n3, trig0, steps; } DmapCase;
static void dmap_make(DmapCase *c, unsigned seed) {
  static const uint32_t sizes[] = {0x100, 0x400, 0x1000, 0x2000, 0x3000, 0x4000};
  c->n3 = sizes[seed % 6]; c->trig0 = 2 + (seed / 6) % 2; /* 2 = HBlank, 1 = VBlank */
  if (seed >= 100) { c->n3 = 0x1000 + 7 * (seed - 100); c->trig0 = 2; } /* varredura fina do tamanho, só com HBlank */
  if (seed >= 200) { c->n3 = 0x400 + 0x100 * (seed - 200); c->trig0 = 0; } /* sem canal 0: só o tempo do canal 3 */
  c->steps = 6000;
}
#endif
