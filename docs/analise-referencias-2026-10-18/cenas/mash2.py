import sys
# mash2.py N [ATÉ]: como o mash_ds.py (Start e A em ritmo fixo), mas o toque alterna entre pontos prováveis de botões da tela de baixo: Sim, Menino, Menina, OK do teclado e o centro
n = int(sys.argv[1]); upto = int(sys.argv[2]) if len(sys.argv) > 2 else n; out = []
for f in range(200, n - 100, 45):
    if f < upto: out.append(f"--press {f}:{'start' if (f // 45) % 3 == 0 else 'a'}:4")
pts = [(120, 80), (64, 100), (120, 117), (190, 100), (232, 176), (130, 153)]
for i, f in enumerate(range(230, n - 100, 70)):
    if f < upto: x, y = pts[i % len(pts)]; out.append(f"--touch {f}:{x}:{y}:20")
print(" ".join(out))
