import sys, struct, collections
sys.path.insert(0, ".")
import cgprog
d, s0, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
a = open(f"{d}/m.bin", "rb").read(); b = open(f"{d}/o.bin", "rb").read(); rec = 68
cnt = collections.Counter(); ex = {}
for k in range(n):
    prog = cgprog.program(s0 + k, 2); prev = list(cgprog.last_regs) + [0, 0]; prevpc = 0x03000000
    for st in range(steps):
        o = (k * steps + st) * rec
        x = struct.unpack("<17I", a[o:o + rec]); y = struct.unpack("<17I", b[o:o + rec])
        if x != y:
            w = prog[(prevpc - 0x03000000) // 4]; rn = (w >> 16) & 15
            kind = "?"
            if (w & 0x0C000000) == 0x04000000:
                off = w & 0xFFF; u = (w >> 23) & 1; p = (w >> 24) & 1; addr = (prev[rn] + (off if u else -off)) if p else prev[rn]
                kind = ("LDR" if w & 0x100000 else "STR") + ("B" if w & 0x400000 else "")
            elif (w & 0x0E000090) == 0x00000090 and (w & 0x60):
                off = ((w >> 4) & 0xF0) | (w & 15); u = (w >> 23) & 1; p = (w >> 24) & 1; addr = (prev[rn] + (off if u else -off)) if p else prev[rn]
                kind = {1: "LDRH", 2: "LDRSB", 3: "LDRSH"}[(w >> 5) & 3] if w & 0x100000 else "STRH"
            elif (w & 0x0E000000) == 0x08000000:
                addr = prev[rn]; kind = "LDM" if w & 0x100000 else "STM"
            elif (w & 0x0FB00FF0) == 0x01000090:
                addr = prev[rn]; kind = "SWPB" if w & 0x400000 else "SWP"
            else: addr = 0
            addr &= 0xFFFFFFFF
            key = (kind, "%02X" % (addr >> 24), addr & 3)
            cnt[key] += 1; ex.setdefault(key, (s0 + k, st, "%08X" % w, "%08X" % addr, [(i, "%08X" % x[i], "%08X" % y[i]) for i in range(15) if x[i] != y[i]][:2]))
            break
        prev = list(x[:15]) + [0, 0]; prevpc = y[15]
for kk, v in sorted(cnt.items(), key=lambda t: (t[0][1], t[0][0], t[0][2])): print(v, kk, ex[kk])
