#!/bin/bash
# rast_all.sh [SEMENTES]: efeito raster do GBA. O programa de rastprog.h escreve ((linha*K) & M) | C em um registrador (ou memória) X ciclos depois do começo
# de cada linha; para cada alvo, varre X e imprime os X em que o mGBA e o nosso motor desenham imagens diferentes. Variáveis: OUT (executores), TMP (imagens),
# XS (lista de X). Os valores ficam dentro do domínio do registrador (bits que o gerador estático também usa): bits sem uso e mapas fora da VRAM dão diferenças
# que não têm a ver com o instante. Limiar 9 só onde há mistura (o nosso GBA mistura em 5 bits e o mGBA em 8: divergência de propósito; um nível de 5 bits vale 8,2 de 255 e o arredondamento chega a 9).
# RASPH_O=3: o programa começa na mesma fase da linha nos dois lados (a partida do harness do nosso motor está 3 ciclos adiante da do mGBA; o laço de espera tem período 7, então 10 também serve).
# Sem isso, a deriva de fase do laço faz o par divergir só na janela onde a escrita cai na fronteira do desenho (fase do quadro, não defeito).
export RASPH_O=${RASPH_O:-3}
H=$(cd "$(dirname "$0")/.." && pwd); B=${OUT:-$H/bin}; N=${1:-8}; T=${TMP:-$H/out}/rast; mkdir -p "$T"
# X de 0 a 1200: o laço do programa leva ~13 ciclos; acima de ~1220 o período passa de uma linha (1232) e o programa pula linhas (aliasing), então não se mede ali
XS=${XS:-"0 40 100 200 300 450 600 750 900 960 980 990 996 1000 1004 1006 1008 1010 1012 1014 1016 1020 1024 1030 1040 1060 1100 1150 1200"}
alvo() { # rótulo família endereço K M C palavra camadas limiar
  local label=$1 fam=$2 addr=$3 k=$4 m=$5 c=$6 word=$7 lay=$8 th=${9:-0} bad="" nx=0
  [ -n "${ONLY:-}" ] && ! echo "$label" | grep -q "$ONLY" && return
  for x in $XS; do
    local d="$T/$addr.$x"; rm -rf "$d"; mkdir -p "$d"
    PF_LAYERS=$lay RASWORD=$word RASA=$addr RASK=$k RASM=$m RASC=$c RASX=$x "$B/rast_mgba" "$B/idle.gba" "$fam" 1 "$N" "$d"
    PF_LAYERS=$lay RASWORD=$word RASA=$addr RASK=$k RASM=$m RASC=$c RASX=$x "$B/rast_ours" "$B/idle.gba" "$fam" 1 "$N" "$d"
    local r; r=$(python3 "$H/cmp.py" "$d" 1 "$N" "$th" | grep -o 'diferentes (>=0,1%) [0-9]*' | grep -o '[0-9]*$' | head -1); nx=$((nx+1)) # grep -o em vez de sed: no Windows o acento de "média" fazia o sed não casar a linha e todo X saía como divergente
    [ "${r:-0}" != 0 ] && bad="$bad $x($r)"
  done
  printf "%-46s fam %7d: %d valores de X, divergem %d:%s\n" "$label" "$fam" "$nx" "$([ -n "$bad" ] && echo $bad | wc -w || echo 0)" "$bad"
}
# fam: 1 texto, 2 afim, 4 bitmap, 8 sprites, 16 janelas, 32 mistura, 64 mosaico, 131072 só 10 sprites, 16384 modo 4
A=0xFFFFFFFF
alvo "BG0HOFS = linha*4" 1 04000010 4 $A 0 "" 1
alvo "BG0VOFS = linha*4" 1 04000012 4 $A 0 "" 1
alvo "BG0CNT: prioridade (linha&3), com BG1 ligado" 1 04000008 1 3 0x1D04 "" 3
alvo "BG0CNT: base do mapa (16 + linha&15)" 1 04000008 256 0x0F00 0x1004 "" 1
alvo "BG0CNT: base dos tiles (0 ou 1)" 1 04000008 4 4 0x1D00 "" 1
alvo "DISPCNT: camadas (linha&15), modo 0" 1 04000000 256 0x0F00 0 "" ""
alvo "DISPCNT: só o BG0 liga e desliga, BG1 sempre" 1 04000000 256 0x0100 0x0200 "" ""
alvo "DISPCNT: branco forçado alterna" 1 04000000 128 0x80 0x0100 "" ""
alvo "DISPCNT: janelas 0, 1 e de OBJ (bits 13 a 15)" 17 04000000 8192 0xE000 0x0100 "" ""
alvo "WIN0H = (linha, linha*2)" 17 04000040 513 0xFFFF 0 "" 1
alvo "WIN0V = (linha, linha*2)" 17 04000044 513 0xFFFF 0 "" 1
alvo "WININ" 17 04000048 4369 0x3F3F 0 "" 1
alvo "WINOUT" 17 0400004A 4369 0x3F3F 0 "" 1
alvo "BLDCNT (limiar 9)" 33 04000050 1057 0x3FFF 0 "" 1 9
alvo "BLDALPHA (limiar 9)" 33 04000052 1057 0x1F1F 0 "" 1 9
alvo "BLDY (limiar 9)" 33 04000054 1 0x1F 0 "" 1 9
alvo "MOSAIC" 65 0400004C 4369 0xFF 0 "" 1
alvo "paleta: cor 0 (pano de fundo)" 1 05000000 1057 0x7FFF 0 "" 1
alvo "paleta: cor 1" 1 05000002 1057 0x7FFF 0 "" 1
alvo "VRAM: dado de tile do BG0 (palavra)" 1 06000000 16843009 $A 0 1 1
alvo "VRAM: mapa do BG0 (palavra)" 1 06004000 3 $A 0 1 1
alvo "BG2PA (afim)" 2 04000020 7 $A 0 "" 4
alvo "BG2PB (afim)" 2 04000022 3 $A 0 "" 4
alvo "BG2PC (afim)" 2 04000024 5 $A 0 "" 4
alvo "BG2PD (afim)" 2 04000026 7 $A 0 "" 4
alvo "BG2X (afim, palavra)" 2 04000028 4096 $A 0 1 4
alvo "BG2Y (afim, palavra)" 2 0400002C 4096 $A 0 1 4
alvo "BG3X (afim, BG3 ligado, palavra)" 2 04000038 4096 $A 0 1 8
alvo "OAM: Y do objeto 0 (atributo 0)" 131080 07000000 1 0xFF 0 "" 0
alvo "OAM: X do objeto 0 (atributo 1)" 131080 07000002 1 0x1FF 0x4000 "" 0
alvo "modo 4: troca de página (DISPCNT bit 4)" 16388 04000000 16 0x10 0x0404 "" ""
# (21 a 22/10/2026, terceira revisão, segunda parte) os demais registradores de vídeo
alvo "BG1HOFS = linha*4" 1 04000014 4 $A 0 "" 2
alvo "BG1VOFS = linha*4" 1 04000016 4 $A 0 "" 2
alvo "BG2HOFS = linha*4 (texto)" 1 04000018 4 $A 0 "" 4
alvo "BG2VOFS = linha*4 (texto)" 1 0400001A 4 $A 0 "" 4
alvo "BG3HOFS = linha*4" 1 0400001C 4 $A 0 "" 8
alvo "BG3VOFS = linha*4" 1 0400001E 4 $A 0 "" 8
alvo "BG1CNT: base do mapa (16 + linha&15)" 1 0400000A 256 0x0F00 0x1004 "" 2
alvo "BG2CNT: base do mapa (16 + linha&15)" 1 0400000C 256 0x0F00 0x1004 "" 4
alvo "BG3CNT: base do mapa (16 + linha&15)" 1 0400000E 256 0x0F00 0x1004 "" 8
alvo "WIN1H = (linha, linha*2)" 17 04000042 513 0xFFFF 0 "" 1
alvo "WIN1V = (linha, linha*2)" 17 04000046 513 0xFFFF 0 "" 1
alvo "BG2CNT (afim): tamanho e repetição" 2 0400000C 1 0xC000 0x0004 "" 4
alvo "BG3Y (afim, palavra)" 2 0400003C 4096 $A 0 1 8
alvo "BG3PA (afim)" 2 04000030 7 $A 0 "" 8
alvo "BG3PB (afim)" 2 04000032 3 $A 0 "" 8
alvo "BG3PC (afim)" 2 04000034 5 $A 0 "" 8
alvo "BG3PD (afim)" 2 04000036 7 $A 0 "" 8
alvo "OAM: atributo 2 do objeto 0 (tile, prioridade, paleta)" 131080 07000004 1 0xFFFF 0 "" 0
alvo "OAM: parâmetro PA do grupo afim 0" 131336 07000006 8 $A 0 "" 0
alvo "BG0CNT: modo de cor e tamanho do mapa" 1 04000008 1 0xC080 0x1004 "" 1
alvo "paleta: cor 2" 1 05000004 1057 0x7FFF 0 "" 1
alvo "paleta de OBJ: cor 1" 131080 05000202 1057 0x7FFF 0 "" 0
