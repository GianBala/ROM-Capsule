#!/usr/bin/env python3
"""cls_tcpu.py DIR NSEEDS STEPS THUMB: classifica cada passo pela instrução (ARM ou Thumb) e mostra, por classe, os pares (ciclos do melonDS, ciclos nossos). DIR tem m.bin, o.bin e w.bin."""
import struct, sys, collections
d, n, steps, thumb = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
only = sys.argv[5] if len(sys.argv) > 5 else None
m = open(d + "/m.bin", "rb").read(); o = open(d + "/o.bin", "rb").read(); w = open(d + "/w.bin", "rb").read()
def cls_arm(x):
    c = x >> 28
    if (x >> 25) & 7 == 0 and (x & 0xF0) == 0x90:
        if (x >> 23) & 3 == 2: return "swp" if (x >> 24) & 1 else "mull"
        return "mul" if (x >> 23) & 1 == 0 else "mull"
    if (x & 0x0FF000F0) == 0x01200070: return "bkpt"
    if (x & 0x0E000090) == 0x90 and (x >> 25) & 7 == 0: return "ldrh/strh" + ("(L)" if x & (1 << 20) else "(S)")
    if (x >> 26) & 3 == 1: return ("ldr" if x & (1 << 20) else "str") + ("b" if x & (1 << 22) else "") + ("-reg" if x & (1 << 25) else "")
    if (x >> 25) & 7 == 4:
        k = bin(x & 0xFFFF).count("1"); return ("ldm" if x & (1 << 20) else "stm") + ("%d" % min(k, 9)) + ("pc" if x & 0x8000 and x & (1 << 20) else "")
    if (x >> 25) & 7 == 5: return "b"
    if (x & 0x0FBF0FFF) == 0x010F0000: return "mrs"
    if (x & 0x0DB0F000) == 0x0120F000: return "msr"
    if (x & 0x0FFF0FF0) == 0x016F0F10: return "clz"
    if (x & 0x0F900FF0) == 0x01000050: return "q" + ["add", "sub", "dadd", "dsub"][(x >> 21) & 3]
    if (x & 0x0F900090) == 0x01000080: return ["smla", "smlaw/smulw", "smlal", "smul"][(x >> 21) & 3] + "xy"
    if (x >> 26) & 3 == 0:
        if (x >> 25) & 1: return "dp-imm" + ("S" if x & (1 << 20) else "")
        return ("dp-regshift" if x & 0x10 else "dp-shiftimm") + ("S" if x & (1 << 20) else "")
    return "outro"
def cls_thumb(h):
    t = h >> 11
    if t < 3: return "t-shift"
    if t == 3: return "t-addsub"
    if t < 8: return "t-imm"
    if (h >> 10) == 0x10:
        return "t-alu-mul" if ((h >> 6) & 15) == 13 else "t-alu"
    if (h >> 10) == 0x11: return "t-hireg-bx" if ((h >> 8) & 3) == 3 else "t-hireg"
    if t == 9: return "t-ldrpc"
    if (h >> 12) == 5: return "t-ldst-reg-" + ("ld" if h & 0x0800 else "st") if not (h & 0x0200) else "t-ldst-reg-h/sb"
    if (h >> 13) == 3: return "t-ldst-imm-" + ("ld" if h & 0x0800 else "st")
    if (h >> 12) == 8: return "t-ldst-h-" + ("ld" if h & 0x0800 else "st")
    if (h >> 12) == 9: return "t-sp-" + ("ld" if h & 0x0800 else "st")
    if (h >> 12) == 10: return "t-addr"
    if (h >> 8) == 0xB0: return "t-addsp"
    if (h >> 12) == 11: return "t-" + ("pop" if h & 0x0800 else "push") + ("+pc/lr" if h & 0x100 else "") + str(bin(h & 0xFF).count("1"))
    if (h >> 12) == 12: return "t-" + ("ldmia" if h & 0x0800 else "stmia") + str(bin(h & 0xFF).count("1"))
    if (h >> 12) == 13: return "t-bcond" if ((h >> 8) & 15) < 14 else "t-swi"
    if t == 28: return "t-b"
    return "t-other"
pairs = collections.defaultdict(collections.Counter)
for s in range(n):
    prog = struct.unpack_from("<II", m, (s * steps) * 8)[0]     # o passo 0 executa a primeira instrução
    for t in range(1, steps):
        i = (s * steps + t) * 8
        pcm, dm = struct.unpack_from("<II", m, i); pco, do = struct.unpack_from("<II", o, i)
        if pcm != pco: break
        idx = (pcm - prog) // (2 if thumb else 4)
        if 0 <= idx < (128 if thumb else 64):
            if thumb:
                x = struct.unpack_from("<H", w, (s * 64) * 4 + idx * 2)[0]; k = cls_thumb(x)
            else:
                x = struct.unpack_from("<I", w, (s * 64 + idx) * 4)[0]
                k = cls_arm(x)
                if (x >> 28) != 14: k += "?c"      # condicional
            if only is None or k.startswith(only): pairs[k][(dm, do)] += 1
for k in sorted(pairs, key=lambda k: -sum(pairs[k].values())):
    tot = sum(pairs[k].values()); mm = ", ".join("%d/%d:%d" % (a, b, c) for (a, b), c in pairs[k].most_common(6))
    print(f"{k:14} {tot:5}  (melonDS/nosso:n) {mm}")
