#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gb.h"
int main(void){GB *g=calloc(1,sizeof *g);g->io[0x40]=0x80;g->io[0x41]=0x28;g->io[0x45]=1;g->ppu_mode=2;ppu_stat_update(g);g->io[0x0f]=0;for(int i=0;i<20;i++)gb_tick(g,1);printf("mode3: mode=%d stat_line=%d expected=0\n",g->ppu_mode,g->stat_line);for(int i=0;i<43;i++)gb_tick(g,1);printf("hblank: IF=%02x expected=02\n",g->io[0x0f]);memset(g,0,sizeof *g);g->pc=0xc000;g->wram[0]=0xfb;g->wram[1]=0xfb;cpu_step(g);cpu_step(g);printf("EI;EI: IME=%d expected=1\n",g->ime);g->sysclk=8;g->io[7]=5;g->io[5]=10;gb_write(g,0xff04,0);printf("DIV reset: TIMA=%d expected=11\n",g->io[5]);free(g);}
