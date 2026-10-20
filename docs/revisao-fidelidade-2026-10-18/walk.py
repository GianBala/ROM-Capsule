import random, sys
# walk.py SEED INICIO FIM : roteiro de entradas (a partir do título: start, A p/ continuar, depois passeio aleatório determinístico)
seed, t0, t1 = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]); r = random.Random(seed)
out = [f"--press 300:start:5", "--press 400:a:5", "--press 480:a:5", "--press 560:a:5", "--press 640:a:5"]
f = t0
while f < t1:
    b = r.choice(["up","down","left","right","left","right","up","down","a","a","b","start"]); h = 8 if b in "ab" or b == "start" else r.choice([10, 16, 24])
    out.append(f"--press {f}:{b}:{h}"); f += h + r.choice([6, 10, 18, 30])
print(" ".join(out))
