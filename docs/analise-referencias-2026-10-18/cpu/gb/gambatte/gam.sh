#!/bin/bash
# gam.sh: recompila os executores do nosso motor (shot_ours_dmg e shot_ours_cgb) e roda a bateria Gambatte (../runsuite.py e ../anasuite.py) numa pasta de trabalho GBW que tem
# suites/gambatte (as ROMs, que não vão para o repositório: GPLv2) e o executor shot_mgba. EXTRA="-DFLAG=..." passa definições ao compilador (para varrer parâmetros).
# Variáveis: GBW (pasta de trabalho), PN (o projeto), GBTMP (pasta das imagens e listas; padrão /tmp/gbs).
GBW=${GBW:?defina GBW}; PN=${PN:-$HOME/Documents/Code/Pokemon-Native}; T=$PN/docs/analise-referencias-2026-10-18/cpu/gb; cd $GBW
cc -O2 -w $EXTRA -I$PN/systems/gb/src -I$PN/common/src -I$PN/build/gen/Red -I$T $T/shot_ours.c $PN/systems/gb/src/*.c $PN/common/src/{clock,link}.c -o shot_ours_dmg -lm || exit 1
cc -O2 -w $EXTRA -I$PN/systems/gbc/src -I$PN/common/src -I$PN/build/gen/Gold -I$T $T/shot_ours.c $PN/systems/gbc/src/*.c $PN/common/src/{clock,link}.c -o shot_ours_cgb -lm || exit 1
python3 $T/runsuite.py > run.log 2>&1 && python3 $T/anasuite.py > ana.log 2>&1
tail -25 ana.log | cut -c1-200
