#!/bin/sh
# Roda o engine_test do 3DS com o UBSan (comportamento indefinido): estouro de inteiro, deslocamento inválido, desalinhamento, índice fora do vetor,
# ponteiro nulo, divisão por zero e conversão de float fora da faixa (NaN e infinito são indefinidos em C). Sai com erro na primeira ocorrência.
#
#   sh systems/3ds/scripts/ubsan.sh            # compila e roda o engine_test
#
# Com a biblioteca do UBSan (Linux, MSYS2 com clang) o programa relata o arquivo e a linha. Sem ela (o GCC do MinGW-w64 não traz o libubsan),
# o script compila em modo armadilha (-fsanitize-undefined-trap-on-error): a execução para no ponto do erro e o filtro de systems/3ds/scripts/trapinfo.c
# imprime o endereço, que o addr2line traduz. O ASan não existe no MinGW-w64; no Linux basta trocar SAN por -fsanitize=address.
set -e
cd "$(dirname "$0")/../../.."
CC=${CC:-gcc}
SAN=${SAN:--fsanitize=undefined -fsanitize=float-cast-overflow -fsanitize=bounds-strict -fsanitize=float-divide-by-zero}
OUT=build/3ds/engine_test_ubsan
SRCS=$(ls systems/3ds/src/*.c | grep -v -e '/main.c' -e '/hires_gl.c')
mkdir -p build/3ds
[ -f build/gen/X/game.h ] || make -s GAME=X build/gen/X/game.h
compila() {
  $CC -O1 -g -std=gnu11 -Wall -Wextra -Wno-unused-parameter $SAN "$@" -Icommon/src -Isystems/3ds/src -Ibuild/gen/X -Igames/Pokemon-X \
    systems/3ds/tests/engine_test.c $SRCS common/src/compat.c common/src/clock.c -o "$OUT" -lm
}
if compila -fno-sanitize-recover=undefined 2>/dev/null; then
  echo "UBSan com a biblioteca"
  "./$OUT"
else
  echo "UBSan sem a biblioteca: modo armadilha"
  compila -fsanitize-undefined-trap-on-error -Wl,--disable-dynamicbase systems/3ds/scripts/trapinfo.c
  [ -f "$OUT.exe" ] && OUT="$OUT.exe" # no Windows o executável ganha a extensão
  SAIDA=$("./$OUT" 2>&1) && rc=0 || rc=$?
  echo "$SAIDA" | tail -4
  END=$(echo "$SAIDA" | sed -n 's/.*excecao [0-9A-Fa-f]* em 0*\([0-9a-f]*\) .*/\1/p' | head -1)
  [ -n "$END" ] && addr2line -e "$OUT" -f -i "0x$END" | head -8
  exit $rc
fi
