#include <stdio.h>
#include <stdlib.h>
#include "systems/gba/src/rtc.c"
int main(void){GBA *g=calloc(1,sizeof *g);g->rtc_off_kind=2;g->rtc_off_addr=0x03000000;g->iwram[0]=0x66;g->iwram[1]=g->iwram[2]=g->iwram[3]=0xff;printf("offset=%lld\n",(long long)game_offset(g));free(g);}
