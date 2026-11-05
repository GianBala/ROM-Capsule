#!/bin/sh
# Compila o SDL2 2.30.11 a partir do código-fonte oficial, só com os drivers "dummy" (sem janela e sem som), em build/tools/sdl2-linux. Serve para compilar e rodar o aplicativo do 3DS em
# Linux SEM root, quando o libsdl2-dev não está instalado e não há sudo (foi assim que o aplicativo foi compilado e testado no WSL em 5/11/2026): o modo --headless e os testes funcionam,
# mas não há janela de verdade nem som (para isso, instale o libsdl2-dev e use `make GAME=X run`).
# Uso: sh systems/3ds/scripts/sdl2-linux-local.sh   e depois   make GAME=X build SDL="$(cat build/tools/sdl2-linux/flags.txt)"
#      SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy Pokemon-X/build/pokex ROM.3ds --headless --frames 300
# O hash abaixo é o do tarball como foi baixado em 5/11/2026 (o mesmo nas duas vezes); não há outra fonte independente dele, então vale como proteção contra troca depois dessa data.
set -eu
cd "$(dirname "$0")/../../.."
VER=2.30.11
SHA=8b8d4aef2038533da814965220f88f77d60dfa0f32685f80ead65e501337da7f
DIR=build/tools/sdl2-linux
if [ -f "$DIR/lib/libSDL2.a" ]; then echo "já existe: $DIR"; cat "$DIR/flags.txt"; exit 0; fi
command -v curl >/dev/null 2>&1 || { echo "falta o curl" >&2; exit 1; }
rm -rf "$DIR-src" "$DIR"
mkdir -p "$DIR-src"
curl -fsSL -o "$DIR-src/sdl2.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$VER/SDL2-$VER.tar.gz"
echo "$SHA  $DIR-src/sdl2.tar.gz" | sha256sum -c - || { rm -rf "$DIR-src"; exit 1; }
tar -xzf "$DIR-src/sdl2.tar.gz" -C "$DIR-src"
PREFIX="$(pwd)/$DIR"
(
  cd "$DIR-src/SDL2-$VER"
  ./configure --prefix="$PREFIX" --disable-video-x11 --disable-video-wayland --disable-video-kmsdrm --disable-video-opengl --disable-video-opengles --disable-video-vulkan \
    --disable-pulseaudio --disable-alsa --disable-jack --disable-sndio --disable-esd --disable-pipewire --disable-libudev --disable-dbus --disable-ibus --disable-fcitx --disable-ime \
    --disable-hidapi --enable-static --disable-shared > ../configure.log 2>&1
  make -j"$(nproc 2>/dev/null || echo 4)" > ../make.log 2>&1
  make install > ../install.log 2>&1
)
echo "-I$PREFIX/include/SDL2 -D_REENTRANT -L$PREFIX/lib -lSDL2 -lm -ldl -lpthread -lrt" > "$DIR/flags.txt"
echo "pronto: $DIR"
cat "$DIR/flags.txt"
