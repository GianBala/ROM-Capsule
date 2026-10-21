import sys, struct, collections
d, s0, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
a = open(f"{d}/m.bin","rb").read(); b = open(f"{d}/o.bin","rb").read()
REC = 17*4; SEED = steps*REC + 4
names = [f"r{i}" for i in range(15)] + ["pc", "cpsr"]
bad = 0; cnt = collections.Counter(); ex = {}
for s in range(n):
    base = s*SEED; first = None
    for st in range(steps):
        ra = struct.unpack_from("<17I", a, base+st*REC); rb = struct.unpack_from("<17I", b, base+st*REC)
        if ra != rb:
            diffs = [names[i] for i in range(17) if ra[i] != rb[i]]
            first = (st, diffs, ra, rb); break
    if first is None and a[base+steps*REC:base+SEED] != b[base+steps*REC:base+SEED]: first = (steps, ["mem"], None, None)
    if first:
        bad += 1; key = ",".join(first[1][:3]); cnt[key] += 1; ex.setdefault(key, (s0+s, first[0], [(names[i], hex(first[2][i]), hex(first[3][i])) for i in range(17) if first[2] and first[2][i] != first[3][i]][:4]))
print(f"{n-bad} de {n} iguais")
for k, v in cnt.most_common(10): print(v, k, ex[k])
