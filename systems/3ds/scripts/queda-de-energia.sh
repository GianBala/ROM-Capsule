#!/bin/sh
# Teste de queda de energia do save do 3DS: o jogo roda de verdade e, a partir da N-ésima gravação do save, cada gravação fica parada no meio (--save-lento MS:N: o arquivo
# temporário já está no disco e a troca pelo save ainda não aconteceu). Nesse instante o processo é morto à força. O save que estava no disco (uma versão intermediária,
# gravada pelas N primeiras vezes) tem de continuar com o mesmo hash e carregar sem aviso de dano.
#
# Uso: sh systems/3ds/scripts/queda-de-energia.sh APP ROM [VEZES] [PASTA]
#   APP    qualquer binário de jogo de 3DS (o mesmo motor em todos)
#   ROM    a ROM descriptografada (.3ds)
#   VEZES  quantas quedas simular, cada uma depois de um número diferente de gravações (padrão 3)
#   PASTA  onde ficam o save e os logs (padrão build/3ds/queda)
# Sai com 0 se todas as quedas deixaram o save íntegro; com 1 se alguma corrompeu o save ou se o jogo não parou numa gravação (aí o teste não provou nada).
set -eu
cd "$(dirname "$0")/../../.."
APP="${1:?uso: sh systems/3ds/scripts/queda-de-energia.sh APP ROM [VEZES] [PASTA]}"
ROM="${2:?uso: sh systems/3ds/scripts/queda-de-energia.sh APP ROM [VEZES] [PASTA]}"
VEZES="${3:-3}"
PASTA="${4:-build/3ds/queda}"
mkdir -p "$PASTA"
PASTA="$(cd "$PASTA" && { pwd -W 2>/dev/null || pwd; })"
APP="$(cd "$(dirname "$APP")" && pwd)/$(basename "$APP")"
SAV="$PASTA/queda.sav"
rm -f "$PASTA"/*.log

falhas=0
for i in $(seq 1 "$VEZES"); do
  depois=$((2 + (i * 3) % 9)) # 5, 8, 2, 5...: cada queda pega o save num ponto diferente da criação (o X faz cerca de 10 gravações no boot)
  rm -f "$SAV" "$SAV.tmp" "$SAV.lock" "$SAV.orig"
  "$APP" "$ROM" --headless --frames 200000 --clock 2026-01-15T12:00 --save "$SAV" --save-lento "20000:$depois" --press 150:a:6 --press 250:a:6 > "$PASTA/queda$i.log" 2>&1 &
  pid=$!
  parado=0
  t=0
  while [ "$t" -lt 600 ]; do # até 120 s esperando o jogo ficar parado numa gravação: um .tmp que ainda existe 2 s depois não é uma gravação normal (essas levam milissegundos)
    if [ -f "$SAV.tmp" ]; then
      sleep 2
      if [ -f "$SAV.tmp" ]; then parado=1; break; fi
    fi
    kill -0 "$pid" 2>/dev/null || break
    sleep 0.2
    t=$((t + 1))
  done
  if [ "$parado" -ne 1 ]; then
    kill -9 "$pid" 2>/dev/null || taskkill //F //IM "$(basename "$APP")" > /dev/null 2>&1 || true
    wait "$pid" 2>/dev/null || true
    echo "queda $i: o jogo não ficou parado numa gravação depois de $depois gravações: o teste não provou nada (veja $PASTA/queda$i.log)" >&2
    falhas=$((falhas + 1)); continue
  fi
  if [ ! -s "$SAV" ]; then
    kill -9 "$pid" 2>/dev/null || taskkill //F //IM "$(basename "$APP")" > /dev/null 2>&1 || true
    wait "$pid" 2>/dev/null || true
    echo "queda $i: não havia save no disco antes da gravação parada" >&2
    falhas=$((falhas + 1)); continue
  fi
  antes="$(sha256sum "$SAV" | cut -d' ' -f1)"
  tam="$(wc -c < "$SAV")"
  # a "queda": morte à força, sem chance de fechar nada
  kill -9 "$pid" 2>/dev/null || taskkill //F //IM "$(basename "$APP")" > /dev/null 2>&1 || true
  wait "$pid" 2>/dev/null || true
  sleep 1
  depois_hash="$(sha256sum "$SAV" | cut -d' ' -f1)"
  if [ "$antes" != "$depois_hash" ]; then echo "queda $i: o save mudou apesar de a troca não ter acontecido" >&2; falhas=$((falhas + 1)); continue; fi
  rm -f "$SAV.orig" "$SAV.lock"
  "$APP" "$ROM" --headless --frames 5 --clock 2026-01-15T12:00 --save "$SAV" > "$PASTA/carga$i.log" 2>&1 || true
  if grep -q "danificado" "$PASTA/carga$i.log" || [ -e "$SAV.orig" ]; then echo "queda $i: o save carregou com aviso de dano (veja $PASTA/carga$i.log)" >&2; falhas=$((falhas + 1)); continue; fi
  echo "queda $i: ok (parada na gravação seguinte à de número $depois; o save de $tam bytes ficou intacto e carregou sem aviso; o .tmp pela metade ficou de lado)"
done
if [ "$falhas" -ne 0 ]; then echo "$falhas queda(s) com problema" >&2; exit 1; fi
echo "$VEZES queda(s) simulada(s): o save ficou íntegro em todas"
