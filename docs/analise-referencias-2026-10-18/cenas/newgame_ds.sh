#!/bin/bash
# newgame_ds.sh JOGO FRAMES  -> roteiro de "jogo novo" (Start/A + toque em "sem informações") nos dois motores, capturas a cada 250 quadros
G=$1; N=$2; F=$(dirname $(readlink -f $0)); R=${PN:-$HOME/Documents/Code/Pokemon-Native}; . $R/Pokemon-$G/game.conf; ROMP="$R/Pokemon-$G/rom/$ROM"; O=$F/out/ng_$G; mkdir -p $O
M=$(python3 $F/mash_ds.py $N); SH=""; RS=""; for ((f=500; f<N; f+=250)); do SH="$SH --shot $f:$O/ours_$f.ppm"; RS="$RS --shot $f:$O/ref_$f.ppm"; done
SDL_VIDEODRIVER=dummy $R/Pokemon-$G/build/$BIN "$ROMP" --headless --frames $N --save $O/ours.sav --config $O/ours.cfg $M $SH > $O/ours.log 2>&1
$F/../melon_ref/mref_ds "$ROMP" --frames $N $M $RS
