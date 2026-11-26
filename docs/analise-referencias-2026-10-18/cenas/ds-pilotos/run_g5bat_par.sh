#!/usr/bin/env bash
# fluxo de pares de batalha da geração 5; uso: run_g5bat_par.sh ID_DO_FLUXO PAR [PAR ...]  -> anota em res/b5_lote.txt e termina com "FIM<ID>"
cd "$(dirname "$0")"
W="${DS_WORK:-$(cd ../../../.. && pwd)/build/tmp/ds-pilotos}"; mkdir -p "$W/res"
id="$1"; shift
unset ORACLE WLOG WEV AIRLOG ATE_MENU DBG_EXE_DIR NOLINK WATCH_SPEC POKE_FORCE7
for par in "$@"; do
  timeout 1800 python run_g5bat_all.py $par 2>&1 | grep "^BAT5\|ERRO" >> "$W/res/b5_lote.txt"
done
echo "FIM$id" >> "$W/res/b5_lote.txt"
