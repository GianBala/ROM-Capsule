#!/usr/bin/env bash
# fluxo de pares da geração 5 (vários fluxos podem rodar ao mesmo tempo: cada par tem pasta e socket próprios; não mata executáveis pelo nome)
# uso: run_g5_par.sh ID_DO_FLUXO PAR [PAR ...]   -> anota em res/t5_lote.txt e termina com "FIM<ID>"
cd "$(dirname "$0")"
W="${DS_WORK:-$(cd ../../../.. && pwd)/build/tmp/ds-pilotos}"; mkdir -p "$W/res"
id="$1"; shift
unset ORACLE WLOG WEV AIRLOG ATE_MENU DBG_EXE_DIR NOLINK WATCH_SPEC
for par in "$@"; do
  timeout 1500 python run_g5trade_all.py $par 2>&1 | grep "^TROCA5\|ERRO" >> "$W/res/t5_lote.txt"
done
echo "FIM$id" >> "$W/res/t5_lote.txt"
