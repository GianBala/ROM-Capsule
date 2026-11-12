#!/bin/bash
# troca_par_gb1.sh JOGO1 SAVE1 JOGO2 SAVE2 [TAG] : só a etapa da troca de troca_gb1.sh, para dois saves da primeira geração JÁ parados diante da atendente (Red, Blue ou Yellow, em qualquer par,
#   inclusive o mesmo jogo duas vezes com saves diferentes). Os saves vêm de `troca_gb1.sh` (o `*4.sav` de cada WORK) ou de outro jeito que dê o Pokémon e a posição; esta etapa nunca os altera (usa cópias).
#   Rode da raiz do repositório, com os jogos compilados. Mesmos roteiro e conferência de troca_gb1.sh, mas por comparação com o que cada save tinha antes: depois da troca o primeiro Pokémon de um é
#   o que o outro tinha (espécie, byte 0x2F2D, e ID do treinador original, 0x2F40 e 0x2F41), sem valores fixos. O JOGO1 abre o ponto de encontro primeiro. Telas em build/cenas/TAG (padrão troca_par_JOGO1_JOGO2).
#   Saída 0 se a troca foi conferida e 1 se não. (Não confere se os saves estão parados diante da atendente: se não estiverem, nada troca e a saída é 1.)
set -u
export MSYS2_ARG_CONV_EXCL='*'
J1=$1; S1=$2; J2=$3; S2=$4; TAG=${5:-troca_par_${1}_${3}}
pm() { if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
C=docs/analise-referencias-2026-10-18/cenas
O=build/cenas/$TAG; mkdir -p "$O"; rm -f "${O:?}"/*
OW=$(pm "$O")
cp "$S1" "$O/a.sav"; cp "$S2" "$O/b.sav"; cp "$S1" "$O/a0.sav"; cp "$S2" "$O/b0.sav"
SOCK=$(pm "$PWD/$O/lk.sock")
. "Pokemon-$J1/game.conf"; BIN1=$BIN; ROM1=$(pm "Pokemon-$J1/rom/$ROM")
. "Pokemon-$J2/game.conf"; BIN2=$BIN; ROM2=$(pm "Pokemon-$J2/rom/$ROM")
SH=""; for q in 2600 3100 3300 3800 4600 5650 7200 7650 7900; do SH="$SH --shot $q:@@/@.$q.ppm"; done
shots() { echo "$SH" | sed "s#@@/@#$OW/$1#g"; }
"Pokemon-$J1/build/$BIN1" "$ROM1" --headless --frames 8000 --link --link-sock "$SOCK" --save "$OW/a.sav" --config "$OW/a.cfg" $(cat "$C/roteiros/gb1_troca.txt") $(shots a) > "$O/a.log" 2>&1 &
PA=$!
sleep 2
"Pokemon-$J2/build/$BIN2" "$ROM2" --headless --frames 8000 --link --link-sock "$SOCK" --save "$OW/b.sav" --config "$OW/b.cfg" $(cat "$C/roteiros/gb1_troca.txt") $(shots b) > "$O/b.log" 2>&1 &
PB=$!
wait $PA; echo "$J1: rc=$? ($(grep 'link:' "$O/a.log" | head -1))"
wait $PB; echo "$J2: rc=$? ($(grep 'link:' "$O/b.log" | head -1))"
b() { od -An -tx1 -j "$2" -N "$3" "$1" | tr -d ' \n'; }
ok=1
chk() { if [ "$2" = "$3" ]; then echo "  ok: $1 = $2"; else echo "  FALHOU: $1: $2, esperado $3"; ok=0; fi; }
echo "antes: $J1 espécie $(b "$O/a0.sav" $((0x2F2D)) 1) ID $(b "$O/a0.sav" $((0x2F40)) 2); $J2 espécie $(b "$O/b0.sav" $((0x2F2D)) 1) ID $(b "$O/b0.sav" $((0x2F40)) 2)"
[ "$(b "$O/a0.sav" $((0x2F2D)) 1)" = "$(b "$O/b0.sav" $((0x2F2D)) 1)" ] && echo "AVISO: as duas espécies são iguais: a troca não seria visível nos bytes"
chk "$J1: espécie do 1º = a que o $J2 tinha" "$(b "$O/a.sav" $((0x2F2D)) 1)" "$(b "$O/b0.sav" $((0x2F2D)) 1)"
chk "$J2: espécie do 1º = a que o $J1 tinha" "$(b "$O/b.sav" $((0x2F2D)) 1)" "$(b "$O/a0.sav" $((0x2F2D)) 1)"
chk "$J1: ID do treinador original do 1º = o que o $J2 tinha" "$(b "$O/a.sav" $((0x2F40)) 2)" "$(b "$O/b0.sav" $((0x2F40)) 2)"
chk "$J2: ID do treinador original do 1º = o que o $J1 tinha" "$(b "$O/b.sav" $((0x2F40)) 2)" "$(b "$O/a0.sav" $((0x2F40)) 2)"
[ $ok = 1 ] && { echo "TROCA CONFERIDA"; exit 0; } || { echo "TROCA NÃO CONFERIDA"; exit 1; }
