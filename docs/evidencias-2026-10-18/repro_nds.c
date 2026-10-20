#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nds.h"
int main(int argc,char **argv){NDS *n=calloc(1,sizeof *n);if(argc<2)return 2;
 if(!strcmp(argv[1],"timers")){for(int cpu=0;cpu<2;cpu++){if(cpu){bus7_wr16(n,0x04000100,0x1234);bus7_wr8(n,0x04000101,0x56);bus7_wr8(n,0x04000102,0x80);bus7_wr8(n,0x04000103,0);}else{bus9_wr16(n,0x04000100,0x1234);bus9_wr8(n,0x04000101,0x56);bus9_wr8(n,0x04000102,0x80);bus9_wr8(n,0x04000103,0);}printf("cpu%d reload=%04x expected=5634 on=%d expected=1\n",cpu,n->timer[cpu][0].reload,n->timer[cpu][0].on);}}
 if(!strcmp(argv[1],"load")){int ok=nds_load(n,argv[2],"");printf("nds_load=%d ARM7 RAM=%08x\n",ok,bus7_rd32(n,0x03800000));nds_free(n);}
 if(!strcmp(argv[1],"backup")){snprintf(n->sav_path,sizeof n->sav_path,"%s",argv[2]);cart_init(n);free(n->save);}
 free(n);return 0;}
