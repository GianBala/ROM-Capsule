import sys, struct, collections
sys.path.insert(0, ".")
import cgprog, cls
# compara por endereço: o programa só salta para frente, então cada pc ocorre uma vez; a referência pode executar duas instruções por chamada
d, s0, n, steps, thumb = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
a = open(f"{d}/m.bin","rb").read(); b = open(f"{d}/o.bin","rb").read(); REC=68; SEED=steps*REC+4
names=[f"r{i}" for i in range(15)]+["pc","cpsr"]
bad=0; groups=collections.defaultdict(list)
for s in range(n):
    base=s*SEED
    ra={}; rb={}; order=[]
    for st in range(steps):
        x=struct.unpack_from("<17I",a,base+st*REC); y=struct.unpack_from("<17I",b,base+st*REC)
        ra.setdefault(x[15], x); rb.setdefault(y[15], y); order.append(y[15])
    first=None
    for pc in order:
        if pc in ra and ra[pc]!=rb[pc]:
            first=(pc, ra[pc], rb[pc]); break
    if first:
        bad+=1
        pc=first[0]
        # a instrução que produziu este estado é a anterior na ordem do nosso motor
        i=order.index(pc); prev=0x02001000 if i==0 else order[i-1]
        w=cgprog.program(s0+s, thumb); idx=(prev-0x02001000)//(2 if thumb else 4)
        wd=w[idx] if 0<=idx<len(w) else 0
        c=cls.cls_th(wd) if thumb else cls.cls_arm(wd)
        groups[c].append((s0+s, hex(wd), [(names[j], hex(first[1][j]), hex(first[2][j])) for j in range(17) if first[1][j]!=first[2][j]][:3]))
print(f"{n-bad} de {n} iguais")
for c,v in sorted(groups.items(), key=lambda x:-len(x[1]))[:10]: print(len(v), c, v[0])
