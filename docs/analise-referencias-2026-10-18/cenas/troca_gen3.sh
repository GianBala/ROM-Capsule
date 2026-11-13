#!/bin/bash
# troca_gen3.sh JOGO1 SAVE1 JOGO2 SAVE2 [TAG] : troca de Pokémon NA TELA entre dois jogos da terceira geração de Ruby, Sapphire ou Emerald (qualquer par), cada um com a CÓPIA de um save em que o
#   jogador já está parado diante do balcão da TROCA do Cable Club (a atendente da esquerda), com a Pokédex e pelo menos dois Pokémon. Os roteiros (roteiros/troca_gen3_*.txt) fazem: Continuar; A até o
#   aviso de salvar, "Start link with 2 players" (só o JOGO1, o líder, confirma) e "Please enter."; um passo para cima na sala; o JOGO1 vai para a cadeira da esquerda e o JOGO2 para a da direita;
#   a escolha da 6ª posição do JOGO1 e da 2ª posição do JOGO2; TRADE; A até "Take good care of...". O jogo grava o save sozinho ao fim; a prova são os bytes do grupo (party3.py --confere).
#   Rode da raiz do repositório, com os jogos compilados. O JOGO1 abre o ponto de encontro primeiro. Telas em build/cenas/TAG (padrão troca_gen3_JOGO1_JOGO2). Saída 0 se a troca foi conferida, 1 se não.
#   O relógio do console é fixado (PAR_ARGS) porque a hora real muda o que o jogo faz de uma execução para a outra. Nunca passe o save de verdade do jogador: use uma cópia.
set -u
J1=$1; S1=$2; J2=$3; S2=$4; TAG=${5:-troca_gen3_${1}_${3}}
C=docs/analise-referencias-2026-10-18/cenas
PY=$(command -v python3 || command -v python)
export PAR_ARGS="${PAR_ARGS:---clock 2026-03-02T21:30}"
bash "$C/par_saves.sh" "$TAG" "$J1" "$S1" "$C/roteiros/troca_gen3_lider.txt" "$J2" "$S2" "$C/roteiros/troca_gen3_filho.txt" 7900 2600 200
O=build/cenas/$TAG
echo "grupos antes e depois:"
for f in a0 a b0 b; do "$PY" "$C/party3.py" "$O/$f.sav" rse; done
"$PY" "$C/party3.py" --confere "$O/a0.sav" "$O/a.sav" "$O/b0.sav" "$O/b.sav" rse 6 2
