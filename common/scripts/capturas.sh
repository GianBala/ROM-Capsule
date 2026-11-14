#!/bin/sh
# Capturas determinísticas sem janela dos 20 jogos: 1400 quadros com Start/A apertados em quadros fixos e três imagens por jogo (quadros
# 400, 900 e 1399). O SHA-256 das 60 imagens (SHA256SUMS) é a impressão digital do comportamento: se uma mudança no código não era para
# alterar o que o jogo desenha, os hashes antes e depois têm de ser idênticos.
# Uso: common/scripts/capturas.sh DESTINO [BASE]   (precisa dos binários: make all-games; usa saves e configurações só em DESTINO)
#      com BASE (uma pasta feita antes por este mesmo script, ou docs/referencia) compara os hashes e sai com erro se algum mudou.
# O script só gera os hashes se os 20 jogos rodaram e deixaram as 3 imagens: resultados de execuções anteriores são apagados no começo,
# então uma execução que falhou nunca é aprovada por imagens velhas.
# JOGOS="Red Yellow" (opcional) restringe a execução, e a comparação com BASE, a esses jogos: serve a quem tem só algumas das ROMs; só os hashes
# desses jogos são conferidos, então "IGUAIS" vale apenas para eles. Sem JOGOS, os 20 são obrigatórios.
set -eu
cd "$(dirname "$0")/../.."
DEST="${1:?uso: common/scripts/capturas.sh DESTINO [BASE]}"
mkdir -p "$DEST"
DEST="$(cd "$DEST" && pwd)"
# MSYS2/Git Bash: o jogo é um programa nativo do Windows e não entende /c/...; "--shot 400:/c/..." não é convertido pelo shell. Com cygpath, os
# argumentos do jogo levam o caminho no formato C:/... e a conversão automática fica desligada.
if command -v cygpath >/dev/null 2>&1; then DESTJ="$(cygpath -m "$DEST")"; export MSYS2_ARG_CONV_EXCL='*'; else DESTJ="$DEST"; fi
rm -f "$DEST"/Pokemon-*.ppm "$DEST"/Pokemon-*.log "$DEST"/Pokemon-*.sav "$DEST"/Pokemon-*.cfg "$DEST/SHA256SUMS" "$DEST/.base.sums"
falhas=0
for d in games/Pokemon-*/; do
  d="${d%/}"
  nome="${d#games/}"
  . "./$d/game.conf"
  if [ -n "${JOGOS:-}" ]; then case " $JOGOS " in *" ${nome#Pokemon-} "*) ;; *) continue ;; esac; fi
  [ "$SYSTEM" = 3ds ] && continue # os jogos de 3DS têm o próprio script (systems/3ds/scripts/capturas.sh) e os próprios hashes, para não mexer nos 60 daqui
  if [ ! -x "$d/build/$BIN" ]; then echo "$d: sem binário (rode make all-games)" >&2; falhas=$((falhas + 1)); continue; fi
  if [ ! -f "$d/rom/$ROM" ]; then echo "$d: sem a ROM $d/rom/$ROM" >&2; falhas=$((falhas + 1)); continue; fi
  if ! timeout 300 "$d/build/$BIN" "$d/rom/$ROM" --headless --frames 1400 --save "$DESTJ/$nome.sav" --config "$DESTJ/$nome.cfg" \
      --press 300:start:5 --press 500:a:5 --press 800:a:5 --press 1000:start:5 \
      --shot "400:$DESTJ/$nome.400.ppm" --shot "900:$DESTJ/$nome.900.ppm" --shot "1399:$DESTJ/$nome.1399.ppm" > "$DEST/$nome.log" 2>&1; then
    echo "$d: saiu com erro (veja $DEST/$nome.log)" >&2; falhas=$((falhas + 1))
  fi
  for q in 400 900 1399; do
    if [ ! -s "$DEST/$nome.$q.ppm" ]; then echo "$d: faltou a imagem do quadro $q" >&2; falhas=$((falhas + 1)); fi
  done
done
if [ "$falhas" -ne 0 ]; then echo "$falhas problema(s): os hashes não foram gerados" >&2; exit 1; fi
(cd "$DEST" && sha256sum ./*.ppm | sed 's|\./||; s| \*|  |' | LC_ALL=C sort -k2 > SHA256SUMS)
echo "$(wc -l < "$DEST/SHA256SUMS") imagens em $DEST (SHA256SUMS)"
if [ -n "${2:-}" ]; then
  tr -d '\015' < "$2/SHA256SUMS" | LC_ALL=C sort -k2 > "$DEST/.base.sums" # a base pode ter fim de linha CRLF (checkout no Windows)
  if [ -n "${JOGOS:-}" ]; then # só os jogos pedidos: Pokemon-<Jogo>.<quadro>.ppm
    pad="$(echo "$JOGOS" | tr -s ' ' '|' | sed 's/^|//; s/|$//')"
    grep -E "  Pokemon-($pad)\.[0-9]+\.ppm$" "$DEST/.base.sums" > "$DEST/.base.sub" || true; mv "$DEST/.base.sub" "$DEST/.base.sums"
  fi
  # comm em vez de diff: o MSYS2 mínimo não tem diffutils. Linhas só da base saem sem recuo; as só desta execução, com um TAB na frente.
  LC_ALL=C sort "$DEST/.base.sums" > "$DEST/.cmp.base"; LC_ALL=C sort "$DEST/SHA256SUMS" > "$DEST/.cmp.novo"
  dif="$(LC_ALL=C comm -3 "$DEST/.cmp.base" "$DEST/.cmp.novo")"; rm -f "$DEST/.cmp.base" "$DEST/.cmp.novo" "$DEST/.base.sums"
  if [ -z "$dif" ]; then echo "IGUAIS a $2"
  else echo "DIFERENTES de $2:" >&2; echo "$dif" >&2; exit 1; fi
fi
