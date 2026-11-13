#!/bin/bash
# provas.sh FONTES_BASE : as quatro provas da mudança de desempenho do DS de 13/11/2026 (docs/desempenho-do-ds-2026-11-13.md). FONTES_BASE é uma cópia do systems/nds/src de ANTES da
# mudança (commit f79868c): git archive f79868c systems/nds | tar -x -C build/equiv-ds/base. O código NOVO é o systems/nds/src do working tree. Rode da raiz ou de qualquer lugar.
#   1) o guarda ((op >> 25) & 7) == 0 de arm_exec escolhe o mesmo ramo que a cadeia antiga nas 2^32 instruções, no ARM9 e no ARM7 (força bruta)
#   2) composite() devolve c1 para qualquer combinação quando (bldcnt & 0x3F3F) == 0
#   3) draw_text novo x antigo em milhões de linhas aleatórias
#   4) compose_line novo x antigo (com janela, 3D, objetos e mistura) em milhões de linhas aleatórias
# Cada prova sai com erro se achar uma diferença. TRIALS=N muda o tamanho dos testes aleatórios (padrão 20 milhões e 10 milhões).
set -u
cd "$(dirname "$0")/../../../.." || exit 2
BASE=${1:?uso: provas.sh FONTES_BASE}; NOVO=systems/nds/src
O=build/equiv-ds/provas; mkdir -p "$O"
GEN=$(ls -d build/gen/*/ 2>/dev/null | head -1); [ -n "$GEN" ] || { echo "falta build/gen/<Jogo>/game.h" >&2; exit 2; }
P=$(dirname "$0")
# a função e o bloco ANTIGOS, extraídos do código de antes (nada é copiado à mão)
awk '/^static void draw_text\(/{f=1} f{print} f&&/^}/{exit}' "$BASE/ppu.c" > "$O/old_text.inc"
awk '/camadas na ordem de desenho/{f=1} f{print} f&&/line\[x\] = composite\(/{g=1} g&&/^    }$/{exit}' "$BASE/ppu.c" > "$O/old_block.inc"
[ -s "$O/old_text.inc" ] && [ -s "$O/old_block.inc" ] || { echo "não achei draw_text/o bloco do compositor em $BASE/ppu.c" >&2; exit 2; }
INC="-I$NOVO -Icommon/src -I$GEN -I$O"
set -e
echo "== 1) decodificação do ARM (2^32 x 2 processadores)"; gcc -O2 -std=gnu11 -w "$P/prova_decode.c" -o "$O/prova_decode" && "$O/prova_decode"
echo "== 2) composite() sem alvo de mistura";                gcc -O2 -std=gnu11 -w $INC "$P/prova_composite.c" -o "$O/prova_composite" -lm && "$O/prova_composite"
echo "== 3) draw_text novo x antigo";                         gcc -O2 -std=gnu11 -w $INC "$P/fuzz_text.c" -o "$O/fuzz_text" -lm && "$O/fuzz_text" "${TRIALS:-20000000}"
echo "== 4) compose_line novo x antigo";                      gcc -O2 -std=gnu11 -w $INC "$P/fuzz_compose.c" -o "$O/fuzz_compose" -lm && "$O/fuzz_compose" "${TRIALS:-10000000}"
echo "TODAS AS PROVAS PASSARAM"
