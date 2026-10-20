#include <stdio.h>
#include "systems/nds/src/cpu.c"
int main(void){Cpu c={0};c.r[0]=c.r[1]=1;c.r[2]=0x7fffffff;c.r[3]=0xffffffff;arm_smul(&c,(2u<<21)|(2u<<16)|(3u<<12)|(1u<<8));printf("%08x:%08x\n",c.r[2],c.r[3]);}
