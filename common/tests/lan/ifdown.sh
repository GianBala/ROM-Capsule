#!/bin/bash
# ifdown.sh PASTA_BIN SCRIPT ITEM LADO... : duas máquinas de mentira; a interface do lado indicado cai por 8 s, uma vez por LADO (a, b), a cada 12 s
B=$1; S=$2; I=$3; shift 3; n=${I%%:*}; T=$(dirname "$(realpath "$0")"); cd "$RC_LAN_DIR"
ip netns add $n-a; ip netns add $n-b; ip link add va$$ type veth peer name vb$$; ip link set va$$ netns $n-a name v0; ip link set vb$$ netns $n-b name v0
for z in "a 1" "b 2"; do set -- $z "$@"; ip -n $n-$1 addr add 10.9.0.$2/24 dev v0; ip -n $n-$1 link set lo up; ip -n $n-$1 link set v0 up; shift 2; done
W=$RC_LAN_DIR/w-$n; rm -rf $W; mkdir -p $W
for j in $RC_LAN_DIR/$B/*.exe; do e=$(basename $j); cat > $W/$e <<Q
#!/bin/bash
case "\$2" in *a.sav) exec ip netns exec $n-a env PIL_IP=10.9.0.2 POKE_LAN_DIRECT=H:47000 $RC_LAN_DIR/$B/$e "\$@";; *) exec ip netns exec $n-b env PIL_IP=10.9.0.1 POKE_LAN_DIRECT=C:47000 $RC_LAN_DIR/$B/$e "\$@";; esac
Q
chmod +x $W/$e; done
( sleep 20; for l in "$@"; do ip -n $n-$l link set v0 down; sleep 8; ip -n $n-$l link set v0 up; sleep 12; done ) &
export PYTHONIOENCODING=utf-8
CBIN=w-$n python3 $T/$S.py $I; rm -rf "$W"; ip netns del $n-a; ip netns del $n-b
