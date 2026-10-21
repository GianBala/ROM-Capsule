import sys, struct
sys.path.insert(0, ".")
import cgprog
d, s0, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]); lim = int(sys.argv[5]) if len(sys.argv) > 5 else 30
a = open(f"{d}/m.bin", "rb").read(); b = open(f"{d}/o.bin", "rb").read(); rec = 68
shown = 0
for k in range(n):
    prog = cgprog.program(s0 + k, 2); regs0 = cgprog.last_regs
    prev = list(regs0) + [0x03000000, 0]; prevpc = 0x03000000
    for st in range(steps):
        o = (k * steps + st) * rec
        x = struct.unpack("<17I", a[o:o + rec]); y = struct.unpack("<17I", b[o:o + rec])
        if x != y:
            w = prog[(prevpc - 0x03000000) // 4]
            rn = (w >> 16) & 15
            print(f"seed {s0+k} passo {st}: {w:08X} Rn=r{rn}={x[rn] if False else prev[rn]:08X} (antes) -> diffs: " + "; ".join(f"r{i} ref {x[i]:08X} nosso {y[i]:08X}" for i in range(15) if x[i] != y[i]))
            shown += 1; break
        prev = list(x[:15]) + [0, 0]; prevpc = y[15]
    if shown >= lim: break
