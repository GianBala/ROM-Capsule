#!/usr/bin/env python3
"""trace_tcpu.py DIR SEMENTE STEPS [THUMB]: mostra, passo a passo, pc, opcode, ciclos do melonDS e nossos (e o primeiro acesso a dados de a.bin)."""
import struct, sys
d, s, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); thumb = int(sys.argv[4]) if len(sys.argv) > 4 else 0
m = open(d + "/m.bin", "rb").read(); o = open(d + "/o.bin", "rb").read(); w = open(d + "/w.bin", "rb").read(); a = open(d + "/a.bin", "rb").read()
prog = struct.unpack_from("<II", m, s * steps * 8)[0]
for t in range(steps):
    i = (s * steps + t) * 8
    pcm, dm = struct.unpack_from("<II", m, i); pco, do = struct.unpack_from("<II", o, i); ad, info = struct.unpack_from("<II", a, i)
    idx = (pcm - prog) // (2 if thumb else 4)
    x = (struct.unpack_from("<H", w, s * 256 + idx * 2)[0] if 0 <= idx < 128 else 0) if thumb else (struct.unpack_from("<I", w, (s * 64 + idx) * 4)[0] if 0 <= idx < 64 else 0)
    print(f"{t:2} pc={pcm:#x}{'' if pcm == pco else '/' + hex(pco)} op={x:08x} melonDS {dm:3} nosso {do:3}{'' if dm == do else '  <<<'}   acc={ad:#x} info={info:#x}")
