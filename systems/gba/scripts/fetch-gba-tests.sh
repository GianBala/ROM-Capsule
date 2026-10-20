#!/bin/sh
# Baixa para build/gba-tests/ as ROMs de teste de https://github.com/jsmolka/gba-tests (licença MIT).
# Cada arquivo é conferido contra um SHA-256 fixo; se não bater, é apagado e o script falha.
set -eu
cd "$(dirname "$0")/../../.."
D=build/gba-tests
mkdir -p "$D"
BASE=https://raw.githubusercontent.com/jsmolka/gba-tests/master
while read -r sha path; do
  f="$D/$(echo "$path" | tr / _)"
  if ! { [ -f "$f" ] && echo "$sha  $f" | sha256sum -c - >/dev/null 2>&1; }; then
    curl -fsSL -o "$f" "$BASE/$path"
    echo "$sha  $f" | sha256sum -c - >/dev/null || { echo "SHA-256 não confere: $path" >&2; rm -f "$f"; exit 1; }
  fi
done <<'LIST'
77ee88662552bdc885c1080c0172ff119d54db791bd73b21808cf1ff1fe5b40e arm/arm.gba
b5cb2291df4ab314b31c598acd9bff2ccfa0b38efff29daadfe97422ce369b67 thumb/thumb.gba
21024fb6aae6343f5f0466dd54e3149de1fbeb23f78e7d85a015c983684d2f87 memory/memory.gba
9d7b369fa1aa661ff03692b3d79c6f644b623d72983d0fc890e6d87a0409a3c9 bios/bios.gba
edb34ba6590d070c8a50cf0f3566b1e3cc679377b978224ff1b872d27f2b1630 save/none.gba
a37ad99c31e3f805eb05a00e498b65bd78e6f43a0a139cd695bea1f88229af2c save/sram.gba
7e2aa32e943aedde88bd750eadcdbf55152d3a1ec61385011b7f15cd85b07c02 save/flash64.gba
9ac50e51d3ce4209dbdf85e472e70c067d5827e9af1bb3e707f6bd9059d5f0c6 save/flash128.gba
bb727d59fa81915a5f5c609f4befb64872d3a3d830bc6ae0149e26410e648f85 unsafe/unsafe.gba
LIST
echo "ROMs de teste prontas em $D"
