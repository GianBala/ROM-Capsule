#!/bin/sh
# Cobertura de linhas e de ramos de cada módulo do motor do 3DS, medida pelo engine_test com o gcov (sem o main.c, que depende do SDL, e sem as ROMs de jogo).
#
#   sh systems/3ds/scripts/cobertura.sh
#
# Os .inc aparecem em linhas próprias; pica_rast.inc e pica_sh8.inc, duas vezes (compilados para SSE2 e para AVX2). Os arquivos de trabalho ficam em build/3ds/cobertura/. Os ramos do arm11.c aparecem baixos porque as tabelas de decodificação são macros que o gcov conta uma
# vez por instrução; as linhas são a medida que vale.
set -e
cd "$(dirname "$0")/../../.."
CC=${CC:-gcc}
OUT=build/3ds/cobertura
rm -rf "$OUT"
mkdir -p "$OUT"
[ -f build/gen/X/game.h ] || make -s GAME=X build/gen/X/game.h
SRCS=$(ls systems/3ds/src/*.c | grep -v -e '/main.c' -e '/hires_gl.c')
$CC -O0 -g --coverage -std=gnu11 -w -Icommon/src -Isystems/3ds/src -Ibuild/gen/X -Igames/Pokemon-X systems/3ds/tests/engine_test.c $SRCS common/src/compat.c common/src/clock.c -o "$OUT/engine_test_cov" -lm
"$PWD/$OUT/engine_test_cov" > "$OUT/saida.txt" 2>&1 || { tail -3 "$OUT/saida.txt"; echo "o engine_test falhou: a cobertura não vale"; exit 1; }
tail -1 "$OUT/saida.txt"
cd "$OUT"
printf '%-20s %16s %16s\n' arquivo linhas ramos
for g in engine_test_cov-*.gcno; do
  m=${g#engine_test_cov-}; m=${m%.gcno}
  [ "$m" = engine_test ] && continue
  gcov -b -o . "$g" 2>/dev/null | awk '
    /^File / { on = 0; if (match($0, /systems\/3ds\/src\/[a-z0-9_]+\.(c|inc)/)) { m = substr($0, RSTART + 16, RLENGTH - 16); on = 1 } next }
    on && /^Lines executed/ { split($2, a, ":"); l = a[2] " de " $4 }
    on && /^Branches executed/ { split($2, b, ":"); r = b[2] " de " $4 }
    on && /^Taken at least once/ { printf "%-20s %16s %16s\n", m, l, r; on = 0 }'
done | sort
