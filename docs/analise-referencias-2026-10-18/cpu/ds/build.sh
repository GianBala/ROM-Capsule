#!/bin/bash
cd $(dirname $0); SCR=${SCR:?defina SCR com a pasta que tem ref/ (mGBA) e melon_ref/ (melonDS)}; R=${PN:-$HOME/Documents/Code/Pokemon-Native}; MELON=$SCR/melon_ref
NDS_SRC=($R/systems/nds/src/{bios,cart,cpu,gpu3d,mem,ppu,spu,sys,wifi}.c)
cc -O2 $XC -w -I$R/systems/nds/src -I$R/common/src -I$R/build/gen/Diamond -I. cpu_ds_ours.c "${NDS_SRC[@]}" $R/common/src/clock.c $R/common/src/compat.c -lm $OURS_LIBS -o cpu_ds_ours 2>&1 | grep error
g++ -O2 $XC -std=c++17 -DARCHITECTURE_x86_64=1 -I$MELON/src/src -I$MELON/src/src/teakra/include -I$MELON/build/src -I. cpu_ds_mel.cpp $MELON/build/src/libcore.a $MELON/build/src/teakra/src/libteakra.a -lpthread -lm $MELON_LIBS -o cpu_ds_mel 2>&1 | grep -E "error" | head
cc -O2 $XC -w -I$R/systems/nds/src -I$R/common/src -I$R/build/gen/Diamond -I. swi_ds_ours.c "${NDS_SRC[@]}" $R/common/src/clock.c $R/common/src/compat.c -lm $OURS_LIBS -o swi_ds_ours 2>&1 | grep error
g++ -O2 $XC -std=c++17 -DARCHITECTURE_x86_64=1 -I$MELON/src/src -I$MELON/src/src/teakra/include -I$MELON/build/src -I. swi_ds_mel.cpp $MELON/build/src/libcore.a $MELON/build/src/teakra/src/libteakra.a -lpthread -lm $MELON_LIBS -o swi_ds_mel 2>&1 | grep -E "error" | head
cc -O2 $XC -w -I$R/systems/nds/src -I$R/common/src -I$R/build/gen/Diamond -I. io_ds_ours.c "${NDS_SRC[@]}" $R/common/src/clock.c $R/common/src/compat.c -lm $OURS_LIBS -o io_ds_ours 2>&1 | grep error
g++ -O2 $XC -std=c++17 -DARCHITECTURE_x86_64=1 -I$MELON/src/src -I$MELON/src/src/teakra/include -I$MELON/build/src -I. io_ds_mel.cpp $MELON/build/src/libcore.a $MELON/build/src/teakra/src/libteakra.a -lpthread -lm $MELON_LIBS -o io_ds_mel 2>&1 | grep -E "error" | head
for eng in a b; do
  FL=""; [ $eng = b ] && FL="-DENGINE_B"
  cc -O2 $XC -w $FL -DGENHDR="\"dsfuzz2d.h\"" -DGEN=dsfuzz2d -I$R/systems/nds/src -I$R/common/src -I$R/build/gen/Diamond -I. fuzz_ds_ours.c "${NDS_SRC[@]}" $R/common/src/clock.c $R/common/src/compat.c -lm $OURS_LIBS -o fuzz2d_ours_$eng 2>&1 | grep error
  g++ -O2 $XC -std=c++17 $FL -DARCHITECTURE_x86_64=1 -DGENHDR="\"dsfuzz2d.h\"" -DGEN=dsfuzz2d -I$MELON/src/src -I$MELON/src/src/teakra/include -I$MELON/build/src -I. fuzz_ds_mel.cpp $MELON/build/src/libcore.a $MELON/build/src/teakra/src/libteakra.a -lpthread -lm $MELON_LIBS -o fuzz2d_mel_$eng 2>&1 | grep -E "error" | head -3
done
cc -O2 $XC -w -I$R/systems/nds/src -I$R/common/src -I$R/build/gen/Diamond -I. dma_ds_ours.c "${NDS_SRC[@]}" $R/common/src/clock.c $R/common/src/compat.c -lm $OURS_LIBS -o dma_ds_ours 2>&1 | grep error
g++ -O2 $XC -std=c++17 -DARCHITECTURE_x86_64=1 -I$MELON/src/src -I$MELON/src/src/teakra/include -I$MELON/build/src -I. dma_ds_mel.cpp $MELON/build/src/libcore.a $MELON/build/src/teakra/src/libteakra.a -lpthread -lm $MELON_LIBS -o dma_ds_mel 2>&1 | grep -E "error" | head
