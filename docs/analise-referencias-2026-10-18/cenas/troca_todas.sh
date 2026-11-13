#!/bin/bash
# troca_todas.sh GERAÇÃO DIRETÓRIO_DOS_SAVES : roda a troca na tela em TODAS as combinações ORDENADAS (o primeiro jogo é o que abre o ponto de encontro, então A-B e B-A são execuções diferentes, e cada jogo
#   também com ele mesmo) e imprime uma tabela. GERAÇÃO = 1 (Red, Blue, Yellow; troca_gen1_saves.sh) ou 3 (Ruby, Sapphire, Emerald, FireRed, LeafGreen; troca_gen3.sh). O diretório tem de ter uma CÓPIA de cada save com o nome do jogo em
#   minúsculas (red.sav, ruby.sav...), já parada diante do balcão da troca. Saída 0 se todas foram conferidas. A segunda geração fica de fora: não grava ao fim da troca e os roteiros dependem do par (ver a README).
set -u
G=${1:?geração (1 ou 3)}; D=${2:?diretório dos saves}
C=docs/analise-referencias-2026-10-18/cenas
case "$G" in 1) JOGOS="Red Blue Yellow"; SC=$C/troca_gen1_saves.sh;; 3) JOGOS="Ruby Sapphire Emerald FireRed LeafGreen"; SC=$C/troca_gen3.sh;; *) echo "geração 1 ou 3" >&2; exit 2;; esac
falhas=0
for a in $JOGOS; do for b in $JOGOS; do
  sa=$D/$(echo "$a" | tr 'A-Z' 'a-z').sav; sb=$D/$(echo "$b" | tr 'A-Z' 'a-z').sav
  r=$(bash "$SC" "$a" "$sa" "$b" "$sb" "troca_${G}_${a}_${b}" 2>&1 | tail -1)
  case "$r" in *"TROCA CONFERIDA"*) s=ok;; *) s="FALHOU"; falhas=$((falhas + 1));; esac
  printf '%-10s %-10s %s\n' "$a" "$b" "$s"
done; done
exit $((falhas > 0))
