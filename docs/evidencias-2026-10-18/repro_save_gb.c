#include <stdlib.h>
#include <stdio.h>
#include "gb.h"
int main(int argc,char **argv){if(argc<3)return 2;GB *g=calloc(1,sizeof *g);if(!gb_load(g,argv[1],argv[2]))return 1;gb_write(g,0,0x0a);gb_write(g,0xa000,42);gb_free(g);free(g);return 0;}
