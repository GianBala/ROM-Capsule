#!/bin/bash
# rundma.sh S0 N : reconstrói, roda os dois executores e compara
cd $(dirname $0); R=${PN:-$HOME/Documents/Code/Pokemon-Native}; MG=$SCR/ref; D="-DENABLE_VFS -DENABLE_VFS_FD -DENABLE_DIRECTORIES -DENABLE_DEBUGGERS -DM_CORE_GB -DM_CORE_GBA -DUSE_PTHREADS -D_GNU_SOURCE"
cc -O2 -w $D -I$MG/mgba/include -I$MG/build/include dma_mgba.c $MG/build/libmgba.a -lm -lpthread -o dma_mgba -I. 2>&1 | grep error
cc -O2 -w -I$R/systems/gba/src -I$R/common/src -I$R/build/gen/FireRed -I. dma_ours.c $R/systems/gba/src/{apu,bios,bus,cpu,ppu,save,serial,rtc}.c $R/common/src/{clock,link}.c -o dma_ours -lm 2>&1 | grep error
cc -O1 -I. dmaprint.c -o dmaprint
rm -rf o_dma; mkdir o_dma; ./dma_mgba idle.gba $1 $2 o_dma; ./dma_ours idle.gba $1 $2 o_dma; python3 dmacmp.py o_dma $1 $2
