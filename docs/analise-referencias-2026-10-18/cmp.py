import sys, numpy as np
from PIL import Image
# cmp.py DIR SEED0 N [limiar]: fração de pixels diferentes entre o mGBA (m_) e o nosso motor (o_)
d, s0, n = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); th = int(sys.argv[4]) if len(sys.argv) > 4 else 8
res = []
for s in range(s0, s0 + n):
    a = np.asarray(Image.open(f"{d}/m_{s}.ppm").convert("RGB")).astype(int); b = np.asarray(Image.open(f"{d}/o_{s}.ppm").convert("RGB")).astype(int)
    res.append((s, (np.abs(a - b).max(axis=2) > th).mean() * 100))
v = np.array([r[1] for r in res])
print(f"{n} sementes: iguais (<0,1%) {int((v<0.1).sum())}, diferentes (>=0,1%) {int((v>=0.1).sum())}; média {v.mean():.2f}%; pior {v.max():.2f}%; piores: " + ", ".join(f"{s}:{p:.1f}%" for s,p in sorted(res,key=lambda x:-x[1])[:6]))
