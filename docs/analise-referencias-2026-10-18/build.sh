#!/bin/bash
# build.sh: compila os executores. Variáveis: MGBA (pasta com mgba/ e build/libmgba.a), MELON (pasta com build/ do melonDS), PN (este projeto), OUT (saída).
set -e
H=$(cd "$(dirname "$0")" && pwd); PN=${PN:-$HOME/Documents/Code/Pokemon-Native}; OUT=${OUT:-$H/bin}; mkdir -p "$OUT"
: "${MGBA:?defina MGBA (ex.: W/ref)}" "${MELON:?defina MELON (ex.: W/melon_ref)}"
# pnport.h (gerado em $OUT, incluído em toda compilação): PN_TMP, a pasta dos saves e arquivos temporários das ferramentas (padrão /tmp/; no Windows
# use PN_TMPDIR=. para a pasta atual: um "/tmp" fixo apontaria para uma pasta inexistente), e setenv no Windows
cat > "$OUT/pnport.h" <<PNEOF
#pragma once
#define PN_TMP "${PN_TMPDIR:-/tmp}/"
#ifdef _WIN32
#include <stdlib.h>
#define setenv(k, v, o) _putenv_s(k, v)
#endif
PNEOF
# Linux: os defines e as libs abaixo bastam. Windows (MSYS2 MINGW64): MGBA_DEFS = os DEFINES de mgba/build/build.ninja (sem USE_PTHREADS),
# MGBA_LIBS="-lws2_32 -lole32 -lshlwapi -luuid -lshell32 -lwinmm" e MELON_LIBS="-lws2_32 -liphlpapi -lslirp -lzstd" e OURS_LIBS="-lws2_32" (o link.c do motor usa Winsock)
D=${MGBA_DEFS:-"-DENABLE_VFS -DENABLE_VFS_FD -DENABLE_DIRECTORIES -DENABLE_DEBUGGERS -DM_CORE_GB -DM_CORE_GBA -DUSE_PTHREADS -D_GNU_SOURCE"}
M="-I$MGBA/mgba/include -I$MGBA/build/include"; L="$MGBA/build/libmgba.a -lm ${MGBA_LIBS--lpthread}"
cc -O2 -include "$OUT/pnport.h" $D $M "$H/gba/fuzz_mgba.c" $L -o "$OUT/fuzz_mgba" -I"$H/gba"
cc -O2 -include "$OUT/pnport.h" $D $M "$H/gb/fuzz_mgba_gb.c" $L -o "$OUT/fuzz_mgba_gb" -I"$H/gb"
cc -O2 -include "$OUT/pnport.h" $D $M "$H/mooneye_mgba.c" $L -o "$OUT/mooneye_mgba"
cc -O2 -include "$OUT/pnport.h" -I"$PN/systems/gba/src" -I"$PN/common/src" -I"$PN/build/gen/FireRed" -I"$H/gba" "$H/gba/fuzz_ours.c" "$PN"/systems/gba/src/{apu,bios,bus,cpu,ppu,save,serial,rtc}.c "$PN"/common/src/{clock,link,compat}.c -lm $OURS_LIBS -o "$OUT/fuzz_ours"
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/gb/src" -I"$PN/common/src" -I"$PN/build/gen/Red" -I"$H/gb" "$H/gb/fuzz_ours_gb.c" "$PN"/systems/gb/src/*.c "$PN"/common/src/{clock,link,compat}.c -lm $OURS_LIBS -o "$OUT/fuzz_ours_dmg"
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/gbc/src" -I"$PN/common/src" -I"$PN/build/gen/Gold" -I"$H/gb" "$H/gb/fuzz_ours_gb.c" "$PN"/systems/gbc/src/*.c "$PN"/common/src/{clock,link,compat}.c -lm $OURS_LIBS -o "$OUT/fuzz_ours_cgb"
NDS_SRC=("$PN"/systems/nds/src/{bios,cart,cpu,gpu3d,mem,ppu,spu,sys,wifi}.c)
for g in 3d 2d; do
  cc -O2 -include "$OUT/pnport.h" -w -DGENHDR="\"dsfuzz$g.h\"" -DGEN=dsfuzz$g -I"$PN/systems/nds/src" -I"$PN/common/src" -I"$PN/build/gen/Diamond" -I"$H/ds" "$H/ds/fuzz_ds_ours.c" "${NDS_SRC[@]}" "$PN/common/src/clock.c" "$PN/common/src/compat.c" -lm $OURS_LIBS -o "$OUT/fuzz_ds${g}_ours"
  g++ -O2 -include "$OUT/pnport.h" -std=c++17 -DARCHITECTURE_x86_64=1 -DGENHDR="\"dsfuzz$g.h\"" -DGEN=dsfuzz$g -I"$MELON/src/src" -I"$MELON/src/src/teakra/include" -I"$MELON/build/src" -I"$H/ds" "$H/ds/fuzz_ds_mel.cpp" "$MELON/build/src/libcore.a" "$MELON/build/src/teakra/src/libteakra.a" -lpthread -lm $MELON_LIBS -o "$OUT/fuzz_ds${g}_mel"
done
# DS 2D do motor B (a tela de baixo): o mesmo gerador com -DDS2D_B
cc -O2 -include "$OUT/pnport.h" -w -DDS2D_B -DGENHDR="\"dsfuzz2d.h\"" -DGEN=dsfuzz2d -I"$PN/systems/nds/src" -I"$PN/common/src" -I"$PN/build/gen/Diamond" -I"$H/ds" "$H/ds/fuzz_ds_ours.c" "${NDS_SRC[@]}" "$PN/common/src/clock.c" "$PN/common/src/compat.c" -lm $OURS_LIBS -o "$OUT/fuzz_ds2db_ours"
g++ -O2 -include "$OUT/pnport.h" -std=c++17 -DDS2D_B -DARCHITECTURE_x86_64=1 -DGENHDR="\"dsfuzz2d.h\"" -DGEN=dsfuzz2d -I"$MELON/src/src" -I"$MELON/src/src/teakra/include" -I"$MELON/build/src" -I"$H/ds" "$H/ds/fuzz_ds_mel.cpp" "$MELON/build/src/libcore.a" "$MELON/build/src/teakra/src/libteakra.a" -lpthread -lm $MELON_LIBS -o "$OUT/fuzz_ds2db_mel"
# DS 3D: BOX_TEST, POS_TEST, VEC_TEST e matrizes de resultado (comparam registradores, não imagens)
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/nds/src" -I"$PN/common/src" -I"$PN/build/gen/Diamond" -I"$H/ds" "$H/ds/box3d_ours.c" "${NDS_SRC[@]}" "$PN/common/src/clock.c" "$PN/common/src/compat.c" -lm $OURS_LIBS -o "$OUT/box3d_ours"
g++ -O2 -include "$OUT/pnport.h" -std=c++17 -DARCHITECTURE_x86_64=1 -I"$MELON/src/src" -I"$MELON/src/src/teakra/include" -I"$MELON/build/src" -I"$H/ds" "$H/ds/box3d_mel.cpp" "$MELON/build/src/libcore.a" "$MELON/build/src/teakra/src/libteakra.a" -lpthread -lm $MELON_LIBS -o "$OUT/box3d_mel"
# DS: captura de tela (os executores de captura incluem sys.c para acabar cada quadro no fim da linha 262, como o RunFrame do melonDS)
NDS_NOSYS=("$PN"/systems/nds/src/{bios,cart,cpu,gpu3d,mem,ppu,spu,wifi}.c)
for g in 2d 3d; do
  cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/nds/src" -I"$PN/common/src" -I"$PN/build/gen/Diamond" -I"$H/ds" "$H/ds/cap${g}_ours.c" "${NDS_NOSYS[@]}" "$PN/common/src/clock.c" "$PN/common/src/compat.c" -lm $OURS_LIBS -o "$OUT/cap${g}_ours"
  g++ -O2 -include "$OUT/pnport.h" -std=c++17 -DARCHITECTURE_x86_64=1 -I"$MELON/src/src" -I"$MELON/src/src/teakra/include" -I"$MELON/build/src" -I"$H/ds" "$H/ds/cap${g}_mel.cpp" "$MELON/build/src/libcore.a" "$MELON/build/src/teakra/src/libteakra.a" -lpthread -lm $MELON_LIBS -o "$OUT/cap${g}_mel"
done
# DS: tempo da linha e do HBlank (timing.nds) e efeito raster (raster.nds + o gerador 2D): um programa do ARM9 mede ou escreve em instantes da linha
python3 "$H/mk_timing.py" "$OUT/timing.nds" 200; python3 "$H/mk_raster.py" "$OUT/raster.nds"; python3 "$H/mk_raster.py" "$OUT/raster_oam.nds" oam
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/nds/src" -I"$PN/common/src" -I"$PN/build/gen/Diamond" -I"$H/ds" "$H/ds/tim_ours.c" "${NDS_SRC[@]}" "$PN/common/src/clock.c" "$PN/common/src/compat.c" -lm $OURS_LIBS -o "$OUT/tim_ours"
g++ -O2 -include "$OUT/pnport.h" -std=c++17 -DARCHITECTURE_x86_64=1 -I"$MELON/src/src" -I"$MELON/src/src/teakra/include" -I"$MELON/build/src" -I"$H/ds" "$H/ds/tim_mel.cpp" "$MELON/build/src/libcore.a" "$MELON/build/src/teakra/src/libteakra.a" -lpthread -lm $MELON_LIBS -o "$OUT/tim_mel"
cc -O2 -include "$OUT/pnport.h" -w -DGENHDR="\"dsfuzz2d.h\"" -DGEN=dsfuzz2d -I"$PN/systems/nds/src" -I"$PN/common/src" -I"$PN/build/gen/Diamond" -I"$H/ds" "$H/ds/ras_ours.c" "${NDS_SRC[@]}" "$PN/common/src/clock.c" "$PN/common/src/compat.c" -lm $OURS_LIBS -o "$OUT/ras_ours"
g++ -O2 -include "$OUT/pnport.h" -std=c++17 -DARCHITECTURE_x86_64=1 -DGENHDR="\"dsfuzz2d.h\"" -DGEN=dsfuzz2d -I"$MELON/src/src" -I"$MELON/src/src/teakra/include" -I"$MELON/build/src" -I"$H/ds" "$H/ds/ras_mel.cpp" "$MELON/build/src/libcore.a" "$MELON/build/src/teakra/src/libteakra.a" -lpthread -lm $MELON_LIBS -o "$OUT/ras_mel"
# DS: captura de som (SNDCAP0/1); inclui sys.c para acabar cada quadro no fim da linha 262, como o RunFrame do melonDS
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/nds/src" -I"$PN/common/src" -I"$PN/build/gen/Diamond" -I"$H/ds" "$H/ds/acap_ours.c" "${NDS_NOSYS[@]}" "$PN/common/src/clock.c" "$PN/common/src/compat.c" -lm $OURS_LIBS -o "$OUT/acap_ours"
g++ -O2 -include "$OUT/pnport.h" -std=c++17 -DARCHITECTURE_x86_64=1 -I"$MELON/src/src" -I"$MELON/src/src/teakra/include" -I"$MELON/build/src" -I"$H/ds" "$H/ds/acap_mel.cpp" "$MELON/build/src/libcore.a" "$MELON/build/src/teakra/src/libteakra.a" -lpthread -lm $MELON_LIBS -o "$OUT/acap_mel"
# DS: temporizadores do ARM9 e do ARM7 (inclui sys.c, como os de captura)
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/nds/src" -I"$PN/common/src" -I"$PN/build/gen/Diamond" -I"$H/ds" "$H/ds/tmr_ours.c" "${NDS_NOSYS[@]}" "$PN/common/src/clock.c" "$PN/common/src/compat.c" -lm $OURS_LIBS -o "$OUT/tmr_ours"
g++ -O2 -include "$OUT/pnport.h" -std=c++17 -DARCHITECTURE_x86_64=1 -I"$MELON/src/src" -I"$MELON/src/src/teakra/include" -I"$MELON/build/src" -I"$H/ds" "$H/ds/tmr_mel.cpp" "$MELON/build/src/libcore.a" "$MELON/build/src/teakra/src/libteakra.a" -lpthread -lm $MELON_LIBS -o "$OUT/tmr_mel"
# som: GBA (afuzz), Game Boy e Color (gafuzz) e DS (dsafuzz)
cc -O2 -include "$OUT/pnport.h" -w $D $M "$H/gba/afuzz_mgba.c" $L -o "$OUT/afuzz_mgba" -I"$H/gba"
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/gba/src" -I"$PN/common/src" -I"$PN/build/gen/FireRed" -I"$H/gba" "$H/gba/afuzz_ours.c" "$PN"/systems/gba/src/{apu,bios,bus,cpu,ppu,save,serial,rtc}.c "$PN"/common/src/{clock,link,compat}.c -lm $OURS_LIBS -o "$OUT/afuzz_ours"
cc -O2 -include "$OUT/pnport.h" -w $D $M "$H/gb/gafuzz_mgba.c" $L -o "$OUT/gafuzz_mgba" -I"$H/gb"
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/gb/src" -I"$PN/common/src" -I"$PN/build/gen/Red" -I"$H/gb" "$H/gb/gafuzz_ours.c" "$PN"/systems/gb/src/*.c "$PN"/common/src/{clock,link,compat}.c -lm $OURS_LIBS -o "$OUT/gafuzz_ours_dmg"
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/gbc/src" -I"$PN/common/src" -I"$PN/build/gen/Gold" -I"$H/gb" "$H/gb/gafuzz_ours.c" "$PN"/systems/gbc/src/*.c "$PN"/common/src/{clock,link,compat}.c -lm $OURS_LIBS -o "$OUT/gafuzz_ours_cgb"
g++ -O2 -include "$OUT/pnport.h" -std=c++17 -DARCHITECTURE_x86_64=1 -I"$MELON/src/src" -I"$MELON/src/src/teakra/include" -I"$MELON/build/src" -I"$H/ds" "$H/ds/dsafuzz_mel.cpp" "$MELON/build/src/libcore.a" "$MELON/build/src/teakra/src/libteakra.a" -lpthread -lm $MELON_LIBS -o "$OUT/dsafuzz_mel"
cc -O2 -include "$OUT/pnport.h" -w -I"$PN/systems/nds/src" -I"$PN/common/src" -I"$PN/build/gen/Diamond" -I"$H/ds" "$H/ds/dsafuzz_ours.c" "${NDS_SRC[@]}" "$PN/common/src/clock.c" "$PN/common/src/compat.c" -lm $OURS_LIBS -o "$OUT/dsafuzz_ours"
python3 "$H/mk_idle.py" "$OUT"
echo "executores em $OUT"
