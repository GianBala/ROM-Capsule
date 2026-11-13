#!/bin/bash
# gam_win.sh: a bateria Gambatte (gam.sh) no Windows (MSYS2 MINGW64). Diferenças para o gam.sh: inclui compat.c e o Winsock, usa o pnport.h do build.sh
# (PN_TMP e setenv) e uma pasta de trabalho relativa (GBTMP), porque o Python do MINGW64 não entende caminhos /tmp nem /e/...; o runsuite.py roda as ROMs
# em lotes (a linha de comando do Windows tem 32 mil caracteres).
# Variáveis: GBW = pasta de trabalho com suites/gambatte (as ROMs, GPLv2, NUNCA no repositório; vêm do zip game-boy-test-roms em build/) e o executor
# shot_mgba.exe (compilado como em ../build.sh); PN = o projeto; PNH = "-include <pnport.h>" (o pnport.h que ../../../build.sh gera); EXTRA = definições -D.
# Resultado esperado em 11/11/2026 (depois das correções N5-17 a N5-19): Color 1.455 acertos (mGBA 1.360; eram 1.435 antes da latência de escrita em LYC, HDMA5 e STAT, de 12/11, e 1.449 antes da tabela de SCX & 7 do fim do desenho, de 13/11) e Game Boy original 826 (mGBA 738); 38 resultados só o mGBA passa.
# (Em 6/11/2026, antes delas: Color 1.404, original 790 e 40 resultados só do mGBA.)
GBW=${GBW:?defina GBW}; PN=${PN:?defina PN}; PNH=${PNH:?defina PNH}
T=$PN/docs/analise-referencias-2026-10-18/cpu/gb; cd "$GBW" || exit 1
export GBTMP=${GBTMP:-gbs_tmp}
cc -O2 -w $PNH $EXTRA -I$PN/systems/gb/src -I$PN/common/src -I$PN/build/gen/Red -I$T $T/shot_ours.c $PN/systems/gb/src/*.c $PN/common/src/{clock,link,compat}.c -o shot_ours_dmg -lm -lws2_32 || exit 1
cc -O2 -w $PNH $EXTRA -I$PN/systems/gbc/src -I$PN/common/src -I$PN/build/gen/Gold -I$T $T/shot_ours.c $PN/systems/gbc/src/*.c $PN/common/src/{clock,link,compat}.c -o shot_ours_cgb -lm -lws2_32 || exit 1
python $T/runsuite.py > run.log 2>&1 && python $T/anasuite.py > ana.log 2>&1
grep -E "^\('(dmg|cgb)'" ana.log | sort -u
