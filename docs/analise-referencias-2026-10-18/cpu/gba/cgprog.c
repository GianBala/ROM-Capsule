#include <stdio.h>
#include <stdlib.h>
#include "cpugen_gba.h"
int main(int argc, char **argv) { CgProg p; cg_make(&p, atoi(argv[1]), atoi(argv[2])); for (int i = 0; i < 40; i++) printf("%08X\n", p.words[i]); for (int i = 0; i < 15; i++) printf("%08X\n", p.r[i]); return 0; }
