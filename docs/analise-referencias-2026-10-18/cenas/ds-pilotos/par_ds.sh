#!/usr/bin/env bash
# F2.7 do plano: pares do DS em DOIS PROCESSOS REAIS com --link (o que o jogador faz com duas janelas, aqui sem janela de verdade e dirigido por um piloto).
# Uso: par_ds.sh TIPO ID PAR [PAR ...]      TIPO = troca4 | troca5 | batalha4 | batalha5 | irtroca | irbatalha | iramigo | irfeeling      PAR = JOGOA-JOGOB (ex.: Black-White)
# Os quatro últimos testam o menu de infravermelho (C-Gear > IR) da geração 5, sem passar pela Union Room (ir_par.py).
# Cada resultado vai para $DS_WORK/res/<TIPO>_lote.txt e a última linha é FIM<ID> (dá para esperar por ela). Vários fluxos podem rodar ao mesmo tempo:
# cada par tem pasta e socket próprios (use SUF=_x para repetir o mesmo par em paralelo). Nunca mata executáveis pelo nome.
# Variáveis úteis: POKE_DS_TIMING=1 (temporização do barramento), CLOCK=AAAA-MM-DDTHH:MM (relógio de partida; com o relógio fixo cada par é determinístico, então
# repetir a mesma combinação não é amostra nova), SAV_A / SAV_B (save de origem de cada lado), DS_WORK, DS_ROMS, DS_SAVES (ver dspaths.py).
cd "$(dirname "$0")"
W="${DS_WORK:-$(cd ../../../.. && pwd)/build/tmp/ds-pilotos}"; mkdir -p "$W/res"
tipo="$1"; id="$2"; shift 2 || { sed -n 2,9p "$0"; exit 2; }
unset ORACLE WLOG WEV AIRLOG ATE_MENU NOLINK WATCH_SPEC POKE_FORCE7 G5LOG G5SNAP G5VARRE
out="$W/res/${tipo}_lote.txt"
for par in "$@"; do
  case "$tipo" in
    troca4)   timeout 1100 python run_g4trade.py "$par" 2>&1 | grep "^TROCA4\|ERRO" >> "$out" ;;
    troca5)   timeout 1500 python run_g5trade_all.py "$par" 2>&1 | grep "^TROCA5\|ERRO" >> "$out" ;;
    batalha5) timeout 1800 python run_g5bat_all.py "$par" 2>&1 | grep "^BAT5\|ERRO" >> "$out" ;;
    batalha4) timeout 1100 python matriz_g4.py "$par" 2>&1 | grep "(entra) x\|ERRO" >> "$out" ;;
    irtroca)   timeout 900 python ir_par.py "${par%-*}" "${par#*-}" trade 2>&1 | grep "^IR5\|ERRO\|Traceback" >> "$out" ;;
    irbatalha) timeout 900 python ir_par.py "${par%-*}" "${par#*-}" battle 2>&1 | grep "^IR5\|ERRO\|Traceback" >> "$out" ;;
    iramigo)   timeout 900 python ir_par.py "${par%-*}" "${par#*-}" friend 2>&1 | grep "^IR5\|ERRO\|Traceback" >> "$out" ;;
    irfeeling) timeout 900 python ir_par.py "${par%-*}" "${par#*-}" feeling 2>&1 | grep "^IR5\|ERRO\|Traceback" >> "$out" ;;
    *) echo "tipo desconhecido: $tipo (troca4 | troca5 | batalha4 | batalha5 | irtroca | irbatalha | iramigo | irfeeling)" >&2; exit 2 ;;
  esac
done
echo "FIM$id" >> "$out"
