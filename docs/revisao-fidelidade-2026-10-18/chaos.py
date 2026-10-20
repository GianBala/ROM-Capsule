import random, sys
# chaos.py SISTEMA SEED FRAMES : botões aleatórios (e toques no DS) a partir do título
sysn, seed, n = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); r = random.Random(seed)
btn = ["a"]*8 + ["b"]*2 + ["start"]*2 + ["select"] + ["up", "down", "left", "right"]*2
if sysn == "nds": btn += ["x", "y", "l", "r"]
elif sysn == "gba": btn += ["l", "r"]
out = []
step = 11 if sysn == 'nds' else max(11, (n - 450) // 240)
for f in range(450, n, step): out.append(f"--press {f}:{r.choice(btn)}:{r.choice([3,4,6,12])}")
if sysn == "nds":
    for f in range(500, n, 70): out.append(f"--touch {f}:{r.randint(0,255)}:{r.randint(0,191)}:{r.choice([4,8,20])}")
print(" ".join(out))
