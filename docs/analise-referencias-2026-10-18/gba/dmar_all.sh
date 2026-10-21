#!/bin/bash
# dmar_all.sh [SEMENTES]: efeito raster por DMA de HBlank (dmarast.h) no mGBA e no nosso motor; imprime os alvos em que as imagens divergem. Variáveis: OUT (executores), TMP (imagens).
# Mesma regra de limiar de rast_all.sh (9 só onde há mistura).
H=$(cd "$(dirname "$0")/.." && pwd); B=${OUT:-$H/bin}; N=${1:-8}; T=${TMP:-$H/out}/dmar; mkdir -p "$T"
alvo() { # rótulo família endereço K M C palavra unidades camadas limiar
  local label=$1 fam=$2 addr=$3 k=$4 m=$5 c=$6 word=$7 u=$8 lay=$9 th=${10:-0}
  local d="$T/$addr.$u"; rm -rf "$d"; mkdir -p "$d"
  PF_LAYERS=$lay RASDW=$word RASU=$u RASA=$addr RASK=$k RASM=$m RASC=$c "$B/dmar_mgba" "$B/idle.gba" "$fam" 1 "$N" "$d"
  PF_LAYERS=$lay RASDW=$word RASU=$u RASA=$addr RASK=$k RASM=$m RASC=$c "$B/dmar_ours" "$B/idle.gba" "$fam" 1 "$N" "$d"
  printf "%-46s fam %7d: " "$label" "$fam"; python3 "$H/cmp.py" "$d" 1 "$N" "$th" | sed 's/; piores.*//'
}
A=0xFFFFFFFF
alvo "BG0HOFS (meia-palavra)" 1 04000010 4 $A 0 "" 1 1
alvo "BG0VOFS (meia-palavra)" 1 04000012 4 $A 0 "" 1 1
alvo "BG0HOFS e BG0VOFS (palavra)" 1 04000010 4 $A 0 1 1 1
alvo "BG0CNT: prioridade, com BG1 ligado" 1 04000008 1 3 0x1D04 "" 1 3
alvo "DISPCNT: camadas" 1 04000000 256 0x0F00 0 "" 1 ""
alvo "WIN0H" 17 04000040 513 0xFFFF 0 "" 1 1
alvo "WIN0V" 17 04000044 513 0xFFFF 0 "" 1 1
alvo "WININ" 17 04000048 4369 0x3F3F 0 "" 1 1
alvo "BLDALPHA (limiar 9)" 33 04000052 1057 0x1F1F 0 "" 1 1 9
alvo "BLDCNT (limiar 9)" 33 04000050 1057 0x3FFF 0 "" 1 1 9
alvo "MOSAIC" 65 0400004C 4369 0xFF 0 "" 1 1
alvo "paleta: cor 0 (céu em degradê)" 1 05000000 1057 0x7FFF 0 "" 1 1
alvo "OAM: Y do objeto 0" 131080 07000000 1 0xFF 0 "" 1 0
alvo "BG2X e BG2Y (2 palavras)" 2 04000028 4096 0x0FFFFFFF 0 1 2 4
alvo "BG2PA..PD, X e Y (4 palavras, modo 7)" 2 04000020 0x1234 0x0FFFFFFF 0 1 4 4
alvo "BG2PA e PB (palavra)" 2 04000020 0x00070003 $A 0 1 1 4
alvo "BG2 modo 3: PA..Y (4 palavras)" 12292 04000020 0x1234 0x0FFFFFFF 0 1 4 4
