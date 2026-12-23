#!/bin/sh
# Monta Pokemon-<Jogo>/dist/<AppImage> com a ROM embutida (comprimida em squashfs/zstd; o jogo lê a ROM direto de lá).
# Uso pessoal: o AppImage contém a ROM, então não o distribua.
# Uso: common/scripts/appimage.sh <Jogo> [ROM]   (ou make GAME=<Jogo> appimage; ROMFILE=/caminho para outra ROM)
set -eu
cd "$(dirname "$0")/../.."
GAME="${1:?uso: common/scripts/appimage.sh <Jogo> [ROM]}"
D="games/Pokemon-$GAME"
[ -f "$D/game.conf" ] || { echo "jogo desconhecido: $GAME (falta $D/game.conf)" >&2; exit 1; }
. "$D/game.conf"
GAME_NAME="$NAME"
PERFIL2="Abrir perfil 2 (outro save, para trocar com este jogo)"
[ "$SYSTEM" != 3ds ] || PERFIL2="Abrir perfil 2 (outro save)" # o 3DS não conecta janelas
GAME_ID=$ID           # ID da janela (StartupWMClass), nome do .desktop e do ícone
GAME_DIR=$DIR         # pasta de dados do usuário: ~/.local/share/$GAME_DIR
OUT="$D/dist/$APPIMAGE"
ROM="${2:-${ROMFILE:-$D/rom/$ROM}}"
ROM_EXT="${ROM##*.}"
[ -f "$ROM" ] || { echo "ROM não encontrado: $ROM" >&2; exit 1; }

TOOL=build/tools/appimagetool/appimagetool
if [ ! -x "$TOOL" ]; then
  mkdir -p "$(dirname "$TOOL")"
  curl -fsSL -o "$TOOL" https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
  echo "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0  $TOOL" | sha256sum -c - || { rm -f "$TOOL"; exit 1; }
  chmod +x "$TOOL"
fi

make --no-print-directory GAME="$GAME" build
A="$D/build/AppDir"
rm -rf "$A"
mkdir -p "$A/usr/bin" "$A/usr/lib" "$A/usr/share/$BIN" "$D/dist"
cp "$D/build/$BIN" "$A/usr/bin/"
cp "$(ldd "$D/build/$BIN" | awk '/libSDL2/{print $3}')" "$A/usr/lib/libSDL2-2.0.so.0"
cp "$ROM" "$A/usr/share/$BIN/rom.$ROM_EXT"
cp "$D/assets/$BIN.png" "$A/$BIN.png"
mkdir -p "$A/usr/share/doc/rom-capsule"
cp LICENSE THIRD-PARTY-NOTICES.md "$A/usr/share/doc/rom-capsule/"

cat > "$A/$BIN.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=$GAME_NAME
Comment=$GAME_NAME rodando nativo
Exec=AppRun
Icon=$BIN
Categories=Game;
Terminal=false
StartupWMClass=$GAME_ID
Actions=perfil2;

[Desktop Action perfil2]
Name=$PERFIL2
Exec=AppRun --perfil 2
EOF

cat > "$A/AppRun" <<APPRUN
#!/bin/sh
HERE="\${APPDIR:-\$(dirname "\$(readlink -f "\$0")")}"
export LD_LIBRARY_PATH="\$HERE/usr/lib\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}"

# Integra com o desktop (idempotente, refeito a cada execução para seguir o AppImage se ele for movido):
#  - ~/.local/share: ícone + $GAME_ID.desktop (barra de tarefas e menu; o ID da janela é "$GAME_ID")
#  - metadata::custom-icon no próprio arquivo (ícone na pasta e na área de trabalho)
integrate() {
  [ -n "\$APPIMAGE" ] || return 0
  share="\${XDG_DATA_HOME:-\$HOME/.local/share}"
  icon="\$share/icons/hicolor/256x256/apps/$GAME_ID.png"
  desk="\$share/applications/$GAME_ID.desktop"
  mkdir -p "\$(dirname "\$icon")" "\$(dirname "\$desk")"
  if ! cmp -s "\$HERE/$BIN.png" "\$icon"; then
    cp "\$HERE/$BIN.png" "\$icon"
    touch "\$share/icons/hicolor" # um icon-theme.cache antigo só é ignorado se a pasta for mais nova que ele
  fi
  cat > "\$desk.new" <<DESK
[Desktop Entry]
Type=Application
Name=$GAME_NAME
Comment=$GAME_NAME rodando nativo
Exec="\$APPIMAGE"
Icon=$GAME_ID
Categories=Game;
Terminal=false
StartupWMClass=$GAME_ID
Actions=perfil2;

[Desktop Action perfil2]
Name=$PERFIL2
Exec="\$APPIMAGE" --perfil 2
DESK
  if cmp -s "\$desk.new" "\$desk"; then rm -f "\$desk.new"; else mv "\$desk.new" "\$desk"; fi
  command -v gio >/dev/null 2>&1 && gio set "\$APPIMAGE" metadata::custom-icon "file://\$icon" >/dev/null 2>&1
  return 0
}

integrate
[ "\$1" = "--integrate" ] && exit 0

data="\${XDG_DATA_HOME:-\$HOME/.local/share}/$GAME_DIR"
mkdir -p "\$data"
exec "\$HERE/usr/bin/$BIN" "\$HERE/usr/share/$BIN/rom.$ROM_EXT" --save "\$data/$GAME_ID.sav" "\$@"
APPRUN
chmod +x "$A/AppRun"

ARCH=x86_64 "$TOOL" "$A" "$OUT"
"$OUT" --integrate
