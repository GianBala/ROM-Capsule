#!/bin/sh
# Prova de equivalência (F1): o executável que o launcher monta (pkn-pack build --v1) é IDÊNTICO, byte a byte, ao que o common/scripts/windows.sh gera.
# A referência é o próprio bloco Python do windows.sh, extraído na hora (assim a prova acompanha o script de verdade) e aplicado às mesmas entradas;
# não compila nenhum jogo e não toca em Pokemon-*/dist (nada de ROM real, nem do usuário). ROMs sintéticas e determinísticas:
# uma por sistema, com tamanhos que não são múltiplos do bloco de cópia, e imagens de 3DS com e sem preenchimento depois da última partição.
# Uso: launcher/tests/equiv.sh   (depois de make -C launcher all; PYTHON=... escolhe o Python)
set -eu
cd "$(dirname "$0")/../.."
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) EXE=.exe ;; *) EXE= ;; esac
PKN="build/launcher/core-$(case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) echo windows ;; *) echo linux ;; esac)/pkn-pack$EXE"
make -C launcher all >/dev/null   # sempre: o make não faz nada se está em dia, e assim nunca se testa um pkn-pack velho
W=build/tmp/launcher-equiv
rm -rf "$W"
mkdir -p "$W/in" "$W/ref" "$W/new"

if [ -z "${PYTHON:-}" ]; then
  for p in python3 python py; do
    if "$p" -c 'import hashlib' >/dev/null 2>&1; then PYTHON=$p; break; fi
  done
fi
[ -n "${PYTHON:-}" ] || { echo "python3 não encontrado" >&2; exit 1; }

# o empacotador de referência: o que está entre `"$PYTHON" - ... <<'PY'` e `PY` no windows.sh
awk '/^"\$PYTHON" - .*<<.PY.$/ {f=1; next} /^PY$/ {f=0} f' common/scripts/windows.sh > "$W/ref-pack.py"
grep -q PKNPACK1 "$W/ref-pack.py" || { echo "não achei o empacotador no windows.sh" >&2; exit 1; }

"$PYTHON" - "$W/in" <<'PY'
import os, random, struct, sys
d = sys.argv[1]
def rnd(n, seed): return random.Random(seed).getrandbits(8 * n).to_bytes(n, "little") if n else b""
def w(name, data):
    with open(os.path.join(d, name), "wb") as f: f.write(data)
def ncsd(parts, size):
    h = bytearray(rnd(0x4000, 9)); h[0x100:0x104] = b"NCSD"
    for i in range(8):
        o, s = parts[i] if i < len(parts) else (0, 0)
        struct.pack_into("<II", h, 0x120 + 8 * i, o, s)
    return bytes(h) + rnd(size - 0x4000, 10)
w("stub.exe", rnd(300000, 1))
w("red.gb", rnd(1 << 20, 2))
w("gold.gbc", rnd(2 << 20, 3))
w("emerald.gba", rnd(4 << 20, 4))
w("odd.nds", rnd(3 * (1 << 20) + 12345, 5))
w("um-byte.gb", rnd(1, 6))
parts = [(0x20, 0x100), (0x120, 0x2000), (0x2120, 0x4000)]   # a última partição termina em 0xC24000 (12,14 MiB)
w("x.3ds", ncsd(parts, 14 << 20))          # com preenchimento depois da última partição (não entra no executável)
w("exato.3ds", ncsd(parts, 0xC24000))      # arquivo do tamanho exato da última partição
PY

falhas=0; casos=0
caso() { # caso STUB ARQUIVO_DA_ROM EXTENSAO
  stub="$1"; rom="$2"; ext="$3"
  n="$(basename "$stub" .exe)-$(basename "$rom")"
  "$PYTHON" "$W/ref-pack.py" "$stub" "$rom" "$W/ref/$n.exe"
  "$PKN" build --v1 --stub "$stub" --rom "$rom" --ext "$ext" --out "$W/new/$n.exe" >/dev/null
  casos=$((casos + 1))
  if cmp -s "$W/ref/$n.exe" "$W/new/$n.exe"; then echo "ok        $n ($(wc -c < "$W/new/$n.exe") bytes)"
  else echo "DIFERENTE $n"; cmp "$W/ref/$n.exe" "$W/new/$n.exe" | head -2; falhas=$((falhas + 1)); fi
}
for r in red.gb gold.gbc emerald.gba odd.nds um-byte.gb x.3ds exato.3ds; do
  caso "$W/in/stub.exe" "$W/in/$r" "${r##*.}"
done
# com um motor de verdade, se houver (o do Red compilado para Windows)
if [ -f games/Pokemon-Red/build/win/pokered.exe ]; then
  cp games/Pokemon-Red/build/win/pokered.exe "$W/in/pokered.exe"
  caso "$W/in/pokered.exe" "$W/in/red.gb" gb
fi
# com a ROM e o motor REAIS do Red, se existirem (só leitura; a saída vai para build/tmp): tem de bater com o dist/PokemonRed.exe que o windows.sh gerou.
# Só avisa se diferir: o dist pode ser mais velho que o motor em build/win (refaça make GAME=Red windows).
REAL_ROM="games/Pokemon-Red/rom/Pokemon - Red Version.gb"
if [ -f "$REAL_ROM" ] && [ -f games/Pokemon-Red/build/win/pokered.exe ] && [ -f games/Pokemon-Red/dist/PokemonRed.exe ]; then
  "$PKN" build --v1 --stub games/Pokemon-Red/build/win/pokered.exe --rom "$REAL_ROM" --ext gb --out "$W/new/real-red.exe" >/dev/null
  if cmp -s "$W/new/real-red.exe" games/Pokemon-Red/dist/PokemonRed.exe; then echo "ok        idêntico ao games/Pokemon-Red/dist/PokemonRed.exe real ($(wc -c < "$W/new/real-red.exe") bytes)"
  else echo "AVISO     difere do games/Pokemon-Red/dist/PokemonRed.exe (o dist é mais velho que o motor ou outra ROM?)"; fi
fi
echo "$casos casos, $falhas diferentes"
[ "$falhas" -eq 0 ]
