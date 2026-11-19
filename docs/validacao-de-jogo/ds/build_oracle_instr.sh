#!/usr/bin/env bash
# Compila o executor do melonDS (mdump_mel.cpp) com o NDS.cpp e o GPU3D.cpp instrumentados (melon_instrumentar.py), no Windows (MSYS2 MINGW64) ou no Linux.
# Uso: build_oracle_instr.sh SAIDA.exe [PASTA_DE_TRABALHO]
# Pré-requisitos: o núcleo do melonDS já compilado (../../analise-referencias-2026-10-18/ds-wifi/build_oracle_win.sh nucleo). Variáveis: MELON_SRC, MELON_BUILD.
set -e
AQUI="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$AQUI/../../.." && pwd)"
OUT="${1:?uso: build_oracle_instr.sh SAIDA.exe [PASTA_DE_TRABALHO]}"
W="${2:-$REPO/build/oracle-instr}"
MELON_SRC="${MELON_SRC:-$REPO/../ROM-Capsule-refs/melonDS}"
MELON_BUILD="${MELON_BUILD:-$REPO/../ROM-Capsule-refs/melon-build}"
export MSYSTEM=MINGW64 PATH="/c/msys64/mingw64/bin:/c/msys64/usr/bin:$PATH" TMP="${TEMP:-/tmp}" TEMP="${TEMP:-/tmp}"
mkdir -p "$W"
python3 "$AQUI/melon_instrumentar.py" "$MELON_SRC" "$W" 2>/dev/null || python "$AQUI/melon_instrumentar.py" "$MELON_SRC" "$W"
FLAGS="-O3 -DNDEBUG -std=gnu++17 -fwrapv -Wno-invalid-offsetof -DARCHITECTURE_x86_64=1 -DNOMINMAX -DWIN32_LEAN_AND_MEAN"
INC="-I$MELON_BUILD/src -I$MELON_SRC/src/teakra/include -I$MELON_SRC/src -I$W"
for f in NDS_instr GPU3D_instr; do g++ $FLAGS $INC -c "$W/$f.cpp" -o "$W/$f.o"; done
PN="$W/pnport.h"
printf '#pragma once\n#define PN_TMP "./"\n#ifdef _WIN32\n#include <stdlib.h>\n#define setenv(k, v, o) _putenv_s(k, v)\n#endif\n' > "$PN"
g++ -O2 -include "$PN" -std=c++17 -DARCHITECTURE_x86_64=1 -I"$MELON_SRC/src" -I"$MELON_SRC/src/teakra/include" -I"$MELON_BUILD/src" "$AQUI/mdump_mel.cpp" \
    "$W/NDS_instr.o" "$W/GPU3D_instr.o" "$MELON_BUILD/src/libcore.a" "$MELON_BUILD/src/teakra/src/libteakra.a" -lpthread -lm -lws2_32 -liphlpapi -lzstd -o "$OUT"
echo "ok: $OUT"
