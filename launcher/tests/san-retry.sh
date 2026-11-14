#!/bin/sh
# Roda um programa sanitizado (ASan/UBSan). O ASan do GCC 9 (Ubuntu 20.04, o contêiner de build) às vezes trava NA PARTIDA com o ASLR de 32 bits dos kernels novos
# (o WSL2, por exemplo): o mapa de memória sorteado colide com o da "sombra" do ASan e o processo cai num segfault dentro do próprio ASan. Não é defeito do código
# (foi corrigido no GCC 11 e no LLVM 12): com outro sorteio, passa. Por isso handle_segv=0: o segfault mata o processo na hora (em vez de um laço infinito de
# "AddressSanitizer:DEADLYSIGNAL") e a nova tentativa é imediata. Os erros de memória de verdade (estouro de buffer, uso depois do free, vazamento...) são achados pela
# instrumentação, não por esse tratador, e continuam sendo relatados; um segfault que se repete nas 6 tentativas também é relatado. Limite de tempo e de tamanho da saída.
# Uso: san-retry.sh COMANDO [ARGUMENTOS...]
out="$(mktemp)"
export ASAN_OPTIONS="${ASAN_OPTIONS:+$ASAN_OPTIONS:}handle_segv=0"
for t in 1 2 3 4 5 6; do
  ( ulimit -f 20000; timeout 900 "$@" > "$out" 2>&1 )
  rc=$?
  if [ "$rc" -ne 0 ] && { grep -a -q 'DEADLYSIGNAL' "$out" || [ "$rc" -eq 139 ]; } && [ "$t" -lt 6 ]; then
    echo "(o ASan travou na partida, sorteio de memória ruim: tentando de novo, $t de 5)" >&2
    continue
  fi
  head -c 60000 "$out"
  rm -f "$out"
  exit "$rc"
done
