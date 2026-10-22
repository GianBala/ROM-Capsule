#!/bin/bash
# scan.sh NOME "FLAGS" [NOME "FLAGS"...]: roda gam.sh com cada conjunto de definições (-D...) e o Mooneye do Color com as mesmas, e guarda scan/pass_NOME.txt (o resultado de cada ROM)
# e scan/moon_NOME.txt (o Mooneye). Compare com famtab.py (por diretório) e gapf.py (o que só o mGBA ou só o nosso passa). Não edite systems/ enquanto roda: cada configuração recompila.
GBW=${GBW:?defina GBW}; PN=${PN:-$HOME/Documents/Code/Pokemon-Native}; T=$PN/docs/analise-referencias-2026-10-18/cpu/gb/gambatte; cd $GBW; mkdir -p scan
while [ $# -gt 0 ]; do n=$1; f=$2; shift 2
  EXTRA="$f" $T/gam.sh >/dev/null 2>&1; python3 $T/passes.py scan/pass_$n.txt
  (cd $PN && rm -f build/gbc/gbc_roms && make test-roms SYS=gbc CFLAGS="-O2 -std=gnu11 -w $f" 2>&1 | grep -a "de .* testes\|FALHOU" > $GBW/scan/moon_$n.txt)
  echo "$n $f done" >> scan/log.txt
done
echo ALLDONE >> scan/log.txt
