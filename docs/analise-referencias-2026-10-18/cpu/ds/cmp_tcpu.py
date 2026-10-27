#!/usr/bin/env python3
"""cmp_tcpu.py DIR NSEEDS STEPS [verbose]: compara os ciclos por passo (ARM9) do melonDS (DIR/m.bin) e do nosso motor (DIR/o.bin); cada passo é (pc, dt).
Imprime quantos passos e quantos programas estão iguais, e os pares (dt melonDS, dt nosso) mais comuns entre os diferentes."""
import struct, sys, collections
d, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
verbose = len(sys.argv) > 4
m = open(d + "/m.bin", "rb").read(); o = open(d + "/o.bin", "rb").read()
tot = eq = 0; progs_eq = 0; pairs = collections.Counter(); first = []
for s in range(n):
    ok = True
    for t in range(1, steps):   # o passo 0 inclui o JumpTo do melonDS (enchimento do pipeline): fica de fora
        i = (s * steps + t) * 8
        pcm, dm = struct.unpack_from("<II", m, i); pco, do = struct.unpack_from("<II", o, i)
        if pcm != pco: break   # o fluxo de execução já divergiu (diferença funcional, não de tempo)
        tot += 1
        if dm == do: eq += 1
        else:
            ok = False; pairs[(dm, do)] += 1
            if len(first) < 20: first.append((s, t, hex(pcm), dm, do))
    progs_eq += ok
print(f"passos iguais {eq}/{tot}; programas iguais {progs_eq}/{n} (o programa para no primeiro desvio de fluxo)")
for (dm, do), c in pairs.most_common(15): print(f"  melonDS {dm:3d} nosso {do:3d}: {c}")
if verbose:
    for f in first: print("  semente %d passo %d pc=%s melonDS %d nosso %d" % f)
