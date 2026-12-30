#!/bin/bash
# caos.sh PASTA_BIN SCRIPT ITEM SEMENTE : quedas e engasgos sorteados, sem parar, até o roteiro acabar
[ "$DENTRO" ] || exec unshare -n env DENTRO=1 bash "$0" "$@"
ip link set lo up; tc qdisc add dev lo root netem delay 1ms; cd "$RC_LAN_DIR"; T=$(dirname "$(realpath "$0")")
n=${3%%:*}; RANDOM=$4
pid() { pgrep -f "/exe .*$n/$1.sav|exe .*$n/$1.sav" | tail -n 1; }
( sleep 14; while :; do
    d=$((RANDOM%100)); s=$((5+RANDOM%115)); s=$((s/10)).$((s%10)); a=$(pid a); b=$(pid b)
    if [ $d -lt 35 ]; then q=perda; tc qdisc change dev lo root netem loss 100%; sleep $s; tc qdisc change dev lo root netem delay 1ms loss 0%
    elif [ $d -lt 55 ]; then q=inacessivel; ip link set lo down; sleep $s; ip link set lo up
    elif [ $d -lt 72 ]; then q=paraA; kill -STOP $a; sleep $s; kill -CONT $a
    elif [ $d -lt 89 ]; then q=paraB; kill -STOP $b; sleep $s; kill -CONT $b
    else q=osdois; kill -STOP $a; sleep 0.7; kill -STOP $b; sleep $s; kill -CONT $a; sleep 1.5; kill -CONT $b; fi
    echo "$(date +%T) $q $s" >> /tmp/caos-$n.txt; g=$((5+RANDOM%60)); sleep $((g/10)).$((g%10))
  done ) 2>/dev/null &
C=$!; rm -f /tmp/caos-$n.txt
export CBIN=$1 LAN=1 PYTHONIOENCODING=utf-8
python3 $T/$2.py $3; kill $C; echo "eventos: $(awk '{print $2}' /tmp/caos-$n.txt | sort | uniq -c | tr '\n' ' ')"
