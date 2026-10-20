#include <stdlib.h>
#include "gb.h"
int main(void){GB *g=calloc(1,sizeof *g);g->rtc.wall=true;unsigned char in[48]={0};in[47]=0x80;rtc_load_footer(g,in,48);free(g);}
