#!/usr/bin/env python3
"""mm_tcpu.py DIR NSEEDS STEPS [LIMITE] [THUMB]: lista os passos com tempo diferente (semente, passo, pc, opcode), até o primeiro desvio de fluxo de cada programa."""
import struct, sys
d, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); lim = int(sys.argv[4]) if len(sys.argv) > 4 else 40; thumb = int(sys.argv[5]) if len(sys.argv) > 5 else 0
m = open(d + "/m.bin", "rb").read(); o = open(d + "/o.bin", "rb").read(); w = open(d + "/w.bin", "rb").read()
k = 0
for s in range(n):
    prog = struct.unpack_from("<II", m, (s * steps) * 8)[0]
    prev = 0
    for t in range(steps):
        i = (s * steps + t) * 8
        pcm, dm = struct.unpack_from("<II", m, i); pco, do = struct.unpack_from("<II", o, i)
        if pcm != pco: break
        idx = (pcm - prog) // (2 if thumb else 4)
        x = (struct.unpack_from("<H", w, s * 256 + idx * 2)[0] if 0 <= idx < 128 else 0) if thumb else (struct.unpack_from("<I", w, (s * 64 + idx) * 4)[0] if 0 <= idx < 64 else 0)
        if t > 0 and dm != do and k < lim:
            print(f"semente {s} passo {t} pc={pcm:#x} op={x:08x} (anterior {prev:08x}) melonDS {dm} nosso {do}"); k += 1
        prev = x
