import sys, struct
# cmp.py PASTA S0 N PASSOS THUMB: acha a primeira diferença de cada semente
d, s0, n, steps, thumb = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
a = open(f"{d}/m.bin", "rb").read(); b = open(f"{d}/o.bin", "rb").read()
rec = 17 * 4; names = [f"r{i}" for i in range(15)] + ["pc", "cpsr"]
bad = 0
for k in range(n):
    for st in range(steps):
        o = (k * steps + st) * rec
        x = struct.unpack("<17I", a[o:o + rec]); y = struct.unpack("<17I", b[o:o + rec])
        if x != y:
            diffs = [f"{names[i]}: ref {x[i]:08X} nosso {y[i]:08X}" for i in range(17) if x[i] != y[i]]
            print(f"semente {s0 + k} passo {st}: " + "; ".join(diffs[:4])); bad += 1; break
print(f"{n - bad} de {n} sementes iguais")
