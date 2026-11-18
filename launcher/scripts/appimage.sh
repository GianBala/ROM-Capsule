#!/bin/sh
# Monta o AppImage do launcher a partir do executável já compilado no Linux.
#   launcher/scripts/appimage.sh <executável> <saída.AppImage>
# Usa o appimagetool 1.9.1 (o mesmo e o mesmo SHA-256 do common/scripts/appimage.sh), baixado uma vez para build/tools/appimagetool/. Roda dentro do contêiner de build,
# que não tem FUSE: o appimagetool é executado com --appimage-extract-and-run. Quem USA o AppImage também não precisa de FUSE (o runtime dele é o estático; verificado na F0).
set -eu
cd "$(dirname "$0")/../.."
EXE=${1:?uso: launcher/scripts/appimage.sh <executável> <saída.AppImage>}
OUT=${2:?uso: launcher/scripts/appimage.sh <executável> <saída.AppImage>}
TOOL=build/tools/appimagetool/appimagetool
if [ ! -x "$TOOL" ]; then
  mkdir -p "$(dirname "$TOOL")"
  curl -fsSL -o "$TOOL" https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
  echo "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0  $TOOL" | sha256sum -c - || { rm -f "$TOOL"; exit 1; }
  chmod +x "$TOOL"
fi
A=build/launcher/AppDir
rm -rf "$A"
mkdir -p "$A/usr/bin" "$A/usr/share/icons/hicolor/256x256/apps"
cp "$EXE" "$A/usr/bin/rom-capsule-launcher"
chmod 755 "$A/usr/bin/rom-capsule-launcher"
cp launcher/assets/AppRun "$A/AppRun"
chmod 755 "$A/AppRun"
cp launcher/assets/rom-capsule-launcher.desktop "$A/"
cp launcher/assets/launcher.png "$A/rom-capsule-launcher.png"
cp launcher/assets/launcher.png "$A/usr/share/icons/hicolor/256x256/apps/rom-capsule-launcher.png"
mkdir -p "$A/usr/share/doc/rom-capsule"
cp LICENSE THIRD-PARTY-NOTICES.md "$A/usr/share/doc/rom-capsule/"
mkdir -p "$(dirname "$OUT")"
rm -f "$OUT"
ARCH=x86_64 "$TOOL" --appimage-extract-and-run "$A" "$OUT"
chmod 755 "$OUT"
ls -l "$OUT"
