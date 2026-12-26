#!/bin/sh
# Compila a SDL3 ESTÁTICA do launcher e instala em build/tools/sdl3-static/<plataforma>/ (windows ou linux).
# O launcher só precisa de janela, renderizador, diálogos de arquivo, processos e controle (a HIDAPI é a leitura dos controles PlayStation e Nintendo): áudio, vibração,
# câmera, sensores e GPU ficam de fora (arquivo menor). As opções ficam anotadas em opcoes.txt: se mudarem aqui, a SDL3 é compilada de novo.
# Os jogos continuam na SDL2 (windows.sh / appimage.sh); a SDL3 é só do launcher.
# Windows: shell MSYS2 MINGW64 (mingw-w64-x86_64-gcc, cmake, ninja, curl, tar). Linux: gcc, cmake, ninja, curl e os pacotes de desenvolvimento do X11 e do Wayland.
# Uso: launcher/scripts/sdl3-static.sh
set -eu
cd "$(dirname "$0")/../.."
VER=3.2.30
SHA=4c3b09330d866dc52eb65b66259a6684ad387252ca8c57901b3a2b534eb42e3d
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) PLAT=windows ;; *) PLAT=linux ;; esac
TOOLS=build/tools/sdl3
OUT=build/tools/sdl3-static/$PLAT
OPT="-DSDL_AUDIO=OFF -DSDL_CAMERA=OFF -DSDL_JOYSTICK=ON -DSDL_HAPTIC=OFF -DSDL_HIDAPI=ON -DSDL_SENSOR=OFF -DSDL_GPU=OFF -DSDL_VULKAN=OFF"
if [ -f "$OUT/include/SDL3/SDL.h" ] && [ "$(cat "$OUT/opcoes.txt" 2>/dev/null)" = "$VER $OPT" ] && [ -n "$(ls "$OUT"/lib*/libSDL3.a 2>/dev/null)" ]; then touch "$OUT/include/SDL3/SDL.h"; echo "SDL3 $VER estática já instalada em $OUT"; exit 0; fi

mkdir -p "$TOOLS"
if [ ! -f "$TOOLS/SDL3-$VER.tar.gz" ]; then
  curl -fsSL -o "$TOOLS/SDL3-$VER.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$VER/SDL3-$VER.tar.gz"
fi
echo "$SHA  $TOOLS/SDL3-$VER.tar.gz" | sha256sum -c - || { rm -f "$TOOLS/SDL3-$VER.tar.gz"; exit 1; }
mkdir -p "$TOOLS/src"
[ -f "$TOOLS/src/SDL3-$VER/CMakeLists.txt" ] || tar -xzf "$TOOLS/SDL3-$VER.tar.gz" -C "$TOOLS/src"

# o cmake do MinGW é um programa do Windows: precisa de caminhos no formato do Windows
if [ "$PLAT" = windows ]; then
  SRC="$(cygpath -m "$PWD/$TOOLS/src/SDL3-$VER")"; BLD="$(cygpath -m "$PWD/$TOOLS/build-$PLAT")"; PREFIX="$(cygpath -m "$PWD/$OUT")"
else
  SRC="$PWD/$TOOLS/src/SDL3-$VER"; BLD="$PWD/$TOOLS/build-$PLAT"; PREFIX="$PWD/$OUT"
fi
rm -rf "$BLD"
cmake -S "$SRC" -B "$BLD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_INSTALL=ON -DSDL_TEST_LIBRARY=OFF \
  $OPT
cmake --build "$BLD"
cmake --install "$BLD"
printf '%s' "$VER $OPT" > "$OUT/opcoes.txt"
touch "$OUT/include/SDL3/SDL.h"  # a data é a do pacote, mais velha que este arquivo: o make a compilaria sempre
echo "SDL3 $VER estática instalada em $OUT"
