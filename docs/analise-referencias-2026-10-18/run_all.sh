#!/bin/bash
# run_all.sh [SEMENTES]: roda todas as famílias de cada sistema (motor do projeto x referência) e imprime a tabela de diferenças.
H=$(cd "$(dirname "$0")" && pwd); B=${OUT:-$H/bin}; N=${1:-60}; T=${TMP:-$H/out}; mkdir -p "$T"
fam() { # sistema rotulo família  (executor_ref executor_nosso rom flags_cmp)
  local sys=$1 label=$2 fam=$3 ref=$4 ours=$5 rom=$6 d="$T/$1_$3"; rm -rf "$d"; mkdir -p "$d"
  "$B/$ref" "$B/$rom" "$fam" 1 "$N" "$d"; "$B/$ours" "$B/$rom" "$fam" 1 "$N" "$d"
  printf "%-4s %-46s fam %6d: " "$sys" "$label" "$fam"; python3 "$H/cmp.py" "$d" 1 "$N" | sed 's/; piores.*//'
}
# GBA (bits: 1 texto, 2 afim, 4 bitmap, 8 sprites, 16 janelas, 32 mistura, 64 mosaico, 256 sprites afins, 512 modo OBJ, 2048 256 cores,
#       4096 matriz identidade, 8192/16384/32768 modo 3/4/5, 65536 sem fundos, 131072 10 sprites, 262144 sem quebra 2D)
fam GBA "fundos de texto" 1 fuzz_mgba fuzz_ours idle.gba; fam GBA "fundos afins" 2 fuzz_mgba fuzz_ours idle.gba
fam GBA "texto + janelas" 16 fuzz_mgba fuzz_ours idle.gba; fam GBA "texto + mistura" 32 fuzz_mgba fuzz_ours idle.gba; fam GBA "texto + mosaico" 64 fuzz_mgba fuzz_ours idle.gba
fam GBA "modo 3, identidade" $((4+8192+4096)) fuzz_mgba fuzz_ours idle.gba; fam GBA "modo 3, matriz aleatória (G3)" $((4+8192)) fuzz_mgba fuzz_ours idle.gba
fam GBA "10 sprites sem quebra 2D" $((8+65536+131072+262144)) fuzz_mgba fuzz_ours idle.gba; fam GBA "10 sprites com quebra 2D" $((8+65536+131072)) fuzz_mgba fuzz_ours idle.gba
fam GBA "10 sprites 256 cores, sem quebra 2D" $((8+2048+65536+131072+262144)) fuzz_mgba fuzz_ours idle.gba
fam GBA "128 sprites (limite de ciclos)" $((8+65536+262144)) fuzz_mgba fuzz_ours idle.gba; fam GBA "modo 3 + 10 sprites (G1)" $((4+8192+4096+8+131072+262144)) fuzz_mgba fuzz_ours idle.gba
# Game Boy / Color (1 fundo, 2 janela, 4 sprites, 8 sprites 8x16, 16 CGB, 32 rolagem, 64 10 sprites)
fam GB "fundo + rolagem + janela" $((1+2+32)) fuzz_mgba_gb fuzz_ours_dmg idle_dmg.gb; fam GB "fundo + 10 sprites 8x8" $((1+4+64)) fuzz_mgba_gb fuzz_ours_dmg idle_dmg.gb
fam GB "fundo + 40 sprites" $((1+4)) fuzz_mgba_gb fuzz_ours_dmg idle_dmg.gb
fam GBC "fundo + rolagem + janela" $((16+1+2+32)) fuzz_mgba_gb fuzz_ours_cgb idle_cgb.gb; fam GBC "fundo + 10 sprites 8x16" $((16+1+4+8+64)) fuzz_mgba_gb fuzz_ours_cgb idle_cgb.gb
fam GBC "fundo + 40 sprites" $((16+1+4)) fuzz_mgba_gb fuzz_ours_cgb idle_cgb.gb
# DS 2D (1 texto, 2 afim, 4 estendido, 8 sprites, 16 janelas, 32 mistura, 64 mosaico, 128 brilho, 256 10 sprites, 512 sem fundos, 8192 sem quebra 2D)
for f in "1:texto" "2:afins" "4:estendidos e bitmap" "17:texto + janelas" "33:texto + mistura" "65:texto + mosaico" "129:texto + brilho principal" "$((8+256+512+8192)):10 sprites"; do
  fam DS2D "${f#*:}" "${f%%:*}" fuzz_ds2d_mel fuzz_ds2d_ours idle.nds; done
# DS 3D (base 8192 = ambos os lados; +256 = 3 polígonos; +1 textura, +2 alfa, +4 iluminação, +16 bordas, +32 névoa, +64 AA, +128 tiras)
for f in "8192:14 polígonos, cor de vértice" "8448:3 polígonos, cor de vértice" "8449:textura" "8450:translucidez" "8452:iluminação" "8464:bordas" "8480:névoa" "8512:anti-serrilhado" "8576:tiras"; do
  fam DS3D "${f#*:}" "${f%%:*}" fuzz_ds3d_mel fuzz_ds3d_ours idle.nds; done
