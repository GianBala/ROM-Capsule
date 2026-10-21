#!/bin/bash
# walkcmp.sh JOGO SISTEMA SAVE SEED FRAMES [flags mref]  -> passeio aleatório determinístico a partir de uma CÓPIA do save, nosso motor x mGBA
G=$1; SYS=$2; SV=$3; SEED=$4; N=$5; shift 5; F=$(dirname $(readlink -f $0))
SAVE=$HOME/.local/share/$SV $F/cmp_game.sh $G $SYS $N 80 "$(python3 $F/walk.py $SEED 800 $N)" "$@" > ${SCR:-/tmp}/walk_$G.txt 2>&1
awk '{gsub("%","",$5); if ($1=="quadro") {n++; if ($5+0>0.5) {b++; l=l" "$2$5}} else e++} END {printf "%d quadros comparados, %d >0.5%%, %d erros:%s\n", n, b, e, l}' $F/out/$G/cmp.txt
echo "  imagens distintas: $(md5sum $F/out/$G/ours/*.ppm | awk '{print $1}' | sort -u | wc -l) de $(ls $F/out/$G/ours | wc -l)"
