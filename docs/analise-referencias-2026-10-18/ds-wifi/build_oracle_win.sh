#!/usr/bin/env bash
# Monta o oráculo do melonDS no Windows (MSYS2 MINGW64): o núcleo (libcore.a) fora do clone e os executores de referência (código nosso, não distribuído).
# Uso: build_oracle_win.sh nucleo            configura e compila o núcleo do melonDS (sem Qt, sem OpenGL, sem JIT)
#      build_oracle_win.sh exec FONTE.cpp SAIDA.exe   compila um executor nosso contra o núcleo
# Variáveis: MELON_SRC (o clone do melonDS, só leitura; padrão ../ROM-Capsule-refs/melonDS), MELON_BUILD (pasta de build, fora do clone; padrão ../ROM-Capsule-refs/melon-build).
# O clone é dado não confiável: o cmake roda com -S apontando para ele e a saída vai para outra pasta. Versão usada: commit 906e9eb (docs/guia-revisao-de-conformidade.md, 4.1).
set -e
REPO="$(cd "$(dirname "$0")/../../.." && pwd)"
MELON_SRC="${MELON_SRC:-$REPO/../ROM-Capsule-refs/melonDS}"
MELON_BUILD="${MELON_BUILD:-$REPO/../ROM-Capsule-refs/melon-build}"
export MSYSTEM=MINGW64 PATH="/c/msys64/mingw64/bin:/c/msys64/usr/bin:$PATH" TMP="${TEMP:-/tmp}" TEMP="${TEMP:-/tmp}"
case "$1" in
  nucleo)
    cmake -S "$MELON_SRC" -B "$MELON_BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_QT_SDL=OFF -DENABLE_OGLRENDERER=OFF -DENABLE_JIT=OFF -DENABLE_GDBSTUB=OFF
    cmake --build "$MELON_BUILD" --target core -j 12
    ;;
  exec)
    SRC="$2"; OUT="$3"; [ -n "$SRC" ] && [ -n "$OUT" ] || { echo "uso: $0 exec FONTE.cpp SAIDA.exe"; exit 2; }
    PN="$(dirname "$OUT")/pnport.h"
    printf '#pragma once\n#define PN_TMP "./"\n#ifdef _WIN32\n#include <stdlib.h>\n#define setenv(k, v, o) _putenv_s(k, v)\n#endif\n' > "$PN"
    g++ -O2 -include "$PN" -std=c++17 -DARCHITECTURE_x86_64=1 -I"$MELON_SRC/src" -I"$MELON_SRC/src/teakra/include" -I"$MELON_BUILD/src" "$SRC" \
        "$MELON_BUILD/src/libcore.a" "$MELON_BUILD/src/teakra/src/libteakra.a" -lpthread -lm -lws2_32 -liphlpapi -lzstd -o "$OUT"
    echo "ok: $OUT"
    ;;
  *) echo "uso: $0 nucleo | exec FONTE.cpp SAIDA.exe"; exit 2 ;;
esac
