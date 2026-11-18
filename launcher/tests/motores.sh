#!/bin/sh
# Prova (F3) que o motor de um jogo de verdade, com a ROM embutida pelo pkn-pack, abre, lê a ROM de dentro do próprio executável (nada se extrai: o motor recebe o executável com
# --rom-offset e --rom-size) e grava o save SÓ onde o trailer manda.
# O motor do Red (make GAME=Red build-win / build-linux) roda com --headless numa ROM de Game Boy sintética, num "ambiente de areia": APPDATA, LOCALAPPDATA e HOME
# apontam para build/tmp, então nada encosta nas pastas reais do usuário (o save do Red de verdade fica onde está).
# Casos: v1 (caminho padrão, igual ao windows.sh), v2 com pasta escolhida, v2 portátil ("."), v2 organizado (saves/), flags de integração (Windows: o atalho ao lado do .exe), a limpeza da ROM que versões anteriores extraíam e o motor do DS (mmap com deslocamento).
# Uso: launcher/tests/motores.sh   (Windows: shell MSYS2 MINGW64; Linux: no contêiner de launcher/docker)
set -eu
cd "$(dirname "$0")/../.."
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) PLAT=windows; EXE=.exe ;; *) PLAT=linux; EXE= ;; esac
ROOT="$PWD"
nat() { if [ "$PLAT" = windows ]; then cygpath -m "$1"; else printf '%s' "$1"; fi; }  # caminho no formato que o programa nativo entende

make -C launcher all >/dev/null
PKN="build/launcher/core-$(case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) echo windows ;; *) echo linux ;; esac)/pkn-pack$EXE"
if [ "$PLAT" = windows ]; then make --no-print-directory GAME=Red build-win >/dev/null 2>&1 || true; ENGINE=games/Pokemon-Red/build/win/pokered.exe
else make --no-print-directory GAME=Red build-linux >/dev/null 2>&1 || true; ENGINE=games/Pokemon-Red/build/linux/pokered; fi
[ -f "$ENGINE" ] || { echo "motor do Red não encontrado ($ENGINE): compile com make GAME=Red build-win (ou build-linux)" >&2; exit 1; }

W=build/tmp/launcher-motores
rm -rf "$W"
mkdir -p "$W/in" "$W/guard/Roaming" "$W/guard/Local" "$W/guard/home"
G="$ROOT/$W/guard"

# uma ROM de Game Boy sintética que o motor aceita: 1 MiB, MBC3 com bateria (0x13), 32 KiB de RAM, logotipo e checksum válidos, e um laço infinito em 0x150
if [ -z "${PYTHON:-}" ]; then
  for p in python3 python py; do
    if "$p" -c 'import hashlib' >/dev/null 2>&1; then PYTHON=$p; break; fi
  done
fi
[ -n "${PYTHON:-}" ] || { echo "python3 não encontrado" >&2; exit 1; }
PYTHONUTF8=1 "$PYTHON" - "$W/in/red.gb" <<'PY'
import sys
logo = bytes.fromhex("CEED6666CC0D000B03730083000C000D0008111F8889000EDCCC6EE6DDDDD999BBBB67636E0EECCCDDDC999FBBB9333E")
r = bytearray(1 << 20)
r[0x100:0x104] = bytes([0x00, 0xC3, 0x50, 0x01])   # NOP; JP 0150
r[0x104:0x134] = logo
r[0x134:0x134 + 11] = b"POKEMON RED"
r[0x147], r[0x148], r[0x149], r[0x14A] = 0x13, 5, 3, 1
x = 0
for i in range(0x134, 0x14D): x = (x - r[i] - 1) & 0xFF
r[0x14D] = x
r[0x150:0x152] = bytes([0x18, 0xFE])                # JR -2
open(sys.argv[1], "wb").write(bytes(r))
PY

falhas=0
ok() { echo "ok        $1"; }
ruim() { echo "FALHOU    $1"; falhas=$((falhas + 1)); }
tem() { if [ -f "$2" ]; then ok "$1"; else ruim "$1 (falta $2)"; fi; }
nao_tem() { if [ -e "$2" ]; then ruim "$1 (não devia existir: $2)"; else ok "$1"; fi; }
vazio() { if [ -z "$(find "$2" -type f 2>/dev/null)" ]; then ok "$1"; else ruim "$1: $(find "$2" -type f | tr '\n' ' ')"; fi; }

run() { # run ARGS...: o motor com o ambiente de areia; a saída vai para o log do caso
  if [ "$PLAT" = windows ]; then APPDATA="$(nat "$G/Roaming")" LOCALAPPDATA="$(nat "$G/Local")" MSYS2_ARG_CONV_EXCL='*' "$@"
  else HOME="$G/home" XDG_DATA_HOME= "$@"; fi
}
id_de() { "$PKN" info "$1" | sed -n 's/^id: //p' | tr -d '\r'; }
limpa_guard() { rm -rf "$W/guard"; mkdir -p "$W/guard/Roaming" "$W/guard/Local" "$W/guard/home"; }
# o motor só grava o .sav quando o jogo escreve na RAM (a ROM sintética não escreve), mas cria a trava <save>.lock no caminho exato do save ao abrir: é ela a prova do caminho
SAV=pokemon-red.sav.lock

# --- A: v1, caminho padrão (o formato do windows.sh) ---
mkdir -p "$W/a"
"$PKN" build --v1 --stub "$ENGINE" --rom "$W/in/red.gb" --ext gb --out "$W/a/Red$EXE" >/dev/null
ID=$(id_de "$W/a/Red$EXE")
if run "$W/a/Red$EXE" --headless --frames 30 --config "$(nat "$ROOT/$W/a/cfg")" > "$W/a.log" 2>&1; then ok "A: v1 abre e sai com 0"; else ruim "A: v1 falhou (veja $W/a.log)"; fi
if [ "$PLAT" = windows ]; then
  tem "A: save em %APPDATA%\\pokered-native" "$W/guard/Roaming/pokered-native/$SAV"
  nao_tem "A: nenhuma ROM extraída em %LOCALAPPDATA%\\pokered-native (o motor lê do executável)" "$W/guard/Local/pokered-native/Pokémon Red.gb"
  tem "A: o atalho '<Nome>.lnk' ao lado do .exe (comportamento de sempre do v1)" "$W/a/Pokémon Red.lnk"
else
  tem "A: save em ~/.local/share/pokered-native" "$W/guard/home/.local/share/pokered-native/$SAV"
  nao_tem "A: nenhuma ROM extraída na pasta dos saves" "$W/guard/home/.local/share/pokered-native/Pokémon Red.gb"
fi
# a ROM que uma versão anterior extraiu (com o nome do jogo e o marcador .rom-id, ou rom-<id>) é uma cópia a mais: a próxima execução apaga; o resto da pasta fica
if [ "$PLAT" = windows ]; then DA="$W/guard/Local/pokered-native"; else DA="$W/guard/home/.local/share/pokered-native"; fi
mkdir -p "$DA"; cp "$W/in/red.gb" "$DA/Pokémon Red.gb"; printf 'abc' > "$DA/.rom-id"; cp "$W/in/red.gb" "$DA/rom-0123abcd.gb"; printf 'x' > "$DA/outra.txt"
run "$W/a/Red$EXE" --headless --frames 5 --config "$(nat "$ROOT/$W/a/cfg")" > "$W/a2.log" 2>&1 || ruim "A: segunda execução falhou"
nao_tem "A: a ROM com o nome do jogo, de versões anteriores, sai" "$DA/Pokémon Red.gb"
nao_tem "A: o marcador .rom-id sai junto" "$DA/.rom-id"
nao_tem "A: a rom-<id> de versões anteriores sai" "$DA/rom-0123abcd.gb"
tem "A: outros arquivos da pasta ficam" "$DA/outra.txt"

# --- B: v2 com pasta escolhida (com acento e espaço): tudo junto lá, nada nas pastas padrão ---
limpa_guard
mkdir -p "$W/b/exe"
D="$ROOT/$W/b/ROM Capsule/pokered-native"
"$PKN" build --v2 --stub "$ENGINE" --rom "$W/in/red.gb" --ext gb --out "$W/b/exe/Red$EXE" --data-dir "$(nat "$D")" --flags 1 >/dev/null
if run "$W/b/exe/Red$EXE" --headless --frames 30 > "$W/b.log" 2>&1; then ok "B: v2 com pasta escolhida abre e sai com 0"; else ruim "B: falhou (veja $W/b.log)"; fi
tem "B: save na pasta escolhida" "$D/$SAV"
nao_tem "B: nenhuma ROM extraída na pasta escolhida" "$D/Pokémon Red.gb"
vazio "B: nada foi gravado nas pastas padrão" "$W/guard"
nao_tem "B: sem atalho ao lado do .exe (flag NO_SIDE_LNK)" "$W/b/exe/Pokémon Red.lnk"

# --- C: v2 portátil ("."): a pasta do próprio executável ---
mkdir -p "$W/c"
"$PKN" build --v2 --stub "$ENGINE" --rom "$W/in/red.gb" --ext gb --out "$W/c/Red$EXE" --data-dir . --flags 3 >/dev/null
if run "$W/c/Red$EXE" --headless --frames 30 > "$W/c.log" 2>&1; then ok "C: v2 portátil abre e sai com 0"; else ruim "C: falhou (veja $W/c.log)"; fi
tem "C: save ao lado do executável" "$W/c/$SAV"
nao_tem "C: nenhuma ROM extraída ao lado do executável" "$W/c/Pokémon Red.gb"
vazio "C: nada nas pastas padrão" "$W/guard"
nao_tem "C: sem atalho (flag NO_DESKTOP_INTEGRATION)" "$W/c/Pokémon Red.lnk"

# --- G: a pasta organizada (flag SUBFOLDERS) ---: saves/ dentro da pasta do jogo (sem rom/: a ROM não se extrai), o atalho "<Nome>.lnk" ao lado do .exe (o motor o mantém: a flag não traz NO_SIDE_LNK)
limpa_guard
mkdir -p "$W/g"
"$PKN" build --v2 --stub "$ENGINE" --rom "$W/in/red.gb" --ext gb --out "$W/g/Red$EXE" --data-dir . --flags 4 >/dev/null
if run "$W/g/Red$EXE" --headless --frames 30 > "$W/g.log" 2>&1; then ok "G: v2 organizado abre e sai com 0"; else ruim "G: falhou (veja $W/g.log)"; fi
tem "G: o save em saves/" "$W/g/saves/$SAV"
nao_tem "G: sem pasta rom/ (nada se extrai)" "$W/g/rom"
nao_tem "G: nada solto na pasta do jogo (o save)" "$W/g/$SAV"
nao_tem "G: nada solto na pasta do jogo (a ROM)" "$W/g/Pokémon Red.gb"
vazio "G: nada nas pastas padrão" "$W/guard"
if [ "$PLAT" = windows ]; then tem "G: o atalho adaptativo ao lado do .exe" "$W/g/Pokémon Red.lnk"; fi
# uma pasta rom/ de uma versão anterior (ROM com o nome do jogo e marcador) sai na próxima execução, e a pasta some quando fica vazia
mkdir -p "$W/g/rom"; cp "$W/in/red.gb" "$W/g/rom/Pokémon Red.gb"; printf '%s' "$ID" > "$W/g/rom/.rom-id"
run "$W/g/Red$EXE" --headless --frames 5 > "$W/g2.log" 2>&1 && ok "G: segunda execução abre" || ruim "G: segunda execução falhou"
nao_tem "G: a pasta rom/ de versões anteriores sai, com o que tinha dentro" "$W/g/rom"
tem "G: o save continua em saves/" "$W/g/saves/$SAV"

# --- D: um argumento do usuário vale mais que o injetado (--save de novo) ---
mkdir -p "$W/d"
if run "$W/c/Red$EXE" --headless --frames 5 --save "$(nat "$ROOT/$W/d/outro.sav")" > "$W/d.log" 2>&1; then ok "D: --save do usuário passa"; else ruim "D: falhou"; fi
tem "D: o save foi para onde o usuário mandou" "$W/d/outro.sav.lock"

# --- E (Windows): --integrate e --unintegrate no v1 ---
if [ "$PLAT" = windows ]; then
  rm -f "$W/a/Pokémon Red.lnk"
  run "$W/a/Red$EXE" --integrate > /dev/null 2>&1 && tem "E: --integrate cria o atalho" "$W/a/Pokémon Red.lnk" || ruim "E: --integrate falhou"
  run "$W/a/Red$EXE" --unintegrate > /dev/null 2>&1
  nao_tem "E: --unintegrate remove o atalho" "$W/a/Pokémon Red.lnk"
fi

# --- F: executável de desenvolvimento (sem ROM embutida) continua pedindo a ROM na linha de comando ---
if run "$ENGINE" "$W/in/red.gb" --headless --frames 5 --save "$(nat "$ROOT/$W/d/dev.sav")" --config "$(nat "$ROOT/$W/d/dev.cfg")" > "$W/f.log" 2>&1; then ok "F: o motor sem ROM embutida roda como sempre"; else ruim "F: o motor puro falhou (veja $W/f.log)"; fi
vazio "F: o motor puro não gravou nas pastas padrão" "$W/guard"

# --- H: o motor do DS: a ROM é mapeada (mmap) a partir de um deslocamento que não é múltiplo de 64 KiB, no meio do executável ---
if [ "$PLAT" = windows ]; then make --no-print-directory GAME=Diamond build-win >/dev/null 2>&1 || true; ENGINE_DS=games/Pokemon-Diamond/build/win/pokediamond.exe
else make --no-print-directory GAME=Diamond build-linux >/dev/null 2>&1 || true; ENGINE_DS=games/Pokemon-Diamond/build/linux/pokediamond; fi
if [ -f "$ENGINE_DS" ]; then
  # uma ROM de DS sintética: 1 MiB, os dois binários (ARM9 e ARM7) são um laço infinito
  PYTHONUTF8=1 "$PYTHON" - "$W/in/ds.nds" <<'PY'
import struct, sys
r = bytearray(1 << 20)
r[0x00:0x06] = b"TESTDS"
r[0x0C:0x10] = b"TEST"
loop = struct.pack("<I", 0xEAFFFFFE)   # b .
r[0x4000:0x4004] = loop
r[0x5000:0x5004] = loop
struct.pack_into("<IIII", r, 0x20, 0x4000, 0x02000800, 0x02000800, 4)
struct.pack_into("<IIII", r, 0x30, 0x5000, 0x037F8000, 0x037F8000, 4)
open(sys.argv[1], "wb").write(bytes(r))
PY
  limpa_guard
  mkdir -p "$W/h"
  "$PKN" build --v2 --stub "$ENGINE_DS" --rom "$W/in/ds.nds" --ext nds --out "$W/h/Diamond$EXE" --data-dir . --flags 4 >/dev/null
  if run "$W/h/Diamond$EXE" --headless --frames 30 > "$W/h.log" 2>&1; then ok "H: o motor do DS abre e sai com 0, lendo a ROM de dentro do executável"; else ruim "H: o motor do DS falhou (veja $W/h.log)"; fi
  tem "H: o save do DS em saves/" "$W/h/saves/pokemon-diamond.sav.lock"
  nao_tem "H: nenhuma ROM extraída (sem rom/)" "$W/h/rom"
  vazio "H: nada nas pastas padrão" "$W/guard"
else echo "pulado    H: o motor do DS não compilou ($ENGINE_DS)"; fi

echo "$falhas falha(s)"
[ "$falhas" -eq 0 ]
