#!/usr/bin/env bash
# F0.7: custo do lockstep entre dois HeartGold sem janela. Uso: medir_lockstep.sh [quadros] [W1 W2 ...]
# Linha de base (sozinho) e um par para cada W. Os saves são CÓPIAS do save do usuário (o original nunca é aberto).
set -u
R="${REPO:-$(cd "$(dirname "$0")/../../.." && pwd)}"; cd "$R"
export PATH="${SDL2_PREFIX:-$R/build/tools/sdl2-mingw/SDL2-2.30.11/x86_64-w64-mingw32}/bin:$PATH"   # SDL2.dll
EXE="${EXE:-$R/games/Pokemon-HeartGold/build/pokeheartgold-ensaio.exe}"   # ou ...-ensaio-dslink.exe (ENSAIO=2 em build_ds_win.sh); POKE_ENSAIO_LAZY=1 liga a leitura preguiçosa
ROM="${DS_ROM_HG:?DS_ROM_HG = caminho (estilo Windows, com barras) da ROM do HeartGold}"
N=${1:-4000}; shift || true
WS=${*:-1024 2048 3072}
W=build/ds-work/lock; mkdir -p $W
ORIG="${DS_SAVE_HG:?DS_SAVE_HG = save do HeartGold a copiar}"
SOCK="$(cd $W && pwd -W 2>/dev/null || pwd)/ensaio.sock"
PRESS=$(python -c "
import sys
n=int(sys.argv[1])
print(' '.join('--press %d:%s:4' % (f, 'start' if (f//45)%3==0 else 'a') for f in range(200, n-100, 45)))" $N)
now() { date +%s%N; }
ms() { echo $(( ($(now) - $1) / 1000000 )); }
fresh() { rm -f $W/$1.sav $W/$1.sav.lock; cp "$ORIG" $W/$1.sav; }

echo "quadros=$N  (DS: 59,83 quadros/s => $(python -c "print(round($N/59.8261,1))") s de jogo)"
if [ "${SKIP_BASE:-0}" != 1 ]; then
fresh a; t0=$(now)
"$EXE" "$ROM" --headless --frames $N --save $W/a.sav --clock 2026-11-18T12:00 $PRESS 2>$W/base.err
b=$(ms $t0); echo "sozinho: ${b} ms  => $(python -c "print(round(($N/59.8261)/($b/1000.0),2))")x tempo real (inclui carga da ROM)"
fi

for Wn in $WS; do
  rm -f $W/ensaio.sock; fresh a; fresh b
  ( t0=$(now); "$EXE" "$ROM" --headless --frames $N --save $W/a.sav --clock 2026-11-18T12:00 --link-ensaio $Wn --link-sock "$SOCK" $PRESS 2>$W/pa_$Wn.err; echo $(ms $t0) > $W/pa_$Wn.ms ) &
  ( t0=$(now); "$EXE" "$ROM" --headless --frames $N --save $W/b.sav --clock 2026-11-18T12:00 --link-ensaio $Wn --link-sock "$SOCK" $PRESS 2>$W/pb_$Wn.err; echo $(ms $t0) > $W/pb_$Wn.ms ) &
  wait
  echo "--- par com W=$Wn:  processo A $(cat $W/pa_$Wn.ms) ms, processo B $(cat $W/pb_$Wn.ms) ms"
  grep -h "^ensaio" $W/pa_$Wn.err $W/pb_$Wn.err | sed 's/^/    /'
done
