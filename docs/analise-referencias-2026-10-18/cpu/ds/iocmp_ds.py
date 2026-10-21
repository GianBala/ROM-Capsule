import sys, struct
lab=["inicial","00","FFFF","AAAA","5555"]
def cmp(d, lo, hi, name):
    try: a=open(f"{d}/m.bin","rb").read(); b=open(f"{d}/o.bin","rb").read()
    except Exception as e: print(name, "sem dados", e); return []
    n=min(len(a),len(b))//10
    rows=[]
    for i in range(n):
        addr=lo+2*i; ra=struct.unpack_from("<5H",a,i*10); rb=struct.unpack_from("<5H",b,i*10)
        if ra!=rb: rows.append((addr,[(lab[k],ra[k],rb[k]) for k in range(5) if ra[k]!=rb[k]]))
    print(name, f"{len(rows)} endereços diferentes de {n}")
    return rows
rows=[]
rows+=cmp("io9/a",0x04000000,0,"ARM9 0000-037F")
rows+=cmp("io9/b",0x04000380,0,"ARM9 0380-07FF")
rows+=cmp("io9/c",0x04000800,0,"ARM9 0800-0FFF")
rows+=cmp("io9/d",0x04001000,0,"ARM9 1000-10FF")
for addr,ds in rows: print(f"9 {addr:08X}: "+"; ".join(f"{l}: mel {x:04X} nosso {y:04X}" for l,x,y in ds))
r7=[]
r7+=cmp("io7/a",0x04000000,0,"ARM7 0000-03FF")
r7+=cmp("io7/b",0x04000400,0,"ARM7 0400-05FF")
for addr,ds in r7: print(f"7 {addr:08X}: "+"; ".join(f"{l}: mel {x:04X} nosso {y:04X}" for l,x,y in ds))
