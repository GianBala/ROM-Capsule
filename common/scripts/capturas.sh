#!/bin/sh
# Capturas determinísticas sem janela dos 20 jogos: 1400 quadros com Start/A apertados em quadros fixos e três imagens por jogo (quadros
# 400, 900 e 1399). O SHA-256 das 60 imagens (SHA256SUMS) é a impressão digital do comportamento: se uma mudança no código não era para
# alterar o que o jogo desenha, os hashes antes e depois têm de ser idênticos.
# Uso: common/scripts/capturas.sh DESTINO [BASE]   (precisa dos binários: make all-games; usa saves e configurações só em DESTINO)
#      com BASE (uma pasta feita antes por este mesmo script, ou docs/referencia) compara os hashes e sai com erro se algum mudou.
# O script só gera os hashes se os 20 jogos rodaram e deixaram as 3 imagens: resultados de execuções anteriores são apagados no começo,
# então uma execução que falhou nunca é aprovada por imagens velhas.
set -eu
cd "$(dirname "$0")/../.."
DEST="${1:?uso: common/scripts/capturas.sh DESTINO [BASE]}"
mkdir -p "$DEST"
DEST="$(cd "$DEST" && pwd)"
rm -f "$DEST"/Pokemon-*.ppm "$DEST"/Pokemon-*.log "$DEST"/Pokemon-*.sav "$DEST"/Pokemon-*.cfg "$DEST/SHA256SUMS" "$DEST/.base.sums"
falhas=0
for d in Pokemon-*/; do
  d="${d%/}"
  . "./$d/game.conf"
  [ "$SYSTEM" = 3ds ] && continue # os jogos de 3DS têm o próprio script (systems/3ds/scripts/capturas.sh) e os próprios hashes, para não mexer nos 60 daqui
  if [ ! -x "$d/build/$BIN" ]; then echo "$d: sem binário (rode make all-games)" >&2; falhas=$((falhas + 1)); continue; fi
  if [ ! -f "$d/rom/$ROM" ]; then echo "$d: sem a ROM $d/rom/$ROM" >&2; falhas=$((falhas + 1)); continue; fi
  if ! timeout 300 "$d/build/$BIN" "$d/rom/$ROM" --headless --frames 1400 --save "$DEST/$d.sav" --config "$DEST/$d.cfg" \
      --press 300:start:5 --press 500:a:5 --press 800:a:5 --press 1000:start:5 \
      --shot "400:$DEST/$d.400.ppm" --shot "900:$DEST/$d.900.ppm" --shot "1399:$DEST/$d.1399.ppm" > "$DEST/$d.log" 2>&1; then
    echo "$d: saiu com erro (veja $DEST/$d.log)" >&2; falhas=$((falhas + 1))
  fi
  for q in 400 900 1399; do
    if [ ! -s "$DEST/$d.$q.ppm" ]; then echo "$d: faltou a imagem do quadro $q" >&2; falhas=$((falhas + 1)); fi
  done
done
if [ "$falhas" -ne 0 ]; then echo "$falhas problema(s): os hashes não foram gerados" >&2; exit 1; fi
(cd "$DEST" && sha256sum ./*.ppm | sed 's|\./||' | LC_ALL=C sort -k2 > SHA256SUMS)
echo "$(wc -l < "$DEST/SHA256SUMS") imagens em $DEST (SHA256SUMS)"
if [ -n "${2:-}" ]; then
  LC_ALL=C sort -k2 "$2/SHA256SUMS" > "$DEST/.base.sums"
  if diff -q "$DEST/.base.sums" "$DEST/SHA256SUMS" >/dev/null; then echo "IGUAIS a $2"; rm -f "$DEST/.base.sums"
  else echo "DIFERENTES de $2:" >&2; diff "$DEST/.base.sums" "$DEST/SHA256SUMS" >&2 || true; rm -f "$DEST/.base.sums"; exit 1; fi
fi
