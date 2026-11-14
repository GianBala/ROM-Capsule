#!/bin/sh
# Confere o --perfil auto nos jogos de Game Boy, Game Boy Color, Game Boy Advance e DS (um jogo de cada sistema; JOGOS="Red Gold" escolhe outros). Sem janela, mas com
# processos de verdade e vivos ao mesmo tempo: a trava do save (flock) só se prova assim. Para cada jogo, com o mesmo --save:
#   1. tudo livre: --perfil auto abre no perfil 1 (sem aviso de troca, e só a trava do perfil 1 aparece);
#   2. com o perfil 1 aberto, um segundo --perfil auto vai para o 2, um terceiro para o 3 e um quarto para o 4 (cada um pega a trava do save do seu perfil);
#   3. com os quatro abertos, um quinto --perfil auto é recusado (saída 1) e um --perfil 1 fixo também (saída 1, sem tentar outro perfil: a regra de sempre);
#   4. fechado o perfil 1, um novo --perfil auto volta para ele.
# Uso: common/scripts/perfil-auto.sh DESTINO   (precisa dos binários: make all-games; o padrão é um jogo de cada sistema de GB a DS: o 3DS só entra por JOGOS="Y", o motor é pesado; nunca toca nos saves reais: usa só DESTINO)
set -eu
cd "$(dirname "$0")/../.."
DEST="${1:?uso: common/scripts/perfil-auto.sh DESTINO}"
mkdir -p "$DEST"
DEST="$(cd "$DEST" && pwd)"
if command -v cygpath >/dev/null 2>&1; then DESTJ="$(cygpath -m "$DEST")"; export MSYS2_ARG_CONV_EXCL='*'; else DESTJ="$DEST"; fi
pids=""
soltar() { # encerra à força os jogos deixados rodando; sem isso eles continuariam até o último quadro
  for p in $pids; do kill -9 "$p" 2>/dev/null || true; wait "$p" 2>/dev/null || true; done
  pids=""
}
trap soltar EXIT
falhas=0; testados=0; vistos=""
for d in games/Pokemon-*/; do
  d="${d%/}"
  nome="${d#games/}"
  . "./$d/game.conf"
  if [ -n "${JOGOS:-}" ]; then case " $JOGOS " in *" ${nome#Pokemon-} "*) ;; *) continue ;; esac
  else case "$SYSTEM" in gb|gbc|gba|nds) ;; *) continue ;; esac; case " $vistos " in *" $SYSTEM "*) continue ;; esac; fi
  if [ ! -x "$d/build/$BIN" ] || [ ! -f "$d/rom/$ROM" ]; then echo "$d: sem binário ou sem ROM, pulado" >&2; continue; fi
  vistos="$vistos $SYSTEM"
  n="Perfil-${nome#Pokemon-}"
  rm -f "$DEST/$n".* "$DEST/$n"-perfil*
  bin="$d/build/$BIN"; rom="$d/rom/$ROM"
  trava() { if [ "$1" -eq 1 ]; then echo "$DEST/$n.sav.lock"; else echo "$DEST/$n-perfil$1.sav.lock"; fi; } # o arquivo de trava do save do perfil $1
  rodar() { # rodar LOG QUADROS ARGS...: em primeiro plano; o código de saída é o do jogo
    l="$1"; q="$2"; shift 2
    "$bin" "$rom" --headless --frames "$q" --save "$DESTJ/$n.sav" --config "$DESTJ/$n.cfg" --clock 2026-03-02T21:30 "$@" > "$DEST/$n.$l.log" 2>&1
  }
  prender() { # prender LOG PERFIL ARGS...: deixa o jogo rodando em segundo plano (pid em $pid) e espera ele pegar a trava do save do PERFIL; sai com 1 se ele morreu antes
    l="$1"; pf="$2"; shift 2
    "$bin" "$rom" --headless --frames 400000 --save "$DESTJ/$n.sav" --config "$DESTJ/$n.cfg" --clock 2026-03-02T21:30 "$@" > "$DEST/$n.$l.log" 2>&1 &
    pid=$!; pids="$pids $pid"
    t=0
    while [ ! -e "$(trava "$pf")" ] && [ "$t" -lt 150 ]; do
      kill -0 "$pid" 2>/dev/null || return 1
      sleep 0.1; t=$((t + 1))
    done
    sleep 0.5 # o arquivo aparece um instante antes do flock: dá tempo de a trava valer antes do próximo jogo abrir
    kill -0 "$pid" 2>/dev/null
  }
  erro() { echo "$d: $1 (veja $DEST/$n.*.log)" >&2; falhas=$((falhas + 1)); }
  ok=1
  # 1. tudo livre
  if rodar livre 5 --perfil auto && ! grep -q "usando o perfil" "$DEST/$n.livre.log" && [ -e "$(trava 1)" ] && [ ! -e "$(trava 2)" ]; then :
  else erro "com tudo livre, --perfil auto não ficou no perfil 1"; ok=0; fi
  rm -f "$(trava 1)"
  # 2. do 1 ao 4
  if [ "$ok" -eq 1 ]; then
    prender p1 1 --perfil 1 || { erro "o jogo do perfil 1 não abriu"; ok=0; }
  fi
  for k in 2 3 4; do
    [ "$ok" -eq 1 ] || break
    if ! prender "p$k" "$k" --perfil auto; then erro "o --perfil auto nº $k não abriu no perfil $k"; ok=0; break; fi
    if ! grep -q "perfil $((k - 1)) em uso; usando o perfil $k" "$DEST/$n.p$k.log"; then erro "o --perfil auto nº $k não avisou a troca para o perfil $k"; ok=0; fi
  done
  # 3. os quatro abertos
  if [ "$ok" -eq 1 ]; then
    p1pid="$(echo "$pids" | awk '{print $1}')"
    rodar cheio 5 --perfil auto && rc=0 || rc=$?
    if [ "$rc" -ne 1 ] || ! grep -q "os quatro perfis já estão em uso" "$DEST/$n.cheio.log"; then erro "com os quatro perfis abertos, --perfil auto devia ser recusado (saída $rc)"; ok=0; fi
    rodar fixo 5 --perfil 1 && rc=0 || rc=$?
    if [ "$rc" -ne 1 ] || grep -q "usando o perfil" "$DEST/$n.fixo.log"; then erro "--perfil 1 com o perfil 1 aberto devia ser recusado sem trocar de perfil (saída $rc)"; ok=0; fi
  fi
  # 4. liberado o perfil 1, o auto volta para ele
  if [ "$ok" -eq 1 ]; then
    kill -9 "$p1pid" 2>/dev/null || true; wait "$p1pid" 2>/dev/null || true
    sleep 0.5
    if ! rodar volta 5 --perfil auto || grep -q "usando o perfil" "$DEST/$n.volta.log"; then erro "com o perfil 1 liberado, --perfil auto devia voltar para ele"; ok=0; fi
  fi
  soltar
  if [ "$ok" -eq 1 ]; then testados=$((testados + 1)); echo "$d ($SYSTEM): auto 1 → 2 → 3 → 4, quinto e --perfil 1 fixo recusados, perfil 1 liberado volta ao 1"; fi
done
if [ "$testados" -eq 0 ] && [ "$falhas" -eq 0 ]; then echo "nenhum jogo testado" >&2; exit 1; fi
if [ "$falhas" -ne 0 ]; then echo "$falhas problema(s)" >&2; exit 1; fi
echo "$testados jogo(s): --perfil auto escolhe o primeiro perfil livre"
