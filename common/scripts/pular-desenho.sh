#!/bin/sh
# O turbo não compõe a imagem dos quadros que o monitor não mostraria (m_set_draw, nds_set_draw): o motor só mantém o estado do vídeo. Isso só vale se não mudar nada do que o jogo faz
# nem do que aparece nos quadros que são desenhados. Para cada cena o jogo roda sem janela duas vezes com os mesmos apertos: uma compondo todo quadro e outra com --draw-every 1000,
# que só compõe os quadros de --shot (os outros ficam sem imagem). As imagens dos quadros pedidos e o save têm de sair iguais byte a byte.
# No DS o relógio do aparelho é o do PC e os jogos o usam de semente de sorteio: duas execuções iguais já diferem em alguns pixels e bytes do save. Nas cenas do DS roda-se
# a referência duas vezes e só se comparam os quadros em que as duas coincidem (os outros ficam de fora), e o save não entra.
# Uso: common/scripts/pular-desenho.sh DESTINO   (precisa dos binários e das ROMs; usa só DESTINO; JOGOS="Emerald FireRed" restringe)
set -eu
cd "$(dirname "$0")/../.."
DEST="${1:?uso: common/scripts/pular-desenho.sh DESTINO}"
mkdir -p "$DEST"; DEST="$(cd "$DEST" && pwd)"
if command -v cygpath >/dev/null 2>&1; then DESTJ="$(cygpath -m "$DEST")"; export MSYS2_ARG_CONV_EXCL='*'; else DESTJ="$DEST"; fi
C=docs/analise-referencias-2026-10-18/cenas/roteiros
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
rm -f "$DEST"/.ruins.*
# cada cena: jogo | roteiro que cria o save de partida (ou -) e seus quadros | roteiro da cena | quadros | passo entre as imagens (no máximo 64 imagens) | determinístico (sim/nao)
CENAS="Emerald - - emerald_criar 3220 50 sim
FireRed firered_criar 8000 firered_batalha 15500 250 sim
Diamond - - diamond_criar 16500 260 nao
Black2 - - black2_criar 17000 265 nao"
echo "$CENAS" | while read -r nome criar qcriar cena quadros passo det; do
  if [ -n "${JOGOS:-}" ]; then case " $JOGOS " in *" $nome "*) ;; *) continue ;; esac; fi
  d="games/Pokemon-$nome"; . "./$d/game.conf"; rom="$d/rom/$ROM"
  if [ ! -x "$d/build/$BIN" ] && [ ! -x "$d/build/$BIN.exe" ]; then echo "$nome: sem binário, pulado" >&2; continue; fi
  if [ ! -f "$rom" ]; then echo "$nome: sem ROM, pulado" >&2; continue; fi
  W="$DEST/$nome"; rm -rf "$W"; mkdir -p "$W/a" "$W/b" "$W/a2"
  printf 'volume=0\n' > "$W/c.cfg"
  if [ "$criar" != "-" ]; then # o save de partida: um jogo novo até o quarto
    "$d/build/$BIN" "$rom" --headless --frames "$qcriar" --save "$DESTJ/$nome/partida.sav" --config "$DESTJ/$nome/c.cfg" $(cat "$C/$criar.txt") > /dev/null 2>&1
    for x in a a2 b; do cp "$W/partida.sav" "$W/$x.sav"; done
  fi
  sa=""; sb=""; sc=""
  for f in $(seq "$passo" "$passo" "$((quadros - 10))"); do sa="$sa --shot $f:$DESTJ/$nome/a/$f.ppm"; sb="$sb --shot $f:$DESTJ/$nome/b/$f.ppm"; sc="$sc --shot $f:$DESTJ/$nome/a2/$f.ppm"; done
  "$d/build/$BIN" "$rom" --headless --frames "$quadros" --save "$DESTJ/$nome/a.sav" --config "$DESTJ/$nome/c.cfg" $(cat "$C/$cena.txt") $sa > /dev/null 2>&1
  if [ "$det" = nao ]; then
    "$d/build/$BIN" "$rom" --headless --frames "$quadros" --save "$DESTJ/$nome/a2.sav" --config "$DESTJ/$nome/c.cfg" $(cat "$C/$cena.txt") $sc > /dev/null 2>&1
  fi
  "$d/build/$BIN" "$rom" --headless --frames "$quadros" --draw-every 1000 --save "$DESTJ/$nome/b.sav" --config "$DESTJ/$nome/c.cfg" $(cat "$C/$cena.txt") $sb > /dev/null 2>&1
  n=0; ruins=0; vazios=0; variam=0
  for f in $(seq "$passo" "$passo" "$((quadros - 10))"); do
    n=$((n + 1))
    [ -s "$W/a/$f.ppm" ] || vazios=$((vazios + 1))
    if [ "$det" = nao ] && ! cmp -s "$W/a/$f.ppm" "$W/a2/$f.ppm"; then variam=$((variam + 1)); continue; fi
    cmp -s "$W/a/$f.ppm" "$W/b/$f.ppm" || { ruins=$((ruins + 1)); echo "$nome: o quadro $f saiu diferente quando os anteriores não foram compostos"; }
  done
  sv=""
  if [ "$det" = sim ] && { [ -f "$W/a.sav" ] || [ -f "$W/b.sav" ]; }; then
    if cmp -s "$W/a.sav" "$W/b.sav"; then sv="; saves iguais"; else sv="; SAVES DIFERENTES"; ruins=$((ruins + 1)); fi
  fi
  [ "$vazios" -eq 0 ] || { echo "$nome: $vazios imagens não foram geradas" >&2; ruins=$((ruins + 1)); }
  # no DS é preciso que a maioria dos quadros seja comparável: senão o teste não prova nada
  if [ "$det" = nao ] && [ "$variam" -gt $((n / 2)) ]; then echo "$nome: $variam de $n quadros variam entre duas execuções normais: pouco para comparar" >&2; ruins=$((ruins + 1)); fi
  if [ "$det" = nao ]; then echo "$nome: $((n - variam)) quadros comparados ($variam variam entre duas execuções normais e ficam de fora), $ruins diferentes$sv"
  else echo "$nome: $n quadros comparados, $ruins diferentes$sv"; fi
  echo "$ruins" > "$DEST/.ruins.$nome"
done
soma=0; for f in "$DEST"/.ruins.*; do [ -f "$f" ] && soma=$((soma + $(cat "$f"))); done
rm -f "$DEST"/.ruins.*
if [ "$soma" -ne 0 ]; then echo "$soma problema(s)" >&2; exit 1; fi
echo "pular o desenho: as imagens desenhadas saíram iguais"
