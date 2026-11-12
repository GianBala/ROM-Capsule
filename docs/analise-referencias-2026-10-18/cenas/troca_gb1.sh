#!/bin/bash
# troca_gb1.sh : a troca de Pokémon entre Red e Blue (Gen 1, sistema gb) JOGADA NA TELA, sem janela (MSYS2 no Windows ou Linux).
#   Rode da raiz do repositório, com Red e Blue compilados (Pokemon-Red/build/pokered, Pokemon-Blue/build/pokeblue; precisa de build/gen/Red).
# 1) o frames_poke monta, pelos menus dos próprios jogos, um save de cada um parado diante da atendente do Cable Club de Viridian:
#    criar (red_criar), laboratório (red_lab_salvar1 / blue_lab_salvar1), segundo combate (red_lab_salvar2) e, daí, o voo até Viridian pelo
#    aviso do próprio jogo (D71A e o bit 3 de D732), o bit 5 de D74B (a Pokédex: sem ele a atendente diz "reserved for 2 friends...") e SAVE pelo
#    menu (gb1_atendente). No Blue o Charmander vira Squirtle (D164 e D16B) para a troca ficar visível.
# 2) os dois executáveis REAIS rodam sem janela com --link e um --link-sock comum (cópias dos saves), conversam com a atendente, salvam,
#    escolhem TRADE CENTER, viram para a mesa (Red à esquerda: `right`; Blue à direita: `left`), escolhem o próprio Pokémon, TRADE e confirmam
#    (red_troca / blue_troca); as telas ficam em WORK (red.QUADRO.ppm, blue.QUADRO.ppm).
# 3) confere os bytes dos saves que o PRÓPRIO JOGO grava ao fim da troca: espécie (0x2F2D), ID (0x2F40) e nome (0x303C) do treinador original.
# Só cópias: nunca o save real. Grava em WORK (padrão build/cenas/troca_gb1). Saída 0 se a troca foi conferida, 1 se não.
set -u
export MSYS2_ARG_CONV_EXCL='*'
pm() { if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
C=docs/analise-referencias-2026-10-18/cenas
O=${WORK:-build/cenas/troca_gb1}; mkdir -p "$O"; rm -f "${O:?}"/*
OW=$(pm "$O")
LIBS="-lm"; case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) LIBS="-lm -lws2_32";; esac
cc -O2 -w -DFR_DMG -Isystems/gb/src -Icommon/src -Ibuild/gen/Red "$C/frames_poke.c" systems/gb/src/*.c common/src/clock.c common/src/link.c common/src/compat.c \
  -Wl,--wrap=time -o "$O/frames_poke" $LIBS || exit 2
. Pokemon-Red/game.conf;  BINR=$BIN; ROMR=$(pm "Pokemon-Red/rom/$ROM")
. Pokemon-Blue/game.conf; BINB=$BIN; ROMB=$(pm "Pokemon-Blue/rom/$ROM")
fp() { # JOGO ENTRADA|- SAIDA ROTEIRO QUADROS [extras]
  local j=$1 in=$2 out=$3 rt=$4 n=$5; shift 5
  . "Pokemon-$j/game.conf"
  if [ "$in" = - ]; then rm -f "$out"; else cp "$in" "$out"; fi
  "$O/frames_poke" "$(pm "Pokemon-$j/rom/$ROM")" --save "$(pm "$out")" --frames "$n" $(cat "$C/roteiros/$rt") "$@" --gravar
}
for j in Red Blue; do
  l=$(echo "$j" | tr 'A-Z' 'a-z'); X=""; [ "$j" = Blue ] && X="--poke 5500:D164:B1 --poke 5500:D16B:B1"
  fp $j - "$O/${l}1.sav" red_criar.txt 5400 || exit 2
  fp $j "$O/${l}1.sav" "$O/${l}2.sav" ${l}_lab_salvar1.txt 19800 || exit 2
  fp $j "$O/${l}2.sav" "$O/${l}3.sav" red_lab_salvar2.txt 11300 || exit 2
  pos=$(fp $j "$O/${l}3.sav" "$O/${l}4.sav" gb1_atendente.txt 7700 $X --peek 6900:D35E:1 --peek 6900:D361:2)
  echo "$j diante da atendente: $pos" | tr '\n' ' '; echo
  echo "$pos" | grep -q "@D35E: 29" && echo "$pos" | grep -q "@D361: 03 0B" || { echo "FALHOU: $j não parou no Centro Pokémon (mapa 29) em Y=3, X=11"; exit 1; }
done
cp "$O/red4.sav" "$O/red.sav"; cp "$O/blue4.sav" "$O/blue.sav"
SOCK=$(pm "$PWD/$O/lk.sock")
SH=""; for q in 2600 2900 3100 3300 3500 3800 4350 5000 5400 6100 6950 7100 7400 7650; do SH="$SH --shot $q:@@/@.$q.ppm"; done
shots() { echo "$SH" | sed "s#@@/@#$OW/$1#g"; }
"Pokemon-Red/build/$BINR" "$ROMR" --headless --frames 7750 --link --link-sock "$SOCK" --save "$OW/red.sav" --config "$OW/red.cfg" $(cat "$C/roteiros/red_troca.txt") $(shots red) > "$O/red.log" 2>&1 &
PR=$!
sleep 2 # o Red abre o ponto de encontro primeiro e vira o "pai": quem chega antes decide o lado da mesa de cada um (o papel do roteiro de cada jogo)
"Pokemon-Blue/build/$BINB" "$ROMB" --headless --frames 7750 --link --link-sock "$SOCK" --save "$OW/blue.sav" --config "$OW/blue.cfg" $(cat "$C/roteiros/blue_troca.txt") $(shots blue) > "$O/blue.log" 2>&1 &
PB=$!
wait $PR; echo "Red: rc=$? ($(grep -c . "$O/red.log") linhas de log; $(grep 'link:' "$O/red.log" | head -1))"
wait $PB; echo "Blue: rc=$? ($(grep 'link:' "$O/blue.log" | head -1))"
b() { od -An -tx1 -j "$2" -N "$3" "$1" | tr -d ' \n'; }
ok=1
chk() { if [ "$2" = "$3" ]; then echo "  ok: $1 = $2"; else echo "  FALHOU: $1: $2, esperado $3"; ok=0; fi; }
echo "bytes dos saves gravados pelo jogo depois da troca:"
chk "Red: grupo (contagem, espécie, fim)"            "$(b "$O/red.sav" $((0x2F2C)) 3)"  01b1ff
chk "Blue: grupo (contagem, espécie, fim)"           "$(b "$O/blue.sav" $((0x2F2C)) 3)" 01b0ff
chk "Red: ID do treinador original do 1º = ID do Blue"  "$(b "$O/red.sav" $((0x2F40)) 2)"  "$(b "$O/blue.sav" $((0x2605)) 2)"
chk "Blue: ID do treinador original do 1º = ID do Red"  "$(b "$O/blue.sav" $((0x2F40)) 2)" "$(b "$O/red.sav" $((0x2605)) 2)"
chk "Red: nome do treinador original do 1º = nome do Blue" "$(b "$O/red.sav" $((0x303C)) 5)" "$(b "$O/blue.sav" $((0x2598)) 5)"
chk "Blue: nome do treinador original do 1º = nome do Red" "$(b "$O/blue.sav" $((0x303C)) 5)" "$(b "$O/red.sav" $((0x2598)) 5)"
echo "antes da troca (saves da atendente): Red $(b "$O/red4.sav" $((0x2F2C)) 3), Blue $(b "$O/blue4.sav" $((0x2F2C)) 3)"
[ $ok = 1 ] && { echo "TROCA CONFERIDA"; exit 0; } || { echo "TROCA NÃO CONFERIDA"; exit 1; }
