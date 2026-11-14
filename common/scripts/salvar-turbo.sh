#!/bin/sh
# Salvar o jogo pelo menu com o turbo ligado: o save que vai para o disco tem de ser o mesmo e estar inteiro, em qualquer velocidade.
# Para cada jogo, a mesma sequência de teclas (Continuar, Start, SAVE, confirmações; roteiros/salvar_<jogo>.txt) roda
#   - sem janela (a referência: o motor sozinho),
#   - no laço da janela de verdade (ritmo, som, gravação periódica e a de saída) a cada velocidade de VELOCIDADES (padrão "4 max"; COM_1X=1 acrescenta o 1x, que leva o tempo real do jogo),
#   e os saves têm de sair iguais byte a byte e passar nas somas de verificação do próprio jogo (validar_save.py).
# Jogos com relógio no cartucho (Gold): o save leva o rodapé do relógio (48 bytes) e dados que o jogo deriva da hora, que anda no tempo real: um save feito 40 s depois (1x) não é igual
# ao feito em 2 s (sem limite), seja qual for a velocidade. Neles o rodapé não entra na comparação, só o "sem limite" e os cortes (curtos, começando fora da virada do minuto) são
# comparados byte a byte, e 1x e 4x só têm de dar um save íntegro.
# Depois, CORTES: a janela fecha em vários quadros no meio do salvamento (como desligar o aparelho ali), sem janela e na janela sem limite, e os dois saves têm de ser iguais. Um corte no instante em que o jogo
# está gravando pode deixar um save inválido: isso é do jogo, igual no aparelho (o Game Boy tem uma cópia só), e o teste só exige que a janela turbo faça exatamente o que o motor sozinho faz.
# Uso: common/scripts/salvar-turbo.sh DESTINO   (precisa dos binários e das ROMs e de cópias dos saves em build/saves_usuario/; usa só DESTINO; JOGOS="Red Gold Emerald" restringe)
set -eu
cd "$(dirname "$0")/../.."
DEST="${1:?uso: common/scripts/salvar-turbo.sh DESTINO}"
mkdir -p "$DEST"; DEST="$(cd "$DEST" && pwd)"
if command -v cygpath >/dev/null 2>&1; then DESTJ="$(cygpath -m "$DEST")"; export MSYS2_ARG_CONV_EXCL='*'; else DESTJ="$DEST"; fi
PY="$(command -v python3 || command -v python)"
C=docs/analise-referencias-2026-10-18/cenas
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
VELOCIDADES="${VELOCIDADES:-4 max}"; [ -n "${COM_1X:-}" ] && VELOCIDADES="1 $VELOCIDADES"
CLK="2026-03-02T21:30"
rm -f "$DEST"/.falhas.*
# jogo | save em build/saves_usuario | tipo | quadros | primeiro e último quadro dos cortes | passo | bytes comparados (0 = o arquivo todo; no Gold, sem o rodapé do relógio)
JOGOS_TESTE="Red red gen1 3200 2140 2560 20 0
Gold gold gen2gs 2600 1700 2120 20 32768
Emerald emerald gen3 3200 2240 2760 20 0"
# com relógio no cartucho, a janela de cada comparação não pode cruzar a virada do minuto
alinha() { [ "$corpo" -eq 0 ] && return 0; while [ "$(date +%S | sed 's/^0//')" -gt 45 ]; do sleep 1; done; }
# iguais A B: os bytes que contam são iguais?
iguais() { if [ "$corpo" -eq 0 ]; then cmp -s "$1" "$2"; else cmp -s -n "$corpo" "$1" "$2"; fi; }
echo "$JOGOS_TESTE" | while read -r nome sv tipo q c0 c1 passo corpo; do
  if [ -n "${JOGOS:-}" ]; then case " $JOGOS " in *" $nome "*) ;; *) continue ;; esac; fi
  falhas=0
  d="games/Pokemon-$nome"; . "./$d/game.conf"
  rom="$d/rom/$ROM"
  if [ ! -x "$d/build/$BIN" ] && [ ! -x "$d/build/$BIN.exe" ]; then echo "$nome: sem binário, pulado" >&2; continue; fi
  if [ ! -f "$rom" ] || [ ! -f "build/saves_usuario/$sv.sav" ]; then echo "$nome: sem ROM ou sem a cópia do save, pulado" >&2; continue; fi
  rot="$(cat "$C/roteiros/salvar_$sv.txt")"
  printf 'volume=0\n' > "$DEST/$nome.cfg"
  cp "build/saves_usuario/$sv.sav" "$DEST/$nome.orig.sav"; cp "$DEST/$nome.orig.sav" "$DEST/$nome.ref.sav"
  alinha
  "$d/build/$BIN" "$rom" --headless --frames "$q" --save "$DESTJ/$nome.ref.sav" --config "$DESTJ/$nome.cfg" --clock "$CLK" $rot > /dev/null 2>&1
  if cmp -s "$DEST/$nome.ref.sav" "$DEST/$nome.orig.sav"; then echo "$nome: a sequência não salvou nada (save igual ao de partida)"; falhas=$((falhas + 1)); fi
  if "$PY" "$C/validar_save.py" "$tipo" "$DESTJ/$nome.ref.sav" > "$DEST/$nome.val" 2>&1; then ref_ok=íntegro; else ref_ok=CORROMPIDO; falhas=$((falhas + 1)); fi
  echo "$nome: a referência (sem janela) salvou e o save está $ref_ok"
  for v in $VELOCIDADES; do
    cp "$DEST/$nome.orig.sav" "$DEST/$nome.v$v.sav"
    alinha
    "$d/build/$BIN" "$rom" --speed "$v" --no-vsync --frames "$q" --save "$DESTJ/$nome.v$v.sav" --config "$DESTJ/$nome.cfg" --clock "$CLK" $rot > /dev/null 2>&1
    if [ "$corpo" -ne 0 ] && [ "$v" != max ]; then r="sem comparar com a referência (o relógio do cartucho anda no tempo real)"
    elif iguais "$DEST/$nome.ref.sav" "$DEST/$nome.v$v.sav"; then r="igual à referência"
    else r="DIFERENTE da referência"; falhas=$((falhas + 1)); fi
    if "$PY" "$C/validar_save.py" "$tipo" "$DESTJ/$nome.v$v.sav" > /dev/null 2>&1; then ok=íntegro; else ok=CORROMPIDO; falhas=$((falhas + 1)); fi
    [ "$v" = max ] && rot_v="sem limite" || rot_v="a ${v}x"
    echo "$nome: salvando $rot_v na janela, o save sai $r e $ok"
  done
  igs=0; total=0; validos=0
  for cut in $(seq "$c0" "$passo" "$c1"); do
    total=$((total + 1))
    cp "$DEST/$nome.orig.sav" "$DEST/$nome.ch.sav"; cp "$DEST/$nome.orig.sav" "$DEST/$nome.cj.sav"
    alinha
    "$d/build/$BIN" "$rom" --headless --frames "$cut" --save "$DESTJ/$nome.ch.sav" --config "$DESTJ/$nome.cfg" --clock "$CLK" $rot > /dev/null 2>&1
    "$d/build/$BIN" "$rom" --speed max --no-vsync --frames "$cut" --save "$DESTJ/$nome.cj.sav" --config "$DESTJ/$nome.cfg" --clock "$CLK" $rot > /dev/null 2>&1
    if iguais "$DEST/$nome.ch.sav" "$DEST/$nome.cj.sav"; then igs=$((igs + 1)); else echo "$nome: corte no quadro $cut: a janela sem limite gravou outra coisa que o motor sozinho"; falhas=$((falhas + 1)); fi
    if "$PY" "$C/validar_save.py" "$tipo" "$DESTJ/$nome.cj.sav" > /dev/null 2>&1; then validos=$((validos + 1)); fi
  done
  echo "$nome: $total cortes durante o salvamento (quadros $c0 a $c1): $igs iguais ao motor sozinho, $validos com o save íntegro"
  echo "$falhas" > "$DEST/.falhas.$nome"
done
soma=0; for f in "$DEST"/.falhas.*; do [ -f "$f" ] && soma=$((soma + $(cat "$f"))); done
rm -f "$DEST"/.falhas.*
if [ "$soma" -ne 0 ]; then echo "$soma problema(s)" >&2; exit 1; fi
echo "salvar com o turbo: todos os saves saíram iguais à referência e íntegros"
