#!/bin/bash
# continuar_ds.sh JOGO PASTA_COM_SAVES(o_save.sav, m_save.sav) FRAMES: continua nas 3 combinações com só A e Start (sem toque); capturas finais em PASTA/E_<combinação>_<quadro>.ppm
g=$1; D=$2; N=${3:-6000}; R=${PN:-$HOME/Documents/Code/Pokemon-Native}; S=${SCR:?SCR = pasta com melon_ref/}
. $R/Pokemon-$g/game.conf; ROMP="$R/Pokemon-$g/rom/$ROM"
M=$(python3 - $N <<'PY'
import sys
n=int(sys.argv[1]); print(" ".join(f"--press {f}:{'start' if (f // 45) % 3 == 0 else 'a'}:4" for f in range(200, n - 100, 45)))
PY
)
cp $D/o_save.sav $D/e_a.sav; cp $D/o_save.sav $D/e_b.sav; cp $D/m_save.sav $D/e_c.sav
SH=""; for f in 2500 3500 4500 $((N-10)); do SH="$SH --shot $f:@@_$f.ppm"; done
(SDL_VIDEODRIVER=dummy $R/Pokemon-$g/build/$BIN "$ROMP" --headless --frames $N --save $D/e_a.sav --config $D/e1.cfg $M ${SH//@@/$D/E_A} > /dev/null 2>&1) &
($S/melon_ref/mref_ds "$ROMP" --frames $N --save $D/e_b.sav $M ${SH//@@/$D/E_B} > /dev/null 2>&1) &
(SDL_VIDEODRIVER=dummy $R/Pokemon-$g/build/$BIN "$ROMP" --headless --frames $N --save $D/e_c.sav --config $D/e2.cfg $M ${SH//@@/$D/E_C} > /dev/null 2>&1) &
wait
