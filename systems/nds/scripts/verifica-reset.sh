#!/bin/bash
# Confere o reset por software (L+R+Start+Select) com a ROM de um jogo: roda duas vezes, uma sem apertar nada (controle) e outra
# apertando os quatro botões no quadro 2400; se o jogo reiniciou, a tela depois do combo difere da do controle e o jogo volta às
# telas de abertura. Imprime as duas capturas lado a lado em Pokemon-<Jogo>/build/reset-<jogo>.png (precisa do Pillow: python3 -c "import PIL").
# Os jogos fazem esse reset pelo próprio NitroSDK (OS_ResetSystem: relê o cartão e salta para a entrada), sem passar pelo SWI 0 do BIOS.
# Uso: systems/nds/scripts/verifica-reset.sh <Jogo>   (um jogo de DS: Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black2, White2)
cd "$(dirname "$0")/../../.." || exit 1
G=${1:?uso: systems/nds/scripts/verifica-reset.sh <Jogo>}
[ -f "games/Pokemon-$G/game.conf" ] || { echo "jogo desconhecido: $G" >&2; exit 1; }
. "./games/Pokemon-$G/game.conf"
[ "$SYSTEM" = nds ] || { echo "$G não é um jogo de DS" >&2; exit 1; }
ROM="games/Pokemon-$G/rom/$ROM"; W=$(mktemp -d)
make --no-print-directory GAME="$G" build >/dev/null || exit 1
run() { rm -f "$W/s.sav"; "games/Pokemon-$G/build/$BIN" "$ROM" --headless --frames 4200 --save "$W/s.sav" --config "$W/c.cfg" "$@" --shot 3000:$W/$tag.3000.ppm --shot 4190:$W/$tag.4190.ppm 2>&1 | grep -v "^ran"; }
tag=ctl; run
tag=rst; run --press 2400:l:40 --press 2400:r:40 --press 2400:start:40 --press 2400:select:40
python3 - "$W" "$BIN" "$G" <<'PY'
import sys
from PIL import Image, ImageChops
w, b = sys.argv[1:3]
ims = {k: Image.open(f"{w}/{k}.ppm").convert("RGB") for k in ("ctl.3000", "rst.3000", "ctl.4190", "rst.4190")}
mudou = ImageChops.difference(ims["ctl.3000"], ims["rst.3000"]).getbbox() is not None
sheet = Image.new("RGB", (256 * 4, 384))
for i, k in enumerate(("ctl.3000", "rst.3000", "ctl.4190", "rst.4190")): sheet.paste(ims[k], (i * 256, 0))
import os; sheet.save(f"games/Pokemon-{sys.argv[3]}/build/reset-{b}.png")
print(("OK: o jogo reiniciou depois do combo (a tela difere do controle)" if mudou else "FALHOU: nada mudou depois do combo") + f"; capturas em games/Pokemon-{sys.argv[3]}/build/reset-{b}.png")
sys.exit(0 if mudou else 1)
PY
rc=$?; rm -rf "$W"; exit $rc
