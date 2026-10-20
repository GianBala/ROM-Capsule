#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nds.h"

/* Wi-Fi do DS sem rede: o hardware que a biblioteca WL do ARM7 inicializa e confere (identificação do chip, máscaras dos
 * registradores, banda base, rádio, interrupções). Os jogos iniciam o Wi-Fi sozinhos em alguns menus; sem esse hardware o
 * WM_Initialize falha e o jogo mostra "erro de comunicação". Nenhum quadro é enviado nem recebido: a busca de redes termina
 * sem achar nenhuma. */


enum {
  W_ID = 0x000, W_POWERFORCE = 0x036, W_POWERSTATE = 0x03C, W_IF = 0x010, W_IE = 0x012, W_RANDOM = 0x044,
  W_BB_CNT = 0x158, W_BB_WRITE = 0x15A, W_BB_READ = 0x15C, W_BB_BUSY = 0x15E,
  W_RF_DATA2 = 0x17C, W_RF_DATA1 = 0x17E, W_RF_BUSY = 0x180,
};
#define REG(o) w->io[(o) >> 1]

/* registradores cujos bits escrevíveis são limitados (a biblioteca escreve padrões e confere a leitura) */
static const struct { uint16_t reg, mask; } MASKED[] = {
  {0x006, 0x003F}, {0x018, 0xFFFF}, {0x01A, 0xFFFF}, {0x01C, 0xFFFF}, {0x020, 0xFFFF}, {0x022, 0xFFFF}, {0x024, 0xFFFF},
  {0x02A, 0x07FF}, {0x050, 0xFFFF}, {0x052, 0xFFFF}, {0x056, 0x0FFE}, {0x058, 0x1FFE}, {0x05A, 0x0FFE}, {0x05C, 0x0FFF},
  {0x062, 0x1FFE}, {0x064, 0x0FFF}, {0x068, 0x1FFE}, {0x06C, 0x0FFF}, {0x074, 0x1FFE}, {0x122, 0xFFFF}, {0x124, 0xFFFF},
  {0x128, 0xFFFF}, {0x130, 0x0FFF}, {0x132, 0x8FFF}, {0x134, 0xFFFF}, {0x140, 0xFFFF}, {0x142, 0xFFFF},
};

/* registradores da banda base que só leem (valor fixo) */
static bool bb_fixed(unsigned i) {
  static const uint8_t ro[] = {0x00, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A,
                               0x27, 0x4D, 0x5D, 0x5E, 0x5F, 0x60, 0x61, 0x64, 0x66};
  if (i >= 0x69) return true;
  for (size_t k = 0; k < sizeof ro; k++) if (ro[k] == i) return true;
  return false;
}

void wifi_reset(NDS *n) {
  Wifi *w = &n->wifi;
  memset(w, 0, sizeof *w);
  w->random = 1;
  REG(W_ID) = 0xC340;                      /* DS Lite */
  memset(&REG(0x018), 0xFF, 6);
  memset(&REG(0x020), 0xFF, 6);
  w->bb[0x00] = 0x6D;                      /* identificação da banda base */
  w->bb[0x5D] = 0x01;
  w->bb[0x64] = 0xFF;
}

uint16_t wifi_read(NDS *n, uint32_t a) {
  Wifi *w = &n->wifi;
  a &= 0x7FFE;
  if (a >= 0x4000 && a < 0x6000) return w->ram[(a & 0x1FFE) >> 1];
  if (a >= 0x2000 && a < 0x4000) return 0xFFFF;
  if (a >= 0x1000) return 0;
  uint16_t v;
  switch (a) {
  case W_RANDOM: w->random = (uint16_t)(((w->random & 1) ^ (((w->random & 0x3FF) << 1) | (w->random >> 10))) & 0x7FF); v = w->random; break;
  case W_BB_READ: v = (REG(W_BB_CNT) & 0xF000) == 0x6000 ? w->bb[REG(W_BB_CNT) & 0xFF] : 0; break;
  case W_BB_BUSY: case W_RF_BUSY: v = 0; break;
  case W_POWERSTATE: v = (REG(W_POWERSTATE) & 0xFF) | ((REG(W_POWERFORCE) & 1) ? 0 : 0x0200); break;   /* estado 2 = acordado */
  default: v = REG(a);
  }
  return v;
}

void wifi_write(NDS *n, uint32_t a, uint16_t v) {
  Wifi *w = &n->wifi;
  a &= 0x7FFE;
  if (a >= 0x4000 && a < 0x6000) { w->ram[(a & 0x1FFE) >> 1] = v; return; }
  if (a >= 0x1000) return;
  switch (a) {
  case W_ID: return;
  case W_IF: REG(W_IF) &= (uint16_t)~v; return;
  case W_BB_CNT:
    REG(W_BB_CNT) = v;
    if ((v & 0xF000) == 0x5000 && !bb_fixed(v & 0xFF)) w->bb[v & 0xFF] = (uint8_t)REG(W_BB_WRITE);
    return;
  case W_RF_DATA2:                         /* o último a ser escrito: os 8 bits baixos de DATA1 são o dado e os bits 8-12 o índice */
    REG(a) = v;
    w->rf[(REG(W_RF_DATA1) >> 8) & 0x3F] = ((uint32_t)v << 16) | REG(W_RF_DATA1);
    return;
  default:
    for (size_t i = 0; i < sizeof MASKED / sizeof *MASKED; i++)
      if (MASKED[i].reg == a) { REG(a) = v & MASKED[i].mask; return; }
    REG(a) = v;
  }
}
