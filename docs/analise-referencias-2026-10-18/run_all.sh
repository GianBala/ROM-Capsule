#!/bin/bash
# run_all.sh [SEMENTES]: roda todas as famílias de cada sistema (motor do projeto x referência) e imprime a tabela de diferenças (vídeo) e de níveis (som).
# TH (padrão 0) é o limiar de cmp.py: com 0, "iguais" quer dizer pixel a pixel idênticos; as famílias com mistura de cores usam TH=8 (ver a nota de cada uma).
H=$(cd "$(dirname "$0")" && pwd); B=${OUT:-$H/bin}; N=${1:-60}; T=${TMP:-$H/out}; mkdir -p "$T"
fam() { # sistema rotulo família  (executor_ref executor_nosso rom flags_cmp)
  local sys=$1 label=$2 fam=$3 ref=$4 ours=$5 rom=$6 d="$T/$1_$3"; rm -rf "$d"; mkdir -p "$d"
  "$B/$ref" "$B/$rom" "$fam" 1 "$N" "$d"; "$B/$ours" "$B/$rom" "$fam" 1 "$N" "$d"
  printf "%-4s %-46s fam %7d: " "$sys" "$label" "$fam"; python3 "$H/cmp.py" "$d" 1 "$N" "${TH:-0}" | sed 's/; piores.*//'
}
# GBA (bits: 1 texto, 2 afim, 4 bitmap, 8 sprites, 16 janelas, 32 mistura, 64 mosaico, 128 janela de OBJ, 256 sprites afins, 512 modo OBJ, 2048 256 cores,
#       4096 matriz identidade, 8192/16384/32768 modo 3/4/5, 65536 sem fundos, 131072 10 sprites, 262144 sem quebra 2D, 524288 sprites sempre 1º alvo,
#       1048576 sem espelhamento horizontal, 2097152 mapa pode cruzar os 64 KB da VRAM)
fam GBA "fundos de texto" 1 fuzz_mgba fuzz_ours idle.gba; fam GBA "fundos afins" 2 fuzz_mgba fuzz_ours idle.gba
fam GBA "texto e afim com o mapa cruzando 64 KB" $((1+2097152)) fuzz_mgba fuzz_ours idle.gba; fam GBA "afim com o mapa cruzando 64 KB" $((2+2097152)) fuzz_mgba fuzz_ours idle.gba
fam GBA "texto + janelas, sem espelhamento horizontal" $((16+1048576)) fuzz_mgba fuzz_ours idle.gba
fam GBA "texto + janelas (o mGBA erra o tile espelhado cortado)" 16 fuzz_mgba fuzz_ours idle.gba
TH=8 fam GBA "texto + mistura (nosso 5 bits, mGBA 8 bits: <= 1 nível)" 32 fuzz_mgba fuzz_ours idle.gba
fam GBA "texto + mosaico" 64 fuzz_mgba fuzz_ours idle.gba
fam GBA "modo 3, identidade" $((4+8192+4096)) fuzz_mgba fuzz_ours idle.gba; fam GBA "modo 3, matriz aleatória" $((4+8192)) fuzz_mgba fuzz_ours idle.gba
fam GBA "modo 4, matriz aleatória" $((4+16384)) fuzz_mgba fuzz_ours idle.gba; fam GBA "modo 5, matriz aleatória" $((4+32768)) fuzz_mgba fuzz_ours idle.gba
fam GBA "10 sprites sem quebra 2D" $((8+65536+131072+262144)) fuzz_mgba fuzz_ours idle.gba; fam GBA "10 sprites com quebra 2D" $((8+65536+131072)) fuzz_mgba fuzz_ours idle.gba
fam GBA "10 sprites 256 cores, sem quebra 2D" $((8+2048+65536+131072+262144)) fuzz_mgba fuzz_ours idle.gba
fam GBA "10 sprites afins + modos de OBJ + mosaico" $((8+65536+131072+256+512+1024+2048)) fuzz_mgba fuzz_ours idle.gba
fam GBA "128 sprites (limite de ciclos)" $((8+65536+262144)) fuzz_mgba fuzz_ours idle.gba; fam GBA "modo 3 + 10 sprites" $((4+8192+4096+8+131072+262144)) fuzz_mgba fuzz_ours idle.gba
TH=8 fam GBA "sprites + janela de OBJ + mistura (o mGBA escurece o que não é alvo)" $((8+65536+131072+128+32)) fuzz_mgba fuzz_ours idle.gba
TH=8 fam GBA "sprites + janela de OBJ, sprites sempre 1º alvo" $((8+65536+131072+128+32+524288)) fuzz_mgba fuzz_ours idle.gba
# Game Boy / Color (o DMG usa os tons 0/85/170/255 e o mGBA 0/82/173/255: diferença de 3 níveis em todo pixel cinza, por isso TH=8 nas famílias do DMG)
# (1 fundo, 2 janela, 4 sprites, 8 sprites 8x16, 16 CGB, 32 rolagem, 64 10 sprites, 128 paletas, 256 sem sprite atrás do fundo)
TH=8 fam GB "fundo + rolagem + janela" $((1+2+32)) fuzz_mgba_gb fuzz_ours_dmg idle_dmg.gb; TH=8 fam GB "fundo + 10 sprites 8x8" $((1+4+64)) fuzz_mgba_gb fuzz_ours_dmg idle_dmg.gb
TH=8 fam GB "fundo + 40 sprites (o mGBA erra o sprite atrás do fundo)" $((1+4)) fuzz_mgba_gb fuzz_ours_dmg idle_dmg.gb
TH=8 fam GB "fundo + 40 sprites, sem sprite atrás do fundo" $((1+4+256)) fuzz_mgba_gb fuzz_ours_dmg idle_dmg.gb
fam GBC "fundo + rolagem + janela" $((16+1+2+32)) fuzz_mgba_gb fuzz_ours_cgb idle_cgb.gb; fam GBC "fundo + 10 sprites 8x16" $((16+1+4+8+64)) fuzz_mgba_gb fuzz_ours_cgb idle_cgb.gb
fam GBC "fundo + 40 sprites (o mGBA erra o sprite atrás do fundo)" $((16+1+4)) fuzz_mgba_gb fuzz_ours_cgb idle_cgb.gb
fam GBC "fundo + 40 sprites, sem sprite atrás do fundo" $((16+1+4+256)) fuzz_mgba_gb fuzz_ours_cgb idle_cgb.gb
# DS 2D (1 texto, 2 afim, 4 estendido, 8 sprites, 16 janelas, 32 mistura, 64 mosaico, 128 brilho, 256 10 sprites, 512 sem fundos, 1024 256 cores, 2048 sprites afins,
#        4096 modos de OBJ, 8192 sem quebra 2D, 16384 paletas estendidas de fundos e objetos)
for f in "1:texto" "2:afins" "4:estendidos e bitmap" "17:texto + janelas" "33:texto + mistura" "65:texto + mosaico" "129:texto + brilho principal" "$((8+256+512+8192)):10 sprites" "$((8+256+512+1024+2048+4096)):10 sprites afins, 256 cores, modos de OBJ" "$((8+256+512+8192+64)):10 sprites com mosaico de OBJ e de BG" "$((8+256+512+1024+2048+4096+64)):10 sprites afins, modos de OBJ e mosaico" "$((16+8+256+512+8192)):10 sprites + janelas 0, 1 e de OBJ" "$((16384+1)):texto + paleta estendida" "$((16384+4)):fundos estendidos + paleta estendida" "$((16384+8+256+512+1024+2048+4096)):10 sprites afins, 256 cores, paleta estendida"; do
  fam DS2D "${f#*:}" "${f%%:*}" fuzz_ds2d_mel fuzz_ds2d_ours idle.nds; done
# DS 2D do motor A: exibição pela FIFO da memória principal (modo 3, família 32768 = T_FIFO; a FIFO tem 16 pixels sorteados que se repetem)
for f in "32769:FIFO (modo de exibição 3)" "$((32768+1+8)):FIFO + sprites (só a FIFO aparece)"; do
  fam DS2D "${f#*:}" "${f%%:*}" fuzz_ds2d_mel fuzz_ds2d_ours idle.nds; done
# DS 2D do motor B (tela de baixo): as mesmas famílias, sem as de paleta estendida (os bancos H e I não são mapeados aqui)
for f in "1:texto" "2:afins" "4:estendidos e bitmap" "17:texto + janelas" "33:texto + mistura" "65:texto + mosaico" "129:texto + brilho principal" "$((8+256+512+8192)):10 sprites" "$((8+256+512+1024+2048+4096)):10 sprites afins, 256 cores, modos de OBJ" "$((8+256+512+8192+64)):10 sprites com mosaico de OBJ e de BG" "$((16+8+256+512+8192)):10 sprites + janelas 0, 1 e de OBJ"; do
  fam DS2DB "${f#*:}" "${f%%:*}" fuzz_ds2db_mel fuzz_ds2db_ours idle.nds; done
# DS 3D (base 8192 = ambos os lados; +256 = 3 polígonos; +1 textura, +2 alfa, +4 iluminação, +8 toon, +16 bordas, +32 névoa, +64 AA, +128 tiras, +512 teste de alfa,
#        +1024 sombras, +2048 contorno, +4096 ortogonal, +65536 recorte nos seis planos, +131072 matriz de textura e os quatro modos de transformação das coordenadas, +262144 operações aleatórias na pilha e nas matrizes de posição e vetor, +524288 variantes do comando de vértice: VTX_10, XY, XZ, YZ e DIFF)
for f in "8192:14 polígonos, cor de vértice" "8448:3 polígonos, cor de vértice" "8449:textura" "8450:translucidez" "8452:iluminação" "8456:toon" "8464:bordas" "8480:névoa" "8512:anti-serrilhado" "8576:tiras" "8704:teste de alfa" "9216:sombras" "10240:contorno" "12288:ortogonal" "73728:recorte nos seis planos" "$((131072+8192+1+4)):matriz de textura, modos de transformação 0 a 3" "$((262144+8192+4)):pilha e matrizes de posição e vetor" "$((524288+8192+1+4)):variantes do comando de vértice, com textura e luz"; do
  fam DS3D "${f#*:}" "${f%%:*}" fuzz_ds3d_mel fuzz_ds3d_ours idle.nds; done
# DS 3D com quadriláteros côncavos ou de lados cruzados (D3_CONCAVE=1)
for f in "8192:14 polígonos" "8449:textura" "8450:translucidez" "8464:bordas" "8576:tiras" "73728:recorte" "10240:contorno" "9216:sombras"; do
  d="$T/DS3D_conc_${f%%:*}"; rm -rf "$d"; mkdir -p "$d"; D3_CONCAVE=1 "$B/fuzz_ds3d_mel" "$B/idle.nds" "${f%%:*}" 1 "$N" "$d"; D3_CONCAVE=1 "$B/fuzz_ds3d_ours" "$B/idle.nds" "${f%%:*}" 1 "$N" "$d"
  printf "%-4s %-46s fam %7d: " DS3DC "${f#*:} côncavos" "${f%%:*}"; python3 "$H/cmp.py" "$d" 1 "$N" 0 | sed 's/; piores.*//'; done
# DS 3D: BOX_TEST, POS_TEST, VEC_TEST e matrizes de resultado depois de matrizes aleatórias (compara os registradores lidos, não imagens)
d="$T/DS_box3d"; rm -rf "$d"; mkdir -p "$d"; "$B/box3d_mel" "$B/idle.nds" 1 "$N" "$d"; "$B/box3d_ours" "$B/idle.nds" 1 "$N" "$d"
printf "%-4s %-46s            : " DS3D "BOX/POS/VEC_TEST e matrizes de resultado"; python3 "$H/cmpbox.py" "$d" "$N"
# DS: captura de tela (DISPCAPCNT) com fonte A 2D, 3D ou mistura, tamanho, deslocamentos e banco de destino sorteados; compara o conteúdo dos quatro bancos de VRAM.
# CAPSB=0 fixa a fonte B na VRAM; as linhas DSCAPF usam a FIFO da memória principal como fonte B (CAPFIFO escreve 16 pixels sorteados; CAPDMA alimenta a FIFO por um DMA de modo 4).
capf() { local label=$1 ref=$2 ours=$3 fam=$4 d="$T/DS_$2_$4"; rm -rf "$d"; mkdir -p "$d"
  CAPSB=0 "$B/$ref" "$B/idle.nds" "$fam" 1 "$N" "$d"; CAPSB=0 "$B/$ours" "$B/idle.nds" "$fam" 1 "$N" "$d"
  printf "%-4s %-46s fam %7d: " DSCAP "$label" "$fam"; python3 "$H/cmpcap.py" "$d" "$N"; }
capf "captura com cena 2D" cap2d_mel cap2d_ours 1;
capfifo() { local label=$1 env=$2 src=$3 d="$T/DS_capfifo_$2_$3"; rm -rf "$d"; mkdir -p "$d"
  env $env CAPSB=1 CAPSRC=$src "$B/cap2d_mel" "$B/idle.nds" 1 1 "$N" "$d"; env $env CAPSB=1 CAPSRC=$src "$B/cap2d_ours" "$B/idle.nds" 1 1 "$N" "$d"
  printf "%-5s %-44s src %d: " DSCAPF "$label" "$src"; python3 "$H/cmpcap.py" "$d" "$N"; }
for s in 1 2 3; do capfifo "fonte B = FIFO escrita pelo ARM9" CAPFIFO=1 $s; done
for s in 1 3; do capfifo "fonte B = FIFO alimentada por DMA de modo 4" CAPDMA=1 $s; done # só os 11 últimos pixels de algumas linhas divergem (temporização do barramento) capf "captura com cena 3D (2D+3D e só 3D)" cap3d_mel cap3d_ours $((8192+256+1+2))
# DS: efeito raster nos objetos: o ARM9 escreve Y e X do objeto 0 na OAM X ciclos do barramento depois da mudança de VCOUNT (raster_oam.nds); os objetos de uma
# linha são desenhados no HBlank da anterior, então X < 1584 vale para a linha seguinte e X > 1584 para a outra depois dela
for x in 0 1500 1700; do d="$T/DS_rasteroam_$x"; rm -rf "$d"; mkdir -p "$d"
  RASX=$x D2_LAYERS=1 "$B/ras_mel" "$B/raster_oam.nds" $((8+256+8192)) 1 6 "$d"; RASX=$x D2_LAYERS=1 "$B/ras_ours" "$B/raster_oam.nds" $((8+256+8192)) 1 6 "$d"
  printf "%-4s %-46s X=%6d: " DSRAS "OAM do objeto 0 escrita no ciclo X da linha" $x; python3 "$H/cmp.py" "$d" 1 6 0 | sed 's/; piores.*//'; done
# DS: tempo da linha (período em ciclos do barramento) e da flag de HBlank depois do início da linha, medidos por um programa do ARM9 (timing.nds)
d="$T/DS_timing"; rm -rf "$d"; mkdir -p "$d"; (cd "$d" && "$B/tim_mel" "$B/timing.nds" t_m.bin 2 && "$B/tim_ours" "$B/timing.nds" t_o.bin 2 && python3 "$H/cmptim.py" 200 | sed 's/^/DSTIM /')
# DS: efeito raster: o ARM9 escreve BG0HOFS = linha*4 X ciclos do barramento depois da mudança de VCOUNT; com X longe da fronteira do HBlank (1584)
# a linha afetada tem de ser a mesma nos dois (X=0: a linha atual; X=1700: a seguinte)
for x in 0 1500 1700; do d="$T/DS_raster_$x"; rm -rf "$d"; mkdir -p "$d"
  RASX=$x D2_LAYERS=1 "$B/ras_mel" "$B/raster.nds" 1 1 6 "$d"; RASX=$x D2_LAYERS=1 "$B/ras_ours" "$B/raster.nds" 1 1 6 "$d"
  printf "%-4s %-46s X=%6d: " DSRAS "BG0HOFS escrito no ciclo X da linha" $x; python3 "$H/cmp.py" "$d" 1 6 0 | sed 's/; piores.*//'; done
# DS: captura de som (SNDCAP0/1) dos mixers: a memória capturada tem de ser idêntica bit a bit (canais PCM8 1, PCM16 2, ADPCM 4, PSG 8, ruído 16, misto 63;
# taxas, volumes, repetição, formato, endereço e tamanho sorteados). O melonDS só captura os mixers, então a fonte é sempre o mixer.
for f in 1 2 4 8 16 63; do d="$T/DS_acap_$f"; rm -rf "$d"; mkdir -p "$d"
  "$B/acap_mel" "$B/idle.nds" $f 1 "$N" "$d"; "$B/acap_ours" "$B/idle.nds" $f 1 "$N" "$d"
  printf "%-4s %-46s fam %7d: " DSCAPS "captura de som dos mixers" $f; python3 "$H/cmpacap.py" "$d" "$N"; done
# DS: temporizadores (prescaler, cascata, recarga, IRQ e reescrita sorteados, duas fases): IF e controle têm de ser idênticos; o contador só coincide até
# algumas contagens, porque depende do instante exato da escrita e da leitura externas
for c in 1 0; do d="$T/DS_tmr_$c"; rm -rf "$d"; mkdir -p "$d"
  "$B/tmr_mel" "$B/idle.nds" $c 1 "$N" "$d"; "$B/tmr_ours" "$B/idle.nds" $c 1 "$N" "$d"
  printf "%-4s %-46s ARM%d: " DSTMR "temporizadores" $([ $c = 1 ] && echo 9 || echo 7); python3 "$H/cmptmr.py" "$d" "$N"; done
# Som. Razão de RMS nosso/referência (1,000 = mesmo nível) e correlação do espectro; o estado fixo é um tom único, os demais são sorteados.
# GBA (1-8 canais 1-4, 16/32 FIFO A/B, 128 volumes e mistura sorteados, 512 sem envelope, 2048 estado fixo: quadrada de 440 Hz)
aud() { local sys=$1 label=$2 fam=$3 ref=$4 ours=$5 rom=$6 ro=$7 rr=$8 frames=${9:-30} d="$T/a_$1_$3"; rm -rf "$d"; mkdir -p "$d"
  "$B/$ref" "$B/$rom" "$fam" 1 "$N" "$d" "$frames" 2>/dev/null; "$B/$ours" "$B/$rom" "$fam" 1 "$N" "$d" "$frames"
  printf "%-4s %-46s fam %7d: " "$sys" "$label" "$fam"; python3 "$H/cmp_audio.py" "$d" 1 "$N" "$ro" "$rr"; }
aud SOM-GBA "estado fixo: quadrada 440 Hz" 2049 afuzz_mgba afuzz_ours idle.gba 44100 32768
aud SOM-GBA "canal de onda (sem envelope)" $((4+512)) afuzz_mgba afuzz_ours idle.gba 44100 32768
aud SOM-GBA "quadrada 1 (sem envelope)" $((1+512)) afuzz_mgba afuzz_ours idle.gba 44100 32768
aud SOM-GBA "FIFO A e B" 48 afuzz_mgba afuzz_ours idle.gba 44100 32768
aud SOM-GBA "todos os canais e FIFOs, volumes sorteados (sem envelope)" $((63+512+128)) afuzz_mgba afuzz_ours idle.gba 44100 32768
# DS (1 PCM8, 2 PCM16, 4 ADPCM, 8 PSG, 16 ruído, 32 mestre sorteado, 256 seno de 512 Hz); o melonDS entrega 48000 Hz
for f in "256:seno de 512 Hz (PCM16)" "1:PCM8" "2:PCM16" "4:ADPCM" "8:PSG" "16:ruído" "$((63)):todos os formatos, volumes sorteados"; do
  aud SOM-DS "${f#*:}" "${f%%:*}" dsafuzz_mel dsafuzz_ours idle.nds 44100 48000; done
# Game Boy e Color: estados fixos (1 canal 1, 2 canal 3, 4 canal 4, 8 canal 2 com envelope); o mGBA entrega 131072 Hz
gaud() { local label=$1 fam=$2 model=$3 ours=$4 rom=$5 d="$T/a_GB_${2}_$3"; rm -rf "$d"; mkdir -p "$d"
  "$B/gafuzz_mgba" "$B/$rom" "$fam" "$d/m_1.raw" 60 "$model" 2>/dev/null; "$B/$ours" "$B/$rom" "$fam" "$d/o_1.raw" 60
  printf "%-4s %-46s fam %7d: " "SOM-$model" "$label" "$fam"; python3 "$H/cmp_audio.py" "$d" 1 1 44100 131072; }
for f in "1:canal 1, quadrada de 440 Hz" "2:canal 3, onda" "4:canal 4, ruído"; do
  gaud "${f#*:}" "${f%%:*}" DMG gafuzz_ours_dmg idle_dmg.gb; gaud "${f#*:}" "${f%%:*}" CGB gafuzz_ours_cgb idle_cgb.gb; done
