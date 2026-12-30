def nada(l):return None
def viv(l,q):
    g=l.g.g;gr=l.grupo('eu')
    hp=[m['hp'] if g==3 else m[1] for m in gr];at=l.pi[l.i] if g==3 else l.campo()
    v=[i for i,h in enumerate(hp) if h and i!=at];return ('t',v[q%len(v)]) if v else None
def trA(l):return viv(l,l.turno) if l.turno in(2,5,7) else None
def trB(l):return viv(l,l.turno+1) if l.turno in(3,7) else None
def fug(l):return ('f',) if l.turno==3 else None
