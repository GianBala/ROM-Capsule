#!/bin/bash
# comparar.sh FONTES_BASE FONTES_NOVO [QUADROS] [FLAGS_BASE] [FLAGS_NOVO]
#   Prova que dois jeitos de compilar o motor do DS (duas pastas de código, ou o mesmo código com flags diferentes) produzem EXATAMENTE a mesma saída: roda as 9 ROMs de DS
#   (e a rockwrestler, se estiver em build/nds-tests) por QUADROS quadros (padrão 6000) com a mesma entrada determinística e o mesmo relógio, e compara, a cada 1000 quadros e no fim, o hash
#   das duas telas, do som e dos registradores das duas CPUs (dsdigest.c). Sai com 0 se os 10 resultados forem iguais.
#   Rode da raiz do repositório (ou de qualquer lugar: o script entra nela), com as ROMs em Pokemon-<Jogo>/rom/ e o build/gen/<Jogo>/game.h feito (make GAME=HeartGold build gera).
#   Para o ponto de partida use uma cópia do código antigo: git archive COMMIT systems/nds | tar -x -C build/equiv-ds/base
set -u
cd "$(dirname "$0")/../../.." || exit 2
BASE=${1:?uso: comparar.sh FONTES_BASE FONTES_NOVO [QUADROS] [FLAGS_BASE] [FLAGS_NOVO]}; NOVO=${2:?}; QUADROS=${3:-6000}; FB=${4:--O2}; FN=${5:--O2}
O=build/equiv-ds; mkdir -p "$O/res_base" "$O/res_novo"
GEN=$(ls -d build/gen/*/ 2>/dev/null | head -1); [ -n "$GEN" ] || { echo "falta build/gen/<Jogo>/game.h: rode make GAME=HeartGold build" >&2; exit 2; }
LIBS="-lm"; case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) LIBS="-lm -lws2_32";; esac
for v in base novo; do
  if [ $v = base ]; then SRC=$BASE; FL=$FB; else SRC=$NOVO; FL=$FN; fi
  gcc $FL -std=gnu11 -w -I"$SRC" -Icommon/src -I"$GEN" "$SRC"/bios.c "$SRC"/cart.c "$SRC"/cpu.c "$SRC"/gpu3d.c "$SRC"/mem.c "$SRC"/ppu.c "$SRC"/spu.c "$SRC"/sys.c "$SRC"/wifi.c \
    common/src/compat.c common/src/clock.c "$(dirname "$0")/dsdigest.c" -o "$O/dsdigest_$v" $LIBS || exit 2
done
LISTA=$O/lista.txt; : > "$LISTA"
for g in Diamond Pearl Platinum HeartGold SoulSilver Black White Black2 White2; do
  ( . "./Pokemon-$g/game.conf"; [ -f "Pokemon-$g/rom/$ROM" ] && echo "$g|Pokemon-$g/rom/$ROM" >> "$LISTA" )
done
[ -f build/nds-tests/rockwrestler.nds ] && echo "rockwrestler|build/nds-tests/rockwrestler.nds" >> "$LISTA"
rodar() { # v "jogo|rom"
  local v=$1 j=${2%%|*} r=${2#*|}
  "$O/dsdigest_$v" "$r" "$QUADROS" "$O/${v}_$j.sav" 1000 > "$O/res_$v/$j.txt" 2> "$O/res_$v/$j.err"
}
export -f rodar; export O QUADROS
for v in base novo; do
  xargs -a "$LISTA" -d '\n' -P 5 -I{} bash -c "rodar $v '{}'"
done
ok=0; ruim=0
while IFS='|' read -r j _; do
  if cmp -s "$O/res_base/$j.txt" "$O/res_novo/$j.txt" && [ -s "$O/res_novo/$j.txt" ]; then ok=$((ok + 1)); printf '%-13s IGUAL  %s\n' "$j" "$(tail -1 "$O/res_novo/$j.txt")"
  else ruim=$((ruim + 1)); echo "$j: DIFERENTE"; diff "$O/res_base/$j.txt" "$O/res_novo/$j.txt" | head -4; fi
done < "$LISTA"
echo "=== $ok iguais, $ruim com problema ==="
[ "$ruim" -eq 0 ]
