#!/usr/bin/env bash
# Build de desenvolvimento do motor do DS no MSYS2 MINGW64 (Git Bash ou shell do MSYS2), sem passar pelo comando único do Makefile: nesta máquina o `gcc` com todas as
# fontes numa linha só falhou com "Cannot create temporary file in C:\WINDOWS\" (causa não investigada); compilar cada fonte para .o e ligar depois funciona.
# ENSAIO=1 gera o executável de medida da F0.7 com o common/src/link.c (-DDS_LINK_ENSAIO); ENSAIO=2, com o dslink.c; ambos separados do de produção.
# Variáveis: SDL2_PREFIX (a SDL2 do MinGW-w64), REPO.
# Uso: build_ds.sh <Jogo> [saida]   (ex.: build_ds.sh HeartGold)
set -e
GAME="$1"; OUT="${2:-}"
REPO="${REPO:-$(cd "$(dirname "$0")/../../.." && pwd)}"
SDLP="${SDL2_PREFIX:-$REPO/build/tools/sdl2-mingw/SDL2-2.30.11/x86_64-w64-mingw32}"   # a SDL2 do MinGW-w64 (a que o `make windows` baixa)
SCW="${TEMP:-/tmp}"
export MSYSTEM=MINGW64 PATH="/c/msys64/mingw64/bin:/c/msys64/usr/bin:$PATH" TMP="$SCW" TEMP="$SCW" TMPDIR="$SCW"
cd "$REPO"
CF="-O3 -std=gnu11 -Wall -Wextra -Wno-unused-parameter -D__USE_MINGW_ANSI_STDIO=1"
INC="-Icommon/src -Icommon/tests -Isystems/nds/src -Ibuild/gen/$GAME -Igames/Pokemon-$GAME"
[ -f build/gen/$GAME/game.h ] || make CC=gcc GAME=$GAME SDL=x build/gen/$GAME/game.h >/dev/null 2>&1
SUF=""; EXTRA=""
if [ "${ENSAIO:-0}" = 1 ]; then SUF="-ensaio"; CF="$CF -DDS_LINK_ENSAIO"; EXTRA="common/src/link.c"; fi   # gancho de medida com o link.c do GB/GBC/GBA (sem alterá-lo)
if [ "${ENSAIO:-0}" = 2 ]; then SUF="-ensaio-dslink"; CF="$CF -DDS_LINK_ENSAIO -DENSAIO_DSLINK"; fi             # gancho de medida com o dslink.c (já em systems/nds/src)
if [ -n "${CFX:-}" ]; then SUF="$SUF-x"; CF="$CF $CFX"; fi   # CFX: definições extras de depuração (ex.: CFX=-DPOKE_TRACE), com objetos separados
OBJ=build/dsobj/$GAME$SUF; mkdir -p "$OBJ"
SRC="$(ls systems/nds/src/*.c) $EXTRA common/src/compat.c common/src/winpack.c common/src/linuxpack.c common/src/packfmt.c common/src/packrun.c common/src/clock.c common/src/resample.c common/src/settings.c common/src/menu.c common/src/frontend.c common/src/layout.c common/src/view.c common/src/pace.c common/src/sessionlog.c"
OBJS=""
for s in $SRC; do
  o="$OBJ/$(echo "$s" | tr '/' '_').o"; OBJS="$OBJS $o"
  if [ ! -f "$o" ] || [ "$s" -nt "$o" ] || [ -n "$(find systems/nds/src common/src -name '*.h' -newer "$o" 2>/dev/null | head -1)" ]; then
    gcc $CF $INC -I$SDLP/include/SDL2 -Dmain=SDL_main -c "$s" -o "$o"
  fi
done
BIN="${OUT:-games/Pokemon-$GAME/build/$(sed -n 's/^BIN=//p' games/Pokemon-$GAME/game.conf)$SUF.exe}"
mkdir -p "$(dirname "$BIN")"
gcc $OBJS -o "$BIN" -L$SDLP/lib -lmingw32 -lSDL2main -lSDL2 -mconsole -lm -lws2_32 -lole32 -loleaut32 -luuid -lshell32
echo "ok: $BIN"
