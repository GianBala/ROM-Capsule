#!/bin/bash
# cmp_ds.sh JOGO FRAMES PASSO "presses/touches..." [flags]  -> compara as capturas do nosso DS com o melonDS (SAVE=arquivo usa uma cópia do save nos dois)
G=$1; N=$2; STEP=$3; PRESS=$4; shift 4
R=${PN:-$HOME/Documents/Code/Pokemon-Native}; F=$(dirname $(readlink -f $0)); REF=$F/../melon_ref/mref_ds
. $R/Pokemon-$G/game.conf; ROMP="$R/Pokemon-$G/rom/$ROM"; O=$F/out/ds_$G; mkdir -p $O/ours $O/ref
[ -n "$SAVE" ] && { cp "$SAVE" $O/ours.sav; cp "$SAVE" $O/ref.sav; } || { rm -f $O/ours.sav $O/ref.sav; }
SHOTS=""; CMPS=""; for ((f=STEP; f<=N; f+=STEP)); do SHOTS="$SHOTS --shot $f:$O/ours/$f.ppm"; CMPS="$CMPS --cmp $f:$O/ours/$f.ppm"; done
SDL_VIDEODRIVER=dummy ${OURS_BIN:-$R/Pokemon-$G/build/$BIN} "$ROMP" --headless --frames $((N+10)) --save $O/ours.sav --config $O/ours.cfg $PRESS $SHOTS >$O/ours.log 2>&1
$REF "$ROMP" --save $O/ref.sav --frames $((N+10)) $PRESS $CMPS --dump $O/ref "$@" 2>&1 | grep -E "^quadro|erro|sem a|tamanho|não" > $O/cmp.txt
cat $O/cmp.txt
