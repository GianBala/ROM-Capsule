#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "gba.h"
int main(int argc,char **argv){
 GBA *g=calloc(1,sizeof *g); const char *mode=argc>1?argv[1]:"";
 if(!strcmp(mode,"branch")){cpu_reset(g);g->pc=0x02000000;g->cpsr=MODE_SYS|F_T;g->ewram[0]=0xfe;g->ewram[1]=0xd1;cpu_step(g);printf("pc=%08x\n",g->pc);}
 if(!strcmp(mode,"div")){g->r[0]=0x80000000;g->r[1]=1;bios_swi(g,6);printf("abs=%08x\n",g->r[3]);}
 if(!strcmp(mode,"softreset")){g->iwram[0x7ffa]=1;bios_swi(g,0);printf("pc=%08x expected=02000000\n",g->pc);}
 if(!strcmp(mode,"unpack")){g->r[0]=0x02000000;g->r[1]=0x02001000;g->r[2]=0x02002000;g->ewram[0x2000]=1;g->ewram[0x2003]=8;bios_swi(g,0x10);puts("returned");}
 if(!strcmp(mode,"huffman")){g->r[0]=0x02000000;g->r[1]=0x02001000;g->ewram[0]=0x20;g->ewram[1]=1;g->ewram[5]=0xc0;bios_swi(g,0x13);puts("returned");}
 if(!strcmp(mode,"wave")){apu_reset(g);apu_write8(g,0x70,0x80);apu_write8(g,0x74,0xff);apu_write8(g,0x75,0x87);g->apu.wave_pos=INT_MAX;apu_step(g,16);printf("wave_pos=%d\n",g->apu.wave_pos);}
 if(!strcmp(mode,"soundreset")){apu_reset(g);apu_write8(g,0x63,0xf0);apu_write8(g,0x65,0x80);g->r[0]=0x40;bios_swi(g,1);printf("SOUNDCNT_X=%02x channel_on=%d envelope=%02x\n",apu_read8(g,0x84),g->apu.ch[0].on,apu_read8(g,0x63));}
 free(g);return 0;
}
