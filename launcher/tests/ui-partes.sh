#!/bin/sh
# O autoteste da interface em processos separados, ao mesmo tempo: cada parte (PKN_SELFTEST_PARTES, ver run_selftest) tem a sua pasta e a sua cópia dos jogos sintéticos, então uma não vê a outra.
# Uso: ui-partes.sh LAUNCHER PASTA SINTETICOS   (sai com 0 se todas passaram; imprime as falhas e a soma). Depois de criar uma parte em run_selftest, some-a a PARTES.
set -u
EXE=$1; D=$2; SYNTH=$3
PARTES=${PARTES:-"logica slot2,grupo,cabo,capsula ui transferir controle controle-tudo-1320 controle-tudo-1080 controle-tudo-en"}
rm -rf "$D"; mkdir -p "$D"
PKN_SELFTEST_PARTES=nenhuma "$EXE" --selftest "$D/0" > "$D/0.log" 2>&1 || { cat "$D/0.log"; exit 1; }   # o antivírus examina um executável novo na primeira abertura: que seja uma só, e antes das partes
i=0; pids=""
for p in $PARTES; do
  i=$((i + 1)); mkdir -p "$D/$i"; cp -r "$SYNTH" "$D/$i/sinteticos"
  PKN_SELFTEST_PARTES="$p" PKN_TRANSF_SYNTH="$D/$i/sinteticos" "$EXE" --selftest "$D/$i/r" > "$D/$i.log" 2>&1 &
  pids="$pids $!"
done
r=0; i=0; total=0
for pid in $pids; do
  i=$((i + 1)); wait "$pid"; rc=$?
  n=$(sed -n 's/^\([0-9][0-9]*\) verificações.*/\1/p' "$D/$i.log" | tail -1)
  [ "$rc" = 0 ] && [ "${n:-0}" -gt 0 ] || { r=1; echo "parte $i: rc=$rc"; }
  cat "$D/$i.log"; total=$((total + ${n:-0}))
done
echo "soma: $total verificações, $([ $r = 0 ] && echo "nenhuma parte falhou" || echo "HOUVE FALHA")"
exit $r
