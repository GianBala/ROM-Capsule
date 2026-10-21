import sys, struct, collections, importlib.util
sys.path.insert(0, ".")
import cgprog
import os
BASE = 0x08001000 if os.environ.get("CG_ROM") else 0x03000000
import cls
ns = {'cls_arm': cls.cls_arm, 'cls_th': cls.cls_th}
d, s0, n, steps, thumb = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
a = struct.unpack(f"<{n*steps}I", open(f"{d}/mc.bin","rb").read()); b = struct.unpack(f"<{n*steps}I", open(f"{d}/oc.bin","rb").read())
tr = open(f"{d}/m.bin","rb").read(); rec = 17
st = collections.defaultdict(lambda: [0, 0, 0])
for s in range(n):
    w = cgprog.program(s0 + s, thumb)
    SB = BASE + (0x200 * s if os.environ.get('CG_ROM') else 0)
    pcs = [SB] + [struct.unpack_from("<I", tr, (s*steps + i)*rec*4 + 15*4)[0] for i in range(steps - 1)]
    for i in range(steps):
        pm = a[s*steps + i - 1] if i else 0; po = b[s*steps + i - 1] if i else 0
        dm = a[s*steps + i] - pm; do = b[s*steps + i] - po
        idx = (pcs[i] - SB) // (2 if thumb == 1 else 4)
        if idx >= len(w): continue
        cls = ns["cls_th"](w[idx]) if thumb == 1 else ns["cls_arm"](w[idx])
        e = st[cls]; e[0] += 1; e[1] += dm - do; e[2] += (dm != do)
for k, (c, sd, nd) in sorted(st.items(), key=lambda x: -abs(x[1][1])):
    if nd: print(f"{k:14s} n={c:5d} dif_total(mGBA-nosso)={sd:6d} passos_diferentes={nd}")
