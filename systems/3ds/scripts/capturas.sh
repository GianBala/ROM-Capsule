#!/bin/sh
# Capturas determinísticas sem janela dos 8 jogos de 3DS: 1500 quadros com o relógio fixo e o A apertado em quadros fixos, e três imagens por jogo (quadros
# 500, 1000 e 1499). O SHA-256 das 24 imagens (SHA256SUMS) é a impressão digital do comportamento: se uma mudança no código não era para alterar o que o
# jogo desenha, os hashes antes e depois têm de ser idênticos. É a regressão por cena do 3DS; fica separada de common/scripts/capturas.sh para não mexer
# nos 60 hashes dos outros sistemas (docs/referencia/SHA256SUMS).
#
# Uso: sh systems/3ds/scripts/capturas.sh APP DESTINO [BASE]
#   APP     qualquer binário de jogo de 3DS (o motor é o mesmo em todos; só o ícone e o nome mudam)
#   DESTINO pasta de trabalho (saves, configurações, imagens, logs); resultados de execuções anteriores são apagados no começo
#   BASE    arquivo SHA256SUMS de uma execução anterior (ou docs/referencia/SHA256SUMS-3ds): compara os hashes e sai com erro se algum mudou
# As ROMs vêm de Pokemon-<Jogo>/rom/<ROM do game.conf> ou, se não estiver lá, de $ROMS_3DS/<ROM> (variável de ambiente; o padrão é 3ds/, que não vai para o repositório).
# Roda JOBS jogos ao mesmo tempo (variável de ambiente; o padrão é 4). A garantia é para duas execuções na mesma plataforma e no mesmo compilador; o
# resultado foi conferido no Windows (GCC 15 do MinGW-w64) e no Linux (GCC 9 e 13), sempre igual; em outro compilador, uma diferença não prova regressão (compare antes com a própria base).
set -eu
cd "$(dirname "$0")/../../.."
APP="${1:?uso: sh systems/3ds/scripts/capturas.sh APP DESTINO [BASE]}"
DEST="${2:?uso: sh systems/3ds/scripts/capturas.sh APP DESTINO [BASE]}"
BASE="${3:-}"
ROMS_3DS="${ROMS_3DS:-3ds}"
FRAMES=1500
mkdir -p "$DEST"
DEST="$(cd "$DEST" && { pwd -W 2>/dev/null || pwd; })" # no Git Bash o executável nativo não abre "/c/..." dentro de FRAME:ARQUIVO; pwd -W dá o caminho do Windows
APP="$(cd "$(dirname "$APP")" && pwd)/$(basename "$APP")"
rm -f "$DEST"/Pokemon-*.ppm "$DEST"/Pokemon-*.log "$DEST"/Pokemon-*.sav "$DEST"/Pokemon-*.cfg "$DEST"/Pokemon-*.falhas "$DEST/SHA256SUMS" "$DEST/.base.sums"
presses="--press 150:a:6 --press 250:a:6"
f=400
while [ "$f" -lt "$FRAMES" ]; do presses="$presses --press $f:a:6"; f=$((f + 200)); done
JOBS="${JOBS:-4}" # jogos ao mesmo tempo (cada um usa até 8 threads de rasterização e uns 300 MB); o resultado de um jogo não depende dos outros
total=0
um_jogo() { # um_jogo PASTA NOME ROM: roda um jogo e escreve cada problema numa linha de NOME.falhas
  # shellcheck disable=SC2086
  if ! timeout 900 "$APP" "$3" --headless --frames "$FRAMES" --clock 2026-01-15T12:00 --save "$DEST/$2.sav" --config "$DEST/$2.cfg" $presses \
      --shot "500:$DEST/$2.500.ppm" --shot "1000:$DEST/$2.1000.ppm" --shot "1499:$DEST/$2.1499.ppm" > "$DEST/$2.log" 2>&1; then
    echo "$1: saiu com erro (veja $DEST/$2.log)" >> "$DEST/$2.falhas"
  fi
  for q in 500 1000 1499; do
    if [ ! -s "$DEST/$2.$q.ppm" ]; then echo "$1: faltou a imagem do quadro $q" >> "$DEST/$2.falhas"; fi
  done
}
for d in games/Pokemon-*/; do
  d="${d%/}"
  nome="${d#games/}"
  (. "./$d/game.conf"; [ "$SYSTEM" = 3ds ]) || continue
  ROM="$(. "./$d/game.conf"; printf '%s' "$ROM")"
  if [ -f "$d/rom/$ROM" ]; then rom="$d/rom/$ROM"; elif [ -f "$ROMS_3DS/$ROM" ]; then rom="$ROMS_3DS/$ROM"; else echo "$d: sem a ROM ($d/rom/$ROM ou $ROMS_3DS/$ROM)" >> "$DEST/$nome.falhas"; continue; fi
  um_jogo "$d" "$nome" "$rom" &
  total=$((total + 1))
  if [ $((total % JOBS)) -eq 0 ]; then wait; fi
done
wait
cat "$DEST"/Pokemon-*.falhas >&2 2>/dev/null || true
falhas="$(cat "$DEST"/Pokemon-*.falhas 2>/dev/null | wc -l)"
if [ "$total" -eq 0 ] || [ "$falhas" -ne 0 ]; then echo "$falhas problema(s): os hashes não foram gerados" >&2; exit 1; fi
(cd "$DEST" && sha256sum ./*.ppm | sed 's|\./||; s/ \*/  /' | LC_ALL=C sort -k2 > SHA256SUMS)
echo "$(wc -l < "$DEST/SHA256SUMS") imagens em $DEST (SHA256SUMS)"
if [ -n "$BASE" ]; then
  tr -d '\r' < "$BASE" | LC_ALL=C sort -k2 > "$DEST/.base.sums" # a base pode ter vindo com CRLF do checkout no Windows
  if diff -q "$DEST/.base.sums" "$DEST/SHA256SUMS" >/dev/null; then echo "IGUAIS a $BASE"; rm -f "$DEST/.base.sums"
  else echo "DIFERENTES de $BASE:" >&2; diff "$DEST/.base.sums" "$DEST/SHA256SUMS" >&2 || true; rm -f "$DEST/.base.sums"; exit 1; fi
fi
