import sys, os, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); import dspaths; S = dspaths.WORK; sys.path.insert(0, D)
from run_g4 import rodar
PARES = [("Platinum", "HeartGold"), ("Diamond", "SoulSilver"), ("Pearl", "HeartGold"), ("HeartGold", "Platinum"), ("SoulSilver", "Diamond"),
         ("Diamond", "Pearl"), ("Diamond", "Platinum"), ("Pearl", "Platinum"), ("Platinum", "Pearl"), ("HeartGold", "SoulSilver"), ("SoulSilver", "HeartGold"),
         ("Diamond", "HeartGold"), ("Pearl", "SoulSilver"), ("Platinum", "SoulSilver"),
         ("Diamond", "Diamond"), ("Pearl", "Pearl"), ("Platinum", "Platinum"), ("HeartGold", "HeartGold"), ("SoulSilver", "SoulSilver")]
PARES += [("Pearl", "Diamond"), ("Platinum", "Diamond"), ("HeartGold", "Diamond"), ("HeartGold", "Pearl"), ("SoulSilver", "Pearl"), ("SoulSilver", "Platinum")]   # os 6 pares ordenados entre jogos diferentes que faltavam: 25 no total (27/11/2026)
if len(sys.argv) > 1: PARES = [p for p in PARES if f"{p[0]}-{p[1]}" in sys.argv[1:]]
out = open(f"{S}/res/matriz_g4.txt", "a", encoding="utf-8")
for ga, gb in PARES:
    t0 = time.time()
    r = rodar(ga, gb, f"{ga}_{gb}")
    if r is None: linha = f"{ga} (entra) x {gb} (líder): sessão não subiu"
    else:
        oka, okb, t, links = r
        linha = f"{ga} (entra) x {gb} (líder): luta A={oka} B={okb} quadros={t} conexoes={sorted(set(links))} ({time.time()-t0:.0f}s)"
    print(linha, flush=True); out.write(linha + "\n"); out.flush()
