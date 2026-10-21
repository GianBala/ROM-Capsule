#include <stdio.h>
#include "cpugen_gb.h"
int main(int argc, char **argv) { static GbCase c; cg_make(&c, atoi(argv[1])); printf("A=%02X F=%02X BC=%02X%02X DE=%02X%02X HL=%02X%02X SP=%04X ime=%d\nprog:", c.a, c.f, c.b, c.c, c.d, c.e, c.h, c.l, c.sp, c.ime); for (int i = 0; i < 96; i++) printf(" %02X", c.prog[i]); printf("\n"); return 0; }
