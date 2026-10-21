import sys, struct, collections
d, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
a = struct.unpack(f"<{n*steps}I", open(f"{d}/mc.bin","rb").read()); b = struct.unpack(f"<{n*steps}I", open(f"{d}/oc.bin","rb").read())
tot = collections.Counter(); same = 0; diffs = []
for s in range(n):
    ma, ob = a[s*steps:(s+1)*steps], b[s*steps:(s+1)*steps]
    tot[(ma[-1]-ob[-1])] += 1
    if ma[-1] == ob[-1]: same += 1
print("sementes com o mesmo total:", same, "de", n)
print("diferença (mGBA - nosso) no total dos passos:", sorted(tot.items())[:12])
