#!/usr/bin/env bash
# fluxo de pares da geração 4 (pode rodar junto com outros: não mata executáveis pelo nome); uso: run_g4_par.sh ID PAR [PAR ...] -> res/t4_lote.txt, termina com FIM<ID>
cd "$(dirname "$0")"
W="${DS_WORK:-$(cd ../../../.. && pwd)/build/tmp/ds-pilotos}"; mkdir -p "$W/res"
id="$1"; shift
unset ORACLE WLOG WEV AIRLOG ATE_MENU DBG_EXE_DIR NOLINK WATCH_SPEC
for par in "$@"; do
  timeout 1100 python run_g4trade.py $par 2>&1 | grep "^TROCA4\|ERRO" >> "$W/res/t4_lote.txt"
done
echo "FIM$id" >> "$W/res/t4_lote.txt"
