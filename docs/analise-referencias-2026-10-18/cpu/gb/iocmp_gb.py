import sys
d=sys.argv[1]; a=open(f"{d}/m.bin","rb").read(); b=open(f"{d}/o.bin","rb").read()
lab=["inicial","gravar 00","gravar FF","gravar AA","gravar 55"]
rows=[]
for ai in range(129):
    addr=0xFF00+ai if ai<128 else 0xFFFF
    ra=a[ai*5:ai*5+5]; rb=b[ai*5:ai*5+5]
    if ra!=rb:
        rows.append((addr,[ (lab[i], ra[i], rb[i]) for i in range(5) if ra[i]!=rb[i]]))
print(len(rows),"registradores com diferença")
for addr,ds in rows: print(f"{addr:04X}:", "; ".join(f"{l}: mGBA {x:02X} nosso {y:02X}" for l,x,y in ds))
