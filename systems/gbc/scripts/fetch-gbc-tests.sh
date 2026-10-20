#!/bin/sh
# Baixa para build/gbc-tests/ as ROMs de teste de https://github.com/c-sp/game-boy-test-roms (release v7.0, pacote de ROMs de
# Blargg, Matt Currie, Mooneye, SameSuite e outros; cada uma com a licença do seu autor). Não são redistribuídas aqui.
# O zip é conferido contra um SHA-256 fixo; se não bater, é apagado e o script falha.
set -eu
cd "$(dirname "$0")/../../.."
D=build/gbc-tests
ZIP=build/game-boy-test-roms-v7.0.zip
SHA=b9a9d7a1075aa35a3d07c07c34974048672d8520dca9e07a50178f5860c3832c
[ -f "$D/.ok" ] && exit 0
mkdir -p build
if ! { [ -f "$ZIP" ] && echo "$SHA  $ZIP" | sha256sum -c - >/dev/null 2>&1; }; then
  curl -fsSL -o "$ZIP" https://github.com/c-sp/game-boy-test-roms/releases/download/v7.0/game-boy-test-roms-v7.0.zip
  echo "$SHA  $ZIP" | sha256sum -c - >/dev/null || { echo "SHA-256 não confere: $ZIP" >&2; rm -f "$ZIP"; exit 1; }
fi
rm -rf "$D"
mkdir -p "$D"
unzip -q -o "$ZIP" 'blargg/*' 'cgb-acid2/*' 'dmg-acid2/*' 'mbc3-tester/*' 'rtc3test/*' 'same-suite/dma/*' 'mooneye-test-suite/acceptance/*' -d "$D"
touch "$D/.ok"
echo "ROMs de teste prontas em $D"
