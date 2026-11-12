#!/bin/bash
# calibrar.sh JOGO QUADROS PASSO "ENTRADAS" — roda o NOSSO jogo sem janela e grava capturas em WORK/JOGO/c.<quadro>.ppm
#   a cada PASSO quadros, ou nos quadros de SHOTLIST="q1 q2 ..." (o --shot aceita no máximo 64 por execução).
#   KEEPSAV=1 mantém o c.sav da execução anterior (para calibrar a parte "continuar" de um save já criado).
# Depois: python3 montage.py WORK/JOGO c SAIDA.png 5 1 gera a folha de contato para olhar os menus e achar o quadro de cada tela.
# Serve para escrever os roteiros de salvar_continuar.sh: aperte, olhe, ajuste os quadros e repita. Rode da raiz do repositório.
set -u
export MSYS2_ARG_CONV_EXCL='*'
pm() { if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
G=$1; FR=$2; ST=$3; PR=$4
O=${WORK:-build/cenas}/$G; mkdir -p "$O"; OW=$(pm "$O"); rm -f "${O:?}"/c.*.ppm "${O:?}"/*.lock
. "Pokemon-$G/game.conf"
SH=""
if [ -n "${SHOTLIST:-}" ]; then for q in $SHOTLIST; do SH="$SH --shot $q:$OW/c.$q.ppm"; done
else for ((q = ST; q <= FR; q += ST)); do SH="$SH --shot $q:$OW/c.$q.ppm"; done; fi
[ -z "${KEEPSAV:-}" ] && rm -f "$O/c.sav"
POKE_DMG_GRAY=1 timeout 600 "Pokemon-$G/build/$BIN" "Pokemon-$G/rom/$ROM" --headless --frames "$FR" --save "$OW/c.sav" --config "$OW/c.cfg" $PR $SH > "$O/c.log" 2>&1
echo "rc=$?"
