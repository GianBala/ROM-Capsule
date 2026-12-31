#!/bin/bash
# par_real.sh MODO JOGO1 SAVE1 PERFIL1 ROTEIRO1 JOGO2 SAVE2 PERFIL2 ROTEIRO2 PASTA : um par de jogos DE VERDADE aberto pelo launcher de verdade. O autoteste (run_par_real) monta as duas builds com as ROMs
#   reais, copia os saves para os perfis numa pasta de testes, clica na seção do painel (MODO = grupo, capsula, rede, rede-capsula ou rede-transfer; os de rede pedem POKE_LAN_LOCAL=1, porque os dois jogos estão no mesmo computador) e no botão, e os jogos abrem com o que o launcher passou MAIS o que está no roteiro
#   (--headless --frames N --press ...). No fim, os saves de antes e de depois ficam em PASTA/{a0,a,b0,b}.sav. ROMS = a pasta onde procurar as ROMs (pelo nome do game.conf). Saída: a do autoteste, ou 3 se o tempo acabou antes do roteiro.
#   PAR_ARGS vai para os dois (padrão: relógio fixo). ATRASO: ms entre as duas aberturas (os roteiros de troca supõem que o JOGO1 é o pai do cabo). SEG: quanto esperar. PKN_PAR_VISIVEL=1 mostra a janela do launcher; PKN_PAR_JANELA1 e 2, o tamanho escolhido para cada jogo (pequena, media...). Os saves são COPIADOS; passe cópias mesmo assim.
set -u
{   # o bash lê o arquivo aos poucos: entre chaves ele lê tudo antes, e editá-lo no meio de um teste longo não o quebra
MODO=$1; J1=$2; S1=$3; P1=$4; R1=$5; J2=$6; S2=$7; P2=$8; R2=$9; O=${10}
cd "$(dirname "$0")/../.."
ROMS=${ROMS:?a pasta das ROMs}
w() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
[ -n "${EXE:-}" ] || case "$(uname -s)" in MINGW*|MSYS*) EXE=build/launcher/ui-windows/rom-capsule-launcher.exe ;; *) EXE=build/launcher/ui-linux/rom-capsule-launcher ;; esac
rom() { (. "games/Pokemon-$1/game.conf"; find "$ROMS" -name "$ROM" 2>/dev/null | head -1); }
rm -rf "$O"; mkdir -p "$O"; O=$(cd "$O" && pwd)
cp "$S1" "$O/a0.sav"; cp "$S2" "$O/b0.sav"
args() { { echo "${PAR_ARGS:---clock 2026-03-02T21:30}"; [ -n "$2" ] && sed "s#@PASTA@#$(w "$O")#g" "$2"; } > "$O/$1.args"; }
args a "$R1"; args b "$R2"
T=$(mktemp -d "${TMPDIR:-/tmp}/${NOME:-pr}.XXXXXX")   # curta: o motor recusa um ponto de encontro de cabo com o caminho longo
export XDG_RUNTIME_DIR=$(mktemp -d "${TMPDIR:-/tmp}/prr.XXXXXX")
trap 'rm -rf "$T" "$XDG_RUNTIME_DIR"' EXIT
# no Linux, o ponto de encontro do cabo fica aqui: cada teste com o seu, senão dois pares ao mesmo tempo se cruzam
PKN_PAR_REAL="$J1|$(w "$(rom "$J1")")|$(w "$O/a0.sav")|$P1|$(w "$O/a.args");$J2|$(w "$(rom "$J2")")|$(w "$O/b0.sav")|$P2|$(w "$O/b.args")" \
PKN_PAR_MODO=$MODO PKN_PAR_SEG=${SEG:-60} PKN_PAR_ATRASO=${ATRASO:-2000} "$EXE" --selftest "$(w "$T")" > "$O/launcher.log" 2>&1
r=$?
grep -q "^--headless\| --headless" "$O/a.args" && grep -q "tempo acabou" "$O/launcher.log" && r=3   # sem janela, o roteiro tem fim: acabar o tempo é teste incompleto (máquina ocupada? aumente SEG), não aprovação
cp "$T/painel.png" "$O/" 2>/dev/null
grep -vE '^save[12]=' "$O/launcher.log" | cut -c1-600
for x in 1:a 2:b; do f=$(sed -n "s/^save${x%:*}=//p" "$O/launcher.log" | tr -d '\r'); [ -n "$f" ] && { cp "$f" "$O/${x#*:}.sav"; [ -f "${f%.sav}.log" ] && cp "${f%.sav}.log" "$O/${x#*:}.log"; }; done
exit $r
}
