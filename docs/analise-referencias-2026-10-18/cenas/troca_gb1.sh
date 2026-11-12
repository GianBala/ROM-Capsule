#!/bin/bash
# troca_gb1.sh [Blue|Yellow] : a troca de Pokémon entre o Red e o Blue (padrão) ou entre o Red e o Yellow (Gen 1), JOGADA NA TELA, sem janela (MSYS2 no Windows ou Linux).
#   Rode da raiz do repositório, com os jogos compilados (Pokemon-Red/build/pokered, Pokemon-Blue/build/pokeblue, Pokemon-Yellow/build/pokeyellow; precisa de build/gen/Red e, no Yellow, build/gen/Yellow)
#   e com python3. O Red usa o motor do Game Boy e o Yellow o do Color (conectam pela geração gb1).
# 1) o frames_poke monta, pelos menus dos próprios jogos, um save de cada um parado diante da atendente do Cable Club de Viridian:
#    criar (red_criar), laboratório (red_lab_salvar1 / blue_lab_salvar1), segundo combate (red_lab_salvar2) e, daí, o voo até Viridian pelo
#    aviso do próprio jogo (D71A e o bit 3 de D732), o bit 5 de D74B (a Pokédex: sem ele a atendente diz "reserved for 2 friends...") e SAVE pelo
#    menu (gb1_atendente). No Blue o Charmander vira Squirtle (D164 e D16B) para a troca ficar visível. O Yellow só tem o quarto (yellow_criar_gbc):
#    recebe o primeiro Pokémon do Red como Squirtle com outro ID de treinador (implantar_grupo_gen1.py) e usa os endereços -1 (yellow_atendente).
# 2) os dois executáveis REAIS rodam sem janela com --link e um --link-sock comum (cópias dos saves), conversam com a atendente, salvam,
#    escolhem TRADE CENTER, vão à mesa (cada janela vira para a mesa; se o lado for o outro, volta andando), escolhem o próprio Pokémon, TRADE e
#    confirmam (gb1_troca, o mesmo para os dois: o lado da mesa depende de quem pede o cabo primeiro); as telas ficam em WORK (red.QUADRO.ppm, blue.QUADRO.ppm).
# 3) confere os bytes dos saves que o PRÓPRIO JOGO grava ao fim da troca: espécie (0x2F2D) e ID do treinador original (0x2F40) trocados; com o Blue, também o nome (0x303C).
# Só cópias: nunca o save real. Grava em WORK (padrão build/cenas/troca_gb1_OUTRO). Saída 0 se a troca foi conferida, 1 se não.
set -u
export MSYS2_ARG_CONV_EXCL='*'
OUTRO=${1:-Blue}; case "$OUTRO" in Blue|Yellow) ;; *) echo "uso: troca_gb1.sh [Blue|Yellow]"; exit 2;; esac
o=$(echo "$OUTRO" | tr 'A-Z' 'a-z')
pm() { if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
C=docs/analise-referencias-2026-10-18/cenas
O=${WORK:-build/cenas/troca_gb1_$o}; mkdir -p "$O"; rm -f "${O:?}"/*
OW=$(pm "$O")
LIBS="-lm"; case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) LIBS="-lm -lws2_32";; esac
COM="common/src/clock.c common/src/link.c common/src/compat.c"
cc -O2 -w -DFR_DMG -Isystems/gb/src -Icommon/src -Ibuild/gen/Red "$C/frames_poke.c" systems/gb/src/*.c $COM -Wl,--wrap=time -o "$O/frames_poke" $LIBS || exit 2
if [ "$OUTRO" = Yellow ]; then
  cc -O2 -w -Isystems/gbc/src -Icommon/src -Ibuild/gen/Yellow "$C/frames_poke.c" systems/gbc/src/*.c $COM -Wl,--wrap=time -o "$O/frames_poke_gbc" $LIBS || exit 2
fi
. Pokemon-Red/game.conf; BINR=$BIN; ROMR=$(pm "Pokemon-Red/rom/$ROM")
. "Pokemon-$OUTRO/game.conf"; BINO=$BIN; ROMO=$(pm "Pokemon-$OUTRO/rom/$ROM")
fp() { # JOGO ENTRADA|- SAIDA ROTEIRO QUADROS [extras]
  local j=$1 in=$2 out=$3 rt=$4 n=$5 fpb="$O/frames_poke"; shift 5
  [ "$j" = Yellow ] && fpb="$O/frames_poke_gbc"
  . "Pokemon-$j/game.conf"
  if [ "$in" = - ]; then rm -f "$out"; else cp "$in" "$out"; fi
  "$fpb" "$(pm "Pokemon-$j/rom/$ROM")" --save "$(pm "$out")" --frames "$n" $(cat "$C/roteiros/$rt") "$@" --gravar
}
chkpos() { # JOGO SAIDA_DO_PEEK
  echo "$1 diante da atendente: $2" | tr '\n' ' '; echo
  echo "$2" | grep -q "@D3[56]. *: 29" && echo "$2" | grep -q "@D36.: 03 0B" || { echo "FALHOU: $1 não parou no Centro Pokémon (mapa 29) em Y=3, X=11"; exit 1; }
}
# Red
fp Red - "$O/red1.sav" red_criar.txt 5400 || exit 2
fp Red "$O/red1.sav" "$O/red2.sav" red_lab_salvar1.txt 19800 || exit 2
fp Red "$O/red2.sav" "$O/red3.sav" red_lab_salvar2.txt 11300 || exit 2
pos=$(fp Red "$O/red3.sav" "$O/red4.sav" gb1_atendente.txt 7700 --peek 6900:D35E:1 --peek 6900:D361:2); chkpos Red "$pos"
# o outro jogo
if [ "$OUTRO" = Blue ]; then
  fp Blue - "$O/blue1.sav" red_criar.txt 5400 || exit 2
  fp Blue "$O/blue1.sav" "$O/blue2.sav" blue_lab_salvar1.txt 19800 || exit 2
  fp Blue "$O/blue2.sav" "$O/blue3.sav" red_lab_salvar2.txt 11300 || exit 2
  pos=$(fp Blue "$O/blue3.sav" "$O/blue4.sav" gb1_atendente.txt 7700 --poke 5500:D164:B1 --poke 5500:D16B:B1 --peek 6900:D35E:1 --peek 6900:D361:2); chkpos Blue "$pos"
else
  fp Yellow - "$O/yellow1.sav" yellow_criar_gbc.txt 5900 || exit 2
  IMP=$(python3 "$C/implantar_grupo_gen1.py" "$O/red4.sav" 2300 -1 --especie ${YESP:-B1} --id ${YID:-165F}) || exit 2
  pos=$(fp Yellow "$O/yellow1.sav" "$O/yellow4.sav" yellow_atendente.txt 7700 $IMP --peek 6900:D35D:1 --peek 6900:D360:2); chkpos Yellow "$pos"
fi
cp "$O/red4.sav" "$O/red.sav"; cp "$O/${o}4.sav" "$O/$o.sav"
SOCK=$(pm "$PWD/$O/lk.sock")
SH=""; for q in 2600 2900 3100 3300 3500 3800 4600 5250 5650 6350 7200 7350 7650 7900; do SH="$SH --shot $q:@@/@.$q.ppm"; done
shots() { echo "$SH" | sed "s#@@/@#$OW/$1#g"; }
"Pokemon-Red/build/$BINR" "$ROMR" --headless --frames 8000 --link --link-sock "$SOCK" --save "$OW/red.sav" --config "$OW/red.cfg" $(cat "$C/roteiros/gb1_troca.txt") $(shots red) > "$O/red.log" 2>&1 &
PR=$!
sleep 2 # o Red abre o ponto de encontro primeiro
"Pokemon-$OUTRO/build/$BINO" "$ROMO" --headless --frames 8000 --link --link-sock "$SOCK" --save "$OW/$o.sav" --config "$OW/$o.cfg" $(cat "$C/roteiros/gb1_troca.txt") $(shots $o) > "$O/$o.log" 2>&1 &
PO=$!
wait $PR; echo "Red: rc=$? ($(grep 'link:' "$O/red.log" | head -1))"
wait $PO; echo "$OUTRO: rc=$? ($(grep 'link:' "$O/$o.log" | head -1))"
b() { od -An -tx1 -j "$2" -N "$3" "$1" | tr -d ' \n'; }
ok=1
chk() { if [ "$2" = "$3" ]; then echo "  ok: $1 = $2"; else echo "  FALHOU: $1: $2, esperado $3"; ok=0; fi; }
echo "bytes dos saves gravados pelo jogo depois da troca:"
chk "Red: grupo (contagem, espécie, fim)"            "$(b "$O/red.sav" $((0x2F2C)) 3)"  01b1ff
chk "$OUTRO: grupo (contagem, espécie, fim)"         "$(b "$O/$o.sav" $((0x2F2C)) 3)" 01b0ff
chk "Red: ID do treinador original do 1º = o que o $OUTRO tinha"  "$(b "$O/red.sav" $((0x2F40)) 2)"  "$(b "$O/${o}4.sav" $((0x2F40)) 2)"
chk "$OUTRO: ID do treinador original do 1º = o que o Red tinha"  "$(b "$O/$o.sav" $((0x2F40)) 2)" "$(b "$O/red4.sav" $((0x2F40)) 2)"
if [ "$OUTRO" = Blue ]; then
  chk "Red: nome do treinador original do 1º = nome do Blue" "$(b "$O/red.sav" $((0x303C)) 5)" "$(b "$O/blue.sav" $((0x2598)) 5)"
  chk "Blue: nome do treinador original do 1º = nome do Red" "$(b "$O/blue.sav" $((0x303C)) 5)" "$(b "$O/red.sav" $((0x2598)) 5)"
fi
echo "antes da troca (saves da atendente): Red $(b "$O/red4.sav" $((0x2F2C)) 3), $OUTRO $(b "$O/${o}4.sav" $((0x2F2C)) 3)"
[ $ok = 1 ] && { echo "TROCA CONFERIDA"; exit 0; } || { echo "TROCA NÃO CONFERIDA"; exit 1; }
