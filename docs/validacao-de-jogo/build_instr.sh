#!/usr/bin/env bash
# Compila o motor de um sistema com os ganchos de validação ligados (-DPOKE_STATECAP e -DPOKE_IOTRACE), sem mexer no executável do produto.
# Uso: build_instr.sh SISTEMA JOGO SAIDA [FLAGS_EXTRAS]
#   SISTEMA: gb | gbc | gba | nds ; JOGO: qualquer jogo do sistema (só fornece o game.h; o motor é o mesmo); SAIDA: o executável.
#   FLAGS_EXTRAS (opcional, uma string): o padrão é "-DPOKE_STATECAP -DPOKE_IOTRACE".
# SDL: com pkg-config (Linux) sai sozinho; no Windows (MSYS2 MINGW64) aponte SDL2_PREFIX para a SDL2 do MinGW-w64 (a pasta com include/ e lib/ da arquitetura x86_64-w64-mingw32).
# Requisitos: o game.h do jogo em build/gen/JOGO (make GAME=JOGO build/gen/JOGO/game.h).
set -e
S="${1:?uso: build_instr.sh SISTEMA JOGO SAIDA [FLAGS]}"; N="${2:?}"; OUT="${3:?}"; EX="${4:--DPOKE_STATECAP -DPOKE_IOTRACE}"
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$REPO"
export MSYSTEM=MINGW64 PATH="/c/msys64/mingw64/bin:/c/msys64/usr/bin:$PATH" TMP="${TEMP:-/tmp}" TEMP="${TEMP:-/tmp}"
[ -f "build/gen/$N/game.h" ] || make GAME="$N" SDL=x "build/gen/$N/game.h" > /dev/null
if [ -n "$SDL2_PREFIX" ]; then SDLC="-I$SDL2_PREFIX/include/SDL2 -Dmain=SDL_main"; SDLL="-L$SDL2_PREFIX/lib -lmingw32 -lSDL2main -lSDL2 -mconsole -lws2_32 -lole32 -loleaut32 -luuid -lshell32"
else SDLC="$(pkg-config --cflags sdl2)"; SDLL="$(pkg-config --libs sdl2)"; fi
COMMON="common/src/compat.c common/src/winpack.c common/src/linuxpack.c common/src/packfmt.c common/src/packrun.c common/src/clock.c common/src/resample.c common/src/settings.c common/src/menu.c common/src/frontend.c common/src/layout.c common/src/view.c common/src/pace.c"
if [ "$S" = nds ]; then MAIN=""; EXTRA="$(ls systems/nds/src/*.c)"; else MAIN="common/src/link.c common/src/main_single.c"; EXTRA="$(ls systems/$S/src/*.c)"; fi
gcc -O2 -std=gnu11 $EX -D__USE_MINGW_ANSI_STDIO=1 -Wno-unused-parameter -Icommon/src -Isystems/$S/src -Ibuild/gen/$N -Igames/Pokemon-$N $SDLC $EXTRA $COMMON $MAIN -o "$OUT" $SDLL -lm
echo "ok: $OUT"
