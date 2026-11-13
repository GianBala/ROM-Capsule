#!/bin/bash
# troca_gen2.sh JOGO1 SAVE1 JOGO2 SAVE2 [LADOS] [TAG] : troca NA TELA entre dois jogos da segunda geração (Gold, Silver, Crystal, qualquer par, inclusive o mesmo jogo duas vezes), com CÓPIAS de saves já parados diante da
#   recepcionista do Cable Club (a primeira, a da troca). LADOS = "ED" (padrão: o JOGO1 senta no banco da esquerda e o JOGO2 no da direita) ou "DE" (o contrário): o banco de cada jogador depende do par, e o parceiro já aparece
#   sentado no outro, então com o banco errado o jogador fica preso e a troca não acontece (troca_gen2_todas.sh tenta os dois). O roteiro (roteiros/troca_gen2_esquerda.txt e _direita.txt): Continuar, A até "Please wait.",
#   o aviso de salvar e "Please come in", a sala, o banco, A na mesa, A no 1º Pokémon, STATS/TRADE → TRADE (a partir do quadro 4.900, com as duas listas já na tela) e A até "Trade completed!".
#   A segunda geração NÃO grava o save ao fim da troca: a prova é a última captura de cada lado ser a tela de fim (gen2_fim.py: fundo branco e só a caixa de texto), não a lista nem a animação. Saída 0 se as duas são.
#   Relógio fixo (PAR_ARGS). Nunca passe o save de verdade do jogador: use cópias.
set -u
J1=$1; S1=$2; J2=$3; S2=$4; LADOS=${5:-ED}; TAG=${6:-troca_gen2_${1}_${3}_$LADOS}
C=docs/analise-referencias-2026-10-18/cenas
PY=$(command -v python3 || command -v python)
export PAR_ARGS="${PAR_ARGS:---clock 2026-03-02T21:30}"
if [ "$LADOS" = ED ]; then R1=$C/roteiros/troca_gen2_esquerda.txt; R2=$C/roteiros/troca_gen2_direita.txt; else R1=$C/roteiros/troca_gen2_direita.txt; R2=$C/roteiros/troca_gen2_esquerda.txt; fi
bash "$C/par_saves.sh" "$TAG" "$J1" "$S1" "$R1" "$J2" "$S2" "$R2" 8800 8400 100
O=build/cenas/$TAG
"$PY" "$C/gen2_fim.py" "$O/a.8700.ppm" "$O/b.8700.ppm" && echo "TROCA CONCLUIDA" || echo "TROCA NAO CONCLUIDA"
