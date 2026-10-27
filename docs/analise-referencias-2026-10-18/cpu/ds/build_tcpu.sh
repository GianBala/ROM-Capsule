#!/bin/bash
# build_tcpu.sh: compila o diferencial de TEMPO da CPU do DS (tcpu_ours e tcpu_mel) em ./bin_tcpu. Precisa de SCR com melon_ref/ (ver build.sh).
cd $(dirname $0); SCR=${SCR:?defina SCR}; R=${PN:-$HOME/Documents/Code/Pokemon-Native}; MELON=$SCR/melon_ref; OUT=${OUT:-./bin_tcpu}; mkdir -p $OUT
NDS_SRC=($R/systems/nds/src/{bios,cart,cpu,gpu3d,mem,ppu,spu,sys,wifi}.c)
cc -O2 -w -I$R/systems/nds/src -I$R/common/src -I$R/build/gen/Diamond -I. tcpu_ours.c "${NDS_SRC[@]}" $R/common/src/clock.c -lm -o $OUT/tcpu_ours 2>&1 | grep error
T=$(mktemp -d); (sed '/#include "dsgen.h"/,$d' cpu_ds_mel.cpp; cat tcpu_main_mel.inc) > $T/tcpu_mel.cpp
g++ -O2 -std=c++17 -DARCHITECTURE_x86_64=1 -I$MELON/src/src -I$MELON/src/src/teakra/include -I$MELON/build/src -I. $T/tcpu_mel.cpp $MELON/build/src/libcore.a $MELON/build/src/teakra/src/libteakra.a -lpthread -lm -o $OUT/tcpu_mel 2>&1 | grep -E "error" | head
