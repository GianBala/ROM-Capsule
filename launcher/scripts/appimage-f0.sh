#!/bin/sh
# Monta o AppImage de teste do F0 (build/launcher/f0/launcher-f0-x86_64.AppImage) com o appimagetool 1.9.1 (o mesmo e o mesmo SHA-256 do common/scripts/appimage.sh).
# Roda dentro do contêiner de build, que não tem FUSE: o appimagetool é executado com --appimage-extract-and-run.
set -eu
cd "$(dirname "$0")/../.."
TOOL=build/tools/appimagetool/appimagetool
if [ ! -x "$TOOL" ]; then
  mkdir -p "$(dirname "$TOOL")"
  curl -fsSL -o "$TOOL" https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
  echo "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0  $TOOL" | sha256sum -c - || { rm -f "$TOOL"; exit 1; }
  chmod +x "$TOOL"
fi
A=build/launcher/f0/AppDir
rm -rf "$A"
mkdir -p "$A/usr/bin"
cp build/launcher/f0/linux/f0 "$A/usr/bin/f0"
cp launcher/f0/AppRun launcher/f0/launcher-f0.desktop "$A/"
chmod +x "$A/AppRun"
cp games/Pokemon-Red/assets/pokered.png "$A/launcher-f0.png"   # ícone provisório, só para o teste
ARCH=x86_64 "$TOOL" --appimage-extract-and-run "$A" build/launcher/f0/launcher-f0-x86_64.AppImage
ls -la build/launcher/f0/launcher-f0-x86_64.AppImage
