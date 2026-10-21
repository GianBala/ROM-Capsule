import sys
# mash_ds.py N : o roteiro do mash9.sh (Start e A em ritmo fixo, toque no centro da tela de baixo de vez em quando)
n = int(sys.argv[1]); out = []
for f in range(200, n - 100, 45): out.append(f"--press {f}:{'start' if (f // 45) % 3 == 0 else 'a'}:4")
for f in range(230, n - 100, 110): out.append(f"--touch {f}:130:153:6")
print(" ".join(out))
