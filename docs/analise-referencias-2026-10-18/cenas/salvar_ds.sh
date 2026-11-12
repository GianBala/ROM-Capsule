#!/bin/bash
# salvar_ds.sh JOGO ARQ_ENTRADAS QUADROS_CRIAR [QUADROS_CONTINUAR]  (Linux ou Windows/MSYS2; SCR = pasta com melon_ref/; PN = raiz do repositório)
# 1) nosso motor e o melonDS criam o save pelo menu do jogo com as MESMAS entradas (ARQ_ENTRADAS, só --press e --touch);
# 2) o save de cada um é continuado nas três combinações (nosso lê o nosso; melonDS lê o nosso; nosso lê o do melonDS) só com Start e A;
# 3) imprime a diferença de pixels dos quadros finais (A x B, A x C). Só cópias de save: nunca o save real.
# Serve a qualquer jogo de DS cujo roteiro de criação já foi calibrado (ver roteiros/white_criar.txt e calibrar.sh).
export MSYS2_ARG_CONV_EXCL='*'
pm() { if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
g=$1; IN=$2; NC=$3; NK=${4:-6000}
R=${PN:-$HOME/Documents/Code/Pokemon-Native}; S=${SCR:?SCR = pasta com melon_ref/}; F=$R/docs/analise-referencias-2026-10-18/cenas
. $R/Pokemon-$g/game.conf; ROMW=$(pm "$R/Pokemon-$g/rom/$ROM"); O=$S/sd_$g; rm -rf "${O:?}"; mkdir -p $O/c; OW=$(pm $O); CW=$OW/c
MREF=$S/melon_ref/mref_ds; [ -x "$MREF.exe" ] && MREF="$MREF.exe"
export SDL_VIDEODRIVER=dummy
CR=$(cat "$IN")
($R/Pokemon-$g/build/$BIN "$ROMW" --headless --frames $NC --save $OW/ours.sav --config $OW/ours.cfg $CR > $O/ours.log 2>&1; echo "$g nosso: rc=$?") &
($MREF "$ROMW" --frames $NC --save $OW/ref.sav $CR > $O/ref.log 2>&1; echo "$g melonDS: rc=$?") &
wait
cp $O/ours.sav $O/c/o_save.sav; cp $O/ours.sav $O/c/o_for_mel.sav; cp $O/ref.sav $O/c/m_save.sav
M=$(python3 "$(pm $F)/mash_ds.py" $NK); SH="--shot $((NK - 10)):@@_$((NK - 10)).ppm"
($R/Pokemon-$g/build/$BIN "$ROMW" --headless --frames $NK --save $CW/o_save.sav --config $CW/o.cfg $M ${SH//@@/$CW/A} > $O/c/A.log 2>&1; echo "A (nosso lê o nosso): rc=$?") &
($R/Pokemon-$g/build/$BIN "$ROMW" --headless --frames $NK --save $CW/m_save.sav --config $CW/o2.cfg $M ${SH//@@/$CW/C} > $O/c/C.log 2>&1; echo "C (nosso lê o do melonDS): rc=$?") &
($MREF "$ROMW" --frames $NK --save $CW/o_for_mel.sav $M ${SH//@@/$CW/B} > $O/c/B.log 2>&1; echo "B (melonDS lê o nosso): rc=$?") &
wait
python3 - "$CW" $((NK - 10)) <<'PY'
import sys
from PIL import Image
d, q = sys.argv[1], sys.argv[2]
im = {k: Image.open(f"{d}/{k}_{q}.ppm").convert("RGB") for k in "ABC"}
def diff(a, b):
    pa, pb = a.load(), b.load(); w, h = a.size
    return 100.0 * sum(1 for x in range(w) for y in range(h) if pa[x, y] != pb[x, y]) / (w * h)
print("A x B %.2f%%; A x C %.2f%%; B x C %.2f%% (quadro %s)" % (diff(im["A"], im["B"]), diff(im["A"], im["C"]), diff(im["B"], im["C"]), q))
PY
echo "As imagens estão em $O/c (A_, B_, C_) para olhar: o jogo tem de estar no ponto salvo nas três."
