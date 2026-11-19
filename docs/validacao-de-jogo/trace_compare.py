#!/usr/bin/env python3
"""trace_compare.py NOSSO.txt REFERENCIA.txt [--quadro F] [--contexto N] [--max K] [--com-pc]

Estratégia E2 (docs/validacao-de-jogo/README.md): compara o FLUXO de operações de E/S dos dois motores numa mesma cena, e não os pixels.
Cada linha do .txt é `F<quadro> <cpu> R|W <endereço> <largura> <valor> <pc>` (POKE_IOTRACE=trace|ARQ|F0|F1|FAIXAS nos dois lados).

Antes de comparar, as leituras repetidas do MESMO endereço com o MESMO valor (um laço de espera no registrador de status) viram uma só, com a contagem de repetições:
quantas vezes o jogo olha depende da velocidade da CPU de cada lado, e o que importa é a SEQUÊNCIA de valores vistos e de comandos escritos. As contagens são
mostradas, mas não contam como divergência.

Saída: para cada quadro, as primeiras divergências (as linhas que um lado tem e o outro não, com o contexto antes) e um resumo por endereço de quantas operações só um lado fez.
Foi assim que se achou o G6: depois do SWAP, a sequência de leituras do GXSTAT mostrava a thread dos sprites passando pela espera antes da hora."""
import re, sys, difflib
from collections import Counter, OrderedDict


def le(path, quadro):
    por_quadro = OrderedDict()
    for l in open(path, encoding="utf-8", errors="replace"):
        m = re.match(r"F(\d+) (\d) ([RW]) ([0-9A-F]+) (\d) ([0-9A-F]+) ([0-9A-F]+)", l)
        if not m: continue
        f = int(m.group(1))
        if quadro is not None and f != quadro: continue
        por_quadro.setdefault(f, []).append((int(m.group(2)), m.group(3), m.group(4), int(m.group(5)), m.group(6), m.group(7)))
    return por_quadro


def colapsa(ops):
    out = []
    for o in ops:
        chave = o[:5]
        if out and out[-1][0] == chave and o[1] == "R":
            out[-1][1] += 1
        else:
            out.append([chave, 1, o[5]])
    return out


def txt(e, com_pc):
    (cpu, rw, a, sz, v), n, pc = e
    return "cpu%d %s %s/%d = %s%s%s" % (cpu, rw, a, sz, v, " x%d" % n if n > 1 else "", " pc=" + pc if com_pc else "")


def main():
    a = sys.argv[1:]
    if len(a) < 2: sys.exit(__doc__)
    quadro, ctx, mx, com_pc = None, 3, 12, False
    i = 2
    while i < len(a):
        if a[i] == "--quadro": quadro = int(a[i + 1]); i += 2
        elif a[i] == "--contexto": ctx = int(a[i + 1]); i += 2
        elif a[i] == "--max": mx = int(a[i + 1]); i += 2
        elif a[i] == "--com-pc": com_pc = True; i += 1
        else: sys.exit("argumento? " + a[i])
    O, R = le(a[0], quadro), le(a[1], quadro)
    quadros = sorted(set(O) & set(R))
    if not quadros: sys.exit("nenhum quadro em comum")
    total_div = 0
    so_nos, so_ref = Counter(), Counter()
    for f in quadros:
        co, cr = colapsa(O[f]), colapsa(R[f])
        ko, kr = [e[0] for e in co], [e[0] for e in cr]
        sm = difflib.SequenceMatcher(None, ko, kr, autojunk=False)
        divs = [op for op in sm.get_opcodes() if op[0] != "equal"]
        total_div += len(divs)
        print("== quadro %d: nosso %d ops (%d depois de colapsar), referência %d (%d); %d trechos diferentes" % (f, len(O[f]), len(co), len(R[f]), len(cr), len(divs)))
        for tag, i1, i2, j1, j2 in divs[:mx]:
            print("  -- %s: nosso[%d:%d] referência[%d:%d]" % (tag, i1, i2, j1, j2))
            for e in co[max(0, i1 - ctx):i1]: print("       = " + txt(e, com_pc))
            for e in co[i1:min(i2, i1 + 6)]: print("     N " + txt(e, com_pc))
            for e in cr[j1:min(j2, j1 + 6)]: print("     R " + txt(e, com_pc))
        for tag, i1, i2, j1, j2 in divs:
            for e in co[i1:i2]: so_nos[(e[0][0], e[0][1], e[0][2])] += 1
            for e in cr[j1:j2]: so_ref[(e[0][0], e[0][1], e[0][2])] += 1
    print("\n== resumo: %d trechos diferentes em %d quadros" % (total_div, len(quadros)))
    print("   operações que só o nosso lado fez (cpu, tipo, endereço): " + ", ".join("%d %s %s ×%d" % (k[0], k[1], k[2], v) for k, v in so_nos.most_common(10)))
    print("   operações que só a referência fez:                      " + ", ".join("%d %s %s ×%d" % (k[0], k[1], k[2], v) for k, v in so_ref.most_common(10)))


main()
