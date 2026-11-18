#!/bin/sh
# Identifica as ROMs REAIS que estiverem em Pokemon-*/rom/ (só leitura; nada é gravado) e confere o veredito contra o catálogo gerado:
#   - cada ROM, com o próprio jogo escolhido, dá VERIFIED (o SHA-1 é o do docs/jogos.md);
#   - sem jogo escolhido, a ROM é reconhecida como o próprio jogo;
#   - com OUTRO jogo escolhido, dá OTHER_GAME apontando para o jogo certo (é o bloqueio de ROM errada).
# Jogos sem ROM na pasta são pulados. Uso: launcher/tests/roms_reais.sh   (depois de make -C launcher all)
set -eu
cd "$(dirname "$0")/../.."
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) EXE=.exe ;; *) EXE= ;; esac
PKN="build/launcher/core-$(case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) echo windows ;; *) echo linux ;; esac)/pkn-pack$EXE"
make -C launcher all >/dev/null   # sempre: o make não faz nada se está em dia, e assim nunca se testa um pkn-pack velho
mkdir -p build/tmp
campo() { printf '%s\n' "$1" | sed -n "s/^$2=//p" | tr -d '\r'; }
falhas=0; testados=0; anterior=""
TAB="$(printf '\t')"
"$PKN" catalog | tr -d '\r' > build/tmp/roms-reais-catalogo.txt
while IFS="$TAB" read -r key soon system ext romfile nome; do
  [ "$soon" = 0 ] || continue
  rom="games/Pokemon-$key/rom/$romfile"
  [ -f "$rom" ] || { echo "pulado    $key (sem ROM em $rom)"; continue; }
  testados=$((testados + 1))
  r=$("$PKN" identify --game "$key" "$rom" || true)
  if [ "$(campo "$r" verdict)" = VERIFIED ] && [ "$(campo "$r" game)" = "$key" ]; then ok1=1; else ok1=0; fi
  r2=$("$PKN" identify "$rom" || true)
  if [ "$(campo "$r2" verdict)" = VERIFIED ] && [ "$(campo "$r2" game)" = "$key" ]; then ok2=1; else ok2=0; fi
  ok3=1
  if [ -n "$anterior" ]; then # contra o jogo anterior da lista: tem de bloquear e apontar o jogo certo
    r3=$("$PKN" identify --game "$anterior" "$rom" || true)
    if [ "$(campo "$r3" verdict)" = OTHER_GAME ] && [ "$(campo "$r3" game)" = "$key" ]; then ok3=1; else ok3=0; fi
  fi
  if [ "$ok1$ok2$ok3" = 111 ]; then echo "ok        $key ($(campo "$r" code))"
  else echo "FALHOU    $key: própria=$ok1 sem-jogo=$ok2 cruzada=$ok3"; printf '%s\n%s\n' "$r" "$r2" | sed 's/^/            /'; falhas=$((falhas + 1)); fi
  anterior="$key"
done < build/tmp/roms-reais-catalogo.txt
echo "$testados ROMs reais testadas, $falhas falhas"
[ "$falhas" -eq 0 ]
