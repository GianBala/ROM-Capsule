#!/bin/bash
# troca_capsula.sh JOGO_GEN1 SAVE_GEN1 JOGO_GEN2 SAVE_GEN2 [ORDEM] [TAG] : TIME CAPSULE na tela, entre um jogo da primeira geração (Red, Blue, Yellow) e um da segunda (Gold, Silver, Crystal). ORDEM = 1 (padrão):
#   o da primeira geração abre o ponto de encontro primeiro; 2: o da segunda. Os saves são CÓPIAS já paradas diante da atendente do Cable Club (o do Gen 2 diante da primeira recepcionista; o Gen 1 como em troca_gen1_saves.sh).
#   A Time Capsule recusa a entrada se QUALQUER Pokémon do grupo do Gen 2 é da segunda geração, sabe golpe da segunda geração ou segura item, então o save do Gen 2 tem de ser o que gen2_tc_save.py faz (dois Pokémon: Pidgeot
#   e Charizard). O roteiro do Gen 2 anda por baixo dos balcões até a 3ª atendente (a da Time Capsule), salva, anda até o banquinho da esquerda e fala com a máquina; o do Gen 1 vai ao TRADE CENTER; cada lado escolhe o 1º Pokémon
#   e TRADE. O Gen 1 grava o save ao fim; party1.py --capsula confere os bytes (o Pidgeot do Gen 2 chega ao fim do grupo, espécie 97, ID FB98, golpes da primeira geração); o Gen 2 não grava, então fica a tela
#   ("Trade completed!" em alguma captura entre 7.000 e 9.400 quadros, por gen2_fim.py --algum; depois dela o jogo volta à lista de escolha). Saída 0 se conferiu. Relógio fixo (PAR_ARGS). Nunca passe o save de verdade do jogador: use cópias.
set -u
G1=$1; S1=$2; G2=$3; S2=$4; ORD=${5:-1}; TAG=${6:-capsula_${1}_${3}_$ORD}
C=docs/analise-referencias-2026-10-18/cenas
PY=$(command -v python3 || command -v python)
export PAR_ARGS="${PAR_ARGS:---clock 2026-03-02T21:30}"
if [ "$ORD" = 1 ]; then
  bash "$C/par_saves.sh" "$TAG" "$G1" "$S1" "$C/roteiros/capsula_gen1.txt" "$G2" "$S2" "$C/roteiros/capsula_gen2.txt" 9600 4300 100; L=a
else
  bash "$C/par_saves.sh" "$TAG" "$G2" "$S2" "$C/roteiros/capsula_gen2.txt" "$G1" "$S1" "$C/roteiros/capsula_gen1.txt" 9600 4300 100; L=b
fi
O=build/cenas/$TAG
"$PY" "$C/party1.py" "$O/${L}0.sav"; "$PY" "$C/party1.py" "$O/$L.sav"
if [ "$ORD" = 1 ]; then L2=b; else L2=a; fi
"$PY" "$C/party1.py" --capsula "$O/${L}0.sav" "$O/$L.sav" 97 FB98 > "$O/gen1.txt"; r1=$?
cat "$O/gen1.txt"
"$PY" "$C/gen2_fim.py" --algum "$O"/$L2.7[0-9]00.ppm "$O"/$L2.8[0-9]00.ppm "$O"/$L2.9[0-4]00.ppm; r2=$?
if [ $r1 = 0 ] && [ $r2 = 0 ]; then echo "CAPSULA CONFERIDA"; else echo "CAPSULA NÃO CONFERE"; fi
