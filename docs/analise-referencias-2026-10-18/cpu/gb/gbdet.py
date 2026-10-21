import sys, struct, subprocess
d, seed, s0, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
a = open(f"{d}/m.bin","rb").read(); b = open(f"{d}/o.bin","rb").read(); R=24; REC=steps*R+16
s = seed - s0
print(subprocess.run(["./progprint", str(seed)], capture_output=True, text=True).stdout)
prog = [int(x,16) for x in subprocess.run(["./progprint", str(seed)], capture_output=True, text=True).stdout.split("prog:")[1].split()]
names = ["A","F","B","C","D","E","H","L","SP","PC","IME"]
prev_pc = 0xC100
for st in range(steps):
    ra = struct.unpack_from("<12H", a, s*REC+st*R); rb = struct.unpack_from("<12H", b, s*REC+st*R)
    off = prev_pc - 0xC100
    op = prog[off:off+3] if 0 <= off < 94 else []
    flag = "" if ra[:11]==rb[:11] else "  <-- DIFERE"
    print(f"{st:2d} pc={prev_pc:04X} op={' '.join('%02X'%x for x in op)}  mGBA " + " ".join(f"{names[i]}={ra[i]:X}" for i in range(11)) + flag)
    if flag: print("          ours " + " ".join(f"{names[i]}={rb[i]:X}" for i in range(11))); break
    prev_pc = ra[9]
