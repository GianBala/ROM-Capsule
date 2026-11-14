#!/bin/sh
# Compila o programa de viabilidade da F0 (launcher/f0/main.cpp) em build/launcher/f0/<plataforma>/f0[.exe], estático.
# Precisa da SDL3 estática (launcher/scripts/sdl3-static.sh, chamado sozinho se faltar).
# Windows: shell MSYS2 MINGW64. Linux: gcc/g++ e os pacotes de desenvolvimento do X11 e do Wayland (a SDL carrega as bibliotecas de janela em tempo de execução).
set -eu
cd "$(dirname "$0")/../.."
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) PLAT=windows; EXE=.exe ;; *) PLAT=linux; EXE= ;; esac
SDL=build/tools/sdl3-static/$PLAT
[ -f "$SDL/include/SDL3/SDL.h" ] || sh launcher/scripts/sdl3-static.sh
OUT=build/launcher/f0/$PLAT
mkdir -p "$OUT/obj"
IM=launcher/third_party/imgui
CXXFLAGS="-std=c++17 -O2 -Wall -Wextra -I$IM -I$SDL/include"

for f in imgui imgui_draw imgui_tables imgui_widgets backends/imgui_impl_sdl3 backends/imgui_impl_sdlrenderer3; do
  o="$OUT/obj/$(basename "$f").o"
  if [ ! -f "$o" ] || [ "$IM/$f.cpp" -nt "$o" ]; then
    echo "compilando $f"
    g++ $CXXFLAGS -c "$IM/$f.cpp" -o "$o"
  fi
done

if [ "$PLAT" = windows ]; then
  LIBS="-L$SDL/lib -lSDL3 -mwindows -lm -lkernel32 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32"
  LINK="-static -s"
else
  PC="$(dirname "$(find "$SDL" -name sdl3.pc | head -1)")"
  LIBS="$(PKG_CONFIG_PATH="$PWD/$PC" pkg-config --static --libs sdl3)"
  LINK="-static-libgcc -static-libstdc++ -s"
fi
g++ $CXXFLAGS launcher/f0/main.cpp "$OUT"/obj/*.o -o "$OUT/f0$EXE" $LINK $LIBS
echo "$OUT/f0$EXE ($(du -h "$OUT/f0$EXE" | cut -f1))"
