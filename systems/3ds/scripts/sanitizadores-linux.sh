#!/bin/sh
# O engine_test do 3DS sob os sanitizadores do GCC, só em Linux (no MinGW-w64 não há ASan nem TSan; o UBSan de lá tem o seu script, ubsan.sh).
# Uso: sh systems/3ds/scripts/sanitizadores-linux.sh asan|ubsan|tsan|thr
#   asan   AddressSanitizer + UBSan + LeakSanitizer (estouros de buffer, uso depois de liberar, comportamento indefinido e vazamentos)
#   ubsan  só o UBSan, em modo fatal
#   tsan   ThreadSanitizer com a rasterização em 4 threads de verdade (procura corridas de dados nas faixas de linhas)
#   thr    sem sanitizador, só com a rasterização em 4 threads de verdade: as mesmas verificações têm de passar como em série.
#          Também é o modo que roda o interpretador com os tratadores encadeados por chamada de cauda, como no jogo (os sanitizadores o desligam)
# Precisa de gcc com libasan, libubsan e libtsan (no Ubuntu vêm com o gcc). O TSan do GCC 13 recusa o mapeamento aleatório de endereços de kernels novos
# ("unexpected memory mapping"): o script roda esse modo com `setarch -R`, que desliga a randomização só para o processo e não precisa de root.
# Sem ROM de jogo: a parte das ROMs reais é pulada. Fica em build/3ds/engine_test_<modo> (ignorado pelo git).
set -eu
cd "$(dirname "$0")/../../.."
modo="${1:?uso: sh systems/3ds/scripts/sanitizadores-linux.sh asan|ubsan|tsan|thr}"
case "$modo" in
  asan) FL="-fsanitize=address,undefined -fno-sanitize-recover=undefined -fsanitize-recover=address" ;;
  ubsan) FL="-fsanitize=undefined -fno-sanitize-recover=undefined" ;;
  tsan) FL="-fsanitize=thread -pthread -DPN_THREAD_TEST" ;;
  thr) FL="-O2 -foptimize-sibling-calls -DN3DS_CAUDA -pthread -DPN_THREAD_TEST" ;;
  *) echo "modo desconhecido: $modo (asan, ubsan, tsan ou thr)" >&2; exit 2 ;;
esac
SRC="systems/3ds/tests/engine_test.c $(ls systems/3ds/src/*.c | grep -v -e '/main\.c$' -e '/hires_gl\.c$') common/src/compat.c common/src/clock.c"
mkdir -p build/3ds
out="build/3ds/engine_test_$modo"
# shellcheck disable=SC2086
cc -O1 -g -fno-var-tracking-assignments -std=gnu11 -Wall -Wextra -Wno-unused-parameter $FL -fno-omit-frame-pointer -Icommon/src -Isystems/3ds/src -Ibuild/gen/X -Igames/Pokemon-X $SRC -o "$out" -lm
# o ASan para no primeiro erro (código de saída diferente de 0); para listar todos de uma vez: ASAN_OPTIONS=detect_leaks=1:halt_on_error=0
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1}"
export TSAN_OPTIONS="${TSAN_OPTIONS:-halt_on_error=1}"
if [ "$modo" = tsan ] && command -v setarch >/dev/null 2>&1; then
  setarch "$(uname -m)" -R "./$out"
else
  "./$out"
fi
