import sys, struct, collections
d, s0, n = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
a = open(f"{d}/m.bin","rb").read(); b = open(f"{d}/o.bin","rb").read(); R = 96
names = ["ciclos","IF"] + [f"dma{k}_{x}" for k in range(4) for x in ("sad","dad","cnt")] + ["pad"]*0
cnt = collections.Counter(); bad = 0; ex = {}
for s in range(n):
    ra = struct.unpack_from("<24I", a, s*R); rb = struct.unpack_from("<24I", b, s*R)
    diffs = []
    for i in range(24):
        if 2 <= i < 14 and (i-2)%3 < 2: continue
        if ra[i] != rb[i]:
            nm = ["ciclos","IF"][i] if i < 2 else (f"dma{(i-2)//3}_{['sad','dad','cnt'][(i-2)%3]}" if i < 14 else ["EWRAM","IWRAM","PAL","VRAM","OAM"][i-14] if i-14 < 5 else f"r{i}")
            diffs.append(nm)
    if diffs:
        bad += 1; cnt[tuple(diffs)] += 1; ex.setdefault(tuple(diffs), (s0+s, ra[0], rb[0]))
print(f"{n-bad} de {n} iguais")
for k, v in cnt.most_common(12): print(v, k, "ex semente/ciclos m,o:", ex[k])
