#include <stdlib.h>
#include "gba.h"
static GBA g;
void *__wrap_calloc(size_t n,size_t s){(void)n;(void)s;return NULL;}
int main(void){g.r[0]=0x02000000;g.r[1]=0x02001000;g.ewram[0]=0x30;g.ewram[1]=1;g.ewram[4]=0;g.ewram[5]=42;bios_swi(&g,0x14);return 0;}
