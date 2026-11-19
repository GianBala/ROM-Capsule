#!/usr/bin/env python3
"""roteiro_aleatorio.py SEMENTE QUADROS [--inicio N] [--abre N] [--sistema gb|gba|nds] > roteiro.txt

Gera argumentos `--press F:botão:duração` (e `--touch` no DS) de um passeio aleatório DETERMINÍSTICO (a mesma semente dá o mesmo roteiro), para a estratégia E4
(docs/validacao-de-jogo/README.md): explorar cenas de um jogo a partir de um save, sem saber o mapa.
  - de 0 a --abre quadros (padrão 1400): A a cada 40 quadros, com Start no começo, para passar pela abertura e escolher "continuar";
  - depois: trechos de direção (cima, baixo, esquerda, direita) de 8 a 40 quadros, com A (falar, confirmar) a cada ~12 trechos e B (sair de menus) a cada ~25;
  - no DS, toques na tela de baixo em pontos aleatórios a cada ~60 trechos.
O passeio não resolve quebra-cabeças nem abre portas de propósito: ele vê o que um jogador distraído veria, e o que ele não alcança fica na lista de lacunas."""
import random, sys

a = sys.argv[1:]
if len(a) < 2: sys.exit(__doc__)
seed, quadros = int(a[0]), int(a[1])
abre, sistema = 1400, "gba"
i = 2
while i < len(a):
    if a[i] == "--abre": abre = int(a[i + 1]); i += 2
    elif a[i] == "--sistema": sistema = a[i + 1]; i += 2
    else: sys.exit("argumento? " + a[i])
r = random.Random(seed)
out = []
f = 120
out.append("--press %d:start:5" % f)
while f < abre:
    f += 40
    out.append("--press %d:a:5" % f)
dirs = ["up", "down", "left", "right"]
n = 0
while f < quadros - 60:
    n += 1
    d = r.choice(dirs)
    dur = r.randint(8, 40)
    out.append("--press %d:%s:%d" % (f, d, dur))
    f += dur + r.randint(4, 20)
    if n % 12 == 0: out.append("--press %d:a:5" % f); f += 30
    if n % 25 == 0: out.append("--press %d:b:5" % f); f += 20
    if sistema == "nds" and n % 60 == 0: out.append("--touch %d:%d:%d:6" % (f, r.randint(10, 245), r.randint(10, 180))); f += 20
print(" ".join(out))
