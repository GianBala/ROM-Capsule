#!/usr/bin/env python3
"""mmr_tcpu.py DIR NSEEDS STEPS: para os passos com tempo diferente, agrupa por (região do primeiro acesso, tamanho, nº de acessos, escrita) os pares (melonDS, nosso). Precisa de a.bin."""
import struct, sys, collections
d, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
m = open(d + "/m.bin", "rb").read(); o = open(d + "/o.bin", "rb").read(); a = open(d + "/a.bin", "rb").read()
g = collections.defaultdict(collections.Counter)
for s in range(n):
    for t in range(1, steps):
        i = (s * steps + t) * 8
        pcm, dm = struct.unpack_from("<II", m, i); pco, do = struct.unpack_from("<II", o, i)
        if pcm != pco: break
        ad, info = struct.unpack_from("<II", a, i)
        key = (ad >> 24, info & 0xFF, info >> 8 & 0xFF, info >> 16 & 1) if info else None
        g[key][(dm, do)] += 1
for k in sorted(g, key=lambda k: (k is None, k)):
    tot = sum(g[k].values()); bad = {p: c for p, c in g[k].items() if p[0] != p[1]}
    if bad or True:
        print("regiao/tam/n/escrita", k, "total", tot, "ruins:", dict(sorted(bad.items(), key=lambda x: -x[1])[:6]))
