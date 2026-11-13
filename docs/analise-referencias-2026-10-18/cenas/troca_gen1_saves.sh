#!/bin/bash
# troca_gen1_saves.sh JOGO1 SAVE1 JOGO2 SAVE2 [TAG] : troca NA TELA entre dois jogos da primeira geração (Red, Blue ou Yellow, em qualquer par, inclusive o mesmo jogo duas vezes) com a CÓPIA de um save em que o
#   jogador já está parado diante da atendente do Cable Club, com a Pokédex e pelo menos dois Pokémon (nada é implantado na RAM, ao contrário de troca_gb1.sh). O roteiro (roteiros/troca_gen1_saves.txt) é o
#   de troca_par_gb1.sh até o aviso de salvar, "Where would you like to go?", a sala e a mesa; escolhe o 1º Pokémon de cada lado em 4.000 quadros (as duas listas já apareceram: 3.900 no Red e 3.940 no Blue),
#   STATS/TRADE → TRADE, e A até "Trade completed!". O jogo grava o save ao fim; party1.py --confere confere os bytes. O JOGO1 abre o ponto de encontro primeiro; telas em build/cenas/TAG.
#   Saída 0 se a troca foi conferida, 1 se não. Fixa o relógio (PAR_ARGS). Nunca passe o save de verdade do jogador: use uma cópia.
set -u
J1=$1; S1=$2; J2=$3; S2=$4; TAG=${5:-troca_gen1_${1}_${3}}
C=docs/analise-referencias-2026-10-18/cenas
PY=$(command -v python3 || command -v python)
export PAR_ARGS="${PAR_ARGS:---clock 2026-03-02T21:30}"
bash "$C/par_saves.sh" "$TAG" "$J1" "$S1" "$C/roteiros/troca_gen1_saves.txt" "$J2" "$S2" "$C/roteiros/troca_gen1_saves.txt" 8000 3800 200
O=build/cenas/$TAG
for f in a0 a b0 b; do "$PY" "$C/party1.py" "$O/$f.sav"; done
"$PY" "$C/party1.py" --confere "$O/a0.sav" "$O/a.sav" "$O/b0.sav" "$O/b.sav" 1 1
