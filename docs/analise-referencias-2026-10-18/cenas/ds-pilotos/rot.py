"""Converte um roteiro do ds.py ("wN", "@N", "botao:HxN", "tap=X,Y,H") em eventos e o executa numa sessão Live (as duas janelas em passo de bloqueio)."""
def eventos(rot, f0=200):
    f = f0; ev = []
    for tok in rot.split():
        if tok[0] == "w" and tok[1:].isdigit(): f += int(tok[1:]); continue
        if tok[0] == "@" and tok[1:].isdigit(): f = int(tok[1:]); continue
        if tok.startswith("tap="):
            v = [int(x) for x in tok[4:].split(",")]; h = v[2] if len(v) > 2 else 8
            ev.append((f, "tap", v[0], v[1], h)); f += h + 20; continue
        rep = 1
        if "x" in tok and not tok.startswith("x") and tok.rsplit("x", 1)[1].isdigit(): tok, r = tok.rsplit("x", 1); rep = int(r)
        hold = 4
        if ":" in tok: tok, h = tok.split(":"); hold = int(h)
        for _ in range(rep): ev.append((f, "key", tok, hold)); f += hold + 14
    return ev

def executa(L, ra, rb, ate, f0=200, frame0=0):
    """ra/rb: roteiros de A e B; ate: quadro absoluto onde parar. Os quadros do roteiro contam desde o início do processo (frame0 = quadro atual da sessão)."""
    evs = sorted([(e[0], "a") + e[1:] for e in eventos(ra, f0)] + [(e[0], "b") + e[1:] for e in eventos(rb, f0)], key=lambda e: e[0])
    t = frame0
    for e in evs:
        if e[0] < t: continue
        if e[0] > ate: break
        if e[0] > t: L.run(e[0] - t); t = e[0]
        if e[2] == "key": L.key(e[1], e[3], e[4])
        else: L.tap(e[1], e[3], e[4], e[5])
    if ate > t: L.run(ate - t); t = ate
    return t
