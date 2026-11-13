#!/bin/bash
# troca_capsula_todas.sh DIRETÓRIO_DOS_SAVES : a Time Capsule em TODAS as combinações da primeira geração (Red, Blue, Yellow) com a segunda (Gold, Silver, Crystal), nos dois sentidos (quem abre o ponto de encontro
#   primeiro), e imprime uma tabela. O diretório tem red.sav, blue.sav, yellow.sav e gold_tc.sav, silver_tc.sav, crystal_tc.sav (os da segunda geração feitos por gen2_tc_save.py, que tira do grupo o que a Time Capsule recusa).
set -u
D=${1:?diretório dos saves}
C=docs/analise-referencias-2026-10-18/cenas
falhas=0
for o in 1 2; do for a in Red Blue Yellow; do for b in Gold Silver Crystal; do
  r=$(bash "$C/troca_capsula.sh" "$a" "$D/$(echo "$a" | tr 'A-Z' 'a-z').sav" "$b" "$D/$(echo "$b" | tr 'A-Z' 'a-z')_tc.sav" "$o" "capsula_${a}_${b}_$o" 2>&1 | tail -1)
  case "$r" in *"CAPSULA CONFERIDA"*) s=ok;; *) s=FALHOU; falhas=$((falhas + 1));; esac
  printf '%-8s %-8s ordem %s %s\n' "$a" "$b" "$o" "$s"
done; done; done
exit $((falhas > 0))
