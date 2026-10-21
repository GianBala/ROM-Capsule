import sys, struct, collections
d, s0, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
a = open(f"{d}/m.bin","rb").read(); b = open(f"{d}/o.bin","rb").read()
ca = struct.unpack(f"<{n*steps}I", open(f"{d}/mc.bin","rb").read()); cb = struct.unpack(f"<{n*steps}I", open(f"{d}/oc.bin","rb").read())
R = 24; REC = steps*R + 16
names = ["A","F","B","C","D","E","H","L","SP","PC","IME"]
bad = 0; cnt = collections.Counter(); ex = {}; cycbad = 0
sys.path.insert(0, ".")
for s in range(n):
    base = s*REC; first = None
    for st in range(steps):
        ra = struct.unpack_from("<12H", a, base+st*R); rb = struct.unpack_from("<12H", b, base+st*R)
        if ra[:11] != rb[:11]:
            diffs = [names[i] for i in range(11) if ra[i] != rb[i]]
            first = (st, diffs, ra[:11], rb[:11]); break
    ha = struct.unpack_from("<4I", a, base+steps*R); hb = struct.unpack_from("<4I", b, base+steps*R)
    if first is None and ha != hb:
        first = (steps, ["mem"+str([i for i in range(4) if ha[i]!=hb[i]])], None, None)
    cd = [i for i in range(steps) if ca[s*steps+i] != cb[s*steps+i]]
    if first: bad += 1; key = ",".join(first[1]); cnt[key] += 1; ex.setdefault(key, (s0+s, first[0]))
    elif cd:
        cycbad += 1; k0 = cd[0]; opw = struct.unpack_from('<12H', a, base+k0*R)[11]
        ex.setdefault('ciclos', []).append((s0+s, k0, ca[s*steps+k0], cb[s*steps+k0], '%02X %02X' % (opw & 255, opw >> 8)))
print(f"estado igual em {n-bad} de {n}; só ciclos diferentes em {cycbad}")
for k, v in cnt.most_common(12): print(v, k, ex[k])
if "ciclos" in ex:
    for e in ex["ciclos"][:10]: print("ciclos:", e)
