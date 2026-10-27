#!/bin/bash
# tcpu_run.sh CPU9 CODE BASE [THUMB] [SEMENTES] [-v]: roda o diferencial de TEMPO por instrução (melonDS contra o nosso motor com POKE_DS_TIMING) e mostra o resumo.
# CPU9 = 1 (ARM9) ou 0 (ARM7); CODE e BASE em hexa (região do código e da base dos dados); THUMB = 0, 1 ou 2 (ARM com endereços de todas as regiões).
# Variáveis: TCPU (pasta de tcpu_mel e tcpu_ours, ver build_tcpu.sh), IDLE (idle.nds), TW (pasta de trabalho), T_CTRL e T_CP15 (configuração do CP15 dos dois lados), CG_V5=1 (instruções do ARMv5).
D=$(cd "$(dirname "$0")" && pwd); TCPU=${TCPU:-./bin_tcpu}; IDLE=${IDLE:-./bin/idle.nds}; TW=${TW:-/tmp/tcpu_work}
C9=$1; CODE=$2; BASE=$3; T=${4:-0}; N=${5:-600}; W=$TW/${C9}_${CODE}_${BASE}_$T; mkdir -p $W; rm -f $W/*
T_CODE=$CODE T_BASE=$BASE $TCPU/tcpu_mel $IDLE $C9 $T 1 $N $W 24
T_TIMING=1 T_CODE=$CODE T_BASE=$BASE $TCPU/tcpu_ours $IDLE $C9 $T 1 $N $W 24
python3 $D/cmp_tcpu.py $W $N 24 ${6:-}
python3 $D/cls_tcpu.py $W $N 24 $T | grep -v "?c" | head -${7:-12}
