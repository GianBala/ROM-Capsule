#!/bin/sh
# Compila a SDL2 ESTÁTICA para Linux e instala em build/tools/sdl2-static/linux/ (o `make GAME=<Jogo> build-linux` usa o sdl2-config de lá).
# Dá um ELF por jogo que só exige a glibc: as bibliotecas de janela, de som e de controle (X11, Wayland, PulseAudio, ALSA, udev...) a SDL carrega com dlopen em tempo de
# execução. Só o build precisa dos pacotes -dev delas (launcher/docker/Dockerfile.linux). O mesmo papel que o SDL2-devel-mingw tem no windows.sh.
# Uso: common/scripts/sdl2-linux.sh   (cmake, ninja, curl e um compilador; compile num Ubuntu 20.04 para o binário rodar em distros mais novas)
set -eu
cd "$(dirname "$0")/../.."
VER=2.30.11
SHA=8b8d4aef2038533da814965220f88f77d60dfa0f32685f80ead65e501337da7f
TOOLS=build/tools/sdl2
OUT=build/tools/sdl2-static/linux
[ "$(uname -s)" = Linux ] || { echo "este script é só para Linux (no Windows o windows.sh baixa a SDL2 para MinGW)" >&2; exit 1; }
if [ -x "$OUT/bin/sdl2-config" ] && [ -f "$OUT/lib/libSDL2.a" ]; then echo "SDL2 $VER estática já instalada em $OUT"; exit 0; fi

mkdir -p "$TOOLS"
[ -f "$TOOLS/SDL2-$VER.tar.gz" ] || curl -fsSL -o "$TOOLS/SDL2-$VER.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$VER/SDL2-$VER.tar.gz"
echo "$SHA  $TOOLS/SDL2-$VER.tar.gz" | sha256sum -c - || { rm -f "$TOOLS/SDL2-$VER.tar.gz"; exit 1; }
mkdir -p "$TOOLS/src"
[ -f "$TOOLS/src/SDL2-$VER/CMakeLists.txt" ] || tar -xzf "$TOOLS/SDL2-$VER.tar.gz" -C "$TOOLS/src"
BLD="$PWD/$TOOLS/build-linux"
rm -rf "$BLD"
cmake -S "$TOOLS/src/SDL2-$VER" -B "$BLD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/$OUT" \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF
cmake --build "$BLD"
cmake --install "$BLD"
echo "SDL2 $VER estática instalada em $OUT"
