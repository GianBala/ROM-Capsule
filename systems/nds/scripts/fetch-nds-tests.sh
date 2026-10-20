#!/usr/bin/env bash
# Baixa a ROM de testes de terceiros usada por `make test-roms` para build/nds-tests/ (ignorada pelo git), conferindo o SHA-256.
# rockwrestler (RockPolish/rockwrestler, sem licença declarada no repositório): por isso fica só no build/, nunca é versionada.
set -euo pipefail
cd "$(dirname "$0")/../../.."
dest=build/nds-tests
mkdir -p "$dest"
commit=b0067a06cddb9bbc9c46ecf0c60a2d572594e581
sha=f905e16510b00500d432b62dbfafc33e9a7179187475981fe74d9e691a96069a
rom=$dest/rockwrestler.nds
if ! { [ -f "$rom" ] && echo "$sha  $rom" | sha256sum -c --status -; }; then
  curl -fsSL "https://raw.githubusercontent.com/RockPolish/rockwrestler/$commit/rockwrestler.nds" -o "$rom"
  echo "$sha  $rom" | sha256sum -c --status - || { echo "SHA-256 diferente do esperado em $rom" >&2; rm -f "$rom"; exit 1; }
fi
echo "ok: $rom"
