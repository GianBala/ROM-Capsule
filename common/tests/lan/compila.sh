#!/bin/sh
# compila.sh JOGO... : o piloto (piloto.c) com o motor de cada jogo, em $RC_LAN_DIR/${CBIN:-bin}/<Jogo>.exe (no Linux, também <Jogo>)
# Precisa do game.h de cada jogo (build/gen/<Jogo>, feito pelo make do jogo) e do SDL2: pkg-config, ou SDL_CFLAGS.
set -e
A=${RC_LAN_DIR:-$PWD}; R=$(cd "$(dirname "$0")/../../.." && pwd); cd "$R"
O=$A/${CBIN:-bin}; mkdir -p "$O"; SDL_CFLAGS=${SDL_CFLAGS:-$(pkg-config --cflags sdl2)}
case $(uname -s) in MINGW*|MSYS*) L="-static -lws2_32 -lwinmm"; W=1;; *) L=; W=;; esac
for J in "$@"; do
  S=$(sed -n 's/^SYSTEM=//p' "games/Pokemon-$J/game.conf" | tr -d '\r'); D=; [ "$S" = gba ] && D=-DEH_GBA
  ${CC:-gcc} -O2 -std=gnu11 -w $D -DSDL_MAIN_HANDLED -DRC_VERSION='"lan"' -DRC_BUILD='"lan"' -Icommon/src "-Isystems/$S/src" "-Ibuild/gen/$J" "-Igames/Pokemon-$J" $SDL_CFLAGS \
    common/tests/lan/piloto.c "systems/$S"/src/*.c common/src/compat.c common/src/clock.c common/src/bandlimit.c common/src/link.c -o "$O/$J.exe" -lm $L
  [ "$W" ] || ln -sf "$J.exe" "$O/$J"
done
