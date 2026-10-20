#!/bin/bash
# savetest.sh JOGO  -> cria um jogo novo por roteiro, salva dentro do jogo (nosso motor e mGBA), e carrega cada save nos dois motores
G=$1; F=$(dirname $(readlink -f $0)); R=~/Documents/Code/Pokemon-Native; . $R/Pokemon-$G/game.conf
ROM="$R/Pokemon-$G/rom/$ROM"; O=$F/out/sv2_$G; mkdir -p $O
P="--press 450:start:5 $(python3 -c "print(' '.join(f'--press {f}:a:5' for f in range(520,6350,47)))") $(python3 -c "print(' '.join(f'--press {f}:b:5' for f in range(6400,6950,50)))") --press 7000:start:5 --press 7150:down:5 --press 7250:down:5 --press 7350:a:5 --press 7500:a:5 --press 8100:a:5"
SDL_VIDEODRIVER=dummy $R/Pokemon-$G/build/$BIN "$ROM" --headless --frames 8300 --save $O/ours.sav --config $O/ours.cfg $P --shot 7450:$O/ours_prompt.ppm --shot 8280:$O/ours_end.ppm > $O/ours_create.log 2>&1
$F/../ref/mref "$ROM" --frames 8300 --save $O/mgba.sav $P
ls -la $O/*.sav | awk '{print "  ", $5, $9}' | sed "s|$O/||"
cmp -l $O/ours.sav $O/mgba.sav | wc -l | sed 's/^/  bytes diferentes entre os dois saves: /'
CONT="--press 450:start:5 --press 600:a:5 --press 700:a:5 --press 800:a:5 --press 900:a:5"
for w in ours mgba; do echo "  save criado por $w, carregado nos dois:"; SAVE=$O/$w.sav $F/cmp_game.sh $G gba 2000 100 "$CONT" 2>&1 | awk '{gsub("%","",$5); n++; if ($5+0>0.5) {b++; l=l" "$2$5}} END {printf "     %d quadros, %d >0.5%%:%s\n", n, b, l}'; cp $F/out/$G/ours/2000.ppm $O/cont_$w.ppm; done
