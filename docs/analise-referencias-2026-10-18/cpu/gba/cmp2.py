import sys, struct, collections, subprocess
# cmp2.py PASTA S0 N PASSOS THUMB: classifica a primeira diferença de cada semente pelo tipo da instrução
d, s0, n, steps, thumb = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
sys.path.insert(0, ".")
import cgprog
a = open(f"{d}/m.bin", "rb").read(); b = open(f"{d}/o.bin", "rb").read()
rec = 17 * 4; names = [f"r{i}" for i in range(15)] + ["pc", "cpsr"]
def cls_arm(w):
    c = w >> 28
    if (w & 0x0FFFFFF0) == 0x012FFF10: return "BX"
    if (w & 0x0E000000) == 0x0A000000: return "B"
    if (w & 0x0FC000F0) == 0x00000090: return "MUL" if not (w & 0x200000) else "MLA"
    if (w & 0x0F8000F0) == 0x00800090: return "MULL"
    if (w & 0x0FB00FF0) == 0x01000090: return "SWP"
    if (w & 0x0E000090) == 0x00000090 and (w & 0x60): return "LDRH/SB/SH" if w & 0x100000 else "STRH"
    if (w & 0x0C000000) == 0x04000000: return ("LDR" if w & 0x100000 else "STR") + ("B" if w & 0x400000 else "")
    if (w & 0x0E000000) == 0x08000000: return "LDM" if w & 0x100000 else "STM"
    if (w & 0x0FBF0FFF) == 0x010F0000: return "MRS"
    if (w & 0x0DB0F000) == 0x0120F000: return "MSR"
    return "DP%X%s" % ((w >> 21) & 15, "s" if w & 0x100000 else "")
def cls_th(h):
    t = h >> 11
    if (h >> 13) == 0 and (h >> 11) != 3: return "F1shift"
    if (h >> 11) == 3: return "F2addsub"
    if (h >> 13) == 1: return "F3imm"
    if (h >> 10) == 0x10: return "F4alu%d" % ((h >> 6) & 15)
    if (h >> 10) == 0x11: return "F5hi"
    if (h >> 11) == 9: return "F6ldrpc"
    if (h >> 12) == 5: return "F7/8"
    if (h >> 13) == 3: return "F9"
    if (h >> 12) == 8: return "F10"
    if (h >> 12) == 9: return "F11"
    if (h >> 12) == 10: return "F12"
    if (h >> 8) == 0xB0: return "F13"
    if (h >> 12) == 11: return "F14"
    if (h >> 12) == 12: return "F15"
    if (h >> 12) == 13: return "F16"
    return "F18"
cnt = collections.Counter(); ex = {}
bad = 0
for k in range(n):
    seed = s0 + k
    prog = cgprog.program(seed, thumb)
    prevpc = 0x03000000
    for st in range(steps):
        o = (k * steps + st) * rec
        x = struct.unpack("<17I", a[o:o + rec]); y = struct.unpack("<17I", b[o:o + rec])
        if x != y:
            idx = (prevpc - 0x03000000) // (2 if thumb == 1 else 4)
            w = (prog[idx] if not thumb else prog[idx])
            c = (cls_th if thumb == 1 else cls_arm)(w)
            dfs = tuple(names[i] for i in range(17) if x[i] != y[i])
            if thumb == 2:
                rn = (w >> 16) & 15 if c not in ('B',) else 0
                base = cgprog.last_regs[rn] if rn < 5 else 0
                reg = "%02X" % (base >> 24) if c != 'B' else ''
                c = c + "@" + reg + ("(L)" if w & 0x100000 else "(S)")
            cnt[(c, dfs[:2])] += 1; ex.setdefault((c, dfs[:2]), (seed, st, w, [(names[i], x[i], y[i]) for i in range(17) if x[i] != y[i]][:3]))
            bad += 1; break
        prevpc = y[15]
for kk, v in sorted(cnt.items(), key=lambda t: -t[1]): print(v, kk, "ex:", ex[kk][0], ex[kk][1], "%08X" % ex[kk][2], ex[kk][3])
import os
if thumb == 2 and os.path.exists(f"{d}/mm.bin"):
    ma = open(f"{d}/mm.bin", "rb").read(); mb = open(f"{d}/om.bin", "rb").read(); names2 = ["EWRAM", "IWRAM", "PAL", "VRAM", "OAM"]; mc = collections.Counter(); mex = {}
    for k in range(n):
        x = struct.unpack("<5I", ma[k*20:k*20+20]); y = struct.unpack("<5I", mb[k*20:k*20+20])
        for i in range(5):
            if x[i] != y[i]: mc[names2[i]] += 1; mex.setdefault(names2[i], s0 + k)
    print("memória diferente:", dict(mc), "exemplos", mex)
print(f"{n - bad} de {n} sementes iguais")
