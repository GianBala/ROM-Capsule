import sys, struct
d, s0, n = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
a = open(f"{d}/m.bin","rb").read(); b = open(f"{d}/o.bin","rb").read()
ra = [struct.unpack_from("<8H", a, i*16) for i in range(len(a)//16)]; rb = [struct.unpack_from("<8H", b, i*16) for i in range(len(b)//16)]
def split(r):
    out=[]; cur=[]
    for x in r:
        if x[0]==0xFFFF and x[4]==0xFFFF and x[1]==0xFFFF: out.append(cur); cur=[]
        else: cur.append(x)
    return out
A=split(ra); B=split(rb); bad=0; ex=[]
for s,(x,y) in enumerate(zip(A,B)):
    if x!=y:
        bad+=1
        if len(ex)<8:
            k=next((i for i,(p,q) in enumerate(zip(x,y)) if p!=q), None)
            ex.append((s0+s,k,x[k] if k is not None else None,y[k] if k is not None else None))
print(f"{len(A)-bad} de {len(A)} iguais")
for e in ex: print(e)
