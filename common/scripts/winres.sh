#!/bin/sh
# Gera Pokemon-<Jogo>/build/win/res.o: os recursos do .exe (ícone do arquivo, informações da versão e o manifesto do Windows).
# O manifesto liga o UTF-8 como página de código do processo (caminhos com acento, como "Área de Trabalho", funcionam em fopen/open), o DPI por monitor
# (a janela fica nítida em telas com ampliação) e os caminhos longos. Chamado pelo Makefile; precisa de python3 com Pillow (o mesmo do `make icon`).
# Uso: common/scripts/winres.sh <Jogo>
set -eu
cd "$(dirname "$0")/../.."
GAME="${1:?uso: common/scripts/winres.sh <Jogo>}"
D="games/Pokemon-$GAME"
[ -f "$D/game.conf" ] || { echo "jogo desconhecido: $GAME (falta $D/game.conf)" >&2; exit 1; }
. "$D/game.conf"
if [ -z "${PYTHON:-}" ]; then # no Windows, python3 pode ser só o atalho da Microsoft Store: vale o primeiro que importa o Pillow
  for p in python3 python py; do
    if "$p" -c 'import PIL' >/dev/null 2>&1; then PYTHON=$p; break; fi
  done
fi
[ -n "${PYTHON:-}" ] || { echo "python3 com Pillow não encontrado (pip install pillow)" >&2; exit 1; }
if [ -n "${WINDRES:-}" ]; then :
elif command -v x86_64-w64-mingw32-windres >/dev/null 2>&1; then WINDRES=x86_64-w64-mingw32-windres
elif command -v windres >/dev/null 2>&1; then WINDRES=windres
else echo "windres não encontrado (pacote mingw-w64; no MSYS2, mingw-w64-x86_64-binutils)" >&2; exit 1; fi

VER="$(tr -d '\r\n' < VERSION)" # a versão da release (duas partes, como 2.0)
W="$D/build/win"
mkdir -p "$W"
"$PYTHON" - "$D/assets/$BIN.png" "$W/icon.ico" <<'PY'
import sys
from PIL import Image
img = Image.open(sys.argv[1]).convert("RGBA")
img.save(sys.argv[2], sizes=[(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (24, 24), (16, 16)])
PY

cat > "$W/app.manifest" <<EOF
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <assemblyIdentity type="win32" name="$ID" version="1.0.0.0"/>
  <application xmlns="urn:schemas-microsoft-com:asm.v3">
    <windowsSettings>
      <activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage>
      <longPathAware xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">true</longPathAware>
      <dpiAware xmlns="http://schemas.microsoft.com/SMI/2005/WindowsSettings">true/pm</dpiAware>
      <dpiAwareness xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">PerMonitorV2,PerMonitor</dpiAwareness>
    </windowsSettings>
  </application>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1">
    <application>
      <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/>
    </application>
  </compatibility>
</assembly>
EOF

cat > "$W/res.rc" <<EOF
#pragma code_page(65001)
1 ICON "icon.ico"
1 24 "app.manifest"
1 VERSIONINFO
FILEVERSION ${VER%.*},${VER#*.},0,0
PRODUCTVERSION ${VER%.*},${VER#*.},0,0
FILEOS 0x4
FILETYPE 0x1
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "041604B0"
    BEGIN
      VALUE "FileDescription", "$NAME"
      VALUE "ProductName", "$NAME"
      VALUE "InternalName", "$BIN"
      VALUE "OriginalFilename", "$BIN.exe"
      VALUE "FileVersion", "$VER.0.0"
      VALUE "ProductVersion", "$VER.0.0"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x0416, 1200
  END
END
EOF

(cd "$W" && "$WINDRES" --input-format=rc --output-format=coff -c 65001 res.rc -o res.o)
