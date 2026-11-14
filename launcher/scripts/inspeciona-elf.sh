#!/bin/sh
# Inspeciona um executável Linux do launcher: bibliotecas obrigatórias (DT_NEEDED), glibc mínima, e as bibliotecas que a SDL carrega por dlopen.
# Uso: launcher/scripts/inspeciona-elf.sh ARQUIVO
set -eu
F="${1:?uso: inspeciona-elf.sh ARQUIVO}"
echo "== tamanho"; ls -la "$F" | awk '{print $5 " bytes"}'
echo "== bibliotecas obrigatórias (DT_NEEDED)"; objdump -p "$F" | awk '/NEEDED/{print "  " $2}'
echo "== glibc mínima exigida"; objdump -T "$F" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1
echo "== bibliotecas carregadas com dlopen (nomes dentro do binário)"
strings -a "$F" | grep -E '^lib(X11|Xext|Xcursor|Xi|Xfixes|Xrandr|Xss|Xtst|xkbcommon|wayland-(client|cursor|egl)|dbus-1|decor-0|udev|EGL|GL|GLESv2|ibus-1.0|fcitx)[A-Za-z0-9._-]*\.so[.0-9]*$' | sort -u | sed 's/^/  /'
echo "== portal e reserva dos diálogos (texto dentro do binário)"
strings -a "$F" | grep -E 'org\.freedesktop\.portal\.FileChooser|zenity|kdialog' | sort -u | head -5 | sed 's/^/  /'
