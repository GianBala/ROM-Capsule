import random, sys
# walkds.py SEED T0 T1 : Start+A p/ continuar, depois passeio aleatório determinístico (sem toques)
seed, t0, t1 = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]); r = random.Random(seed)
out = ["--press 700:start:5"] + [f"--press {f}:a:5" for f in range(900, t0, 60)]
f = t0
while f < t1:
    b = r.choice(["up","down","left","right","left","right","up","down","a","b","start","x"]); h = 8 if b in ("a","b","start","x") else r.choice([14, 24, 36])
    out.append(f"--press {f}:{b}:{h}"); f += h + r.choice([10, 20, 40])
print(" ".join(out))
