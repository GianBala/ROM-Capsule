#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "game.h"
#include "nds.h"
int main(void) {
  NDS *n = calloc(1, sizeof *n);
  bus9_wr16(n, 0x04000100, 0x1234);
  bus9_wr8(n, 0x04000101, 0x56);
  printf("ARM9 reload após escrever 0x1234 e depois o byte alto 0x56: %04X (esperado 5634)\n", n->timer[0][0].reload);
  bus9_wr16(n, 0x04000102, 0x0080);              /* liga o timer */
  printf("ARM9 controle depois de ligar: cnt=%04X; ", n->timer[0][0].cnt);
  bus9_wr8(n, 0x04000102, 0x80); bus9_wr8(n, 0x04000103, 0x00);
  printf("escrever 0 no byte alto do controle: cnt=%04X (esperado 0080: o timer continua ligado)\n", n->timer[0][0].cnt);
  return 0;
}
