#!/usr/bin/env bash
# Compila, no Windows (MSYS2 MINGW64) ou no Linux, os executores do mGBA desta pasta contra a libmgba compilada FORA do clone, com os MESMOS defines do build.ninja da biblioteca
# (uma libmgba sem ENABLE_DEBUGGERS e um executor com ele têm struct mCore de layouts diferentes: as cenas "batem" por sorte; ver docs/conformidade-2026-11-11.md).
# Uso: build_oracle_gba.sh replay SAIDA.exe       o replay_gba_mgba.c (E3, GBA)
#      build_oracle_gba.sh replay-gb SAIDA.exe    o ../gb/replay_gb_mgba.c (E3, Game Boy e Color)
#      build_oracle_gba.sh mdump SAIDA.exe        o mdump_mgba.c com a instrumentação de E/S (E1): gera io_gba_instr.c e io_gb_instr.c (mgba_instrumentar.py) e os liga antes da libmgba
# Pré-requisito, uma vez (o clone é só leitura; o commit é o do guia):
#   git -C ROM-Capsule-refs/mgba archive 9660a668 | tar -x -C ROM-Capsule-refs/mgba-src
#   cmake -S ROM-Capsule-refs/mgba-src -B ROM-Capsule-refs/mgba-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DLIBMGBA_ONLY=ON -DENABLE_DEBUGGERS=ON -DBUILD_QT=OFF -DBUILD_SDL=OFF \
#         -DBUILD_GL=OFF -DBUILD_GLES2=OFF -DBUILD_GLES3=OFF -DBUILD_EXAMPLE=OFF -DBUILD_PYTHON=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DUSE_FFMPEG=OFF -DUSE_LIBZIP=OFF -DUSE_MINIZIP=OFF \
#         -DUSE_PNG=OFF -DUSE_LZMA=OFF -DUSE_SQLITE3=OFF -DUSE_EDITLINE=OFF -DUSE_ZLIB=ON -DUSE_DISCORD_RPC=OFF && cmake --build ROM-Capsule-refs/mgba-build --target mgba
# Variáveis: MGBA_SRC (padrão ../ROM-Capsule-refs/mgba-src), MGBA_BUILD (padrão ../ROM-Capsule-refs/mgba-build).
set -e
AQUI="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$AQUI/../../.." && pwd)"
MGBA_SRC="${MGBA_SRC:-$REPO/../ROM-Capsule-refs/mgba-src}"
MGBA_BUILD="${MGBA_BUILD:-$REPO/../ROM-Capsule-refs/mgba-build}"
export MSYSTEM=MINGW64 PATH="/c/msys64/mingw64/bin:/c/msys64/usr/bin:$PATH" TMP="${TEMP:-/tmp}" TEMP="${TEMP:-/tmp}"
DEFS="-DBUILD_STATIC -DENABLE_DEBUGGERS -DENABLE_DIRECTORIES -DENABLE_VFS -DENABLE_VFS_FD -DHAVE_SETLOCALE -DHAVE_STRDUP -DHAVE_VASPRINTF -DM_CORE_GB -DM_CORE_GBA -D_FILE_OFFSET_BITS=64 -D_GNU_SOURCE"
INC="-I$MGBA_SRC/include -I$MGBA_BUILD/include -I$MGBA_SRC/src"
LIBS="$MGBA_BUILD/libmgba.a -lz -lm -lws2_32 -lshlwapi -lole32 -luuid -lwinmm -lshell32"
case "$1" in
  replay)    gcc -O2 -std=gnu11 $DEFS $INC "$AQUI/replay_gba_mgba.c" $LIBS -o "$2" ;;
  replay-gb) gcc -O2 -std=gnu11 $DEFS $INC "$AQUI/../gb/replay_gb_mgba.c" $LIBS -o "$2" ;;
  mdump)
    W="${3:-$REPO/build/oracle-instr-mgba}"; mkdir -p "$W"
    python3 "$AQUI/mgba_instrumentar.py" "$MGBA_SRC" "$W" 2>/dev/null || python "$AQUI/mgba_instrumentar.py" "$MGBA_SRC" "$W"
    for f in io_gba_instr io_gb_instr; do gcc -O3 -std=c11 -fwrapv -DNDEBUG $DEFS $INC -c "$W/$f.c" -o "$W/$f.o"; done
    gcc -O2 -std=gnu11 $DEFS $INC "$AQUI/mdump_mgba.c" "$W/io_gba_instr.o" "$W/io_gb_instr.o" $LIBS -o "$2" ;;
  *) echo "uso: $0 replay|replay-gb|mdump SAIDA.exe [PASTA]"; exit 2 ;;
esac
echo "ok: $2"
