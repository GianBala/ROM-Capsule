#!/bin/sh
# Confere o "Reiniciar o jogo" do menu nos jogos de Game Boy, Game Boy Color, Game Boy Advance e DS: --restart 600 faz, sem janela, o mesmo reinício que o item do menu (grava, libera o motor e carrega o mesmo
# cartucho e save de novo). Depois do reinício o jogo tem de ser o de uma execução nova: o quadro 1200 de quem reinicia no 600 é igual ao quadro 600 de quem nunca reiniciou (mesmo save em branco e mesmo
# relógio), e diferente do quadro 1200 de quem não reiniciou (senão o teste não distingue nada; nesse caso só avisa).
# Uso: common/scripts/reiniciar.sh DESTINO   (precisa dos binários: make all-games; JOGOS="Red Gold" restringe; os jogos de 3DS ficam de fora: o reinício deles se confere rodando duas vezes, com e sem --restart; nunca toca nos saves reais: usa só DESTINO)
set -eu
cd "$(dirname "$0")/../.."
DEST="${1:?uso: common/scripts/reiniciar.sh DESTINO}"
mkdir -p "$DEST"
DEST="$(cd "$DEST" && pwd)"
if command -v cygpath >/dev/null 2>&1; then DESTJ="$(cygpath -m "$DEST")"; export MSYS2_ARG_CONV_EXCL='*'; else DESTJ="$DEST"; fi
rm -f "$DEST"/Reiniciar-*.ppm "$DEST"/Reiniciar-*.log "$DEST"/Reiniciar-*.sav "$DEST"/Reiniciar-*.cfg
falhas=0; testados=0
for d in games/Pokemon-*/; do
  d="${d%/}"
  nome="${d#games/}"
  . "./$d/game.conf"
  if [ -n "${JOGOS:-}" ]; then case " $JOGOS " in *" ${nome#Pokemon-} "*) ;; *) continue ;; esac; fi
  [ "$SYSTEM" = 3ds ] && continue
  if [ ! -x "$d/build/$BIN" ] || [ ! -f "$d/rom/$ROM" ]; then echo "$d: sem binário ou sem ROM, pulado" >&2; continue; fi
  n="Reiniciar-${nome#Pokemon-}"
  rodar() { # rodar SUFIXO QUADROS QUADRO_DA_IMAGEM [--restart N]
    s="$1"; q="$2"; f="$3"; shift 3
    "$d/build/$BIN" "$d/rom/$ROM" --headless --frames "$q" --save "$DESTJ/$n.$s.sav" --config "$DESTJ/$n.$s.cfg" --clock 2026-03-02T21:30 "$@" --shot "$f:$DESTJ/$n.$s.ppm" > "$DEST/$n.$s.log" 2>&1
  }
  if ! rodar nova 700 600 || ! rodar reinicia 1300 1200 --restart 600 || ! rodar continua 1300 1200; then echo "$d: saiu com erro (veja $DEST/$n.*.log)" >&2; falhas=$((falhas + 1)); continue; fi
  testados=$((testados + 1))
  if cmp -s "$DEST/$n.nova.ppm" "$DEST/$n.reinicia.ppm"; then r="igual a uma execução nova"; else r="DIFERENTE de uma execução nova"; falhas=$((falhas + 1)); fi
  if cmp -s "$DEST/$n.continua.ppm" "$DEST/$n.reinicia.ppm"; then r="$r (aviso: o quadro 1200 sem reinício coincide, o teste não distingue)"; fi
  echo "$d: reiniciado no quadro 600, o quadro 1200 é $r"
done
if [ "$testados" -eq 0 ]; then echo "nenhum jogo testado" >&2; exit 1; fi
if [ "$falhas" -ne 0 ]; then echo "$falhas problema(s)" >&2; exit 1; fi
echo "$testados jogo(s): o reinício deixa o jogo como numa execução nova"
