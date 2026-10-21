#!/bin/bash
# salvar_hgss.sh JOGO (HeartGold ou SoulSilver; SCR = pasta com melon_ref/): jogo novo (mash), sai do quarto, mãe, menu de toque, SAVE, YES; depois continua o save nas três combinações (nosso/nosso, melonDS/nosso, nosso/melonDS)
g=$1; R=${PN:-$HOME/Documents/Code/Pokemon-Native}; S=${SCR:?SCR = pasta com melon_ref/}; O=$S/sv_$g; F=$R/docs/analise-referencias-2026-10-18/cenas
. $R/Pokemon-$g/game.conf; ROMP="$R/Pokemon-$g/rom/$ROM"; rm -rf $O; mkdir -p $O/ref $O/c
PRE=$(python3 - <<'PY'
upto=6900; n=9000; out=[]
for f in range(200, n - 100, 45):
    if f < upto: out.append(f"--press {f}:{'start' if (f // 45) % 3 == 0 else 'a'}:4")
for f in range(230, n - 100, 110):
    if f < upto: out.append(f"--touch {f}:130:153:6")
print(" ".join(out))
PY
)
EXTRA="--press 7000:left:90 --press 7100:right:16 --press 7128:right:16 --press 7156:up:16 --press 7184:up:16 --press 7212:left:16"
for f in $(seq 7330 35 10300); do EXTRA="$EXTRA --press $f:a:4"; done
EXTRA="$EXTRA --touch 10400:122:72:15 --touch 10700:226:94:15"
for f in $(seq 10900 60 14900); do EXTRA="$EXTRA --press $f:a:4"; done
SH=""; for f in 9700 10300 10750 11800 12800 15000; do SH="$SH --shot $f:@@/q_$f.ppm"; done
(SDL_VIDEODRIVER=dummy $R/Pokemon-$g/build/$BIN "$ROMP" --headless --frames 15100 --save $O/ours.sav --config $O/ours.cfg $PRE $EXTRA ${SH//@@/$O} > $O/ours.log 2>&1; echo "$g nosso: rc=$?") &
($S/melon_ref/mref_ds "$ROMP" --frames 15100 --save $O/ref.sav $PRE $EXTRA ${SH//@@/$O/ref} > $O/ref.log 2>&1; echo "$g melonDS: rc=$?") &
wait
cp $O/ours.sav $O/c/o_save.sav; cp $O/ours.sav $O/c/o_for_mel.sav; cp $O/ref.sav $O/c/m_save.sav
M=$(python3 $F/mash_ds.py 6000); SH="--shot 5990:@@_5990.ppm"
(SDL_VIDEODRIVER=dummy $R/Pokemon-$g/build/$BIN "$ROMP" --headless --frames 6000 --save $O/c/o_save.sav --config $O/c/o.cfg $M ${SH//@@/$O/c/A} > $O/c/A.log 2>&1; echo "A rc=$?") &
(SDL_VIDEODRIVER=dummy $R/Pokemon-$g/build/$BIN "$ROMP" --headless --frames 6000 --save $O/c/m_save.sav --config $O/c/o2.cfg $M ${SH//@@/$O/c/C} > $O/c/C.log 2>&1; echo "C rc=$?") &
($S/melon_ref/mref_ds "$ROMP" --frames 6000 --save $O/c/o_for_mel.sav $M ${SH//@@/$O/c/B} > $O/c/B.log 2>&1; echo "B rc=$?") &
wait
sha256sum $O/ours.sav $O/ref.sav | cut -c1-16
