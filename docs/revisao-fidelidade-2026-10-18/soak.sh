#!/bin/bash
# soak.sh JOGO SISTEMA FRAMES SEED -> roda o jogo com o motor sob ASan/UBSan e entradas aleatórias; grava o relatório em logs/JOGO_SEED.log
G=$1; S=$2; N=$3; SEED=$4; D=$(dirname $(readlink -f $0)); R=~/Documents/Code/Pokemon-Native; . $R/Pokemon-$G/game.conf
mkdir -p $D/logs $D/work; W=$D/work/${G}_$SEED
export ASAN_OPTIONS=detect_leaks=1:detect_stack_use_after_return=0 UBSAN_OPTIONS=print_stacktrace=1 SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
timeout 3000 $D/san_$S "$R/Pokemon-$G/rom/$ROM" --headless --frames $N --save $W.sav --config $W.cfg $(python3 $D/chaos.py $S $SEED $N) > $D/logs/${G}_$SEED.log 2>&1
echo "exit=$?" >> $D/logs/${G}_$SEED.log
