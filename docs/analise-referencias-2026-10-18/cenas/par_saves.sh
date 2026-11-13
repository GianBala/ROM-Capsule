#!/bin/bash
# par_saves.sh TAG JOGO1 SAVE1 ROT1 JOGO2 SAVE2 ROT2 QUADROS CAPTURA_INI CAPTURA_PASSO : dois jogos de verdade ligados por --link, sem janela, cada um com a CÓPIA do seu save e o seu
# roteiro (arquivo com --press ...). Serve às trocas na segunda e na terceira geração, onde os saves já partem na frente do balcão (troca_gen3.sh; roteiros/troca_gen2_*.txt).
# JOGO1 sobe primeiro e espera 2 s: ele é o "pai" do cabo. Grava as telas em build/cenas/TAG/{a,b}.QUADRO.ppm, os saves finais em a.sav e b.sav (os de partida ficam em a0.sav e b0.sav) e os logs.
# PAR_ARGS="--clock 2026-03-02T21:30" (opcional) vai para os dois jogos: o relógio do console vem da hora real e muda o que o jogo faz de uma execução para a outra.
# NUNCA passe o save de verdade do jogador: o script copia o que recebe, mas quem escolhe o arquivo é quem chama (use cópias em build/saves_usuario/).
set -u
export MSYS2_ARG_CONV_EXCL='*'
TAG=$1; J1=$2; S1=$3; RT1=$4; J2=$5; S2=$6; RT2=$7; FR=$8; SI=$9; SPS=${10}
R="$(cd "$(dirname "$0")/../../.." && pwd)"; cd "$R"
pm() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
O=build/cenas/$TAG; mkdir -p "$O"; find "$O" -maxdepth 1 -type f -delete
OW=$(pm "$PWD/$O")
cp "$S1" "$O/a.sav"; cp "$S1" "$O/a0.sav"; cp "$S2" "$O/b.sav"; cp "$S2" "$O/b0.sav"
SOCK=$(pm "$PWD/$O/lk.sock")
. Pokemon-$J1/game.conf; BIN1=$BIN; ROM1=$(pm "Pokemon-$J1/rom/$ROM")
. Pokemon-$J2/game.conf; BIN2=$BIN; ROM2=$(pm "Pokemon-$J2/rom/$ROM")
shots() { local s=""; for q in $(seq "$SI" "$SPS" $((FR-10))); do s="$s --shot $q:$OW/$1.$q.ppm"; done; echo "$s"; }
# shellcheck disable=SC2046,SC2086
"Pokemon-$J1/build/$BIN1" "$ROM1" --headless --frames "$FR" --link --link-sock "$SOCK" --save "$OW/a.sav" --config "$OW/a.cfg" ${PAR_ARGS:-} $(cat "$RT1") $(shots a) > "$O/a.log" 2>&1 &
PA=$!
sleep 2
# shellcheck disable=SC2046,SC2086
"Pokemon-$J2/build/$BIN2" "$ROM2" --headless --frames "$FR" --link --link-sock "$SOCK" --save "$OW/b.sav" --config "$OW/b.cfg" ${PAR_ARGS:-} $(cat "$RT2") $(shots b) > "$O/b.log" 2>&1 &
PB=$!
wait $PA; echo "$J1: rc=$? ($(grep 'link:' "$O/a.log" | head -1))"
wait $PB; echo "$J2: rc=$? ($(grep 'link:' "$O/b.log" | head -1))"
