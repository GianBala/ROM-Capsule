#!/bin/bash
# troca_gen2_todas.sh DIRETÓRIO_DOS_SAVES : a troca na tela em TODAS as combinações ordenadas entre Gold, Silver e Crystal (inclusive cada jogo com ele mesmo; o primeiro abre o ponto de encontro), tentando os dois
#   arranjos de bancos (troca_gen2.sh ED e DE) e imprimindo qual deu certo. O diretório tem gold.sav, silver.sav e crystal.sav (cópias, na frente da recepcionista). Saída 0 se todas as 9 foram concluídas.
set -u
D=${1:?diretório dos saves}
C=docs/analise-referencias-2026-10-18/cenas
falhas=0
for a in Gold Silver Crystal; do for b in Gold Silver Crystal; do
  r=falhou
  for l in ED DE; do
    s=$(bash "$C/troca_gen2.sh" "$a" "$D/$(echo "$a" | tr 'A-Z' 'a-z').sav" "$b" "$D/$(echo "$b" | tr 'A-Z' 'a-z').sav" "$l" "troca_2_${a}_${b}_$l" 2>&1 | tail -1)
    case "$s" in *"TROCA CONCLUIDA"*) r="ok ($l)"; break;; esac
  done
  [ "$r" = falhou ] && falhas=$((falhas + 1))
  printf '%-8s %-8s %s\n' "$a" "$b" "$r"
done; done
exit $((falhas > 0))
