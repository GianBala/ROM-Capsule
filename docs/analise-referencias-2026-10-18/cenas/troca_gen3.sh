#!/bin/bash
# troca_gen3.sh JOGO1 SAVE1 JOGO2 SAVE2 [TAG] : troca de Pokémon NA TELA entre dois jogos da terceira geração (Ruby, Sapphire, Emerald, FireRed ou LeafGreen, qualquer par, inclusive o mesmo jogo duas vezes), cada
#   um com a CÓPIA de um save em que o jogador já está parado diante do balcão da TROCA do Cable Club: o da esquerda nos jogos de Hoenn, o da DIREITA nos de Kanto (o do meio é a Union Room, sem fio); a Pokédex e
#   pelo menos dois Pokémon. O roteiro de cada lado é o início do jogo (roteiros/troca_gen3_inicio_rse.txt ou _frlg.txt: Continuar, no FRLG passar o resumo e andar 4 passos para a direita, A até o aviso de salvar,
#   "Start link with 2 players" e "Please enter.") mais a sala (roteiros/troca_gen3_sala_lider.txt ou _filho.txt): um passo para cima, o JOGO1 (líder, o que abre o ponto de encontro) vai para a cadeira da esquerda e o
#   JOGO2 para a da direita, o líder escolhe a 6ª posição e o outro a 2ª, TRADE e A até "Take good care of...". A sala do FRLG aparece uns 650 quadros depois da de Hoenn e o líder de Hoenn espera o parceiro, então todos os apertos da sala saem deslocados para começar em 4.500 (e o A do início vai até 4.400).
#   O jogo grava o save sozinho ao fim; a prova são os bytes do grupo (party3.py --confere). Telas em build/cenas/TAG (padrão troca_gen3_JOGO1_JOGO2). Saída 0 se a troca foi conferida, 1 se não.
#   O relógio do console é fixado (PAR_ARGS) porque a hora real muda o que o jogo faz de uma execução para a outra. Nunca passe o save de verdade do jogador: use uma cópia.
set -u
J1=$1; S1=$2; J2=$3; S2=$4; TAG=${5:-troca_gen3_${1}_${3}}
C=docs/analise-referencias-2026-10-18/cenas
PY=$(command -v python3 || command -v python)
export PAR_ARGS="${PAR_ARGS:---clock 2026-03-02T21:30}"
mkdir -p build/tmp
# roteiro JOGO PAPEL ARQUIVO: início do jogo, A de 80 em 80 quadros até 4.400 (o líder de Hoenn espera o FRLG, que chega ao balcão mais tarde, então a confirmação não tem hora fixa) e a sala do papel começando em 4.500
roteiro() {
  case "$1" in FireRed|LeafGreen) ini=frlg;; *) ini=rse;; esac
  ult=$(sed 's/ --press /\n/g' "$C/roteiros/troca_gen3_inicio_$ini.txt" | awk -F: 'NR>1 && $1+0>m {m=$1+0} END {print m}')
  { cat "$C/roteiros/troca_gen3_inicio_$ini.txt"
    for ((f = ult + 80; f <= 4400; f += 80)); do echo -n " --press $f:a:4"; done
    sed 's/ --press /\n/g' "$C/roteiros/troca_gen3_sala_$2.txt" | awk -F: 'NR==1{sub(/^--press /,"")} {printf " --press %d:%s:%s", $1+1550, $2, $3}'; echo; } > "$3"
}
tipo() { case "$1" in FireRed|LeafGreen) echo frlg;; *) echo rse;; esac; }
roteiro "$J1" lider "build/tmp/${TAG}_a.txt"; roteiro "$J2" filho "build/tmp/${TAG}_b.txt"
bash "$C/par_saves.sh" "$TAG" "$J1" "$S1" "build/tmp/${TAG}_a.txt" "$J2" "$S2" "build/tmp/${TAG}_b.txt" 10000 2600 200
O=build/cenas/$TAG
echo "grupos antes e depois:"
for f in a0 a; do "$PY" "$C/party3.py" "$O/$f.sav" "$(tipo "$J1")"; done
for f in b0 b; do "$PY" "$C/party3.py" "$O/$f.sav" "$(tipo "$J2")"; done
"$PY" "$C/party3.py" --confere "$O/a0.sav" "$O/a.sav" "$O/b0.sav" "$O/b.sav" "$(tipo "$J1"),$(tipo "$J2")" 6 2
