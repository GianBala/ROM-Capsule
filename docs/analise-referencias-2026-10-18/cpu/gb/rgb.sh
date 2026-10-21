#!/bin/bash
# rgb.sh MODELO(dmg|cgb) S0 N PASSOS [REGIAO_HEX]: roda os dois e compara
cd $(dirname $0); M=$(echo $1 | tr a-z A-Z); rm -rf o_g; mkdir o_g
GB_REGION=$5 timeout 900 ./cpu_gb_mgba idle_$1.gb $M $2 $3 o_g $4; GB_REGION=$5 timeout 900 ./cpu_gb_ours_$1 idle_$1.gb $M $2 $3 o_g $4; python3 cmpgb.py o_g $2 $3 $4
