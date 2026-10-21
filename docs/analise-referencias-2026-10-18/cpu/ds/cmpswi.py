import sys, struct
d, n = sys.argv[1], int(sys.argv[2]); regs=[int(x) for x in sys.argv[3].split(",")]
a=open(f"{d}/m.bin","rb").read(); b=open(f"{d}/o.bin","rb").read(); R=24+0x400
mem=0; rg=0; ex=[]
for s in range(n):
    ra=struct.unpack_from("<6I",a,s*R); rb=struct.unpack_from("<6I",b,s*R)
    if ra[4]!=rb[4] or a[s*R+24:(s+1)*R]!=b[s*R+24:(s+1)*R]: mem+=1; 
    if any(ra[r]!=rb[r] for r in regs):
        rg+=1
        if len(ex)<3: ex.append((s+1,[hex(ra[r]) for r in regs],[hex(rb[r]) for r in regs]))
print(f"memória diferente {mem}, registradores diferentes {rg} de {n}", ex)
