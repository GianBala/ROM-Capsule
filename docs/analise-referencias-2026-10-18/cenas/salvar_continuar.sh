#!/bin/bash
# salvar_continuar.sh JOGO SIS ARQ_CRIAR QUADROS_CRIAR ARQ_CONTINUAR QUADROS_CONTINUAR "QUADROS DAS CAPTURAS"
#   SIS: gb | gbc | gba (Game Boy original, Color, GBA). Rode da raiz do repositório, com o jogo compilado (make all-games).
# 1) cada motor cria o save pelo menu do jogo com o MESMO roteiro (nosso e mGBA);
# 2) cada save é continuado nas duas combinações (nosso lê o nosso e o do mGBA);
# 3) compara a tela do nosso jogo com o mGBA lendo o mesmo save (melhor quadro numa janela de ±120, GBA ±150).
# JANELA=0 compara o quadro EXATO (e o --dump grava o quadro exato do mGBA); a janela padrão (120, GBA 150) esconde diferenças de poucos quadros.
# Precisa de SCR (a pasta com ref/mref ou ref/mref.exe) e grava em WORK (padrão build/cenas/JOGO). Só cópias: nunca o save real.
# Windows (MSYS2): os caminhos que vão para executáveis nativos passam por cygpath -m e MSYS2_ARG_CONV_EXCL='*'.
set -u
export MSYS2_ARG_CONV_EXCL='*'
pm() { if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
G=$1; S=$2; CR=$(cat "$3"); NCR=$4; CO=$(cat "$5"); NCO=$6; SHOTS=$7
: "${SCR:?aponte SCR para a pasta com ref/mref}"
MREF="$SCR/ref/mref"; [ -x "$MREF.exe" ] && MREF="$MREF.exe"
O=${WORK:-build/cenas}/$G; mkdir -p "$O"; rm -f "${O:?}"/*
OW=$(pm "$O"); . "Pokemon-$G/game.conf"; ROMP="Pokemon-$G/rom/$ROM"
DM=""; [ "$S" = gb ] && DM="--dmg"; WIN=${JANELA:-120}; [ "$S" = gba ] && WIN=${JANELA:-150}
export POKE_DMG_GRAY=1
# 1) criar
timeout 900 "Pokemon-$G/build/$BIN" "$ROMP" --headless --frames "$NCR" --save "$OW/ours.sav" --config "$OW/o.cfg" $CR > "$O/o_create.log" 2>&1; echo "criar (nosso): rc=$?"
timeout 900 "$MREF" "$ROMP" $DM --save "$OW/ref.sav" --frames "$NCR" $CR > "$O/r_create.log" 2>&1; echo "criar (referência): rc=$?"
python3 - "$OW" <<'PY'
import sys
d = sys.argv[1]; a = open(d + '/ours.sav', 'rb').read(); b = open(d + '/ref.sav', 'rb').read()
print(f"save nosso: {len(a)} bytes, {sum(1 for x in a if x)} não zero; save do mGBA: {len(b)} bytes, {sum(1 for x in b if x)} não zero; "
      f"bytes diferentes (no tamanho comum): {sum(1 for x, y in zip(a, b) if x != y)}")
PY
# 2) continuar nas combinações
for sv in ours ref; do
  cp "$O/$sv.sav" "$O/cont_$sv.sav"; SHN=""; CMN=""
  for q in $SHOTS; do SHN="$SHN --shot $q:$OW/ours_on_$sv.$q.ppm"; CMN="$CMN --cmp $q:$OW/ours_on_$sv.$q.ppm"; done
  timeout 600 "Pokemon-$G/build/$BIN" "$ROMP" --headless --frames "$NCO" --save "$OW/cont_$sv.sav" --config "$OW/o2.cfg" $CO $SHN > "$O/o_cont_$sv.log" 2>&1
  cp "$O/$sv.sav" "$O/refcont_$sv.sav"
  echo "nosso lendo o save $( [ $sv = ours ] && echo NOSSO || echo do mGBA ) x mGBA lendo o mesmo save:"
  timeout 600 "$MREF" "$ROMP" $DM --save "$OW/refcont_$sv.sav" --frames "$NCO" --win $WIN $CO $CMN --dump "$OW" 2>&1 | grep -E '^quadro' | sed 's/(melhor deslocamento \([+-]*[0-9]*\), diferença média \([0-9.]*\))/(\1; média \2)/'
done
echo "(o mref só compara o quadro F se F + janela < QUADROS_CONTINUAR)"
