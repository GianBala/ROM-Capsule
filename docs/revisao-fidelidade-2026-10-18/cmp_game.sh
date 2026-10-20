#!/bin/bash
# cmp_game.sh JOGO SISTEMA(gb|gba) FRAMES PASSO "presses..." [extra flags de mref]  -> compara as capturas do nosso motor com o mGBA
G=$1; SYS=$2; N=$3; STEP=$4; PRESS=$5; shift 5
R=~/Documents/Code/Pokemon-Native; F=$(dirname $(readlink -f $0)); REF=$F/../ref/mref
. $R/Pokemon-$G/game.conf; ROMP="$R/Pokemon-$G/rom/$ROM"
O=$F/out/$G; rm -rf $O; mkdir -p $O/ours $O/ref
[ -n "$SAVE" ] && { cp "$SAVE" $O/ours.sav; cp "$SAVE" $O/ref.sav; }
SHOTS=""; CMPS=""; for ((f=STEP; f<=N; f+=STEP)); do SHOTS="$SHOTS --shot $f:$O/ours/$f.ppm"; CMPS="$CMPS --cmp $f:$O/ours/$f.ppm"; done
SDL_VIDEODRIVER=dummy $R/Pokemon-$G/build/$BIN "$ROMP" --headless --frames $((N+10)) --save $O/ours.sav --config $O/ours.cfg $PRESS $SHOTS >$O/ours.log 2>&1
$REF "$ROMP" --save $O/ref.sav --frames $((N+10)) $PRESS $CMPS --dump $O/ref "$@" 2>&1 | grep -E "^quadro|erro|sem a|tamanho" > $O/cmp.txt
cat $O/cmp.txt
