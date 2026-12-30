#!/bin/bash
# trava.sh PASTA_BIN SCRIPT ITEM LADO DURACAO INTERVALO VEZES : congela o processo de um dos lados (o computador que engasga)
[ "$DENTRO" ] || exec unshare -n env DENTRO=1 bash "$0" "$@"
ip link set lo up; tc qdisc add dev lo root netem delay 1ms; cd "$RC_LAN_DIR"; T=$(dirname "$(realpath "$0")")
n=${3%%:*}
( for k in $(seq $7); do sleep $6; for p in $(ls /proc | grep -E '^[0-9]+$'); do tr '\0' ' ' < /proc/$p/cmdline 2>/dev/null | grep -q "^[^ ]*exe .*/$n/$4.sav" && P=$p; done; kill -STOP $P; sleep $5; kill -CONT $P; done ) &
export CBIN=$1 LAN=1 PYTHONIOENCODING=utf-8
python3 $T/$2.py $3
